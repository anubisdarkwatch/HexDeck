#pragma once
// The spectrum of a band, from raw samples of the radio. Arithmetic only, so it
// also runs on a PC (crowpanel-p4/tests/waves.cpp); Capture.h gets the samples.
//
// A sweep stops at a few channels per band. At each stop short snapshots at
// 40 MS/s are turned into power per frequency, of which the middle 20 MHz count.
// The C5 has no floating point unit, so the transform works in integers.
#include <cmath>
#include <cstdint>
#include <cstring>
#include <algorithm>

namespace waves {
constexpr int Fft=256, Columns=100;    // a sweep is this many levels, low to high frequency
constexpr int Samples=1024;            // per snapshot
constexpr int Block=32;                // samples averaged to find a jump of the offset
constexpr int KHz=40000;               // sample rate
constexpr int Quiet=8, Loudest=63;     // the level of the noise floor, and the most; 1 dB apart. 0: not heard
constexpr uint8_t stops2[]={1,3,5,7,9,11,13};
constexpr uint8_t stops5[]={36,40,44,48,52,56,60,64,100,104,108,112,116,120,124,128,132,136,140,144,149,153,157,161,165};

inline int stops(bool five) { return five?sizeof(stops5):sizeof(stops2); }
inline int channel(bool five,int stop) { return five?stops5[stop]:stops2[stop]; }
// Where a column lies: at which stop, and its edges in kHz from that stop's centre.
// 2.4 GHz: 2402 to 2482 MHz without a gap. 5 GHz: four columns per channel.
struct Place { int stop,from,to; };
inline Place place(bool five,int column) {
    if (five) return {column/4,-10000+5000*(column%4),-5000+5000*(column%4)};
    const int from=800*column, stop=std::clamp((from+400-5000)/10000,0,int(sizeof(stops2))-1);
    return {stop,from-10000-10000*stop,from-9200-10000*stop};
}

// The same column seen from another stop. At 2.4 GHz neighbouring stops overlap,
// so a burst caught at one of them does not end at a seam. False: out of its reach.
inline bool seen(bool five,int column,int stop,Place &p) {
    p=place(five,column);
    if (p.stop==stop) return true;
    if (five) return false;
    const int shift=10000*(p.stop-stop);
    p={stop,p.from+shift,p.to+shift};
    return p.from>=-10000 && p.to<=10000;
}
// Wi-Fi comes in bursts: more snapshots per stop miss fewer. 5 GHz has too many stops for that.
inline int shots(bool five) { return five?3:6; }

struct Tables {
    int16_t cosine[Fft], hann[Fft]; uint8_t mirror[Fft];
    Tables() {
        for (int i=0;i<Fft;++i) {
            const float c=std::cos(6.2831853f*i/Fft);
            cosine[i]=int16_t(std::lround(4096*c)); hann[i]=int16_t(std::lround(2048*(1-c)));
            int m=0; for (int b=0;b<8;++b) m|=(i>>b&1)<<(7-b);
            mirror[i]=uint8_t(m);
        }
    }
};
inline const Tables &tables() { static const Tables t; return t; }
inline int32_t re[Fft], im[Fft];
inline void transform() {
    const Tables &t=tables();
    for (int i=0;i<Fft;++i) if (t.mirror[i]>i) { std::swap(re[i],re[t.mirror[i]]); std::swap(im[i],im[t.mirror[i]]); }
    for (int half=1;half<Fft;half*=2) for (int k=0;k<half;++k) {
        const int turn=k*(Fft/2/half), c=t.cosine[turn], s=-t.cosine[(turn+Fft*3/4)%Fft];      // e^-i
        for (int a=k;a<Fft;a+=2*half) {
            const int b=a+half;
            const int32_t x=(re[b]*c-im[b]*s)>>12, y=(re[b]*s+im[b]*c)>>12;
            re[b]=re[a]-x; im[b]=im[a]-y; re[a]+=x; im[a]+=y;
        }
    }
}

// One sweep in the making, and what is remembered from one to the next.
struct Sweep {
    bool five=false;
    uint64_t power[Columns];           // the strongest seen, averaged over the column's bins
    uint64_t rough[Columns];           // the weakest seen in parts with a jump, for want of better
    uint32_t noise=0;                  // of the quietest snapshot, per sample
    int clipped=0, taken=0;
    int gain=40, most=60, wait=0;
    float floor=0; bool known=false;   // the noise floor in dB
    uint8_t level[Columns];            // the finished sweep

    void open(bool upper) { five=upper; gain=std::min(40,most); wait=0; known=false; begin(); }
    void begin() { memset(power,0,sizeof(power)); memset(rough,0,sizeof(rough)); noise=~0u; clipped=taken=0; }
    // Samples as the radio delivers them: I in bits 0-9 and Q in bits 10-19, signed.
    // Its Q is negated. Taken as it is, every stop would come out mirrored.
    // Returns how many quarters of the snapshot were good.
    //
    // When the receiver changes its gain, its offset jumps. Such a jump looks like
    // a signal at the centre of the stop, several MHz wide. It gives itself away by
    // power in the averages of 0.8 us, where a Wi-Fi signal has next to none.
    // Strong bursts cause these jumps, so what stands well above the jump's own
    // spectrum, which falls with the square of the frequency, still counts.
    int add(int stop,const uint32_t *raw) {
        const Tables &t=tables();
        int good=0;
        for (int part=0;part<Samples/Fft;++part,raw+=Fft) {
            int32_t mi=0,mq=0;
            for (int n=0;n<Fft;++n) {
                re[n]=int32_t(raw[n]<<22)>>22; im[n]=-(int32_t(raw[n]<<12)>>22);
                clipped+=abs(re[n])>=510 || abs(im[n])>=510;
                mi+=re[n]; mq+=im[n];
            }
            mi/=Fft; mq/=Fft;
            uint32_t sum=0, slow=0;
            for (int n=0;n<Fft;n+=Block) {
                int32_t bi=0,bq=0;
                for (int k=n;k<n+Block;++k) { bi+=re[k]-mi; bq+=im[k]-mq; }
                bi/=Block; bq/=Block;
                slow+=(bi*bi+bq*bq)*Block;
            }
            for (int n=0;n<Fft;++n) {
                re[n]-=mi; im[n]-=mq;
                sum+=re[n]*re[n]+im[n]*im[n];
                re[n]=re[n]*t.hann[n]>>10; im[n]=im[n]*t.hann[n]>>10;
            }
            noise=std::min(noise,sum/Fft);
            const bool jump=slow>sum/6;
            good+=!jump;
            transform();
            for (int c=0;c<Columns;++c) {
                Place p;
                if (!seen(five,c,stop,p)) continue;
                uint64_t all=0; int bins=0;
                // The middle bins hold the receiver's own offset, not a signal.
                for (int k=bin(p.from);k<bin(p.to);++k) if (k<-1 || k>1) {
                    const int64_t a=re[k&(Fft-1)], b=im[k&(Fft-1)];
                    all+=a*a+b*b; ++bins;
                }
                if (!bins) continue;
                all=all/bins+1;
                const int near=p.from>0?bin(p.from):p.to<0?-bin(p.to):0;       // the bin next to the centre
                if (!jump || (near && all>4*415ull*slow/(near*near))) power[c]=std::max(power[c],all);
                else if (!rough[c] || all<rough[c]) rough[c]=all;
            }
        }
        ++taken;
        return good;
    }
    static int bin(int khz) { return int(std::floor(khz*float(Fft)/KHz+.5f)); }
    // Turns the sweep into levels above the noise floor and sets the gain for the next.
    void finish() {
        for (int c=0;c<Columns;++c) if (!power[c]) power[c]=rough[c];
        // What was left out at a stop's centre: loud on both sides means loud between.
        for (int c=0;c<Columns;++c) {
            const Place p=place(five,c);
            if (p.from>0 || p.to<0) continue;
            const int left=five?c/4*4:std::max(c-1,0), right=five?c/4*4+3:std::min(c+1,Columns-1);
            power[c]=std::max(power[c],std::min(power[left],power[right]));
        }
        float db[Columns], sorted[Columns]; int heard=0;
        for (int c=0;c<Columns;++c) if (power[c]) sorted[heard++]=db[c]=10*std::log10(float(power[c]));
        if (heard) {
            std::nth_element(sorted,sorted+heard/5,sorted+heard);
            const float low=sorted[heard/5];
            floor=!known || low<floor?low:floor+std::min(.3f,low-floor); known=true;
        }
        for (int c=0;c<Columns;++c)
            level[c]=power[c]?uint8_t(std::clamp(int(std::lround(db[c]-floor))+Quiet,1,Loudest)):0;
        if (wait) --wait;
        int next=gain;
        if (clipped>taken*4) { next-=4; wait=20; }          // too loud: back off, and stay there a while
        else if (noise<14) { if (!wait) next+=2; }
        else if (noise>120) next-=2;
        next=std::clamp(next,4,std::max(4,most));
        if (next!=gain) { gain=next; known=false; }
        begin();
    }
    // One character per level, from '0' up.
    void write(char *out) const { for (int c=0;c<Columns;++c) out[c]=char('0'+level[c]); out[Columns]=0; }
};
}
