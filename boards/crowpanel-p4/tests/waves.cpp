// The C5 scanner's spectrum arithmetic, on made-up radio samples.
#include "../../c5-scanner/firmware/HexScanC5/Waves.h"
#include <cassert>
#include <cstdio>
#include <random>
using namespace waves;
static std::mt19937 dice(7);
static uint32_t raw[Samples];
// Noise, an offset, and a tone this many kHz from the centre, with Q negated as the C5 does.
static void air(float khz,float loud,float noise=2.f,float offset=20) {
    std::normal_distribution<float> hiss(0,noise);
    for (int n=0;n<Samples;++n) {
        const float a=6.2831853f*khz*n/KHz;
        auto cut=[](float v) { return std::clamp(int(std::lround(v)),-512,511)&1023; };
        raw[n]=uint32_t(cut(loud*std::cos(a)+hiss(dice)+offset))|uint32_t(cut(-loud*std::sin(a)+hiss(dice)-offset))<<10|40u<<20;
    }
}
static void sweep(Sweep &s,int mhz,float loud,float noise=2.f) {
    for (int k=0;k<stops(s.five);++k) {
        const int ch=channel(s.five,k), centre=s.five?5000+5*ch:2407+5*ch;
        const float off=1000.f*(mhz-centre);
        for (int i=0;i<3;++i) { air(off,std::fabs(off)<12000?loud:0,noise); s.add(k,raw); }
    }
    s.finish();
}
static int loudest(const Sweep &s) { return int(std::max_element(s.level,s.level+Columns)-s.level); }
int main() {
    // The transform agrees with the definition.
    for (int n=0;n<Fft;++n) { re[n]=int(dice()%4096)-2048; im[n]=int(dice()%4096)-2048; }
    double r[Fft],q[Fft];
    for (int k=0;k<Fft;++k) { r[k]=q[k]=0; for (int n=0;n<Fft;++n) { double a=-6.283185307179586*k*n/Fft; r[k]+=re[n]*cos(a)-im[n]*sin(a); q[k]+=re[n]*sin(a)+im[n]*cos(a); } }
    transform();
    for (int k=0;k<Fft;++k) assert(std::fabs(re[k]-r[k])<60 && std::fabs(im[k]-q[k])<60);
    // Every column belongs to a stop and has bins of its own.
    for (bool five:{false,true}) for (int c=0;c<Columns;++c) {
        Place p=place(five,c);
        assert(p.stop>=0 && p.stop<stops(five) && p.from>=-10000 && p.to<=10000 && Sweep::bin(p.to)-Sweep::bin(p.from)>=5);
    }
    // A receiver that sets its own gain is not steered.
    {
        Sweep q; q.steer=false; const int was=q.gain;
        for (int r=0;r<5;++r) { for (int k=0;k<stops(false);++k) { air(4000,0,.3f); q.add(k,raw); } q.finish(); }
        assert(q.gain==was);
        q.steer=true; for (int k=0;k<stops(false);++k) { air(4000,0,.3f); q.add(k,raw); } q.finish(); assert(q.gain!=was);
    }
    // The way of setting the gain that the receiver follows, or none.
    {
        Trial t; assert(t.best()==0);
        auto noise=[&](int way,std::initializer_list<float> v) { int k=0; for (float x:v) { for (int i=0;i<Trial::Looks;++i) { air(5000,i==3?200:0,x); t.add(raw); } t.step(way,k++); } };
        noise(0,{12,12,12,12}); noise(1,{12,9,14,12}); assert(t.best()==0);
        noise(2,{1,4,20,90}); noise(3,{2,4,20,60}); assert(t.best()==2 && t.db[2][3]-t.db[2][0]>30 && std::abs(t.db[0][0]-t.db[0][3])<=1);
        noise(2,{1,30,20,90}); assert(t.best()==2 || t.best()==3); noise(2,{1,60,4,90}); assert(t.best()==3);
    }
    // A tone shows in its own column and nowhere else, across both bands.
    Sweep s; s.most=60;
    for (int mhz=2403;mhz<2482;mhz+=2) {
        s.open(false); sweep(s,mhz,60);
        int at=loudest(s), want=int((mhz-2402)/.8f);
        if (abs(at-want)>1 || s.level[at]<Quiet+15) { printf("%d MHz: column %d, not %d, level %d\n",mhz,at,want,s.level[at]); return 1; }
        int others=0; for (int c=0;c<Columns;++c) others+=abs(c-at)>2 && s.level[c]>Quiet+8;
        assert(!others);
    }
    for (int ch:{36,64,100,144,149,165}) for (int off:{-7,-2,3,8}) {
        s.open(true); sweep(s,5000+5*ch+off,60);
        const int k=int(std::find(stops5,stops5+sizeof(stops5),ch)-stops5);
        assert(loudest(s)==4*k+(off+10)/5);
    }
    // A burst across channel 6 that is only on the air at one stop has no seam 5 MHz from it.
    s.open(false);
    for (int k=0;k<stops(false);++k) { air(channel(false,k)==5?7000:0,channel(false,k)==5?60:0,2); s.add(k,raw); }
    s.finish(); assert(channel(false,2)==5 && abs(loudest(s)-int((2432+7-2402)/.8f))<=1 && s.level[loudest(s)]>Quiet+15);
    // A network on channel 11, 20 MHz wide, shows around channel 11 and not beside it.
    s.open(false);
    for (int k=0;k<stops(false);++k) for (int mhz=2453;mhz<2472;mhz+=2) {
        const int off=mhz-2407-5*channel(false,k);
        air(1000.f*off,abs(off)<12?60:0); s.add(k,raw);
    }
    s.finish();
    for (int c=0;c<Columns;++c) { const float mhz=2402.4f+.8f*c; if (mhz<2450 || mhz>2474) assert(s.level[c]<Quiet+10); }
    for (int mhz=2453;mhz<2472;mhz+=2) assert(s.level[int((mhz-2402)/.8f)]>Quiet+15);
    // The receiver's offset jumps in some snapshots at every stop: nothing shows at the centres.
    auto jumpy=[](int at,int by) { for (int n=at;n<Samples;++n) { auto up=[&](int s) { int v=int(raw[n]<<(22-s))>>22; return uint32_t(std::clamp(v+by,-512,511)&1023)<<s; }; raw[n]=up(0)|up(10)|40u<<20; } };
    for (bool all:{false,true}) {
        s.open(false);
        for (int k=0;k<stops(false);++k) for (int i=0;i<8;++i) { air(0,0,3); if (all || i<4) jumpy(100+97*i,40); const int good=s.add(k,raw); assert(all || i<4?good==3:good==4); }
        s.finish();
        for (int c=0;c<Columns;++c) assert(s.level[c] && s.level[c]<=Quiet+6);
    }
    // Strong bursts on channel 11 that make the receiver jump each time are still seen, with
    // no spike beside them and no gap at the centre of a stop. The other half of the time is quiet.
    s.open(false);
    for (int k=0;k<stops(false);++k) for (int i=0;i<6;++i) {
        std::fill(raw,raw+Samples,0u); std::normal_distribution<float> hiss(0,3); float x[Samples],y[Samples];
        for (int n=0;n<Samples;++n) { x[n]=hiss(dice); y[n]=hiss(dice); }
        bool heard=false;
        if (i%2) for (int f=-28;f<=28;++f) {
            const float off=2462-2407-5*channel(false,k)+f*.3125f; if (std::fabs(off)>11) continue;
            heard=true; const float turn=float(dice()%628)/100;
            for (int n=0;n<Samples;++n) { const float a=6.2831853f*off*n/40+turn; x[n]+=12*std::cos(a); y[n]-=12*std::sin(a); }
        }
        for (int n=0;n<Samples;++n) raw[n]=uint32_t(std::clamp(int(x[n]),-512,511)&1023)|uint32_t(std::clamp(int(y[n]),-512,511)&1023)<<10;
        if (heard) for (int n:{100,356,612,868}) jumpy(n,n%512==100?120:-120);
        s.add(k,raw);
    }
    s.finish();
    for (int c=0;c<Columns;++c) {
        const float mhz=2402.4f+.8f*c;
        if (mhz<2450 || mhz>2474) assert(s.level[c]<Quiet+10);
        if (mhz>2454 && mhz<2470) assert(s.level[c]>Quiet+12);
    }
    // A receiver that is more sensitive at some stops than at others: no steps in the picture.
    s.open(false);
    for (int k=0;k<stops(false);++k) for (int i=0;i<6;++i) { air(4000,k==5 && i>3?100:0,k<4?12:3); s.add(k,raw); }
    s.finish();
    for (int c=0;c<Columns;++c) if (abs(c-int((2466-2402)/.8f))>2) assert(s.level[c]>=Quiet-5 && s.level[c]<=Quiet+5);
    assert(abs(loudest(s)-int((2466-2402)/.8f))<=1 && s.level[loudest(s)]>Quiet+20);
    // The gain did not take in some snapshots, or the receiver was off: the picture stays as it is.
    s.open(false);
    for (int round=0;round<3;++round) {
        for (int k=0;k<stops(false);++k) for (int i=0;i<10;++i) { air(4000,k==5 && i==5?200:0,i%4==0?1.2f:i==7?0:12); if (i==7) std::fill(raw,raw+Samples,0u); s.add(k,raw); }
        s.finish(); s.gain=40;
        for (int c=0;c<Columns;++c) if (abs(c-int((2466-2402)/.8f))>2) assert(s.level[c]>=Quiet-5 && s.level[c]<=Quiet+6);
        assert(s.level[loudest(s)]>Quiet+20 && s.shownSpread>=15);
    }
    // Where every part has one, the weakest still stands in.
    s.open(true); air(0,0,3); for (int n:{100,356,612,868}) jumpy(n,40); assert(s.add(0,raw)==0); s.finish(); assert(s.level[0] && s.level[3]);
    // A wide signal around the centre of a stop is no jump.
    { std::normal_distribution<float> hiss(0,40); int good=0;
      for (int i=0;i<200;++i) { float a=0,b=0; for (int n=0;n<Samples;++n) { const float x=hiss(dice),y=hiss(dice); raw[n]=uint32_t(int(x+a)&1023)|uint32_t(int(y+b)&1023)<<10; a=x; b=y; } s.open(false); good+=s.add(1,raw); }
      assert(good>=780); }
    // Only noise and the receiver's offset: a flat floor at the quiet level.
    s.open(false); for (int i=0;i<5;++i) sweep(s,2440,0,3);
    for (int c=0;c<Columns;++c) assert(s.level[c]>=Quiet-6 && s.level[c]<=Quiet+6);
    // Full scale does not overflow, and turns the gain down; silence turns it up.
    s.open(false); const int before=s.gain; sweep(s,2440,700); assert(s.gain<before && s.level[loudest(s)]>50);
    s.open(false); sweep(s,2440,0,.8f); assert(s.gain>40); for (int i=0;i<40;++i) sweep(s,2440,0,.8f); assert(s.gain==60);
    // Stops that were refused stay 0, and the line fits the link.
    s.open(true); air(0,0); s.add(0,raw); s.finish(); assert(s.level[3] && !s.level[4] && !s.level[99]);
    char text[Columns+1]; s.write(text); assert(strlen(text)==100 && text[99]=='0' && !strchr(text,' '));
    s.begin(); s.finish(); assert(!s.level[0]);
    puts("Spectrum arithmetic checks passed.");
}
