#pragma once
// Included inside namespace darkwatch after the glyph rain. The opening: the mast
// is drawn from the ground up, its beacon lights, the dish sends a signal along
// the gold lines and the logo ignites as it passes. Then the motto and signature
// arrive and light keeps moving until the menu opens.
//
// To stay smooth, the finished picture is prepared once in the panel's own
// pixels. Each frame then touches only the lit parts that change. The background
// stays black: the glyph rain starts with the home screen. Positions below are
// those of the 1280 x 720 artwork; the small screens show it at a quarter of the
// size, in the middle.
#ifndef HEXDECK_STAGE
// Boards that draw straight to their panel. The Sunton S3 and T-Display-P4 have
// their own stage, which writes to the frame buffer without the scaled canvas.
struct PanelStage {
    static constexpr int width=W, height=H;
    static constexpr unsigned period=16;
    uint16_t *canvas() { return nullptr; }
    void shrink(const uint16_t*,const uint64_t*,uint16_t*) {}
    void clear() { panel.fillScreen(black); }
    void open() { batch(panel,true,0); }
    void close() { batch(panel,false,0); }
    void put(int x,int y,int w,const uint16_t *c) { panel.pushImage(x,y,w,1,c); }
};
inline PanelStage stage;
#endif
namespace boot {
using Stage=std::remove_reference_t<decltype(stage)>;
constexpr int OW=Stage::width, OH=Stage::height;
constexpr int Unit=fx::Small?4:1, Drop=fx::Small?(H-180)/2:0;
constexpr int Length=3500, Still=1200;
constexpr int MostPerFrame=50;     // a slow frame stretches time instead of jumping
constexpr int MottoAt=1500, MottoFor=650, SignAt=1950, SignFor=450;
constexpr int cellW=(OW+63)/64;    // one bit of `Data::lit` covers this many pixels
constexpr int artRows=fx::Small?H:720;

struct Data {
    uint64_t lit[OH];              // which parts of each row hold artwork
    uint16_t ax[OW]; int16_t ay[OH];   // artwork position of each panel pixel
    uint16_t line[OW];
};
constexpr char motto[]="COMMAND THE SPECTRUM.";
constexpr int mottoGap=6, letterPitch=48;
inline Data *data=nullptr;
inline uint16_t *pic=nullptr;      // finished picture (not on Lite: it reads flash)
inline uint16_t *letters=nullptr;  // A to Z in red, for the motto
inline int clock=0;                // ms into the opening
inline uint32_t lastTick=0, stillFrom=0;
inline bool started=false, moving=false;
inline unsigned period=16;
inline unsigned frames=0, longest=0;   // reported on the serial port

// How far each light has travelled at time t, in artwork pixels.
inline int mastRow(int t) { return 730-t; }                       // moving up
inline int signalX(int t) { return 270+(t-650)*11/10; }           // from the dish
inline int waveOut(int t) { return (t-650)*5/4; }                 // out from the mast
inline int sheenX(int t) { return 340+(t-2250)*13/10; }           // across the logo
inline int packetX(int t) { return 240+(t-2050)*9/10; }           // along the red lines
constexpr int mastGlow=110, signalGlow=230, waveGlow=170, sheenWide=90, packetWide=110;
constexpr int lead=28;             // soft front edge, so motion does not step
constexpr int foot=165;            // where the red lines leave the mast

// Values shared by every pixel of one frame. Brightness runs from 0 to 256.
struct Now { int t,mast,signal,wave,sheen,packet,arcs[2],arcHeat[2],beacon,sign[3],motto; };
inline Now now;

inline int ramp(int t,int from,int span) { return std::min(256,std::max(0,(t-from)*256/span)); }
inline uint16_t heat(uint16_t c,int v) { return v<=0?c:fx::mix(c,0xFFDB,std::min(256,v)); }
// Artwork `out` pixels behind the front of a light that trails off over `glow`.
inline uint16_t arrive(uint16_t c,int out,int glow,int extra=0) {
    int v=std::max(extra,256-out*256/glow);
    c=heat(c,v);
    return out<lead?fx::mix(black,c,(out+1)*256/lead):c;
}
inline int near(int d,int wide) { return 256-abs(d)*256/wide; }

inline int mottoL=0,mottoR=0,mottoT=0,mottoB=0;   // the motto's place, full-size kits
// One lit artwork pixel as it looks now; black where nothing has arrived yet.
inline uint16_t light(uint16_t c,int x,int y) {
    bool accent=(c>>11)>((c>>5)&63);
    if (x>955 && y>=600) {
        int part=x<1036?0:y<648?1:2;
        return fx::mix(black,c,now.sign[fx::Small?0:part]);
    }
    if (fx::Small) {               // Lite's picture includes the motto
        if (x>570 && x<1060 && y>392 && y<440) {
            int behind=now.motto-x;
            return behind<0?black:arrive(c,behind,90);
        }
    } else if (y>=mottoT && y<mottoB && x>=mottoL && x<mottoR) return black;   // see words()
    if (y>=504 && y<676 && (accent || (x>245 && y<652))) {
        int out=now.wave-abs(x-foot);
        return out<0?black:arrive(c,out,waveGlow,now.t>2050?near(x-now.packet,packetWide):0);
    }
    if (x<283 || (x<380 && y<350) || (x<445 && y<150) || y>=640) {
        int above=y-now.mast;
        return above<0?black:arrive(c,above,mastGlow);
    }
    int out=now.signal-x, v=0;
    if (out<0) return black;
    if (now.t>2200) v=near(x+(y-172)/2-now.sheen,sheenWide)*7/8;
    if (accent && now.t>1500 && x>=555 && x<620 && y>=220 && y<326) {
        // The radio arcs flash one after the other.
        int dx=x-540, dy=y-273, outer=dx*dx+dy*dy>48*48;
        c=fx::mix(black,c,now.arcs[outer]);
        v=std::max(v,now.arcHeat[outer]);
    }
    return arrive(c,out,signalGlow,v);
}
inline uint16_t source(int ox,int oy) { return pic?pic[oy*OW+ox]:splashPixel(ox,oy); }

struct Box { int l,t,r,b; };
inline Box toPanel(int x0,int y0,int x1,int y1) {
    x0=std::max(0,x0); y0=std::max(0,y0); x1=std::min(1280,x1); y1=std::min(720,y1);
    if (fx::Small) return {x0/Unit,std::max(0,y0/Unit+Drop),(x1+Unit-1)/Unit,std::min(OH,(y1+Unit-1)/Unit+Drop)};
    return {x0*OW/1280,y0*OH/720,(x1*OW+1279)/1280,(y1*OH+719)/720};
}
// Repaint the artwork inside a rectangle. Runs without artwork are skipped.
inline void show(int x0,int y0,int x1,int y1) {
    Box b=toPanel(x0,y0,x1,y1);
    if (b.r<=b.l || b.b<=b.t) return;
    for (int y=b.t;y<b.b;++y) {
        uint64_t bits=data->lit[y];
        if (!bits) continue;
        int ay=data->ay[y];
        for (int c=b.l/cellW, last=(b.r-1)/cellW;c<=last;) {
            if (!(bits>>c&1)) { ++c; continue; }
            int end=c;
            while (end<=last && (bits>>end&1)) ++end;
            int l=std::max(b.l,c*cellW), r=std::min(b.r,end*cellW);
            for (int x=l;x<r;++x) {
                uint16_t s=source(x,y);
                data->line[x]=s?light(s,data->ax[x],ay):black;
            }
            stage.put(l,y,r-l,data->line+l);
            c=end;
        }
    }
}
// The mast's lamp lights the dark around it too.
inline void lamp() {
    Box b=toPanel(130,0,205,45);
    for (int y=b.t;y<b.b;++y) {
        int ay=data->ay[y];
        for (int x=b.l;x<b.r;++x) {
            uint16_t s=source(x,y), c=s?light(s,data->ax[x],ay):black;
            int dx=data->ax[x]-167, dy=ay-10, d=dx*dx+dy*dy;
            if (d<34*34) {
                float glow=1-std::sqrt(float(d))/34;
                c=fx::mix(c,glow>.72f?0xFD75:red,int(now.beacon*std::min(1.f,glow*1.4f)));
            }
            data->line[x]=c;
        }
        stage.put(b.l,y,b.r-b.l,data->line+b.l);
    }
}
void words(int from,int to);       // the motto, by each kit
void compose(uint16_t *canvas);    // the finished 1280 x 720 picture, full-size kits
void composeLetters(uint16_t *canvas);

inline void step(int from,int to) {
    now.t=to; now.mast=mastRow(to); now.signal=signalX(to); now.wave=waveOut(to);
    now.sheen=sheenX(to); now.packet=packetX(to);
    now.motto=575+520*ramp(to,MottoAt,MottoFor)/256;
    if (to>=MottoAt+MottoFor) now.motto=2000;
    for (int i=0;i<3;++i) now.sign[i]=ramp(to,SignAt+i*100,SignFor-200);
    for (int i=0;i<2;++i) {
        int beat=((to-1500)*2/5+(i?200:256))&255, left=256-beat;     // a 640 ms beat
        now.arcs[i]=90+left*166/256;
        now.arcHeat[i]=std::max(0,140-beat*4);
    }
    int beat=std::max(0,to-760)%620;
    now.beacon=beat<75?beat*256/75:std::max(0,256-(beat-75)*256/465);
    int a=mastRow(from), b=mastRow(to);
    if (a+mastGlow>0) show(0,b,480,a+mastGlow+1);
    if (to>=760) lamp();
    a=signalX(from)-signalGlow; b=signalX(to);
    if (b>283 && a<1280) show(std::max(283,a),160,b+1,a<560?462:380);
    a=waveOut(from)-waveGlow; b=waveOut(to);
    if (b>0 && a<1115) {
        a=std::max(0,a);
        show(foot+a,504,foot+b+1,676);
        if (a<foot) show(foot-b,504,foot-a+1,676);
    }
    if (to>2050 && packetX(from)-packetWide<1280)
        show(packetX(from)-packetWide,504,packetX(to)+packetWide,676);
    if (to>1500) show(555,220,620,326);
    if (to>2200 && sheenX(from)-sheenWide<1360)
        show(std::max(396,sheenX(from)-sheenWide-104),170,sheenX(to)+sheenWide+4,376);
    words(from,to);
    if (to>=SignAt && from<SignAt+SignFor) show(956,600,1280,704);
}

inline void *grab(size_t bytes) {
#if defined(ARDUINO) && defined(BOARD_HAS_PSRAM)
    return ps_calloc(1,bytes);
#else
    return calloc(1,bytes);
#endif
}
inline void release() {
    free(data); free(pic); free(letters);
    data=nullptr; pic=letters=nullptr;
}
inline void markLit() {
    memset(data->lit,0,sizeof(data->lit));
    for (int y=0;y<OH;++y) for (int x=0;x<OW;++x)
        if (source(x,y)) { data->lit[y]|=uint64_t(1)<<(x/cellW); x+=cellW-1-x%cellW; }
}
// Turn a full-size canvas into the panel's own pixels.
inline void reduce(uint16_t *canvas) {
    if (canvas==pic) return;
    auto *used=static_cast<uint64_t*>(calloc(artRows,8));
    if (!used) return;
    for (int y=0;y<artRows;++y) for (int c=0;c<64;++c) {
        const uint16_t *p=canvas+y*1280+c*20;
        for (int i=0;i<20;++i) if (p[i]) { used[y]|=uint64_t(1)<<c; break; }
    }
    stage.shrink(canvas,used,pic);
    free(used);
}
inline bool prepare() {
    // The lookup tables are read for every pixel, so they stay in fast memory.
#ifdef ARDUINO
    data=static_cast<Data*>(heap_caps_calloc(1,sizeof(Data),MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT));
#else
    data=static_cast<Data*>(calloc(1,sizeof(Data)));
#endif
    if (!data) return false;
    for (int x=0;x<OW;++x) data->ax[x]=fx::Small?x*Unit+Unit/2:(2*x+1)*1280/(2*OW);
    for (int y=0;y<OH;++y) data->ay[y]=fx::Small?(y-Drop)*Unit+Unit/2:(2*y+1)*720/(2*OH);
    if (!fx::Small) {
        pic=static_cast<uint16_t*>(grab(OW*OH*2));
        if (!pic) return false;
        uint16_t *canvas=stage.canvas()?stage.canvas():pic;
        composeLetters(canvas);
        reduce(canvas);
        Box b=toPanel(0,mottoT,1280,mottoB);
        size_t size=OW*(b.b-b.t)*2;
        letters=static_cast<uint16_t*>(grab(size));
        if (!letters) return false;
        memcpy(letters,pic+b.t*OW,size);
        memset(pic+std::max(0,b.t-2)*OW,0,OW*(b.b-b.t+4)*2);
        memset(canvas+mottoT*1280,0,1280*(mottoB-mottoT)*2);
        compose(canvas);
        reduce(canvas);
    }
    markLit();
    return true;
}
inline void begin() {
    moving=started=false; clock=0; frames=longest=0; period=stage.period;
    if (rain::enabled) {
        stage.clear();
        moving=prepare();
        if (!moving) { release(); panel.fillScreen(black); }
    }
    if (!moving) splash();
}
// Draw the next frame when it is due. Returns false once the opening is over.
inline bool tick(uint32_t ms) {
    if (!started) { started=true; lastTick=stillFrom=ms; return true; }
    if (!moving) return ms-stillFrom<unsigned(Still);
    if (clock>=Length) return false;
    unsigned gone=ms-lastTick;
    if (gone<period) return true;
    lastTick=ms;
    int next=clock+std::min<unsigned>(gone,MostPerFrame);
    stage.open();
    step(clock,next);
    stage.close();
    clock=next;
    // Settle on a pace the board can hold: an even rhythm looks smoother than
    // a faster one that stumbles.
    int spent=std::max(0,int(millis()-ms));
    period=std::max(std::max<unsigned>(stage.period,spent+1),period-1);
    ++frames; longest=std::max(longest,unsigned(spent));
    return true;
}
// The menu draws over whatever is left.
inline void end() {
#ifdef ARDUINO
    if (moving && frames) Serial.printf("Opening: %u frames, %d ms each on average, longest took %u ms\n",
                                        frames,int(clock/frames),longest);
#endif
    release(); moving=false;
}
}
