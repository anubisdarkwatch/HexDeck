// Host renderer: draws the original 1280x720 HEXDECK artwork into PPM files so
// make_assets.py can derive the 320x240 Lite assets from the same source art.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <algorithm>
#include <vector>
constexpr int W=1280,H=720;
inline uint32_t millis(){return 0;}
struct Panel {
    std::vector<uint16_t> fb=std::vector<uint16_t>(W*H);
    void fillRect(int x,int y,int w,int h,uint16_t c){
        for(int j=std::max(0,y);j<std::min(H,y+h);++j) for(int i=std::max(0,x);i<std::min(W,x+w);++i) fb[j*W+i]=c;}
    void fillScreen(uint16_t c){std::fill(fb.begin(),fb.end(),c);}
    void pushImage(int x,int y,int w,int h,const uint16_t *p){
        for(int j=0;j<h;++j) for(int i=0;i<w;++i) if(x+i>=0&&x+i<W&&y+j>=0&&y+j<H) fb[(y+j)*W+x+i]=p[j*w+i];}
} panel;
#define HEXDECK_TAG ""
#include "Darkwatch.h"
void dump(const char *n){
    FILE *f=fopen(n,"wb"); fprintf(f,"P6\n%d %d\n255\n",W,H);
    for(auto c:panel.fb){fputc((c>>11)*255/31,f);fputc(((c>>5)&63)*255/63,f);fputc((c&31)*255/31,f);}
    fclose(f);
}
int main(int argc,char**argv){
    darkwatch::rain::enabled=false;
    panel.fillScreen(0); darkwatch::splash(); dump("splash.ppm");
    panel.fillScreen(0); darkwatch::masthead(true); dump("masthead.ppm");
    darkwatch::heading("",false); dump("heading.ppm");
    // Tool icons, stacked vertically, and the hieroglyph masks as 8-bit alpha.
    constexpr int n=assets::iconSize;
    FILE *f=fopen("icons.ppm","wb"); fprintf(f,"P6\n%d %d\n255\n",n,n*assets::iconCount);
    for(int k=0;k<assets::iconCount;++k) for(int i=0;i<n*n;++i){uint16_t c=darkwatch::iconPixel(k,i);
        fputc((c>>11)*255/31,f);fputc(((c>>5)&63)*255/63,f);fputc((c&31)*255/31,f);}
    fclose(f);
    f=fopen("glyphs.pgm","wb"); fprintf(f,"P5\n24 %d\n255\n",24*assets::glyphCount);
    for(int i=0;i<24*24*assets::glyphCount;++i) fputc(darkwatch::alpha(assets::hieroglyphs,i)*17,f);
    fclose(f);
}
