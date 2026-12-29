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

// Where analog video cameras transmit. The chip hears no further up than this.
constexpr uint8_t stopsVideo[]={100,104,108,112,116,120,124,128,132,136,140,144,149,153,157,161,165,169,173,177};

// Which stops: 0 for 2.4 GHz, 1 for 5 GHz, 2 for video.
inline int stops(int band) { return band==2?sizeof(stopsVideo):band?sizeof(stops5):sizeof(stops2); }
inline int channel(int band,int stop) { return band==2?stopsVideo[stop]:band?stops5[stop]:stops2[stop]; }
// Where a column lies: at which stop, and its edges in kHz from that stop's centre.
// 2.4 GHz: 2402 to 2482 MHz without a gap. Else four columns per channel;
// the video stops leave the last twenty empty.
struct Place { int stop,from,to; };
inline Place place(int band,int column) {
    if (band) return {column/4,-10000+5000*(column%4),-5000+5000*(column%4)};
    const int from=800*column, stop=std::clamp((from+400-5000)/10000,0,int(sizeof(stops2))-1);
    return {stop,from-10000-10000*stop,from-9200-10000*stop};
}

// The same column seen from another stop. At 2.4 GHz neighbouring stops overlap,
// so a burst caught at one of them does not end at a seam. False: out of its reach.
inline bool seen(int band,int column,int stop,Place &p) {
    p=place(band,column);
    if (p.stop==stop) return true;
    if (band) return false;
    const int shift=10000*(p.stop-stop);
    p={stop,p.from+shift,p.to+shift};
    return p.from>=-10000 && p.to<=10000;
}
// Wi-Fi comes in bursts: more snapshots per stop miss fewer. 5 GHz has too many stops for that.
inline int shots(int band) { return band?3:6; }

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
//
// The receiver sets its gain by itself, and none of the ways tried here changes
// that: high in silence, low while something strong is on the air. But each sample
// tells the gain it was taken at. So the noise is learned for every gain, and what
// is heard counts by how far it lies above the noise of its own gain.
struct Sweep {
    static constexpr float None=-99;
    static constexpr float Step=.75f;  // dB per step of the gain, at the least
    static constexpr float Least=26;   // rounding alone makes this much noise
    int five=0;                        // the band, as above
    bool told=true;                    // told: the samples do carry their gain
    int even=0, odd=0;                 // parts at one gain, and parts across a change
    int taken=0;
    float noise[256];                  // per gain, in dB; None: not known
    uint8_t heardAt[256];              // how many parts it was learned from, up to 255
    int sweeps=0;                      // finished since the band was opened
    float best[Columns];               // the strongest at each column, as a ratio to the noise
    float poor[Columns];               // the weakest in parts with a jump, for want of better
    int lowest=0, highest=0;           // the gains of the last sweep
    int from=255, to=0;
    uint8_t level[Columns];            // the finished sweep

    void open(int band) { five=band; told=true; even=odd=sweeps=0; forget(); begin(); }
    // The first sweeps only teach the noise.
    bool ready() const { return sweeps>(five?1:2); }
    void forget() { std::fill(noise,noise+256,None); memset(heardAt,0,sizeof(heardAt)); }
    void begin() {
        std::fill(best,best+Columns,0.f); std::fill(poor,poor+Columns,0.f);
        taken=0; from=255; to=0;
    }
    // Near the least that is heard at this gain, as traffic only ever adds to the noise.
    // A few parts are far too quiet, where the gain was just changing. One of them
    // must not pull the noise down, or the whole band lights up: hence small steps.
    void learn(int gain,float heard) {
        float &n=noise[gain]; uint8_t &count=heardAt[gain];
        const bool early=count<20;
        if (n==None) n=heard;
        else if (heard<n) n-=early?std::max(.4f,(n-heard)/4):std::min(.4f,n-heard);
        else n+=early?.2f:.04f;
        if (count<255) ++count;
    }
    // At a low gain there may always be something on the air. But its noise is no
    // higher than that of a higher gain, less the difference.
    float floor(int gain) const {
        float n=noise[gain];
        for (int g=gain+1;g<256;++g) if (heardAt[g]>=20) {
            const float most=std::max(Least,noise[g]-Step*(g-gain));
            if (n==None || most<n) n=most;
        }
        return n;
    }
    // The noise in one part: most of the band around a stop may be busy, but hardly all of it.
    static uint64_t hush() {
        uint64_t some[22]; int n=0;
        for (int k=-57;k<=52;k+=5) {
            uint64_t all=0;
            for (int i=k;i<k+5;++i) { const int64_t a=re[i&(Fft-1)], b=im[i&(Fft-1)]; all+=a*a+b*b; }
            some[n++]=all/5+1;
        }
        std::nth_element(some,some+7,some+n);
        return some[7];
    }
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
            int clipped=0; bool mixed=false;
            int gain=raw[Fft/2]>>20&255;
            for (int n=0;n<Fft;++n) {
                re[n]=int32_t(raw[n]<<22)>>22; im[n]=-(int32_t(raw[n]<<12)>>22);
                clipped+=abs(re[n])>=510 || abs(im[n])>=510;
                mixed|=int(raw[n]>>20&255)!=gain;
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
            if (sum<2*Fft) continue;            // the receiver was off
            ++(mixed?odd:even);
            from=std::min(from,gain); to=std::max(to,gain);
            if (!told) { gain=0; mixed=false; }
            const bool jump=mixed || slow>sum/6;
            good+=!jump;
            transform();
            const float heard=10*std::log10(float(hush()));
            if (!jump && clipped<Fft/16) learn(gain,heard);
            float under=floor(gain);
            if (under==None) under=heard;
            const float scale=std::pow(10.f,-under/10);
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
                const float ratio=float(all)*scale;
                if (!jump || (!mixed && near && all>4*415ull*slow/(near*near))) best[c]=std::max(best[c],ratio);
                else if (poor[c]==0 || ratio<poor[c]) poor[c]=ratio;
            }
        }
        ++taken;
        return good;
    }
    static int bin(int khz) { return int(std::floor(khz*float(Fft)/KHz+.5f)); }
    // Turns the sweep into levels above the noise.
    void finish() {
        const float lift=five?4.7f:7.4f;       // the strongest of many looks at noise lies this far above it
        float db[Columns];
        for (int c=0;c<Columns;++c) {
            const float r=best[c]>0?best[c]:poor[c];
            db[c]=r>0?10*std::log10(r)-lift:None;
        }
        // What was left out at a stop's centre: loud on both sides means loud between.
        for (int c=0;c<Columns;++c) {
            const Place p=place(five,c);
            if (p.from>0 || p.to<0) continue;
            const int left=five?c/4*4:std::max(c-1,0), right=five?c/4*4+3:std::min(c+1,Columns-1);
            db[c]=std::max(db[c],std::min(db[left],db[right]));
        }
        for (int c=0;c<Columns;++c) level[c]=db[c]>None?uint8_t(std::clamp(int(std::lround(db[c]))+Quiet,1,Loudest)):0;
        lowest=std::min(from,to); highest=to;
        // A chip that does not tell its gain has something else there, which changes all the time.
        const bool tells=even>=odd;
        if (tells!=told) { told=tells; forget(); }
        even/=2; odd/=2; ++sweeps;
        begin();
    }
    // One character per level, from '0' up.
    void write(char *out) const { for (int c=0;c<Columns;++c) out[c]=char('0'+level[c]); out[Columns]=0; }
};
}
