#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>

// The same logical canvas drives the menu, the plots and their touch regions.
constexpr int W=1280,H=720;
namespace lily {
constexpr int nativeW=568, nativeH=1232, viewW=1160, viewH=556;
constexpr int padX=(nativeH-viewW)/2, padY=(nativeW-viewH)/2;
inline bool touchToCanvas(unsigned rx,unsigned ry,int& x,int& y) {
    if (rx>=1060 || ry>=2400) return false;
    int u=int(ry*nativeH/2400)-padX;
    int v=nativeW-1-int(rx*nativeW/1060)-padY;
    if (u<0 || u>=viewW || v<0 || v>=viewH) return false;
    x=(2*u+1)*W/(2*viewW);
    y=(2*v+1)*H/(2*viewH);
    return true;
}
inline uint16_t le16(const uint8_t *p) {return p[0]+256u*p[1];}
inline bool validSum(const uint8_t *p,size_t n) {
    if(n<2) return false;
    uint16_t sum=0;
    for(size_t i=0;i<n-2;i++) sum+=p[i];
    return sum==le16(p+n-2);
}
// GT9895 puts the event register address after five variable-length arrays.
inline uint32_t reportAddress(const uint8_t *data,size_t n) {
    if(n<87 || n>1024 || le16(data)!=n || !validSum(data,n)) return 0;
    size_t pos=32;
    for(int i=0;i<5;i++){
        if(pos>=n-2) return 0;
        pos+=1+size_t(data[pos])*2;
    }
    if(pos+48>n-2) return 0;
    return le16(data+pos+44) | (uint32_t(le16(data+pos+46))<<16);
}
struct Touch {
    bool down=false;
    bool parse(const uint8_t *p,int &x,int &y){
        if(!(p[0]&0x80) || !validSum(p,8)) return false;
        unsigned count=p[2]&15;
        if(!count){ down=false; return false; }
        if(count!=1 || !validSum(p+8,10) || down) return false;
        down=true;
        return touchToCanvas(le16(p+10),le16(p+12),x,y);
    }
};
class Canvas {
    uint16_t *pixels=nullptr;
    static constexpr int step=32, columns=(W+step-1)/step, rows=(H+step-1)/step;
    bool dirty[columns][rows]{};
    struct Coord { int i, frac; };
    Coord xs[viewW],ys[viewH];
    static Coord sample(int a,int src,int dst) {
        int f=((2*a+1)*src*128)/dst-128;
        return {f>>8, f&255};
    }
    static uint32_t spread(uint16_t c){return (uint32_t(c)|(uint32_t(c)<<16))&0x07e0f81fU;}
    static uint16_t mix(uint16_t a,uint16_t b,unsigned frac) {
        if(a==b)return a;
        uint32_t c=(spread(a)*(32-(frac>>3))+spread(b)*(frac>>3))>>5;
        c&=0x07e0f81fU;
        return uint16_t(c|(c>>16));
    }
    void mark(int x,int y,int r,int b){
        for(int i=x/step;i<=(r-1)/step;i++)
            for(int j=y/step;j<=(b-1)/step;j++)dirty[i][j]=true;
    }
public:
    void begin(uint16_t *p) {
        pixels=p;
        for(int i=0;i<viewW;i++)xs[i]=sample(i,W,viewW);
        for(int j=0;j<viewH;j++)ys[j]=sample(j,H,viewH);
        fillScreen(0);
    }
    void fillRect(int x,int y,int w,int h,uint16_t c){
        int r=std::min(W,x+w), b=std::min(H,y+h);
        x=std::max(0,x);y=std::max(0,y);
        if(x>=r || y>=b)return;
        mark(x,y,r,b);
        for(int j=y;j<b;j++)std::fill(pixels+j*W+x,pixels+j*W+r,c);
    }
    void pushImage(int x,int y,int w,int h,const uint16_t *src) {
        if(x<0 || y<0 || w<=0 || h<=0 || x+w>W || y+h>H)return;
        mark(x,y,x+w,y+h);
        for(int j=0;j<h;j++)memcpy(pixels+(y+j)*W+x,src+j*w,w*2);
    }
    void fillScreen(uint16_t c){fillRect(0,0,W,H,c);}
    void drawFastHLine(int x,int y,int n,uint16_t c){fillRect(x,y,n,1,c);}
    void drawFastVLine(int x,int y,int n,uint16_t c){fillRect(x,y,1,n,c);}
    void drawRect(int x,int y,int w,int h,uint16_t c){
        drawFastHLine(x,y,w,c);drawFastHLine(x,y+h-1,w,c);
        drawFastVLine(x,y,h,c);drawFastVLine(x+w-1,y,h,c);
    }
    void drawCircle(int x,int y,int r,uint16_t c){
        int i=r,j=0,e=1-r;
        while(i>=j){
            for(int a:{-1,1})for(int b:{-1,1}){
                fillRect(x+a*i,y+b*j,1,1,c);fillRect(x+a*j,y+b*i,1,1,c);
            }
            j++; if(e<0)e+=2*j+1;else{--i;e+=2*(j-i)+1;}
        }
    }
    uint16_t *data() { return pixels; }
    // Forget pending changes: the panel already shows them, or never should.
    void settle() { memset(dirty,0,sizeof(dirty)); }
    // The whole canvas in view pixels, row by row. `used` has a bit for each
    // block of 20 canvas pixels that is not black; the rest is skipped.
    void reduce(const uint64_t *used,uint16_t *out) const {
        for(int v=0;v<viewH;v++){
            auto py=ys[v]; const auto *line=pixels+W*py.i, *next=py.i<H-1?line+W:line;
            uint64_t bits=used[py.i]|used[std::min(H-1,py.i+1)];
            for(int u=0;u<viewW;u++){
                auto px=xs[u];int nx=std::min(W-1,px.i+1);
                out[v*viewW+u]=((bits>>(px.i/20)|bits>>(nx/20))&1)?
                    mix(mix(line[px.i],line[nx],px.frac),mix(next[px.i],next[nx],px.frac),py.frac):0;
            }
        }
    }
    // Rotate into physical portrait scan order, updating only changed blocks.
    template<class Sync> void flush(uint16_t *fb,Sync sync){
        for(int i=0;i<columns;i++){
            bool updated=false;
            int first=std::max(0,i*step*viewW/W-1);
            int last=std::min(viewW,(i+1)*step*viewW/W+2);
            for(int j=0;j<rows;j++)if(dirty[i][j]){
                dirty[i][j]=false; updated=true;
                int top=std::max(0,j*step*viewH/H-1);
                int end=std::min(viewH,(j+1)*step*viewH/H+2);
                for(int v=top;v<end;v++){
                    auto py=ys[v]; const auto *line=pixels+W*py.i;
                    for(int u=first;u<last;u++){
                        auto px=xs[u];int nx=std::min(W-1,px.i+1);
                        auto *next=py.i<H-1?line+W:line;
                        uint16_t a=mix(line[px.i],line[nx],px.frac);
                        uint16_t b=mix(next[px.i],next[nx],px.frac);
                        fb[(u+padX)*nativeW+nativeW-1-padY-v]=mix(a,b,py.frac);
                    }
                }
            }
            if(updated)sync(fb+(first+padX)*nativeW,(last-first)*nativeW*2);
        }
    }
};
// Where the opening draws: panel pixels, straight into the portrait frame
// buffer. `canvas` is only borrowed to prepare the artwork, and is reduced with the same filter.
struct Stage {
    static constexpr int width=viewW, height=viewH;
    static constexpr unsigned period=16;
    uint16_t *fb=nullptr;
    Canvas *source=nullptr;
    void (*sync)(uint16_t*,size_t)=nullptr;
    int top=nativeH, end=0;      // changed rows of the portrait buffer
    uint16_t *canvas() { return source->data(); }
    void shrink(const uint16_t*,const uint64_t *used,uint16_t *out) { source->reduce(used,out); }
    void clear() {
        source->fillScreen(0); source->settle();
        memset(fb,0,nativeW*nativeH*2); sync(fb,nativeW*nativeH*2);
    }
    void open() { top=nativeH; end=0; }
    void put(int x,int y,int w,const uint16_t *c) {
        if (x<0 || y<0 || x+w>viewW || y>=viewH) return;
        uint16_t *to=fb+(x+padX)*nativeW+nativeW-1-padY-y;
        for (int i=0;i<w;++i,to+=nativeW) *to=c[i];
        top=std::min(top,x+padX); end=std::max(end,x+padX+w);
    }
    void close() { if (end>top) sync(fb+top*nativeW,size_t(end-top)*nativeW*2); }
};
}
