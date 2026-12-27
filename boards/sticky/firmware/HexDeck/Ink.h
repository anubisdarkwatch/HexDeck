#pragma once
// Turns the shared colour artwork into black ink on paper. The picture is drawn
// as on the colour boards, reduced to 800 x 480, and each pixel then becomes
// ink or paper. Edges (text, rails, engraving) are cut at the middle of their
// own contrast so they stay crisp, and smooth shading becomes a fine dot
// pattern. Bright gold turns into solid ink, the dark background into paper.
#include "S3Geometry.h"

namespace ink {
using s3::nativeW; using s3::nativeH;
constexpr int Stride=nativeW/8, FrameBytes=Stride*nativeH, GrayBytes=FrameBytes*2;

// How much ink a colour asks for, 0-255. The darkest fills stay clean paper.
inline uint8_t tone(uint16_t c) {
    int r=(c>>11)*255/31, g=((c>>5)&63)*255/63, b=(c&31)*255/31;
    int bright=(3*std::max(r,std::max(g,b))+(r*77+g*150+b*29)/256)/4;
    return uint8_t(std::clamp((bright-62)*255/130,0,255));
}
constexpr uint8_t dots[8][8]={{0,32,8,40,2,34,10,42},{48,16,56,24,50,18,58,26},{12,44,4,36,14,46,6,38},{60,28,52,20,62,30,54,22},
                              {3,35,11,43,1,33,9,41},{51,19,59,27,49,17,57,25},{15,47,7,39,13,45,5,37},{63,31,55,23,61,29,53,21}};

// The drawing canvas plus a mask of areas printed in reverse: selected cards and
// controls are solid ink with paper-coloured text.
class Canvas : public s3::Canvas {
    uint8_t *reverse=nullptr;
    static int px(int x) { return x*nativeW/W; }
    static int py(int y) { return y*nativeH/H; }
public:
    bool newPage=false;            // the whole screen was cleared since the last look
    void begin(uint16_t *pixels,uint8_t *mask) {
        reverse=mask; memset(mask,0,FrameBytes);
        s3::Canvas::begin(pixels);
    }
    const uint8_t *mask() const { return reverse; }
    void solid(int x,int y,int w,int h,int cut,bool on) {
        int l=std::max(0,px(x+1)+1), r=std::min(nativeW,px(x+w-1)), t=std::max(0,py(y+1)+1), b=std::min(nativeH,py(y+h-1));
        if (!on) { l=std::max(0,px(x)-1); r=std::min(nativeW,px(x+w)+1); t=std::max(0,py(y)-1); b=std::min(nativeH,py(y+h)+1); cut=0; }
        for (int v=t;v<b;++v) {
            int in=std::max(0,px(cut)-std::min(v-t,b-1-v));
            for (int u=l+in;u<r-in;++u) {
                uint8_t bit=0x80>>(u&7);
                if (on) reverse[v*Stride+u/8]|=bit; else reverse[v*Stride+u/8]&=~bit;
            }
        }
    }
    void fillRect(int x,int y,int w,int h,uint16_t c) {
        if (!c && w>8 && h>8) solid(x,y,w,h,0,false);
        s3::Canvas::fillRect(x,y,w,h,c);
    }
    void fillScreen(uint16_t c) { newPage=true; memset(reverse,0,FrameBytes); s3::Canvas::fillRect(0,0,W,H,c); }
};

// Ink for one row: 0-255 per pixel, contrast already decided. `rows` are the
// tones above, at and below; the first and last row pass themselves twice.
struct Printer {
    const uint16_t *fb; const uint8_t *mask;
    uint8_t line[3][nativeW];
    int have=-2;
    void load(int v,uint8_t *to) {
        v=std::clamp(v,0,nativeH-1);
        const uint16_t *from=fb+v*nativeW;
        uint16_t last=0; uint8_t t=tone(0);
        for (int x=0;x<nativeW;++x) {
            if (from[x]!=last) { last=from[x]; t=tone(last); }
            to[x]=t;
        }
        for (int i=0;i<Stride;++i) if (uint8_t m=mask[v*Stride+i])
            for (int k=0;k<8;++k) if (m&(0x80>>k)) to[i*8+k]=255-to[i*8+k];
    }
    // Calls put(x,ink) with ink 0-255, sharpened at edges, rows top to bottom.
    template<class Put> void row(int y,Put put) {
        if (have!=y-1) { load(y-1,line[(y+2)%3]); load(y,line[y%3]); }
        load(y+1,line[(y+1)%3]);
        have=y;
        const uint8_t *a=line[(y+2)%3],*b=line[y%3],*c=line[(y+1)%3];
        uint8_t lo[nativeW],hi[nativeW];
        for (int x=0;x<nativeW;++x) { lo[x]=std::min(a[x],std::min(b[x],c[x])); hi[x]=std::max(a[x],std::max(b[x],c[x])); }
        for (int x=0;x<nativeW;++x) {
            int p=x?x-1:0,n=x<nativeW-1?x+1:x;
            int low=std::min(lo[p],std::min(lo[x],lo[n])), high=std::max(hi[p],std::max(hi[x],hi[n]));
            put(x,int(b[x]),low,high);
        }
    }
};
// One bit per pixel, 1 = white, most significant bit first. `night` prints
// paper-coloured artwork on solid ink.
inline void mono(const uint16_t *fb,const uint8_t *mask,uint8_t *out,bool night) {
    static Printer print; print.fb=fb; print.mask=mask; print.have=-2;
    memset(out,night?0:0xff,FrameBytes);
    for (int y=0;y<nativeH;++y) {
        uint8_t *to=out+y*Stride;
        print.row(y,[&](int x,int t,int low,int high) {
            bool on=high-low>=72 ? 2*t>low+high : t*64>dots[y&7][x&7]*256+128;
            if (on) to[x>>3]^=0x80>>(x&7);
        });
    }
}
// Two bits per pixel, 0 black to 3 white, for the opening and the sleep picture.
inline void gray(const uint16_t *fb,const uint8_t *mask,uint8_t *out,bool night) {
    static Printer print; print.fb=fb; print.mask=mask; print.have=-2;
    memset(out,0,GrayBytes);
    for (int y=0;y<nativeH;++y) {
        uint8_t *to=out+y*Stride*2;
        print.row(y,[&](int x,int t,int,int) {
            int level=std::min(3,(t*3*64+dots[y&7][x&7]*255+128)/(255*64));
            if (!night) level=3-level;
            to[x>>2]|=level<<(6-2*(x&3));
        });
    }
}
// The panel is mounted upside down.
inline void turnMono(const uint8_t *from,uint8_t *to) {
    for (int i=0;i<FrameBytes;++i) {
        uint8_t v=from[i];
        v=v>>4|v<<4; v=(v&0xCC)>>2|(v&0x33)<<2; v=(v&0xAA)>>1|(v&0x55)<<1;
        to[FrameBytes-1-i]=v;
    }
}
inline void turnGray(const uint8_t *from,uint8_t *to) {
    for (int i=0;i<GrayBytes;++i) {
        uint8_t v=from[i];
        v=v>>4|v<<4; v=(v&0xCC)>>2|(v&0x33)<<2;
        to[GrayBytes-1-i]=v;
    }
}
// A frame around what the buttons on the side have selected. Panel pixels.
inline void ring(uint8_t *out,int x,int y,int w,int h,bool night) {
    auto dot=[&](int u,int v,bool on) {
        if (u<0 || v<0 || u>=nativeW || v>=nativeH) return;
        uint8_t bit=0x80>>(u&7);
        if (on!=night) out[v*Stride+u/8]&=~bit; else out[v*Stride+u/8]|=bit;
    };
    for (int k=0;k<6;++k)
        for (int u=x+k;u<x+w-k;++u) { dot(u,y+k,k<4); dot(u,y+h-1-k,k<4); }
    for (int k=0;k<6;++k)
        for (int v=y+k;v<y+h-k;++v) { dot(x+k,v,k<4); dot(x+w-1-k,v,k<4); }
}

// Turns a GT911 point (bytes 1-4 of its record) from the sensor's place, upright
// and running backwards, to panel pixels.
inline void turnPoint(uint8_t *p,unsigned maxX,unsigned maxY) {
    unsigned rx=p[1]|p[2]<<8, ry=p[3]|p[4]<<8;
    unsigned x=nativeW-1-std::min(nativeW-1u,ry*nativeW/maxY), y=nativeH-1-std::min(nativeH-1u,rx*nativeH/maxX);
    p[1]=x; p[2]=x>>8; p[3]=y; p[4]=y>>8;
}

// Which refresh the next picture needs, and when it may start.
struct Pace {
    static constexpr unsigned Limit=20;    // quick refreshes before a cleaning one
    enum Mode { Quick, Clean };
    unsigned quick=0;
    bool mustClean=true;           // after a failure, a grey picture or at the start
    Mode choose(bool newPage) const { return mustClean || quick>=Limit || (newPage && quick>=Limit*3/5)?Clean:Quick; }
    void done(Mode m,bool ok) { mustClean=!ok; quick=m==Quick && ok?quick+1:0; }
    // Live tools update at their own rate; a touch, a new page or an alarm shows at once.
    static bool due(uint32_t now,uint32_t last,uint32_t touched,unsigned gap,bool urgent) {
        if (urgent || now-touched<1500) return true;
        if (now-touched>120000) gap*=3;
        return now-last>=gap;
    }
};
}
