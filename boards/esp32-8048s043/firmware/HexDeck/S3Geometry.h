#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>

// The shared art, menus and touch regions use a 1280 x 720 drawing canvas.
// The 4.3-inch panel is 800 x 480 landscape, so each flush area-averages the
// canvas onto the panel. The horizontal and vertical factors differ (0.625 and
// 0.667), which keeps the full panel in use, as on the LILYGO AMOLED port.
constexpr int W=1280,H=720;
namespace s3 {
constexpr int nativeW=800, nativeH=480;

// Map a GT911 report in its configured resolution to the drawing canvas.
inline bool touchToCanvas(unsigned rx,unsigned ry,unsigned maxX,unsigned maxY,int &x,int &y) {
    if (!maxX || !maxY || rx>=maxX || ry>=maxY) return false;
    x=int((2*rx+1)*W/(2*maxX));
    y=int((2*ry+1)*H/(2*maxY));
    return true;
}

// GT911 status byte at 0x814E and the first point record from 0x814F.
struct Touch {
    bool down=false;
    // Returns true once per new press. Repeated reports of the same press and
    // releases are ignored so taps behave like the other HEXDECK boards.
    bool parse(uint8_t status,const uint8_t *point,unsigned maxX,unsigned maxY,int &x,int &y) {
        if (!(status&0x80)) return false;
        unsigned count=status&15;
        if (!count || count>5) { down=false; return false; }
        if (down) return false;
        down=true;
        unsigned rx=point[1]|(unsigned(point[2])<<8);
        unsigned ry=point[3]|(unsigned(point[4])<<8);
        return touchToCanvas(rx,ry,maxX,maxY,x,y);
    }
};

// Separable box filter. Each panel pixel covers 1.6 x 1.5 canvas pixels, so
// three taps per axis are always enough. Weights in each axis sum to 256.
struct Taps { int16_t first; uint8_t count; uint16_t weight[3]; };
inline Taps taps(int dst,int src,int dstSize) {
    // Work in units of 1/dstSize of a source pixel to keep the math exact.
    long begin=long(dst)*src, end=long(dst+1)*src, span=end-begin;
    Taps t{int16_t(begin/dstSize),0,{0,0,0}};
    unsigned total=0;
    for (int k=t.first;k<src && long(k)*dstSize<end && t.count<3;++k) {
        long lo=std::max(begin,long(k)*dstSize), hi=std::min(end,long(k+1)*dstSize);
        unsigned w=unsigned((hi-lo)*256/span);
        t.weight[t.count++]=w; total+=w;
    }
    if (t.count) t.weight[0]+=256-total;
    return t;
}

class Canvas {
    uint16_t *pixels=nullptr;
    static constexpr int step=32, columns=(W+step-1)/step, rows=(H+step-1)/step;
    bool dirty[columns][rows]{};
    Taps xs[nativeW], ys[nativeH];
    void mark(int x,int y,int r,int b){
        for(int i=x/step;i<=(r-1)/step;i++)
            for(int j=y/step;j<=(b-1)/step;j++)dirty[i][j]=true;
    }
    uint16_t sample(int u,int v) const {
        const Taps &tx=xs[u], &ty=ys[v];
        unsigned r=0,g=0,b=0;
        for (int j=0;j<ty.count;++j) {
            const uint16_t *line=pixels+(ty.first+j)*W+tx.first;
            unsigned rr=0,gg=0,bb=0;
            for (int i=0;i<tx.count;++i) {
                uint16_t c=line[i]; unsigned w=tx.weight[i];
                rr+=(c>>11)*w; gg+=((c>>5)&63)*w; bb+=(c&31)*w;
            }
            unsigned w=ty.weight[j];
            r+=rr*w; g+=gg*w; b+=bb*w;
        }
        // Round from 16 fractional bits.
        r=(r+32768)>>16; g=(g+32768)>>16; b=(b+32768)>>16;
        return uint16_t((r<<11)|(g<<5)|b);
    }
public:
    void begin(uint16_t *p) {
        pixels=p;
        for(int i=0;i<nativeW;i++)xs[i]=taps(i,W,nativeW);
        for(int j=0;j<nativeH;j++)ys[j]=taps(j,H,nativeH);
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
    // The whole canvas in panel pixels, row by row. `used` has a bit for each
    // block of 20 canvas pixels that is not black; the rest is skipped.
    void reduce(const uint64_t *used,uint16_t *out) const {
        for(int v=0;v<nativeH;v++){
            uint64_t bits=0;
            for(int j=0;j<ys[v].count;j++)bits|=used[ys[v].first+j];
            for(int u=0;u<nativeW;u++){
                int a=xs[u].first/20, b=(xs[u].first+xs[u].count-1)/20;
                out[v*nativeW+u]=((bits>>a|bits>>b)&1)?sample(u,v):0;
            }
        }
    }
    // Downscale changed canvas blocks into the landscape frame buffer. sync()
    // receives each written run of panel rows so the cache can be flushed.
    template<class Sync> void flush(uint16_t *fb,Sync sync){
        for(int j=0;j<rows;j++){
            int top=nativeH, end=0;
            for(int i=0;i<columns;i++)if(dirty[i][j]){
                dirty[i][j]=false;
                // Pad by one panel pixel: boundary taps reach into neighbours.
                int left=std::max(0,i*step*nativeW/W-1);
                int right=std::min(nativeW,((i+1)*step*nativeW+W-1)/W+1);
                int t=std::max(0,j*step*nativeH/H-1);
                int e=std::min(nativeH,((j+1)*step*nativeH+H-1)/H+1);
                for(int v=t;v<e;v++)
                    for(int u=left;u<right;u++)fb[v*nativeW+u]=sample(u,v);
                top=std::min(top,t); end=std::max(end,e);
            }
            if(end>top)sync(fb+top*nativeW,size_t(end-top)*nativeW*2);
        }
    }
};
// Where the opening draws: panel pixels, straight into the frame buffer. `canvas`
// is only borrowed to prepare the artwork, and is reduced with the same filter.
struct Stage {
    static constexpr int width=nativeW, height=nativeH;
    unsigned period=33;            // set to the panel's own refresh by the board
    uint16_t *fb=nullptr;
    Canvas *source=nullptr;
    void (*sync)(uint16_t*,size_t)=nullptr;
    int top=nativeH, end=0;
    uint16_t *canvas() { return source->data(); }
    void shrink(const uint16_t*,const uint64_t *used,uint16_t *out) { source->reduce(used,out); }
    void clear() {
        source->fillScreen(0); source->settle();
        memset(fb,0,nativeW*nativeH*2); sync(fb,nativeW*nativeH*2);
    }
    void open() { top=nativeH; end=0; }
    void put(int x,int y,int w,const uint16_t *c) {
        if (x<0 || y<0 || x+w>nativeW || y>=nativeH) return;
        memcpy(fb+y*nativeW+x,c,w*2);
        top=std::min(top,y); end=std::max(end,y+1);
    }
    void close() { if (end>top) sync(fb+top*nativeW,size_t(end-top)*nativeW*2); }
};
}
