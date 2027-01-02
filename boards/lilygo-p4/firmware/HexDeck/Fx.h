#pragma once
// Included inside namespace darkwatch, after the drawing kit's basics. Ambient
// motion and instruments for the 2.0 screens. Every size derives from the panel,
// so the same file runs on the 1280 x 720 canvas and the 320 x 240 Lite panels.
// Each pixel is computed once per frame and pushed in rows, so nothing flickers.
namespace fx {
inline bool fresh=false;           // a newer HEXDECK is waiting: the home pages say so
constexpr bool Small=W<400;
#ifdef HEXDECK_INK
constexpr bool Large=true;     // e-paper: larger type, so fewer things per page
#else
constexpr bool Large=false;
#endif
#ifdef HEXDECK_POCKET
constexpr bool Tiny=true;      // a very small screen: large type and one thing per page
#else
constexpr bool Tiny=false;
#endif
// The wording for this board: the short one where type is large.
constexpr const char *brief(const char *full,const char *compact) { return Large || Tiny?compact:full; }
constexpr unsigned frameMs=Tiny?45:Small?90:70;
inline uint32_t frame=0;                 // animation frames since boot
inline uint32_t frameAt=0;
inline bool due(uint32_t now) {
    if (now-frameAt<frameMs) return false;
    frameAt=now; ++frame;
    return true;
}
inline uint32_t scramble(uint32_t n) {
    n=(n^(n>>16))*0x7feb352du;
    n=(n^(n>>15))*0x846ca68bu;
    return n^(n>>16);
}
inline float fraction(float v) { return v-std::floor(v); }
// Finer than the kit's 15-step blend, for wide gradients. k is 0-256.
inline uint16_t mix(uint16_t a,uint16_t b,int k) {
    int r=((a>>11)*(256-k)+(b>>11)*k+128)>>8, g=(((a>>5)&63)*(256-k)+((b>>5)&63)*k+128)>>8,
        l=((a&31)*(256-k)+(b&31)*k+128)>>8;
    return uint16_t((r<<11)|(g<<5)|l);
}
inline unsigned level(float v) { return v<=0?0:v>=1?15:unsigned(v*15+.5f); }

// ---- rubies ----
// Icon pixels that belong to a gem or a red light, brightened or dimmed.
inline uint16_t gem(uint16_t c,int pulse) {      // pulse -8..8
    int r=c>>11,g=(c>>5)&63,b=c&31;
    if (r<7 || g>r || b*2>r+2) return c;
    return pulse>=0 ? blend(c,0xFB6D,pulse) : blend(c,black,-pulse);
}
inline int heartbeat(uint32_t now,unsigned period) {
    return int(std::lround(7*std::sin(6.2832f*(now%period)/period)));
}

// ---- light running along the header rule ----
struct Rule { int y=0,a0=0,a1=0,b0=0,b1=0,gem=0; };
inline Rule rule;
inline void ruleTick(uint32_t now) {
    if (!rule.y) return;
    constexpr unsigned period=3200;
    float p=(now%period)/float(period);
    constexpr int tall=Small?3:5, mid=tall/2;
    int length=rule.a1-rule.a0;
    float head=p*1.45f*length, tail=length*.40f;
    for (int side=0;side<2;++side) {
        int left=side?rule.b0:rule.a0;
        paint(left,rule.y-mid,length,tall,[&](int x,int y)->uint16_t {
            int along=side?length-1-x:x, off=abs(y-mid);
            float d=head-along;
            float v=d<0?std::max(0.f,1+d/(Small?3:8)):std::max(0.f,1-d/tail);
            if (off) return blend(black,off==1?gold:red,level(v*v*(off==1?.45f:.22f)));
            return blend(bronze,light,level(v));
        });
    }
    // The gem flares as the two lights meet.
    float flare=std::max(0.f,1-std::fabs(p-.76f)*7);
    int r=rule.gem;
    for (int dy=-r;dy<=r;++dy) {
        int half=r-abs(dy);
        panel.fillRect(W/2-half,rule.y+dy,2*half+1,1,blend(ruby,light,level(.25f+flare*.7f)));
    }
}

// ---- instruments ----
// Angles are 0-255 clockwise from east, so north is 192.
struct Polar {
    uint8_t *angle=nullptr;
    int half=0;
    bool fit(int h) {
        if (half==h && angle) return true;
        free(angle);
        angle=static_cast<uint8_t*>(malloc(h*h));
        half=angle?h:0;
        if (!angle) return false;
        for (int y=0;y<h;++y) for (int x=0;x<h;++x)
            angle[y*h+x]=uint8_t(std::lround(std::atan2(float(y),float(x))*40.7437f));
        return true;
    }
    void drop() { free(angle); angle=nullptr; half=0; }
    uint8_t at(int dx,int dy) const {
        int q=angle[std::min(abs(dy),half-1)*half+std::min(abs(dx),half-1)];
        return uint8_t(dx>=0 ? (dy>=0?q:256-q) : (dy>=0?128-q:128+q));
    }
};
inline Polar polar;
// A polished ring: light catches it at the upper left and lower right.
inline uint16_t metal(uint8_t a,float across) {
    int t=abs(int(uint8_t(a+32)&127)-64);
    uint16_t c=t>44?blend(gold,light,(t-44)*12/20):blend(bronze,gold,t*15/44);
    return blend(darkGold,c,level(1-std::fabs(across*2-1)*.85f));
}
struct Blip { int x,y; uint16_t color; bool strong; };    // offsets from the centre
struct Hits { const Blip *list; int count; };
// Rings, bezel and a sweep that leaves a fading trail. sweep<0 draws it at
// rest. Between full draws only the quadrants the trail crosses are painted.
// heat, 64 steps of 0-15 by the square of the distance, makes rings glow red.
constexpr int trail=72;
inline int swept=0;
inline void radar(int left,int top,int size,int sweep,Hits hits,bool full,const uint8_t *heat=nullptr) {
    int R=size/2;
    if (!polar.fit(R+1)) { if (full) panel.fillRect(left,top,size,size,black); return; }
    int dot=Small?2:6, near[16], nears=0;
    const float rim=R*(Small?.94f:.955f);
    const int rim2=int(rim*rim), out2=R*R;
    int ring[3][2];
    for (int k=0;k<3;++k) {
        float r=rim*(k+1)/3.f, w=Small?.7f:1.f;
        ring[k][0]=int((r-w)*(r-w)); ring[k][1]=int((r+w)*(r+w));
    }
    // From the end of the last trail to just ahead of the beam.
    int from=swept-trail-2, span=uint8_t(sweep-swept)+trail+5;
    swept=sweep;
    for (int q=0;q<4;++q) {
        bool crossed=full || sweep<0;
        for (int k=0;k<=span && !crossed;k+=k+16>span && k<span?span-k:16) crossed=(uint8_t(from+k)>>6)==q;
        if (!crossed) continue;
        int ox=(q==0||q==3)?R:0, oy=q<2?R:0;
        paint(left+ox,top+oy,size-R,size-R,[&](int px,int py)->uint16_t {
            int dx=px+ox-R,dy=py+oy-R,r2=dx*dx+dy*dy;
            if (!px) {
                nears=0;
                for (int i=0;i<hits.count && nears<16;++i)
                    if (abs(hits.list[i].y-dy)<=dot*2) near[nears++]=i;
            }
            if (r2>=out2) return black;
            uint8_t a=polar.at(dx,dy);
            if (r2>=rim2) return metal(a,(std::sqrt(float(r2))-rim)/(R-rim));
            uint16_t c=mix(black,wine,80+r2/(out2/140+1));
            if (heat) if (int h=heat[r2*64/out2]) c=blend(c,h>9?0xFA00:red,h);
            for (auto &k:ring) if (r2>=k[0] && r2<k[1]) c=blend(c,bronze,7);
            if (!dx || !dy) c=blend(c,bronze,5);
            // Tick marks inside the bezel.
            if (r2>rim2*85/100 && (a&15)<(Small?2:1)) c=blend(c,gold,9);
            if (sweep>=0) {
                uint8_t behind=uint8_t(sweep-a);
                if (behind<trail) c=mix(c,behind<2?gold:red,behind<2?205:(trail-behind)*150/trail);
            }
            for (int n=0;n<nears;++n) {
                const Blip &b=hits.list[near[n]];
                int u=b.x-dx,v=b.y-dy,d=u*u+v*v;
                if (d>dot*dot*4) continue;
                int age=sweep<0?0:uint8_t(sweep-polar.at(b.x,b.y));
                int glow=age<trail?15-age/9:7;
                if (d<=dot*dot) c=blend(c,d<=dot*dot/4 && b.strong?light:b.color,glow);
                else c=blend(c,b.color,glow*(dot*dot*4-d)/(dot*dot*6));
            }
            return c;
        });
    }
}
// Half-circle meter: segments run from red to gold, a ruby marks the peak.
inline void gauge(int left,int top,int w,float value,float peak,float shimmer) {
    int R=w/2,h=R;
    if (!polar.fit(R+1)) return;
    constexpr int segments=Small?26:44;
    const float in=R*.70f, line=R*.655f;
    const int out2=R*R,in2=int(in*in),line2=int(line*line),track2=int(line*line*.965f),mark2=int(line*line*.80f);
    paint(left,top,w,h,[&](int x,int y)->uint16_t {
        int dx=x-R,dy=y-h+1,r2=dx*dx+dy*dy;
        if (r2>=out2 || r2<mark2) return black;
        uint8_t a=polar.at(dx,dy);
        float t=(uint8_t(a-128)+(dx>0 && a==0?256:0))/128.f;
        if (r2<track2) return std::fabs(t-peak)<(Small?.012f:.007f)?red:black;
        if (r2<line2) return bronze;
        if (r2<in2) return black;
        float cell=t*segments;
        if (fraction(cell)<(Small?.30f:.24f)) return black;
        float at=std::floor(cell)/segments;
        float across=(std::sqrt(float(r2))-in)/(R-in);
        if (at>value || value<=0) return blend(black,outline,across>.9f||across<.1f?7:4);
        uint16_t c=blend(red,gold,level(at*1.15f));
        c=blend(c,black,level((1-across)*.45f));
        float d=std::fabs(at-shimmer);
        return d<.09f?blend(c,light,level((1-d/.09f)*.75f)):c;
    });
}
// Text drawn larger than its font, sampled smoothly.
inline void bigText(int left,int top,int w,const char *s,const Face &face,float scale,uint16_t ink) {
    int width=int(measure(face,s)*scale), h=int(face.height*scale), start=(w-width)/2;
    paint(left,top,w,h,[&](int x,int y)->uint16_t {
        if (x<start || x>=start+width) return black;
        float u=(x-start)/scale,v=y/scale;
        const char *p=s;
        while (*p && u>=face.advance[glyph(*p)]) u-=face.advance[glyph(*p++)];
        if (!*p) return black;
        int i=int(u),j=int(v);
        float fu=u-i,fv=v-j;
        float a=(glyphAlpha(face,*p,i,j)*(1-fu)+glyphAlpha(face,*p,i+1,j)*fu)*(1-fv)
               +(glyphAlpha(face,*p,i,j+1)*(1-fu)+glyphAlpha(face,*p,i+1,j+1)*fu)*fv;
        a=std::clamp((a-7.5f)*1.7f+7.5f,0.f,15.f);
        return blend(black,ink,unsigned(a+.5f));
    });
}
// A glowing line through one height (0-1) per column.
inline int16_t heights[W];
template<class Value,class Ink>
void trace(int left,int top,int w,int h,Value value,Ink ink,uint16_t bg=black) {
    for (int x=0;x<w;++x) heights[x]=int16_t((1-std::clamp(value(x),0.f,1.f))*(h-1));
    constexpr int halo=Small?2:5;
    paint(left,top,w,h,[&](int x,int y)->uint16_t {
        int a=heights[x],b=x?heights[x-1]:a,lo=std::min(a,b),hi=std::max(a,b);
        int d=y<lo?lo-y:y>hi?y-hi:0;
        if (d>halo) return bg;
        unsigned amount=ink.amount(x);
        if (!amount) return bg;
        return blend(bg,d<=(Small?0:1)?ink.color(x):red,d<=(Small?0:1)?amount:amount*(halo+1-d)/(halo*3));
    });
}

// ---- live strips for the wide tiles ----
struct Pulse {      // a bright head with a fading tail
    int head,w;
    unsigned amount(int x) const { int d=head-x; if (d<0) d+=w; return d<w*4/5?std::max(1,15-d*15/(w*4/5)):0; }
    uint16_t color(int x) const { int d=head-x; if (d<0) d+=w; return d<w/14?light:gold; }
};
struct Even {
    uint16_t c; unsigned a;
    unsigned amount(int) const { return a; }
    uint16_t color(int) const { return c; }
};
inline void strip(Tool tool,int left,int top,int w,int h,uint32_t now) {
    const float t=now/1000.f;
    switch (tool) {
    case Tool::Network: {
        // Packets hop between nodes.
        constexpr int nodes=5;
        int step=(w-h)/(nodes-1), mid=h/2, size=h/4;
        float at=fraction(t*.28f)*(nodes-1)*step+h/2, back=(1-fraction(t*.21f))*(nodes-1)*step+h/2;
        paint(left,top,w,h,[&](int x,int y)->uint16_t {
            int k=std::clamp((x-h/2+step/2)/step,0,nodes-1),u=abs(x-h/2-k*step),d=u+abs(y-mid);
            if (d<=size) {
                float lit=std::max(0.f,1-std::fabs(at-h/2-k*step)/(step*.7f));
                if (d>=size-(Small?1:3)) return gold;
                return blend(wine,red,level(.25f+lit*.75f));
            }
            int line=abs(y-mid);
            float g1=std::fabs(x-at),g2=std::fabs(x-back),tail=step*.45f;
            float v=std::max(g1<tail?1-g1/tail:0,g2<tail?(1-g2/tail)*.6f:0);
            if (x<h/2 || x>h/2+(nodes-1)*step) return black;
            if (!line) return blend(bronze,light,level(v));
            return line<=(Small?1:3)?blend(black,g1<g2?gold:red,level(v*.6f)):black;
        });
        break; }
    case Tool::Lan: {
        // Hosts answering, one cell at a time.
        int pitch=std::max(5,h/4);
        unsigned slot=now/420;
        float into=(now%420)/420.f;
        paint(left,top,w,h,[&](int x,int y)->uint16_t {
            int c=x/pitch,r=y/pitch,u=x%pitch,v=y%pitch;
            if (u>=pitch-2 || v>=pitch-2 || (c+1)*pitch>w || (r+1)*pitch>h) return black;
            auto on=[&](unsigned s) { return scramble(s*977+c*31+r*7)%5==0?1.f:.12f; };
            float g=on(slot)*(1-into)+on(slot+1)*into;
            return blend(black,scramble(c*13+r)%9==0?red:gold,level(g*.95f));
        });
        break; }
    case Tool::Logger: {
        // Records filling a tape.
        int pitch=Small?4:11;
        float shift=t*(Small?9:26);
        paint(left,top,w,h,[&](int x,int y)->uint16_t {
            float p=x+shift;
            int k=int(p/pitch);
            if (int(p)%pitch>=pitch-(Small?1:4)) return black;
            int tall=h/6+scramble(k)%(h*3/4), up=h-1-y;
            if (up>tall) return black;
            if (up>tall-(Small?1:3)) return light;
            return blend(ruby,gold,level(up/float(h)*(.4f+.6f*x/w)));
        });
        break; }
    case Tool::Gps: {
        // Satellites on two crossing orbits.
        float cx=w*.5f,cy=h*.5f,a=w*.46f,b=h*.42f;
        float px[4],py[4];
        for (int i=0;i<4;++i) {
            float q=t*(i&1?.55f:-.42f)+i*1.9f;
            px[i]=cx+a*std::cos(q); py[i]=cy+b*std::sin(q)*(i&1?1:.45f);
        }
        paint(left,top,w,h,[&](int x,int y)->uint16_t {
            for (int i=0;i<4;++i) {
                float d=std::fabs(x-px[i])+std::fabs(y-py[i]);
                if (d<h*.13f) return d<h*.06f?light:red;
            }
            float dx=(x-cx)/a,dy=(y-cy)/b;
            float r=dx*dx+dy*dy,s=dx*dx+dy*dy/.2025f;
            uint16_t c=black;
            if (std::fabs(r-1)<(Small?.09f:.05f)) c=bronze;
            if (std::fabs(s-1)<(Small?.16f:.10f)) c=blend(c,gold,8);
            float q=dx*dx*(a*a)/(b*b)+dy*dy;
            if (q<.13f) c=blend(gold,bronze,level(std::fabs(dx*a/b+dy)*1.6f));
            return c;
        });
        break; }
    case Tool::Finder: {
        // Rings close in on a ruby.
        const float cx=w*.5f, cy=h*.5f, reach=w*.48f;
        paint(left,top,w,h,[&](int x,int y)->uint16_t {
            const float dx=std::fabs(x-cx), dy=std::fabs(y-cy)*1.6f, d=std::sqrt(dx*dx+dy*dy);
            if (dx+std::fabs(y-cy)<h*.20f) return dx+std::fabs(y-cy)<h*.09f?light:red;
            if (d>reach || d<h*.30f) return black;
            const float at=fraction(d/(w*.13f)+t*.8f);
            return at<(Small?.34f:.20f)?blend(black,at<.07f?light:gold,level(.95f-d/reach*.85f)):black;
        });
        break; }
    case Tool::Zigbee: {
        // A honeycomb whose cells pass a message on.
        const float r=h/(Small?3.f:4.4f), tall=r*1.5f, wide=r*1.732f;
        const unsigned slot=now/380; const float into=(now%380)/380.f;
        paint(left,top,w,h,[&](int x,int y)->uint16_t {
            // The nearest of the two rows of centres around this pixel.
            const int r0=int(std::floor(y/tall)); int bc=0,br=0; float best=1e9f;
            for (int k=r0;k<=r0+1;++k) {
                const float off=k&1?wide*.5f:0; const int c=int(std::lround((x-off)/wide));
                const float dx=x-off-c*wide, dy=y-k*tall, d=dx*dx+dy*dy;
                if (d<best) { best=d; bc=c; br=k; }
            }
            const float dx=std::fabs(x-(br&1?wide*.5f:0)-bc*wide), dy=std::fabs(y-br*tall);
            const float edge=std::max(dx,dx*.5f+dy*.866f)/(wide*.5f);
            if (edge>(Small?.80f:.88f)) return black;
            auto on=[&](unsigned s) { return scramble(s*911+bc*37+br*11)%6==0?1.f:.10f; };
            const float g=on(slot)*(1-into)+on(slot+1)*into;
            return blend(black,scramble(bc*17+br*5)%7==0?red:gold,level(g*(.55f+edge*.45f)));
        });
        break; }
    case Tool::Tracker: {
        // Someone walks ahead and a tag keeps the same distance behind.
        const float mid=h*.5f, swing=h*.32f, turn=6.2832f/(w*.46f);
        const float head=fraction(t*.075f)*(w*1.35f), tag=head-w*.26f;
        auto path=[&](float x) { return mid+swing*std::sin(x*turn); };
        const float hy=path(head), ty=path(tag);
        paint(left,top,w,h,[&](int x,int y)->uint16_t {
            const float a=std::fabs(x-head)+std::fabs(y-hy), b=std::fabs(x-tag)+std::fabs(y-ty);
            if (a<h*.15f) return a<h*.06f?light:gold;
            if (b<h*.15f) return b<h*.06f?light:red;
            if (b<h*.34f) return blend(black,red,level((.34f-b/h)*1.6f));
            const int pitch=Small?5:14;
            if (x>head || x%pitch>=pitch/2 || std::fabs(y-path(x))>(Small?.8f:2.2f)) return black;
            return blend(black,x<tag?red:gold,level(1.f-(head-x)/(w*1.1f)));
        });
        break; }
    case Tool::Camera: {
        // An eye looks from side to side and blinks.
        const float cx=w*.5f, cy=h*.5f, half=w*.30f;
        const float look=std::sin(t*.9f)*w*.13f, lid=std::min(1.f,std::fabs(fraction(t*.21f)-.5f)*22);
        paint(left,top,w,h,[&](int x,int y)->uint16_t {
            const float u=(x-cx)/half, dy=std::fabs(y-cy);
            if (std::fabs(u)>=1) {
                // Light on both sides, like a lens being swept.
                const float far=(std::fabs(x-cx)-half)/(w*.5f-half);
                return dy<(Small?.8f:1.6f)?blend(black,gold,level((1-far)*.8f)):black;
            }
            const float open=h*.46f*(1-u*u)*std::max(.08f,lid), edge=open-dy;
            if (edge<0) return black;
            if (edge<(Small?1.3f:3)) return gold;
            const float dx=x-cx-look, d=std::sqrt(dx*dx+dy*dy);
            if (d<h*.09f) return light;
            if (d<h*.24f) return blend(red,ruby,level(d/(h*.24f)));
            if (d<h*.29f) return brass;
            return blend(black,wine,9);
        });
        break; }
    case Tool::Drone: {
        // Lights cross the sky above the pyramids.
        const float base=h-1;
        struct Peak { float x,tall; }; const Peak peaks[]={{w*.24f,h*.44f},{w*.47f,h*.62f},{w*.70f,h*.36f}};
        float px[3],py[3];
        for (int i=0;i<3;++i) { const float p=fraction(t*(.05f+.017f*i)+i*.37f); px[i]=(i==1?1-p:p)*w; py[i]=h*(.12f+.11f*i)+h*.05f*std::sin(t*2+i*2); }
        const bool wink=now%900<450;
        paint(left,top,w,h,[&](int x,int y)->uint16_t {
            for (int i=0;i<3;++i) {
                const float dx=std::fabs(x-px[i]), dy=std::fabs(y-py[i]);
                if (dx+dy<h*.055f+.6f) return i==1 && wink?light:red;
                if (dy<(Small?.6f:1.2f) && dx<h*.20f) return gold;          // the arms
            }
            for (auto &p:peaks) {
                const float side=(x-p.x)/1.5f, up=base-y, left1=p.tall-up-std::fabs(side);
                if (left1<0) continue;
                if (left1<(Small?1:2)) return gold;
                return blend(black,side<0?gold:bronze,level(side<0?.55f:.30f));
            }
            return y>=h-(Small?1:2)?darkGold:black;
        });
        break; }
    case Tool::Fpv: {
        // Picture lines: a sync notch, then the brightness of each line.
        const int line=std::max(12,w/5), roll=int(t*(Small?16:52));
        paint(left,top,w,h,[&](int x,int y)->uint16_t {
            const int p=x+roll, n=p/line, k=p%line;
            const float u=k/float(line);
            float v=u<.10f?.95f:u<.18f?.72f:.42f-.30f*std::sin((u-.18f)*3.83f)-.07f*std::sin(u*21+n*1.7f+t);
            const float d=std::fabs(y-v*(h-1));
            if (u<.10f) return y>=v*(h-1)-(Small?1:2)?red:blend(black,red,2);
            if (d<(Small?1:2)) return light;
            return y>v*(h-1) && y<h*.72f?blend(black,gold,level(.75f-(y-v*(h-1))/h)):black;
        });
        break; }
    case Tool::Gadget: {
        // Spectacles with a light in one lens; a glint crosses them.
        const float cx=w*.5f, cy=h*.5f, tall=h*.44f, half=std::min(w*.19f,h*.95f), out=half+h*.12f, round=tall*.7f;
        const float glint=fraction(t*.30f)*w*1.5f-w*.25f; const bool lit=fraction(t*.55f)<.6f;
        paint(left,top,w,h,[&](int x,int y)->uint16_t {
            const float side=x<cx?-1.f:1.f, u=std::fabs(x-cx-side*out), v=std::fabs(y-cy);
            const float a=std::max(0.f,u-half+round), b=std::max(0.f,v-tall+round), in=round-std::sqrt(a*a+b*b);
            if (in<0) return std::fabs(y-cy+tall*.35f)<(Small?1.f:2.4f) && std::fabs(x-cx)<w*.49f?gold:black;
            if (in<(Small?1.6f:4.f)) return gold;
            if (side<0 && u+v<h*.20f) return u+v<h*.08f?light:lit?red:ruby;
            const float g=std::fabs(x-y*.6f-glint);
            return g<h*.22f?blend(wine,gold,level(1-g/(h*.22f))):blend(black,wine,8);
        });
        break; }
    default: break;
    }
}
}
