#pragma once
// Included inside namespace darkwatch after the glyph rain. The opening: the mast
// is drawn from the ground up, its beacon lights, the dish sends a signal along
// the gold lines and the logo ignites as it passes. Then the motto and signature
// arrive and light keeps moving until the menu opens. Positions are those of the
// 1280 x 720 artwork; Lite shows it at a quarter of the size, 30 rows down.
// Only the strips that changed are painted, so slow panels keep up.
namespace boot {
constexpr int Unit=fx::Small?4:1, Drop=fx::Small?30:0;
constexpr int Length=3500, Still=1200;
constexpr unsigned frameMs=33;
constexpr int Settled=1<<20;
constexpr int MottoAt=1500, MottoFor=650, SignAt=1950, SignFor=450;
inline int clock=Settled;          // ms into the opening; Settled is the finished picture
inline int before=0;
inline uint32_t startedAt=0;

// How far each light has travelled at time t, in artwork pixels.
inline int mastRow(int t) { return 730-t; }                       // moving up
inline int signalX(int t) { return 270+(t-650)*11/10; }           // from the dish
inline int waveOut(int t) { return (t-650)*5/4; }                 // out from the mast
inline int sheenX(int t) { return 340+(t-2250)*13/10; }           // across the logo
inline int packetX(int t) { return 240+(t-2050)*9/10; }           // along the red lines
constexpr int mastGlow=90, signalGlow=180, waveGlow=100, sheenWide=70, packetWide=80;
constexpr int foot=165;            // where the red lines leave the mast

inline bool beaconLit(int t) { return t>=760; }
inline float beacon(int t) {
    float beat=std::fmod((t-760)/620.f,1.f);
    return beat<.12f?beat/.12f:std::max(0.f,1-(beat-.12f)/.75f);
}
inline uint16_t heat(uint16_t c,float v) {
    return v<=0?c:fx::mix(c,0xFFDB,int(std::min(1.f,v)*256));
}
inline float ramp(int t,int from,int span) { return std::min(1.f,std::max(0.f,(t-from)/float(span))); }

// One pixel of the artwork as it looks now; black where nothing has arrived yet.
inline uint16_t art(int px,int py) {
    uint16_t c=splashPixel(px,py);
    if (clock==Settled) return c;
    int x=px*Unit+Unit/2, y=(py-Drop)*Unit+Unit/2, t=clock;
    if (beaconLit(t) && y<40 && x>130 && x<204) {
        int dx=x-167, dy=y-10;
        float glow=1-std::sqrt(float(dx*dx+dy*dy))/34;
        if (glow>0) return fx::mix(c,glow>.72f?0xFD75:red,int(256*beacon(t)*std::min(1.f,glow*1.4f)));
    }
    if (c==black) return c;
    if (fx::Small) {               // Lite's picture includes the motto and signature
        if (x>955 && y>600) return fx::mix(black,c,int(256*ramp(t,SignAt,SignFor)));
        if (x>570 && x<1060 && y>392 && y<440) {
            int head=575+int(500*ramp(t,MottoAt,MottoFor));
            if (x>head) return black;
            return heat(c,t<MottoAt+MottoFor?1-(head-x)/70.f:0);
        }
    }
    if (y>=504 && y<676 && ((c>>11)>((c>>5)&63) || (x>245 && y<652))) {
        int out=waveOut(t)-abs(x-foot);
        if (out<0) return black;
        float v=1-out/float(waveGlow), p=1-abs(x-packetX(t))/float(packetWide);
        return heat(c,std::max(v,t>2050?p:0.f));
    }
    if (x<283 || (x<380 && y<350) || (x<445 && y<150) || y>=640) {
        int above=y-mastRow(t);
        return above<0?black:heat(c,1-above/float(mastGlow));
    }
    int gone=signalX(t)-x;
    if (gone<0) return black;
    float v=1-gone/float(signalGlow);
    if (t>2200) v=std::max(v,.85f*(1-abs(x+(y-172)/2-sheenX(t))/float(sheenWide)));
    if (x>=555 && x<620 && y>=220 && y<326 && t>1500 && (c>>11)>((c>>5)&63)) {
        // The radio arcs flash one after the other.
        int dx=x-540, dy=y-273;
        bool outer=dx*dx+dy*dy>48*48;
        float beat=std::fmod((t-1500)/640.f+(outer?.78f:1.f),1.f);
        c=fx::mix(black,c,int(256*(.35f+.65f*std::max(0.f,1-beat))));
        v=std::max(v,.55f*(1-beat*4));
    }
    return heat(c,v);
}
// Repaint a rectangle of the artwork, with the rain behind it.
inline void show(int x0,int y0,int x1,int y1) {
    x0=std::max(0,x0)/Unit; y0=std::max(0,y0)/Unit+Drop;
    x1=std::min(1280,x1+Unit-1)/Unit; y1=std::min(720,y1+Unit-1)/Unit+Drop;
    if (x1<=x0 || y1<=y0) return;
    paint(x0,y0,x1-x0,y1-y0,[&](int x,int y) {
        uint16_t c=art(x0+x,y0+y);
        return c==black?rain::at(x0+x,y0+y):c;
    });
}
void words(int t);                 // motto and signature, drawn by each kit

inline void step(int t) {
    int last=before;
    before=clock=t;
    int from=mastRow(last), to=mastRow(t);
    if (from+mastGlow>0) show(0,to,445,from+mastGlow+1);
    if (beaconLit(t)) show(130,0,205,45);
    from=signalX(last)-signalGlow; to=signalX(t);
    if (to>283 && from<1280) show(std::max(283,from),160,to+1,from<560?462:380);
    from=waveOut(last)-waveGlow; to=waveOut(t);
    if (to>0 && from<1115) {
        from=std::max(0,from);
        show(foot+from,504,foot+to+1,foot+to>880?600:676);
        // The lines dip lowest near the mast; finish that part on its own.
        if (foot+to>880 && foot+from<880) show(foot+from,600,880,676);
        if (from<foot) show(foot-to,504,foot-from+1,676);
    }
    if (t>2050 && packetX(last)-packetWide<1280) {
        int a=packetX(last)-packetWide, b=packetX(t)+packetWide;
        show(a,504,b,b>880?600:676);
        if (b>880 && a<880) show(a,600,880,676);
    }
    if (t>1500) show(555,220,620,326);
    if (t>2200 && sheenX(last)-sheenWide<1360)
        show(std::max(396,sheenX(last)-sheenWide-104),170,sheenX(t)+sheenWide+4,376);
    words(t);
}
inline void begin() {
    if (!rain::enabled) { clock=Settled; splash(); return; }
    clock=before=0; startedAt=0;
    panel.fillScreen(black);
    rain::begin(millis(),true);
}
inline unsigned length() { return rain::enabled?Length:Still; }
inline void tick(uint32_t now) {
    if (clock==Settled) return;
    if (!startedAt) startedAt=now|1;
    int t=int(now-startedAt);
    if (t-before>=int(frameMs)) step(t);
    rain::tick(now,true);
}
// The menu draws over whatever is left, and later rain uses the finished art.
inline void end() { clock=Settled; }
}
