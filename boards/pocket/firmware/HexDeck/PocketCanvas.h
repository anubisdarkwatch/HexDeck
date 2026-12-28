#pragma once
// The pocket HEXDECK's picture, touch gestures and buttons, without any
// hardware calls, so the host tests use the same code.
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
constexpr int W=320,H=172;
namespace pocket {
// Everything is drawn into memory first. What moves over the finished picture
// (a page sliding in, the frame around a chosen button, an alarm) is mixed in
// row by row on the way to the screen and never damages the picture.
class Canvas {
public:
    uint16_t *fb=nullptr;
    bool veil=false;                        // on: drawing calls do nothing
    int outside=0;                          // pixels drawn off the panel, for the tests
    bool begin(void *(*grab)(size_t)) {
        fb=static_cast<uint16_t*>(grab(W*H*2)); old=static_cast<uint16_t*>(grab(W*H*2)); banner=static_cast<uint16_t*>(grab(W*H*2));
        return fb && old && banner;
    }
    void fillRect(int x,int y,int w,int h,uint16_t c) {
        if (!clip(x,y,w,h)) return;
        for (int j=y;j<y+h;++j) std::fill_n(fb+j*W+x,w,c);
        touch(y,h);
    }
    void fillScreen(uint16_t c) { fillRect(0,0,W,H,c); }
    void pushImage(int x,int y,int w,int h,const uint16_t *p) {
        const int x0=x,y0=y,stride=w;
        if (!clip(x,y,w,h)) return;
        for (int j=0;j<h;++j) memcpy(fb+(y+j)*W+x,p+(y+j-y0)*stride+x-x0,w*2);
        touch(y,h);
    }
    void drawRect(int x,int y,int w,int h,uint16_t c) {
        fillRect(x,y,w,1,c); fillRect(x,y+h-1,w,1,c); fillRect(x,y,1,h,c); fillRect(x+w-1,y,1,h,c);
    }
    void drawFastHLine(int x,int y,int w,uint16_t c) { fillRect(x,y,w,1,c); }
    void drawFastVLine(int x,int y,int h,uint16_t c) { fillRect(x,y,1,h,c); }
    void drawCircle(int cx,int cy,int r,uint16_t c) {
        for (int y=-r;y<=r;++y) for (int x=-r;x<=r;++x) {
            int d=x*x+y*y;
            if (d<=r*r+r && d>=r*r-r) fillRect(cx+x,cy+y,1,1,c);
        }
    }
    void touch(int y,int h) { top=std::min(top,y); bottom=std::max(bottom,y+h); }

    // ---- effects ----
    // Call before drawing the next page: the old one leaves to the side.
    void slide(int way,uint32_t now) { memcpy(old,fb,W*H*2); direction=way; slideAt=now; }
    void ring(int x,int y,int w,int h) {
        if (rx==x && ry==y && rw==w && rh==h) return;
        rx=x; ry=y; rw=w; rh=h; touch(0,H);
    }
    void alarm(uint32_t now) { alarmAt=now; ringing=true; }
    bool ringing=false;
    // A message over the foot of the screen for some seconds: draw it between these.
    void bannerBegin(int y) { std::swap(fb,banner); bannerY=y; }
    void bannerEnd(uint32_t now) { std::swap(fb,banner); bannerAt=now; bannerOn=true; }
    void bannerOff() { if (bannerOn) touch(0,H); bannerOn=false; }
    // The rows that need sending. Call once per frame, before row().
    bool frame(uint32_t now,int &from,int &to) {
        shift=0;
        if (direction) {
            uint32_t t=now-slideAt;
            if (t>=SlideFor) direction=0;
            else { float left=1-t/float(SlideFor); shift=int(W*left*left*left)*direction; }
            touch(0,H);
        }
        glow=0;
        if (ringing) {
            uint32_t t=now-alarmAt;
            if (t>=AlarmFor) ringing=false;
            else { int p=t%500; glow=p<250?p*15/250:(500-p)*15/250; }
            touch(0,H);
        }
        if (bannerOn && now-bannerAt>=4200) bannerOff();
        if (top>=bottom) return false;
        from=std::max(0,top); to=std::min(H,bottom);
        top=H; bottom=0;
        return true;
    }
    void row(int y,uint16_t *out) const {
        const uint16_t *now=fb+y*W;
        if (!shift) memcpy(out,now,W*2);
        else if (shift>0) {                 // the new page comes in from the right
            memcpy(out,old+y*W+W-shift,shift*2); memcpy(out+shift,now,(W-shift)*2);
        } else { memcpy(out,now-shift,(W+shift)*2); memcpy(out+W+shift,old+y*W,-shift*2); }
        if (rw && !shift && y>=ry && y<ry+rh) {
            const int v=std::min(y-ry,ry+rh-1-y);
            for (int x=rx;x<rx+rw;++x) {
                int e=std::min(v,std::min(x-rx,rx+rw-1-x));
                if (e<3 && x>=0 && x<W) out[x]=e==1?0xFFFF:0xE589;
            }
        }
        if (bannerOn && y>=bannerY) memcpy(out,banner+y*W,W*2);
        if (glow) for (int x=0;x<W;++x) {
            // Toward red: more at the edges, so the text stays readable.
            int e=std::min(std::min(x,W-1-x),std::min(y,H-1-y)), k=glow*std::max(5,15-e/4)/15;
            int r=out[x]>>11,g=(out[x]>>5)&63,b=out[x]&31;
            r+=(31-r)*k/15; g-=g*k/30; b-=b*k/30;
            out[x]=r<<11|g<<5|b;
        }
    }
    bool sliding() const { return direction; }
private:
    static constexpr uint32_t SlideFor=230, AlarmFor=3000;
    uint16_t *old=nullptr,*banner=nullptr;
    bool bannerOn=false; int bannerY=H; uint32_t bannerAt=0;
    int top=0,bottom=H,direction=0,shift=0,glow=0,rx=0,ry=0,rw=0,rh=0;
    uint32_t slideAt=0,alarmAt=0;
    bool clip(int &x,int &y,int &w,int &h) {
        if (veil || w<=0 || h<=0) return false;
        const int area=w*h;
        int r=std::min(W,x+w),b=std::min(H,y+h);
        x=std::max(0,x); y=std::max(0,y); w=r-x; h=b-y;
        if (w<=0 || h<=0) { outside+=area; return false; }
        outside+=area-w*h;
        return true;
    }
};

// ---- fingers ----
enum class Move : uint8_t { None, Tap, Left, Right, Up, Down };   // where the finger went
class Finger {
public:
    int x=0,y=0;                            // where a tap was
    Move feed(bool down,int nx,int ny,uint32_t now) {
        if (down) {
            if (!held) { held=true; x=nx; y=ny; since=now; }
            lx=nx; ly=ny; seen=now;
            return Move::None;
        }
        // The controller can skip a report: a short gap is not a lift.
        if (!held || now-seen<35) return Move::None;
        held=false;
        int dx=lx-x,dy=ly-y;
        if (abs(dx)>=36 && abs(dx)>abs(dy)) return dx<0?Move::Left:Move::Right;
        if (abs(dy)>=30 && abs(dy)>abs(dx)) return dy<0?Move::Up:Move::Down;
        return abs(dx)<24 && abs(dy)<24 && now-since<1500 ? Move::Tap : Move::None;
    }
    bool down() const { return held; }
private:
    bool held=false;
    int lx=0,ly=0;
    uint32_t since=0,seen=0;
};
enum class Press : uint8_t { None, Short, Long };
class Button {
public:
    Press feed(bool down,uint32_t now) {
        if (down!=raw) { raw=down; changed=now; }
        if (now-changed<20) return Press::None;
        if (raw && !held) { held=true; since=now; told=false; }
        else if (raw && !told && now-since>=600) { told=true; return Press::Long; }
        else if (!raw && held) { held=false; if (!told) return Press::Short; }
        return Press::None;
    }
private:
    bool raw=false,held=false,told=false;
    uint32_t changed=0,since=0;
};
// Charge of a single lithium cell at rest, from its voltage.
inline int charge(int millivolts) {
    static const int curve[][2]={{3300,0},{3500,5},{3610,10},{3690,20},{3730,30},{3770,40},{3820,50},{3870,60},{3950,70},{4020,80},{4090,90},{4170,100}};
    if (millivolts<=curve[0][0]) return 0;
    for (int i=1;i<12;++i) if (millivolts<curve[i][0])
        return curve[i-1][1]+(curve[i][1]-curve[i-1][1])*(millivolts-curve[i-1][0])/(curve[i][0]-curve[i-1][0]);
    return 100;
}
}
