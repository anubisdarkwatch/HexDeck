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

// Which way of setting the gain does the receiver follow? Its noise is measured
// at some gains for each way, in dB; the noise has to rise with the gain.
struct Trial {
    static constexpr int Ways=4, Steps=4, Looks=8;
    static constexpr int8_t gains[Steps]={10,25,40,55};
    int8_t db[Ways][Steps]{};
    uint32_t quiet[Looks*4]; int n=0;
    void add(const uint32_t *raw) {
        for (int part=0;part<4;++part,raw+=Fft) {
            int32_t mi=0,mq=0; uint32_t sum=0;
            for (int i=0;i<Fft;++i) { mi+=int32_t(raw[i]<<22)>>22; mq+=int32_t(raw[i]<<12)>>22; }
            mi/=Fft; mq/=Fft;
            for (int i=0;i<Fft;++i) { const int32_t a=(int32_t(raw[i]<<22)>>22)-mi, b=(int32_t(raw[i]<<12)>>22)-mq; sum+=a*a+b*b; }
            if (n<Looks*4) quiet[n++]=sum;
        }
    }
    void step(int way,int k) {
        std::sort(quiet,quiet+n);
        db[way][k]=n?int8_t(std::lround(10*std::log10(quiet[n/4]/float(Fft)+.1f))):-99;       // traffic is louder than the noise
        n=0;
    }
    // The way with the widest rise, or 0 (automatic) if none is followed.
    int best() const {
        int way=0,most=11;
        for (int w=1;w<Ways;++w) {
            bool rises=true;
            for (int k=0;k<Steps;++k) rises&=db[w][k]>-99 && (!k || db[w][k]>=db[w][k-1]-2);
            const int rise=db[w][Steps-1]-db[w][0];
            if (rises && rise>most) { most=rise; way=w; }
        }
        return way;
    }
};

// One sweep in the making, and what is remembered from one to the next.
struct Sweep {
    bool five=false;
    uint64_t power[Columns];           // at this stop: the strongest seen, averaged over the column's bins
    uint64_t rough[Columns];           // the weakest seen in parts with a jump, for want of better
    int clipped=0, taken=0;
    bool steer=true;                   // false when the receiver sets its gain by itself
    int gain=40, most=60, wait=0;
    // The receiver is not equally sensitive at every stop, so each has its own noise floor.
    static constexpr float None=-99;
    static constexpr int Most=64;
    float base[sizeof(stops5)];        // per stop, in dB; None: not known
    float best[Columns], poor[Columns];     // dB above the floor, from the stops so far
    uint64_t quiet[2][Most]; int quiets[2];     // the floor of each part, without and with a jump
    int at=-1;                         // the stop being listened to
    uint32_t loud[256]; int levels=0;  // power per sample of the parts of this sweep
    // How even the receiver is: the lowest and highest floor of the stops, and the
    // widest range of floors at one of them, in dB. For the scanner's own screen.
    float low=None, high=None, spread=0; int shownLow=0, shownHigh=0, shownSpread=0;
    uint8_t level[Columns];            // the finished sweep

    void open(bool upper) { five=upper; gain=std::min(40,most); wait=0; forget(); begin(); }
    void forget() { std::fill(base,base+sizeof(stops5),None); }
    void begin() {
        std::fill(best,best+Columns,None); std::fill(poor,poor+Columns,None);
        clipped=taken=levels=0; low=high=None; spread=0; at=-1;
    }
    void arrive(int stop) {
        leave(); at=stop; quiets[0]=quiets[1]=0;
        memset(power,0,sizeof(power)); memset(rough,0,sizeof(rough));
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
    // Turns what was heard at a stop into dB above the floor there.
    void leave() {
        if (at<0) return;
        const int kind=quiets[0]?0:1, n=quiets[kind];
        if (!n) { at=-1; return; }
        uint64_t *const q=quiet[kind];
        // The middle one: a few parts taken at another gain must not set the floor.
        std::sort(q,q+n);
        auto dB=[](uint64_t p) { return 10*std::log10(float(p)); };
        const float now=dB(q[n/2]);
        low=low==None?now:std::min(low,now); high=std::max(high,now);
        spread=std::max(spread,dB(q[n*9/10])-dB(q[n/10]));
        float &b=base[at];
        b=b==None?now:b+std::clamp(now-b,-2.f,.3f);
        float least=b;
        for (float other:base) if (other!=None) least=std::min(least,other);
        b=std::min(b,least+10);                 // a stop that never falls quiet does not become its own floor
        const float lift=five?3.2f:5.9f;       // the strongest of many looks at noise lies this far above it
        auto db=[&](uint64_t p) { return 10*std::log10(float(p))-b-lift; };
        for (int c=0;c<Columns;++c) {
            if (power[c]) best[c]=std::max(best[c],db(power[c]));
            else if (rough[c]) poor[c]=poor[c]==None?db(rough[c]):std::min(poor[c],db(rough[c]));
        }
        at=-1;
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
        if (stop!=at) arrive(stop);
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
            if (sum<2*Fft) continue;            // the receiver was off
            if (levels<256) loud[levels++]=sum/Fft;
            const bool jump=slow>sum/6;
            good+=!jump;
            transform();
            if (quiets[jump]<Most) quiet[jump][quiets[jump]++]=hush();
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
        leave();
        float db[Columns];
        for (int c=0;c<Columns;++c) db[c]=best[c]>None?best[c]:poor[c];
        // What was left out at a stop's centre: loud on both sides means loud between.
        for (int c=0;c<Columns;++c) {
            const Place p=place(five,c);
            if (p.from>0 || p.to<0) continue;
            const int left=five?c/4*4:std::max(c-1,0), right=five?c/4*4+3:std::min(c+1,Columns-1);
            db[c]=std::max(db[c],std::min(db[left],db[right]));
        }
        for (int c=0;c<Columns;++c) level[c]=db[c]>None?uint8_t(std::clamp(int(std::lround(db[c]))+Quiet,1,Loudest)):0;
        shownLow=int(low); shownHigh=int(high); shownSpread=int(spread+.5f);
        std::nth_element(loud,loud+levels/4,loud+levels);
        const uint32_t noise=levels?loud[levels/4]:0;
        if (wait) --wait;
        int next=gain;
        if (clipped>taken*4) { next-=4; wait=20; }          // too loud: back off, and stay there a while
        else if (noise<14) { if (!wait) next+=2; }
        else if (noise>120) next-=2;
        next=std::clamp(next,4,std::max(4,most));
        if (steer && next!=gain) { gain=next; forget(); }
        begin();
    }
    // One character per level, from '0' up.
    void write(char *out) const { for (int c=0;c<Columns;++c) out[c]=char('0'+level[c]); out[Columns]=0; }
};
}
