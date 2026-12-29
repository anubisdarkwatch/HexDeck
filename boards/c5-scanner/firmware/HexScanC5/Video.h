#pragma once
// Finds analog 5.8 GHz video, as FPV drones and wireless cameras send it, in raw
// samples of the radio. Arithmetic only, so it also runs on a PC
// (crowpanel-p4/tests/video.cpp); Capture.h gets the samples.
//
// Such a transmitter is frequency modulated, which leaves three marks:
//   - it is never silent, and its strength does not change. Wi-Fi comes in bursts
//     and its strength jumps about like noise;
//   - its frequency moves over several MHz. A plain carrier, such as a motion
//     sensor's, stays where it is;
//   - every picture line starts alike. A snapshot is shorter than a line, but the
//     processor's clock says when each was taken, so many of them laid on top of
//     each other at the length of a line fit together: 525 lines (NTSC) or 625 (PAL).
// Digital video links use the same kind of signal as Wi-Fi and are not found.
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <algorithm>

namespace video {
constexpr int Samples=1024, Part=256;  // a snapshot at 40 MS/s
constexpr int Slice=32;                // samples per value of the frequency: 0.8 us
constexpr int Slices=Samples/Slice;
constexpr int First=4, Looks=32;       // snapshots for a first look, and for a close one
constexpr float Line525=63.5556f, Line625=64.f;     // us per picture line

struct Finding {
    int sure=0;                        // 0 nothing, 1 steady and wide, 2 with picture lines
    int lines=0;                       // 525 or 625
    float mhz=0;                       // the middle, from the centre of the stop
};
struct Look {
    int taken=0, steady=0;
    float freq[Looks][Slices];         // MHz from the centre
    float at[Looks];                   // us, when the snapshot began
    bool good[Looks];
    uint32_t began=0;
    int16_t x[Samples], y[Samples];    // room to work in
    float all[Looks*Slices];

    void begin() { taken=steady=0; }
    // cycles: the processor's clock when the snapshot began.
    void add(const uint32_t *raw,uint32_t cycles,uint32_t perMicrosecond) {
        if (taken==Looks) return;
        if (!taken) began=cycles;
        const int me=taken++;
        at[me]=float(cycles-began)/perMicrosecond;
        // I in bits 0-9 and Q, negated, in bits 10-19, less the receiver's offset. That is
        // taken from the whole snapshot: an even part of a picture can stay at the
        // centre for a while, and would go with it.
        int32_t mx=0, my=0;
        for (int n=0;n<Samples;++n) {
            x[n]=int16_t(int32_t(raw[n]<<22)>>22); y[n]=int16_t(-(int32_t(raw[n]<<12)>>22));
            mx+=x[n]; my+=y[n];
        }
        mx/=Samples; my/=Samples;
        int even=0, parts=0;
        for (int p=0;p<Samples;p+=Part) {
            bool mixed=false;
            for (int n=p;n<p+Part;++n) mixed|=(raw[n]^raw[p])>>20&255;
            uint64_t two=0, four=0;
            for (int n=p;n<p+Part;++n) {
                x[n]-=mx; y[n]-=my;
                const uint32_t a=x[n]*x[n]+y[n]*y[n];
                two+=a; four+=uint64_t(a)*a;
            }
            if (two<2*Part) continue;  // the receiver was off
            ++parts;
            // 1 for a constant strength, 2 for noise and for Wi-Fi.
            const float shape=float(four)*Part/(float(two)*float(two));
            even+=!mixed && shape<1.45f;
        }
        good[me]=parts>=3 && even>=parts-1;
        steady+=good[me];
        if (!good[me]) return;
        // The turn from one sample to the next is the frequency.
        for (int s=0;s<Slices;++s) {
            int32_t re=0,im=0;
            for (int n=s*Slice+1;n<(s+1)*Slice;++n) {
                re+=x[n]*x[n-1]+y[n]*y[n-1]; im+=y[n]*x[n-1]-x[n]*y[n-1];
            }
            freq[me][s]=std::atan2(float(im),float(re))*(40/6.2831853f);
        }
    }
    bool worth() const { return steady*2>=taken && taken; }      // a closer look, that is
    // How much of the frequency's movement repeats at this period, 0 to 1.
    float repeats(float period) const {
        constexpr int Bins=32;
        float sum[Bins]={}, square=0, all=0; int count[Bins]={}, n=0;
        for (int k=0;k<taken;++k) if (good[k]) {
            float t=std::fmod(at[k],period);
            for (int s=0;s<Slices;++s,t+=Slice/40.f) {
                const int b=int(t*(Bins/period))%Bins; const float f=freq[k][s];
                sum[b]+=f; ++count[b]; all+=f; square+=f*f; ++n;
            }
        }
        if (!n) return 0;
        const float mean=all/n, total=square-n*mean*mean;
        float between=0;
        for (int b=0;b<Bins;++b) if (count[b]) { const float d=sum[b]/count[b]-mean; between+=d*d*count[b]; }
        return total>0?between/total:0;
    }
    float chance() const {             // the same at lengths that mean nothing
        float most=0;
        for (float period:{57.31f,60.17f,61.73f,66.29f,68.93f,71.87f}) most=std::max(most,repeats(period));
        return most;
    }
    // Does the frequency move, or is it only noise that makes it look so? Noise differs
    // from one value to the next as much as between any two.
    bool moves() const {
        float all=0, square=0, step=0; int n=0, steps=0;
        for (int k=0;k<taken;++k) if (good[k]) for (int s=0;s<Slices;++s) {
            const float f=freq[k][s]; all+=f; square+=f*f; ++n;
            if (s) { const float d=f-freq[k][s-1]; step+=d*d; ++steps; }
        }
        return n && square/n-(all/n)*(all/n)>.75f*step/steps;
    }
    Finding finish() {
        Finding f;
        if (steady<taken*3/5 || steady<First) return f;
        int n=0;
        for (int k=0;k<taken;++k) if (good[k]) for (float v:freq[k]) all[n++]=v;
        auto at=[&](int i) { std::nth_element(all,all+i,all+n); return all[i]; };
        const float low=at(n/20), high=at(n-1-n/20), inner=at(n*4/5)-at(n/5);
        if (high-low<1.f) return f;    // a plain carrier
        f.mhz=(low+high)/2;
        const float ntsc=repeats(Line525), pal=repeats(Line625), by=chance(), best=std::max(ntsc,pal);
        if (best>.3f && best>by*1.4f) { f.sure=2; f.lines=ntsc>pal?525:625; }
        // Without lines it must really be wide most of the time. The receiver's own offset
        // and weak tones stay close to one place, with a few stray values.
        else if (steady>=taken*4/5 && inner>2.f && moves()) f.sure=1;
        return f;
    }
};
}
