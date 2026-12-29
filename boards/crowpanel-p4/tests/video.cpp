// The C5 scanner's search for analog video, on made-up radio samples.
#include "../../c5-scanner/firmware/HexScanC5/Video.h"
#include "../../c5-scanner/firmware/HexScanC5/Waves.h"
#include <cassert>
#include <complex>
#include <cstdio>
#include <cstring>
#include <functional>
#include <random>
#include <vector>
using namespace video;
using cf=std::complex<float>;
static std::mt19937 dice(11);
static float chance1() { return (dice()&0xFFFFFF)/16777216.f; }
static std::normal_distribution<float> bell(0,1);
// What the radio passes of a 40 MS/s signal: about 9 MHz to each side.
static std::vector<cf> filtered(const std::vector<cf> &in) {
    constexpr int T=20; static float tap[2*T+1]; static bool made=false;
    if (!made) { made=true; for (int k=-T;k<=T;++k) tap[k+T]=(k?std::sin(6.2831853f*9.2f/40*k)/(3.1415927f*k):2*9.2f/40)*(.54f+.46f*std::cos(3.1415927f*k/T)); }
    std::vector<cf> out(Samples);
    for (int n=0;n<Samples;++n) for (int k=0;k<=2*T;++k) out[n]+=in[n+k]*tap[k];
    return out;
}
constexpr int Long=Samples+40;
static uint32_t raw[Samples];
static void store(const std::vector<cf> &in,float loud,float hiss,int gain=40) {
    std::vector<cf> v(Long);
    for (int n=0;n<Long;++n) v[n]=in[n]*loud+cf(bell(dice),bell(dice))*hiss*1.47f;      // the filter leaves half of the noise
    v=filtered(v);
    auto cut=[](float a) { return uint32_t(std::clamp(int(std::lround(a)),-512,511))&1023; };
    for (int n=0;n<Samples;++n) raw[n]=cut(v[n].real()+14)|cut(-v[n].imag()-9)<<10|uint32_t(gain)<<20;
}
// A picture signal at a time in us: sync, porches with colour burst, then a picture
// that changes along the line, less from line to line, and has some detail.
struct Camera {
    float line=Line625; int rows=312; int kind=0; double drift=1; float swing=3.5f, sound=.35f; float phase[8];
    Camera() { for (auto &p:phase) p=chance1()*6.28f; }
    float at(double us) const {
        us=us*drift+1234.5; const double l=us/line; const long number=long(l); const float t=float((l-number)*line); const int row=number%rows;
        const float colour=std::sin(6.2831853*std::fmod(us*(line==Line625?4.43361875:3.579545),1.));
        if (row<3) return t<line/2-4.7f || (t>line/2 && t<line-4.7f)?-.4f:0;                  // the field's own sync
        if (t<4.7f) return -.4f;
        if (t<10.5f) return t>5.6f && t<7.9f?.2f*colour:0;
        if (t>line-1.5f || row<20) return 0;
        const float u=(t-10.5f)/(line-12), v=row/float(rows);
        if (kind==1) return .45f;                                                     // an even grey picture
        if (kind==2) return .05f;                                                     // the lens cap
        float s=.42f+.25f*std::sin(5*u+3*v+phase[0])+.12f*std::sin(23*u+phase[1]+9*v)+.08f*std::sin(90*u+40*v+phase[2]);
        s+=v>.5f && u>.3f && u<.6f?.2f:0;
        return std::clamp(s+.06f*colour,0.f,1.f);
    }
};
static std::vector<cf> fm(const Camera &c,double start,float off) {
    std::vector<cf> v(Long); static double turn=0;
    for (int n=0;n<Long;++n) {
        const double us=start+n/40.;
        turn+=6.283185307/40*(off+c.swing*2*(c.at(us)-.3f)+c.sound*std::sin(6.283185307*std::fmod(us*6.5,1.)));
        v[n]=std::polar(1.f,float(std::fmod(turn,6.283185307)));
    }
    return v;
}
static std::vector<cf> ofdm(float wide=8.2f) {
    std::vector<cf> v(Long); int at=0;
    while (at<Long) {
        std::vector<cf> sum(160);
        for (float f=-wide;f<=wide;f+=.3125f) { const cf a=std::polar(1.f,.785398f+1.570796f*(dice()&3)); for (int n=0;n<160;++n) sum[n]+=a*std::polar(1.f,6.2831853f*f*(n-32)/40); }
        for (int n=0;n<160 && at<Long;++n) v[at++]=sum[n]/std::sqrt(2*wide/.3125f);
    }
    return v;
}
// Snapshots about 0.6 ms apart, as in Modes.h.
using Source=std::function<void(double)>;
static int looked=0;
static Finding watch(const Source &source,bool force=false) {
    static Look l; double t=chance1()*20000; const double zero=t;
    l.begin(); looked=0;
    for (int n=0;n<Looks;++n) {
        if (n==First && !force && !l.worth()) return {};
        source(t); l.add(raw,uint32_t(int64_t((t-zero)*240)+4000000000u),240); ++looked;
        t+=560+chance1()*90;
    }
    return l.finish();
}
// With a number it prints what it finds and starts the dice there: the limits below
// hold for any start, not only this one.
int main(int argc,char **argv) {
    const bool talk=argc>1;
    if (talk) dice.seed(atoi(argv[1]));
    // Video from both systems, near and far, off the centre, with clocks that are off a little.
    for (float loud:{350.f,60.f,14.f}) {
      int all=0, certain=0;
      for (bool pal:{true,false}) for (float off:{-5.f,0.f,4.f}) {
        int found=0, sure=0; float worst=0;
        for (int k=0;k<20;++k) {
            Camera c; c.line=pal?Line625:Line525; c.rows=pal?312:262; c.drift=1+(k%5-2)*40e-6; c.swing=2.5f+k%3; c.sound=k&1?.35f:0;
            const Finding f=watch([&](double t) { store(fm(c,t,off),loud,loud>300?4:4.5f); });
            found+=f.sure>0; sure+=f.sure==2 && f.lines==(pal?625:525); if (f.sure) worst=std::max(worst,std::fabs(f.mhz-off));
        }
        if (talk) printf("%s loud %3.0f off %2.0f: %d of 20, %d with lines, off by %.1f\n",pal?"PAL ":"NTSC",loud,off,found,sure,worst);
        all+=found; certain+=sure; assert(worst<4);
      }
      assert(all>=(loud>20?114:105) && certain>=(loud>20?108:95));      // of 120
    }
    // A camera with nothing to see still sends its lines.
    for (int kind:{1,2}) { int sure=0; for (int k=0;k<20;++k) { Camera c; c.kind=kind; sure+=watch([&](double t) { store(fm(c,t,1),80,4); }).sure==2; } if (talk) printf("kind %d: %d\n",kind,sure); assert(sure>=14); }
    // The wrong things: noise, Wi-Fi in bursts and without a break, a plain carrier at any
    // strength, nothing at all, and carriers that wander or hop.
    struct { const char *name; Source s; } not_[]={
        {"noise",[](double) { store(std::vector<cf>(Long),0,20); }},
        {"strong noise",[](double) { store(std::vector<cf>(Long),0,250); }},
        {"busy Wi-Fi",[](double) { store(dice()&3?ofdm():std::vector<cf>(Long),90,4); }},
        {"digital video",[](double) { store(ofdm(),90,4); }},
        {"narrow digital",[](double) { store(ofdm(4),120,4); }},
        {"carrier",[](double) { Camera c; c.kind=2; c.swing=0; c.sound=0; store(fm(c,0,2.2f),100,4); }},
        {"weak carrier",[](double) { Camera c; c.kind=2; c.swing=0; c.sound=0; store(fm(c,0,-3),12,4.5f); }},
        // The receiver's own: its offset settles after a change of gain, or leaks as a weak tone.
        {"settling",[](double) { std::vector<cf> v(Long); const cf a=std::polar(60.f+chance1()*200,chance1()*6.28f); const float us=6+chance1()*60; for (int n=0;n<Long;++n) v[n]=a*std::exp(-n/40.f/us); store(v,1,4+chance1()*4); }},
        {"leak",[](double) { Camera c; c.kind=2; c.swing=0; c.sound=0; auto v=fm(c,0,-1); const cf a=std::polar(40.f,chance1()*6.28f); for (int n=0;n<Long;++n) v[n]=v[n]*9.f+a*std::exp(-n/1200.f); store(v,1,4); }},
        {"off",[](double) { std::fill(raw,raw+Samples,0u); }}};
    for (auto &w:not_) for (bool force:{false,true}) {
        int found=0; for (int k=0;k<40;++k) found+=watch(w.s,force).sure>0;
        if (talk) printf("%s: %d of 40\n",w.name,found);
        assert(!found);
    }
    // Wide and steady, but without lines: reported as possible only.
    { int one=0,two=0; for (int k=0;k<40;++k) { const float rate=.011f+k*.0007f; const Finding f=watch([&](double t) { std::vector<cf> v(Long); double a=0; for (int n=0;n<Long;++n) { a+=6.283185307/40*4*std::sin(6.283185307*rate*(t+n/40.)); v[n]=std::polar(1.f,float(std::fmod(a,6.283185307))); } store(v,80,4); }); one+=f.sure==1; two+=f.sure==2; }
      if (talk) printf("sweeping carrier: %d possible, %d sure\n",one,two);
      assert(one+two>=36 && two<=8); }
    // Video under Wi-Fi bursts half as strong in a third of the looks is still found.
    { int found=0; for (int k=0;k<20;++k) { Camera c; found+=watch([&](double t) { auto v=fm(c,t,0); if (dice()%10==0) { auto w=ofdm(); for (int n=0;n<Long;++n) v[n]+=w[n]*.5f; } store(v,80,4); }).sure==2; } if (talk) printf("with Wi-Fi: %d of 20\n",found); assert(found>=12); }
    // The spectrum of that band shows it where it is, though it fills its stop and the
    // receiver turns its gain down for it. Columns without a stop stay empty.
    { waves::Sweep s; s.open(2); Camera c; double t=0;
      for (int round=0;round<4;++round) {
          for (int k=0;k<waves::stops(2);++k) for (int i=0;i<3;++i,t+=601) {
              const int off=5806-5000-5*waves::channel(2,k);
              if (std::abs(off)<14) store(fm(c,t,off),150,4,30); else store(std::vector<cf>(Long),0,40,60);
              s.add(k,raw);
          }
          s.finish();
      }
      assert(s.ready() && waves::channel(2,15)==161);
      for (int k=0;k<20;++k) { const int most=*std::max_element(s.level+4*k,s.level+4*k+4)-waves::Quiet; if (talk) printf("%d ",most); assert(k==15?most>=20:most<=6); }
      for (int i=80;i<100;++i) assert(!s.level[i]);
      if (talk) puts(""); }
    puts("Analog video checks passed.");
}
