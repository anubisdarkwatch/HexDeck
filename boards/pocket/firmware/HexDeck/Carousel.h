// Included inside namespace darkwatch. The menu: one tool at a time, large, with
// its neighbours waiting on both sides.
namespace carousel {
constexpr int Count=[] { int n=0; for (auto &g:pages::groups) n+=g.count; return n+1; }();   // the last is Settings
inline int at=0;                       // chosen tool
inline float seen=0;                   // where the picture is, on its way there
inline bool stale=true;
inline uint32_t drawnAt=0;
struct Place { int group,item; Tool tool; const char *title; };
inline Place place(int i) {
    i=(i%Count+Count)%Count;
    for (int g=0;g<pages::Groups;++g) {
        if (i<pages::groups[g].count) return {g,i,pages::groups[g].tools[i].tool,pages::groups[g].tools[i].title};
        i-=pages::groups[g].count;
    }
    return {pages::Groups,0,Tool::Settings,fx::fresh?"UPDATE READY":"SETTINGS"};
}
inline void turn(int step) { at+=step; stale=true; }
// To the first tool of the next or previous group.
inline void jump(int step) {
    int g=place(at).group;
    if (step<0) { while (place(at-1).group==g) --at; --at; while (place(at-1).group==place(at).group) --at; }
    else while (place(at).group==g) ++at;
    stale=true;
}
// An icon at any size, over what is there. Its black is see-through.
inline void emblem(int index,int cx,int cy,float scale,unsigned bright,int pulse) {
    constexpr int n=100;
    const int size=int(n*scale), step=int(65536/scale);
    const uint16_t *from=assets::icons100+index*n*n;
    for (int y=0;y<size;++y) {
        int py=cy-size/2+y;
        if (py<0 || py>=H) continue;
        const uint16_t *line=from+std::min(n-1,(y*step)>>16)*n;
        for (int x=std::max(0,size/2-cx);x<size && cx-size/2+x<W;++x) {
            uint16_t c=line[std::min(n-1,(x*step)>>16)];
            if (c) panel.fb[py*W+cx-size/2+x]=blend(black,fx::gem(c,pulse),bright);
        }
    }
}
inline void cell(int right,int top) {
    const int full=pocket::cell;
    char s[8];
    if (full<0) snprintf(s,sizeof(s),"USB"); else snprintf(s,sizeof(s),"%d%%",full);
    if (full>=0) {
        right-=30;
        panel.fillRect(right,top+3,26,14,bronze); panel.fillRect(right+1,top+4,24,12,black); panel.fillRect(right+26,top+7,3,6,bronze);
        panel.fillRect(right+3,top+6,20*full/100,8,full<20?red:gold);
        right-=5;
    }
    text(right-measure(assets::brand,s),top,s,assets::brand,sand);
}
inline void draw(uint32_t now) {
    constexpr int Top=27, Mid=74, NameY=122;
    panel.fillScreen(black);
    if (rain::enabled) rain::draw(Top,Top+6*rain::cell,now);
    image(4,2,assets::wordmark);
    cell(W-5,3);
    const int near=int(std::lround(seen));
    const auto p=place(near);
    if (demo) center(104,3,130,19,"DEMO",assets::brand,red);
    else center(104,3,130,19,p.group<pages::Groups?pages::groups[p.group].name:"DECK",assets::brand,sand);
    rule(Top-1,2);
    if (rain::enabled) fx::ruleTick(now);
    // The far ones first.
    for (int side:{2,1,0}) for (int k:{near-side,near+side}) {
        float d=k-seen, far=std::min(1.6f,std::fabs(d));
        emblem(int(place(k).tool),W/2+int(d*128*(1-far*.06f)),Mid,.92f-.40f*std::min(1.f,far),unsigned(std::max(0.f,15-far*8)),
               k==near && rain::enabled?fx::heartbeat(now,1700):0);
        if (!side) break;
    }
    const float off=std::fabs(near-seen);
    over((W-measure(assets::bold,p.title))/2,NameY,p.title,assets::bold,light,unsigned(std::max(0.f,15-off*30)));
    // One mark per tool, with a gap between groups.
    int x=(W-(Count*11+pages::Groups*10))/2+5;
    for (int i=0;i<Count;++i) {
        bool here=place(i).tool==p.tool;
        if (i && place(i).group!=place(i-1).group) x+=10;
        diamond(x,164,here?5:2,here?gold:outline);
        x+=11;
    }
}
inline void tick(uint32_t now) {
    if (rain::enabled) {
        if (!fx::due(now)) return;
        float d=at-seen;
        seen=std::fabs(d)<.02f?at:seen+d*.34f;
    } else {
        if (!stale && now-drawnAt<5000) return;
        seen=at;
    }
    stale=false; drawnAt=now;
    draw(now);
}
}
inline void menu(int,bool) { panel.slide(way,millis()); sheet::title="HOME"; sheet::opened=true; sheet::stale=false; markIndex=-1; carousel::stale=true; }
inline void homeTick(int,uint32_t now) { carousel::tick(now); }
