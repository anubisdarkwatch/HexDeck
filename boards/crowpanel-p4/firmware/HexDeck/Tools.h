// Included in main.cpp after the network tools. The tools added in HEXDECK 2.0:
// Signal Finder, Drone ID, Zigbee Scan, Security Check, Tracker Finder, Deauth
// Alarm, LAN Scan and GPS, in 2.2 Home Guard and Fake AP, and in 2.3 Camera
// Finder, in 2.8 FPV Video, in 2.9 Crowd Alarm, and after 2.11 Gadget Finder and Room Check. All of them listen only; LAN Scan asks ARP questions on a network the
// user joined.
//
// Every screen has an instrument on the left and a column of text or cards on
// the right, sized from the panel, so the four board families share this file.
namespace tools {
namespace fx=darkwatch::fx;
using darkwatch::blend;
using assets::Face;
constexpr bool Small=fx::Small, Large=fx::Large, Tiny=fx::Tiny, Tight=Small || Large;   // Tight: the short texts
constexpr int Top=Small?34:Large?96:104, Floor=Tiny?H:Small?207:626;         // drawing area, panel pixels
constexpr int Box=Tiny?136:Small?168:Large?440:480, BoxX=Small?5:Large?26:34, BoxY=Tiny?33:Small?36:Large?140:120;
constexpr int ColX=Tiny?152:Small?180:Large?490:560, ColW=W-ColX-(Small?4:24);
constexpr int Cards=Tiny?2:Large?3:4, CardY=Tiny?34:Small?51:Large?160:152, CardStep=Tiny?69:Small?39:Large?155:119, CardH=CardStep-(Small?3:9);
const Face &Title=assets::bold, &Body=Small?assets::small:assets::data, &Fine=assets::small;

uint32_t enteredAt=0, textAt=0, drawnAt=0;
bool fresh=true;           // paint the whole instrument on the next frame
int offset=0;              // first card shown

#ifndef HEXDECK_ALARM
#define HEXDECK_ALARM() ((void)0)
#endif
// Sounds once when a tool has more to warn about than before.
int warnings=0;
void warn(int n) { if (n>warnings) HEXDECK_ALARM(); warnings=n; }

// ---- text ----
// One line of at most w pixels, cut with ".." if needed; clears what is left of w.
void line(int x,int y,int w,const char *s,const Face &face,uint16_t ink,uint16_t bg=black) {
    char buf[96];
    snprintf(buf,sizeof(buf),"%s",s);
    int n=strlen(buf);
    if (darkwatch::measure(face,buf)>w) {
        while (n>1 && (buf[n]=0,darkwatch::measure(face,buf)+darkwatch::measure(face,"..")>w)) --n;
        if (n<int(sizeof(buf))-3) strcat(buf,"..");
    }
    int used=darkwatch::measure(face,buf);
    darkwatch::text(x,y,buf,face,ink,bg);
    if (used<w) panel.fillRect(x+used,y,w-used,face.height,bg);
}
// The same in the largest face that fits, on a line as high as Body.
void fitLine(int x,int y,int w,const char *s,uint16_t ink,uint16_t bg=black) {
    if (!Large || darkwatch::measure(Body,s)<=w) { line(x,y,w,s,Body,ink,bg); return; }
    panel.fillRect(x,y,w,Body.height,bg);
    line(x,y+(Body.height-Fine.height)/2,w,s,Fine,ink,bg);
}
// Wraps between words. Returns the y below the last line.
int wrap(int x,int y,int w,const char *s,const Face &face,uint16_t ink,bool draw=true) {
    while (*s && (!draw || y+face.height<=Floor)) {
        char buf[96];
        int n=0,cut=0;
        for (;s[n] && n<int(sizeof(buf))-1;++n) {
            buf[n]=s[n]; buf[n+1]=0;
            if (darkwatch::measure(face,buf)>w) break;
            if (s[n+1]==' ' || !s[n+1]) cut=n+1;
        }
        if (!cut) cut=std::max(n,1);
        buf[cut]=0;
        if (draw) line(x,y,w,buf,face,ink);
        y+=face.height+(Small?1:4);
        s+=cut;
        while (*s==' ') ++s;
    }
    return y;
}
void macText(const uint8_t *m,char *out) {
    sprintf(out,"%02X:%02X:%02X:%02X:%02X:%02X",m[0],m[1],m[2],m[3],m[4],m[5]);
}
// The maker and the last three bytes, or the whole address if the maker is unknown.
void whoText(const uint8_t *m,char *out,size_t n,const char *maker) {
    char mac[18]; macText(m,mac);
    if (maker) snprintf(out,n,Tight?"%.11s %s":"%s  %s",maker,mac+9);
    else snprintf(out,n,"%s",mac);
}

// ---- the card column ----
struct Card { char title[40], note[56], badge[12]; bool hot; };
char shown[Cards][112];
char status[80];
void forget() { for (auto &s:shown) s[0]=1; status[0]=1; status[1]=0; }
#ifdef HEXDECK_POCKET
#include "PocketCards.h"
#else
void say(const char *s,uint16_t ink=sand) {
    if (!strcmp(s,status)) return;
    snprintf(status,sizeof(status),"%s",s);
    fitLine(ColX,Top,ColW,s,ink);
}
void card(int slot,const Card *c) {
    if (shown[0][0]=='=') {               // help text is showing: clear it first
        panel.fillRect(ColX,CardY,ColW,Floor-CardY,black);
        for (auto &s:shown) s[0]=0;
    }
    char key[112]="";
    if (c) snprintf(key,sizeof(key),"%s|%s|%s|%d",c->title,c->note,c->badge,c->hot);
    if (!strcmp(key,shown[slot])) return;
    strcpy(shown[slot],key);
    int y=CardY+slot*CardStep;
    if (!c) { panel.fillRect(ColX,y,ColW,CardH,black); return; }
    uint16_t bg=c->hot?wine:panelBlack;
    darkwatch::bevel(ColX,y,ColW,CardH,bg,c->hot?gold:darkwatch::darkGold,c->hot?red:darkwatch::outline,Small?4:12);
    const int pad=Small?6:20, first=Small?4:Large?12:16;
    int badge=darkwatch::measure(Body,c->badge), room=ColW-2*pad-badge-(badge?pad:0);
    fitLine(ColX+pad,y+first,room,c->title,c->hot?gold:light,bg);
    if (badge) darkwatch::text(ColX+ColW-pad-badge,y+first,c->badge,Body,c->hot?light:gold,bg);
    line(ColX+pad,y+(Small?19:Large?82:64),ColW-2*pad,c->note,Fine,sand,bg);
}
// Text in place of cards while there is nothing to list.
void empty(const char *s) {
    char key[112];
    snprintf(key,sizeof(key),"=%s",s);
    if (!strcmp(key,shown[0])) return;
    panel.fillRect(ColX,CardY,ColW,Floor-CardY,black);
    forget();
    snprintf(shown[0],sizeof(shown[0]),"%s",key);
    for (int i=1;i<Cards;++i) shown[i][0]=0;
    const int y=CardY+(Small?2:14);
    bool fits=!Large || wrap(ColX,y,ColW,s,Body,light,false)<=Floor;
    wrap(ColX,y,ColW,s,fits?Body:Fine,light);
}
#endif
int cardAt(int x,int y) {
    int px=ColorDisplay::px(x),py=ColorDisplay::py(y);
    if ((!Tiny && px<ColX) || py<CardY) return -1;
    int i=(py-CardY)/CardStep;
    return i<Cards?i:-1;
}
void page4(int count,int step) {
    int next=offset+step*Cards;
    if (next>=0 && next<count) { offset=next; textAt=0; }
}
// The controls of a tool that has one action. A list with more cards than fit gets
// a third control that turns its pages; with large type it is always there. What
// stands left and right of it stays under the finger.
int listed=0;
const char *acts[2]={};
bool leafing=Large;              // the third control is there
void controls(const char *act,const char *act2=nullptr,bool pages=Large) {
    listed=0; acts[0]=act; acts[1]=act2; leafing=pages;
    if (!leafing) {
        if (act2) { button(0,270,act); button(270,270,act2); button(540,260,"Home"); }
        else { button(0,400,act); button(400,400,"Home"); }
        return;
    }
    if (act2) { button(0,200,act); button(200,200,act2); } else button(0,300,act);
    button(act2?400:300,act2?200:250,"Page 1/1"); button(act2?600:550,act2?200:250,"Home");
}
// Keeps the page inside a list of n cards and says which page it is.
void paged(int n,bool two=false) {
#ifdef HEXDECK_POCKET
    entries=n;
#endif
    if (offset>=n) offset=0;
    if (Tiny) return;             // swipes turn them there
    if (!leafing) { if (n<=Cards) return; controls(acts[0],acts[1],true); }
    int now=(offset/Cards+1)*100+std::max(1,(n+Cards-1)/Cards);
    if (now==(listed?listed:101)) return;
    listed=now;
    char s[16]; snprintf(s,sizeof(s),"Page %d/%d",now/100,now%100);
    darkwatch::control((two?400:300)*W/800,(two?200:250)*W/800,s,false);
}
void turnPage() { offset+=Cards; textAt=0; }     // paged() goes back to the first after the last

// ---- shared pieces ----
// Time for decoration only. It stands still with Motion off, so a picture that
// shows the same data is the same picture; the e-paper board relies on that.
uint32_t beat(uint32_t now) { return darkwatch::rain::enabled?now:1500; }
// How far an instrument moves toward its new value in one frame: all the way then.
float ease(float step) { return darkwatch::rain::enabled?step:1; }
int sweep(uint32_t now,unsigned period=3600) {
    return darkwatch::rain::enabled?int((now%period)*256/period):-1;
}
fx::Blip dots[84];           // one tool draws at a time, and the CYDs and the Core2 are short of memory
fx::Blip blip(const uint8_t *key,int n,float r,uint16_t color,bool strong) {
    // Radios here cannot tell direction: the angle only keeps marks apart.
    float a=(arsenal::hash(key,n)%628)/100.f, R=Box*.5f*(.10f+.76f*r);
    return {int(R*std::cos(a)),int(R*std::sin(a)),color,strong};
}
fx::Blip compass(double degrees,float r,uint16_t color,bool strong) {
    float a=float(degrees-90)*.0174533f, R=Box*.5f*(.10f+.80f*r);
    return {int(R*std::cos(a)),int(R*std::sin(a)),color,strong};
}
void frame(Page p,const char *name,Tool art) {
#ifdef HEXDECK_POCKET
    leaf=entries=0; helping=false;
#endif
    page=p; fresh=true; offset=0; enteredAt=millis(); textAt=0; drawnAt=0; warnings=0;
    forget();
    header(name);
    if (Small) darkwatch::toolMark(int(art));
}
// Gilded frame around a scope; the trace is drawn inside it.
constexpr int Rim=Small?4:12;
void scope(int x,int y,int w,int h) {
    darkwatch::paint(x,y,w,h,[&](int u,int v) { return darkwatch::framePixel(u,v,w,h); });
}
void stopFinder();
namespace finder { void hush(); }
namespace spectrum { void drop(); }
void stopGuard();
// Ends whatever the open tool was listening to.
void stop() {
    stopFinder();
    finder::hush();
    stopGuard();
    ble::unlisten();
    sniff::stop();
    longrange::stop();
    arp::running=false;
    live::wantNames=live::wantCameras=live::wantTricks=live::wantThings=live::follow=false;
#ifdef HEXDECK_LINK_AIR
    dualband::air::looking=false;
#endif
    if (dualband::mode[0]) dualband::setMode("");
    if (dualband::assist[0]) dualband::setAssist("");
    fx::polar.drop();
    spectrum::drop();
}
// Bluetooth adverts for the open tool. In demo mode demo::feed() makes them.
bool hearBle(bool (*want)(const live::Advert &)) {
    if (demo::enabled) { live::want=want; return true; }
    return ble::listening || ble::listen(want);
}
// The sniffer needs Wi-Fi started but not joined to a network.
bool openWifi() {
    if (!radio::station()) return false;
    if (WiFi.status()==WL_CONNECTED) { net::disconnect(); net::note="Left the network to listen."; }
    return true;
}
// One radio for two jobs: some seconds of Bluetooth, then some of Wi-Fi. A C5
// scanner takes the Wi-Fi part when there is one.
struct Turns {
    bool onWifi=false;
    uint32_t since=0;
    void open(uint32_t now) { onWifi=false; since=now; }
    // Call often. True while it is Bluetooth's turn.
    bool bluetooth(uint32_t now,bool c5,unsigned bleTime,unsigned wifiTime,const uint8_t *channels,int n,unsigned dwell) {
        if (!sniff::Native || demo::enabled) return true;
        if (c5) { if (onWifi) { onWifi=false; sniff::stop(); } return true; }
        if (now-since>(onWifi?wifiTime:bleTime)) {
            since=now; onWifi=!onWifi;
            if (onWifi) { ble::unlisten(); longrange::pause(); if (!openWifi() || !sniff::start(channels,n,dwell)) onWifi=false; }
            else sniff::stop();
        }
        sniff::tick(now);
        return !onWifi;
    }
};
const char *noC5() {
#if defined(HEXDECK_NO_C5)
    return "This tool needs the HEXDECK C5 scanner add-on, and this board has no free port for it.";
#elif defined(HEXDECK_PORTABLE)
    return "This C5's only radio is busy with your phone. A second C5 board with the HEXDECK scanner firmware does this job: power it nearby, then pair it in Settings, C5 Link.";
#elif defined(HEXDECK_LINK_AIR)
    return "This tool needs the HEXDECK C5 scanner add-on. Wire it up, or pair one over Bluetooth in Settings, C5 Link. This screen then starts by itself.";
#else
    if (dualband::helping()) return "The plugged-in radio module has no Wi-Fi, so this tool also needs the HEXDECK C5 scanner add-on. Connect it and this screen starts by itself.";
    return "This tool needs the HEXDECK C5 scanner add-on with up-to-date firmware. Connect it and this screen starts by itself.";
#endif
}

// ---- Signal Finder ----
namespace finder {
char name[33]="", address[18]="";
uint8_t mac[6];
bool isBle=false, random=false, scanning=false;
bool client=false;         // not an access point: follow the frames it sends
int channel=0;
constexpr int History=96, ScopeY=Small?70:206, ScopeH=Small?100:300;
constexpr int TraceX=Tiny?206:ColX, TraceY=Tiny?34:ScopeY, TraceW=Tiny?110:ColW, TraceH=Tiny?72:ScopeH;
int8_t past[History]; int points=0;
float level=-100, best=-100, slow=-100;
uint32_t heardAt=0, pointAt=0, trackSeen=0;
float shown=0;
int number=0;
char feel[24]="";
void sample(int rssi,uint32_t now) {
    if (now-heardAt>5000 || !heardAt) level=slow=rssi;
    level+=(rssi-level)*.35f;
    slow+=(rssi-slow)*.07f;
    best=std::max(best,level);
    heardAt=now;
}
// Beeps that come faster and higher the stronger the signal is, so nobody has
// to watch the screen on the way. A board with a loudspeaker defines
// HEXDECK_TONE(hz,ms), which must not wait, and HEXDECK_TONE_END.
struct Beep { unsigned every, hz; };
inline Beep beep(float dbm) {
    const float near=std::clamp((dbm+95)/55,0.f,1.f);      // -95 dBm: once a second; -40: ten times
    return {unsigned(1000*std::pow(.1f,near)),unsigned(400*std::pow(4.5f,near))};
}
#ifdef HEXDECK_TONE
constexpr bool Sounds=true;
constexpr char SoundKey[]="finderSound";
bool sound=false; uint32_t beepAt=0;
void hush() { if (beepAt) { beepAt=0; HEXDECK_TONE_END; } }
void remember() { static bool read=false; if (!read && prefsReady) { read=true; sound=prefs.getBool(SoundKey,false); } }
void turnSound() { sound=!sound; if (!sound) hush(); if (prefsReady) prefs.putBool(SoundKey,sound); }
void chirp(uint32_t now,bool lost) {
    if (!sound || lost || now-heardAt>3000) return;        // silence: nothing heard just now
    const Beep b=beep(level);
    if (beepAt && now-beepAt<b.every) return;
    beepAt=now?now:1;
    HEXDECK_TONE(b.hz,std::min(60u,b.every/2));
}
#else
constexpr bool Sounds=false, sound=false;
void hush() {}
void remember() {}
void turnSound() {}
void chirp(uint32_t,bool) {}
#endif
constexpr int BleLeft=Sounds?220:260, SoundLeft=Sounds?440:520, HomeLeft=Sounds?620:520;
void keys() {
    button(0,BleLeft,Sounds && Small?"Wi-Fi":"Wi-Fi target"); button(BleLeft,SoundLeft-BleLeft,Sounds && Small?"BLE":"BLE target");
    if (Sounds) button(SoundLeft,HomeLeft-SoundLeft,"Sound",sound);
    button(HomeLeft,800-HomeLeft,"Home");
}
void open() {
    stop();
    remember();
    frame(Page::Finder,Tiny && address[0]?name:"SIGNAL FINDER",Tool::Finder);
    keys();
    number=1; feel[0]=0;
    if (!address[0] || Tiny) return;
    scope(ColX,ScopeY,ColW,ScopeH);
    line(ColX,Top,ColW,name,Small?assets::nav:Title,gold);
    char text[60];
    if (isBle) snprintf(text,sizeof(text),"%s  %s",address,random?"random":"public");
    else snprintf(text,sizeof(text),"%s  ch %d",address,channel);
    line(ColX,Top+(Small?16:Large?62:52),ColW,text,Fine,sand);
}
// Scanners in different places. Two: which of them the target is closer to.
// Three that stand in a triangle: roughly where it is between them. Walls and
// different antennas bend this, so it is a hint and not a position.
#ifdef HEXDECK_LINK_AIR
bool mapped=false;                       // the map stands where the trace was
float strong[3], atX=0, atY=0, goX=0, goY=0; uint32_t counted[3]{}; bool placed=false;
// Readings swing by several dB while nothing moves. The middle one of the last
// few drops the outliers, and the mean of those over some seconds stands still.
constexpr int Kept=15;
int8_t kept[3][Kept]; int keeps[3]{};
void steady(int i,int rssi) {
    if (!counted[i]) keeps[i]=0;
    kept[i][keeps[i]++%Kept]=int8_t(rssi);
    const int n=std::min(keeps[i],Kept);
    int8_t sorted[Kept]; std::copy(kept[i],kept[i]+n,sorted); std::sort(sorted,sorted+n);
    const float off=sorted[n/2]-strong[i];
    strong[i]=n==1?rssi:strong[i]+off*std::max(std::fabs(off)>3?.3f:.05f,1.f/keeps[i]);      // far off: it has moved
}
// The map needs a screen with room for it.
bool several() { return !Small && dualband::team()>2 && !isBle && !demo::enabled; }
void places(uint32_t now) {
    static uint32_t told=0;
    using namespace dualband;
    if (Small || now-told<1000 || team()!=2 || strncmp(mode,"TRACK",5)) return;    // no free line on a small screen
    told=now;
    char text[60]; int n=0; const char *first=nullptr;
    for (int i=0;i<air::Slots;++i) if (member(i)) {
        auto &o=air::slots[i];
        char db[8]="--";
        if (o.trackAt && now-o.trackAt<4000) snprintf(db,sizeof(db),"%d",o.track);
        n+=snprintf(text+n,sizeof(text)-n,first?"   %s %s":"%s %s",first && !strcmp(first,o.who.name)?"other":o.who.name,db);
        first=o.who.name;
    }
    line(ColX,Top+(Large?62:52),ColW,text,Fine,sand);
}
// The map: 1 left, 2 right, 3 at the top, as the C5 Link page lists them.
constexpr int MapW=300, MapH=248, MapX=ColX+44, MapY=ScopeY+38, Inset=14;
constexpr int NodeX[]={Inset,MapW-Inset,MapW/2}, NodeY[]={MapH-Inset,MapH-Inset,Inset};
void map(uint32_t now,bool full) {
    using namespace dualband;
    float sum=0, x=0, y=0; int heard=0, best=-1;
    for (int i=0;i<3;++i) {
        auto &o=air::slots[i];
        if (!o.trackAt || now-o.trackAt>5000) { counted[i]=0; continue; }
        if (counted[i]!=o.trackAt) { steady(i,o.track); counted[i]=o.trackAt; }
        const float w=std::pow(10.f,strong[i]/20);
        sum+=w; x+=w*NodeX[i]; y+=w*NodeY[i]; ++heard;
        if (best<0 || strong[i]>strong[best]) best=i;
    }
    const bool sure=heard==3;
    if (sure) {
        x/=sum; y/=sum;
        if (!placed) { atX=goX=x; atY=goY=y; placed=true; }
        // It rests until the place has really changed, then glides there.
        if (std::hypot(x-goX,y-goY)>14) { goX=x; goY=y; }
        atX+=(goX-atX)*ease(.06f); atY+=(goY-atY)*ease(.06f);
    } else placed=false;
    const float beatR=fx::fraction(beat(now)/1800.f)*46;
    darkwatch::paint(MapX,MapY,MapW,MapH,[&](int px,int py)->uint16_t {
        uint16_t c=black;
        // The triangle: how far outside its nearest side.
        const float slope=float(MapW/2-Inset)/(MapH-2*Inset);
        const float reach=(py-Inset)*slope, side=std::fabs(px-MapW/2.f);
        if (py>=Inset && py<=MapH-Inset && side<=reach+1) {
            c=darkwatch::blend(black,wine,5);
            if (reach-side<2 || py>MapH-Inset-2) c=darkwatch::bronze;
        }
        for (int i=0;i<3;++i) {
            const int u=px-NodeX[i], v=py-NodeY[i], d=u*u+v*v;
            if (d<=100) c=d<=30?(counted[i]?light:darkwatch::bronze):i==best?gold:darkwatch::darkGold;
        }
        if (sure) {
            const float u=px-atX, v=py-atY, d=std::sqrt(u*u+v*v);
            if (d<46) c=darkwatch::blend(c,red,fx::level((1-d/46)*.8f));
            if (std::fabs(d-beatR)<1.5f) c=darkwatch::blend(c,gold,fx::level(1-beatR/46));
            if (d<8) c=d<4?light:gold;
        }
        return c;
    });
    static uint32_t wroteAt=0;
    if (!full && now-wroteAt<500) return;
    wroteAt=now;
    darkwatch::text(MapX-22,MapY+MapH-Inset-Body.height/2,"1",Body,gold,black);
    darkwatch::text(MapX+MapW+6,MapY+MapH-Inset-Body.height/2,"2",Body,gold,black);
    darkwatch::text(MapX+MapW/2-darkwatch::measure(Body,"3")/2,MapY-Body.height,"3",Body,gold,black);
    const int x0=MapX+MapW+44, w=ColX+ColW-Rim-8-x0;
    char s[48];
    for (int i=0;i<3;++i) {
        if (counted[i]) snprintf(s,sizeof(s),"%d  %s  %d",i+1,air::slots[i].who.name,int(std::lround(strong[i])));
        else snprintf(s,sizeof(s),"%d  %s  --",i+1,air::slots[i].who.name);
        line(x0,ScopeY+34+i*46,w,s,Body,i==best?gold:sand);
    }
    int next=-1;
    for (int i=0;i<3;++i) if (i!=best && counted[i] && (next<0 || strong[i]>strong[next])) next=i;
    if (!sure) snprintf(s,sizeof(s),"%d of 3 hear it",heard);
    else if (strong[best]-strong[next]>=6) snprintf(s,sizeof(s),"Closest to %d",best+1);
    else {
        const int last=3-best-next;
        if (strong[next]-strong[last]>=6) snprintf(s,sizeof(s),"Between %d and %d",std::min(best,next)+1,std::max(best,next)+1);
        else snprintf(s,sizeof(s),"In the middle");
    }
    line(x0,ScopeY+190,w,s,Body,sure?light:sand);
    line(x0,ScopeY+236,w,sure?"Rough guess":"Move them closer",Fine,sand);
}
#else
constexpr bool mapped=false;
bool several() { return false; }
void places(uint32_t) {}
#endif
void target(const char *who,const char *where,bool bt,bool isRandom,int ch,int rssi,bool noAp=false) {
    snprintf(name,sizeof(name),"%s",who);
    snprintf(address,sizeof(address),"%s",where);
    dualband::parseMac(address,mac);
    isBle=bt; random=isRandom; channel=ch; client=noAp && !bt;
    points=0; heardAt=0; best=-100; shown=0;
    sample(rssi,millis());
    open();
}
bool wanted(const live::Advert &a) { return a.random==random && !memcmp(a.mac,mac,6); }
void listen(uint32_t now) {
    if (demo::enabled) { if (now-heardAt>=200) sample(demo::approach(now),now); return; }
    if (isBle) {
        if (now-enteredAt>200) hearBle(wanted);
        live::Advert a;
        while (live::adverts.take(a)) sample(a.rssi,now);
        return;
    }
    if (client && sniff::Native && channel<=14 && !several()) {
        if (!sniff::active() && now-enteredAt>200 && openWifi()) {
            static uint8_t only; only=channel;
            memcpy(live::followed,mac,6); live::followRssi=-128; live::follow=true;
            sniff::start(&only,1,1000);
        }
        int heard=live::followRssi;
        if (heard>-128) { live::followRssi=-128; sample(heard,now); }
        return;
    }
    if (channel>14 || client || several()) {
        // Three scanners draw a map. Only the C5 hears 5 GHz, and only it sniffs for the boards that cannot.
        if (!dualband::canListen()) return;
        char mode[40]; snprintf(mode,sizeof(mode),"TRACK %s %d",address,channel);
        dualband::setMode(mode);
        places(now);
        if (dualband::trackAt && dualband::trackAt!=trackSeen) { trackSeen=dualband::trackAt; sample(dualband::trackRssi,now); }
        return;
    }
    if (scanning) {
        int n=WiFi.scanComplete();
        if (n==WIFI_SCAN_RUNNING) return;
        scanning=false;
        if (n>0 && !memcmp(WiFi.BSSID(uint8_t(0)),mac,6)) sample(WiFi.RSSI(0),now);
        WiFi.scanDelete();
    }
    if (radio::station())
        scanning=WiFi.scanNetworks(true,true,true,120,channel,nullptr,mac)==WIFI_SCAN_RUNNING;
}
void draw(uint32_t now) {
    if (!address[0]) {
        if (Tiny) say("Pick a signal to walk to");
        empty("Walk toward a signal. Pick a Wi-Fi network or a Bluetooth device, then tap Find signal on its page.");
        fx::gauge(BoxX,BoxY+(Small?20:60),Box,.5f+.45f*std::sin(beat(now)/900.f),-1,fx::fraction(beat(now)/2400.f));
        return;
    }
    bool lost=now-heardAt>6000;
    chirp(now,lost);
    float value=lost?0:std::clamp((level+100)/65.f,.02f,1.f);
    shown+=(value-shown)*ease(.3f);
    constexpr int GaugeX=Tiny?4:BoxX, Gauge=Tiny?194:Box;
    fx::gauge(GaugeX,BoxY,Gauge,shown,std::clamp((best+100)/65.f,0.f,1.f),fx::fraction(beat(now)/1600.f)*1.3f);
    int db=lost?0:int(std::lround(level));
    if (Tiny && fresh) {
        number=1; feel[0]=0; textAt=0;
        scope(TraceX,TraceY,TraceW,TraceH);
    }
#ifdef HEXDECK_POCKET
    {                                    // the dial is drawn anew each time, also under the number
        number=db;
        char text[12]; snprintf(text,sizeof(text),db?"%d":"--",db);
        panel.fillRect(GaugeX+42,BoxY+44,Gauge-84,53,black);
        darkwatch::over(GaugeX+(Gauge-darkwatch::measure(Huge,text))/2,BoxY+38,text,Huge,light);
    }
#else
    if (db!=number) {
        number=db;
        char text[12]; snprintf(text,sizeof(text),db?"%d":"--",db);
        fx::bigText(BoxX,BoxY+Box/2+(Small?4:14),Box,text,Title,Small?2.f:Large?2.2f:2.6f,light);
    }
#endif
    const char *word="Hold steady";
    if (lost) word=now-enteredAt<6000?"Listening...":"Signal lost";
    else if (level>-42) word="Right here";
    else if (level-slow>2.2f) word="Getting warmer";
    else if (level-slow<-2.2f) word="Getting colder";
    if (strcmp(word,feel)) {
        snprintf(feel,sizeof(feel),"%s",word);
        if (Tiny) {
            // The whole foot of the screen says it in one colour.
            const uint16_t bg=lost?panelBlack:level>-42?gold:level>slow+2.2f?ruby:wine;
            darkwatch::bevel(4,134,W-8,36,bg,gold,lost?darkwatch::outline:red);
            darkwatch::center(8,134,W-16,36,word,Title,level>-42 && !lost?black:light,bg);
        } else {
        int y=BoxY+Box/2+(Small?46:150);
        panel.fillRect(BoxX,y,Box,Title.height,black);
        darkwatch::center(BoxX,y,Box,Title.height,word,darkwatch::measure(Title,word)<=Box?Title:Body,lost?sand:level>slow || level>-42?gold:red);
        }
    }
    if (now-pointAt>=250) {
        pointAt=now;
        if (points==History) memmove(past,past+1,--points);
        past[points++]=lost?-100:int8_t(level);
    }
    const int tw=TraceW-2*Rim;
    float step=tw/float(History-1);
#ifdef HEXDECK_LINK_AIR
    if (const bool m=several();m || mapped) {
        const bool turned=m!=mapped || (fresh && m);
        mapped=m;
        if (turned) { scope(ColX,ScopeY,ColW,ScopeH); placed=false; if (m) for (auto &c:counted) c=0; }
        if (m) map(now,turned);
    }
#endif
    if (!mapped) fx::trace(TraceX+Rim,TraceY+Rim,tw,TraceH-2*Rim,[&](int x) {
        float u=x/step;
        int i=points-History+int(u);
        if (i<0) return 0.f;
        float f=fx::fraction(u), a=past[i], b=past[std::min(i+1,points-1)];
        return (a+(b-a)*f+100)/65.f;
    },fx::Even{gold,14});
    char text[40];
    snprintf(text,sizeof(text),"Best %d dBm",int(std::lround(best)));
    if (Tiny) snprintf(text,sizeof(text),"Best %d",int(std::lround(best)));
    if (now-textAt>500) { textAt=now; line(TraceX,TraceY+TraceH+(Tiny?2:Small?6:18),TraceW,text,Tiny?Fine:Body,sand); }
    if ((channel>14 || (client && !sniff::Native)) && !isBle && !dualband::canListen()) {
        if (Tiny) { if (strcmp(feel,"!")) { strcpy(feel,"!"); darkwatch::bevel(4,134,W-8,36,wine,gold,red); darkwatch::center(8,134,W-16,36,"Needs C5 scanner",Title,light,wine); } }
        else say(client?"Connect the C5 scanner":"5 GHz: connect the C5 scanner",red);
    }
}
}
void stopFinder() {
    if (!finder::scanning) return;
    // The next scan must not pick up this one's single network.
    uint32_t began=millis();
    while (WiFi.scanComplete()==WIFI_SCAN_RUNNING && millis()-began<1500) delay(10);
    WiFi.scanDelete();
    finder::scanning=false;
}
void findSelected() {
    if (bluetooth) { auto &d=ble::devices[focus]; finder::target(d.name,d.address,true,d.randomAddress,0,d.rssi); }
    else { auto &a=aps[focus]; finder::target(a.name,a.address,false,false,a.channel,a.rssi); }
}

// ---- Tracker Finder ----
namespace tracker {
struct Tag { uint8_t mac[6]; bool random, away, placed, moved; const char *name; float rssi; uint32_t first,last; double lat,lon; };
constexpr int Max=16;
Tag tags[Max]; int count=0;
bool wanted(const live::Advert &a) { arsenal::TrackerInfo t; return arsenal::tracker(a.payload,a.length,t); }
bool hot(const Tag &t) { return t.moved || t.last-t.first>=600000; }
void open() {
    stop();
    frame(Page::Tracker,"TRACKER FINDER",Tool::Tracker);
    controls("Clear list");
}
void hear(const live::Advert &a,uint32_t now) {
    arsenal::TrackerInfo info;
    if (!arsenal::tracker(a.payload,a.length,info)) return;
    int i=0;
    while (i<count && memcmp(tags[i].mac,a.mac,6)) ++i;
    if (i==count) {
        if (count==Max) for (int k=i=0;k<Max;++k) if (int32_t(tags[k].last-tags[i].last)<0) i=k;
        if (count<Max) ++count;
        tags[i]={}; memcpy(tags[i].mac,a.mac,6);
        tags[i].random=a.random; tags[i].rssi=a.rssi; tags[i].first=now;
    }
    Tag &t=tags[i];
    t.name=info.name; t.away=info.away; t.last=now;
    t.rssi+=(a.rssi-t.rssi)*.3f;
    if (arsenal::current(live::gps,now)) {
        if (!t.placed) { t.placed=true; t.lat=live::gps.lat; t.lon=live::gps.lon; }
        else if (arsenal::distance(t.lat,t.lon,live::gps.lat,live::gps.lon)>300) t.moved=true;
    }
}
void listen(uint32_t now) {
    if (now-enteredAt>200) hearBle(wanted);
    live::Advert a;
    while (live::adverts.take(a)) hear(a,now);
    for (int i=0;i<count;) if (now-tags[i].last>180000) tags[i]=tags[--count]; else ++i;
}
void draw(uint32_t now,bool text) {
    fx::Blip b[Max];
    for (int i=0;i<count;++i)
        b[i]=blip(tags[i].mac,6,arsenal::range(int(tags[i].rssi)),hot(tags[i])?red:gold,tags[i].away);
    fx::radar(BoxX,BoxY,Box,sweep(now),{b,count},fresh);
    if (!text) return;
    if (!count) {
        say("Listening for tags");
        empty("AirTags, Find My items, Tiles, SmartTags and Find Hub tags show up here. The closer to the middle, the stronger the signal. The angle is not a direction.");
        return;
    }
    std::sort(tags,tags+count,[](const Tag &a,const Tag &b){ return hot(a)!=hot(b)?hot(a):a.rssi>b.rssi; });
    int near=0, moved=0;
    for (int i=0;i<count;++i) { near+=hot(tags[i]); moved+=tags[i].moved; }
    char s[60];
    // Only a GPS can tell a tag that follows from one that lives here.
    if (moved) snprintf(s,sizeof(s),"%d may be travelling with you",moved);
    else if (near) snprintf(s,sizeof(s),Tight?"%d near for 10 min":"%d near you for over 10 min",near);
    else snprintf(s,sizeof(s),"%d tag%s near. Tap one to find it",count,count==1?"":"s");
    say(s,near?red:sand); warn(near);
    paged(count);
    for (int i=0;i<Cards;++i) {
        int k=offset+i;
        if (k>=count) { card(i,nullptr); continue; }
        auto &t=tags[k]; Card c{};
        snprintf(c.title,sizeof(c.title),"%s",t.name);
        snprintf(c.badge,sizeof(c.badge),"%d",int(std::lround(t.rssi)));
        unsigned minutes=(t.last-t.first)/60000;
        if (t.moved) snprintf(c.note,sizeof(c.note),"Moved with you, %u min",minutes);
        else if (minutes) snprintf(c.note,sizeof(c.note),"Near you %u min%s",minutes,t.away && !Tight?", away from its owner":"");
        else snprintf(c.note,sizeof(c.note),"%s",t.away?"Away from its owner":"Just appeared");
        c.hot=hot(t);
        card(i,&c);
    }
}
void pick(int i) {
    if (i<0 || (i+=offset)>=count) return;
    char mac[18]; macText(tags[i].mac,mac);
    finder::target(tags[i].name,mac,true,tags[i].random,0,int(tags[i].rssi));
}
}

// ---- Drone ID ----
namespace drone {
constexpr int Max=16;
arsenal::Drone list[Max]; int count=0, view=0;
int made=0, alike=0;                // how many look made up, and how many share a strength
uint32_t madeAt=0;
Turns turns;
uint8_t order[Max];
const uint8_t channels[]={6};
bool wanted(const live::Advert &a) { return arsenal::bleRemoteId(a.payload,a.length)!=nullptr; }
void open() {
    stop();
    count=view=made=alike=0; turns.open(millis());
    live::rids.clear();
    frame(Page::Drone,"DRONE ID",Tool::Drone);
    controls("Show position");
}
// The list keeps its order, so cards stay where they are.
void drop(int i) { std::move(list+i+1,list+count,list+i); --count; }
void message(const uint8_t *mac,int rssi,live::Link link,const uint8_t *m,uint32_t now) {
    int i=0;
    while (i<count && memcmp(list[i].mac,mac,6)) ++i;
    if (i==count) {
        if (count==Max) for (int k=i=0;k<Max;++k) if (int32_t(list[k].seen-list[i].seen)<0) i=k;
        if (count<Max) ++count;
        list[i]={}; memcpy(list[i].mac,mac,6); list[i].rssi=rssi;
    }
    auto &d=list[i];
    arsenal::remoteId(d,m);
    d.rssi=(d.rssi*3+rssi)/4; d.link=link; d.seen=now;
    // One drone may send in several ways at once: keep one entry with all it said.
    if (d.id[0]) for (int k=0;k<count;++k)
        if (k!=i && !strcmp(list[k].id,d.id)) {
            auto &old=list[k];
            memcpy(old.mac,d.mac,6); old.rssi=d.rssi; old.link=link; old.seen=now;
            drop(i);
            break;
        }
}
// Long range on this board's own radio shuts the Bluetooth library down, and a
// wireless scanner needs that library.
bool ownFar() {
#ifdef HEXDECK_LINK_AIR
    if (dualband::air::paired()) return false;
#endif
    return longrange::Native;
}
void listen(uint32_t now) {
    bool c5=dualband::canListen();
    // An H2 module or the C5 adds long-range Bluetooth for boards that cannot hear
    // it themselves. With the module the C5 can stay on Wi-Fi.
    const bool aid=!ownFar() && dualband::helpFar();
    dualband::setAssist(aid?"RIDL":"");
    if (c5) dualband::setMode(!ownFar() && !aid && dualband::canFar()?"RIDL":"RID");
    if (turns.bluetooth(now,c5,4000,3000,channels,1,1000) && now-enteredAt>200) {
        bool far=ownFar() && !longrange::failed && !demo::enabled;
        if (far && !longrange::running) ble::release();
        if (!far || (!longrange::listening && !longrange::start(false))) hearBle(wanted);
    }
    live::Advert a;
    while (live::adverts.take(a))
        if (auto m=arsenal::bleRemoteId(a.payload,a.length)) message(a.mac,a.rssi,live::Bluetooth,m,now);
    live::Rid r;
    while (live::rids.take(r)) message(r.mac,r.rssi,r.link,r.message,now);
    for (int i=0;i<count;) if (now-list[i].seen>60000) drop(i); else ++i;
    if (now-madeAt>=500) { madeAt=now; made=arsenal::spoofs(list,count,arsenal::current(live::gps,now)?&live::gps:nullptr,alike); }
}
void distanceText(char *out,size_t n,double metres) {
    if (metres<1000) snprintf(out,n,"%d m",int(metres)); else snprintf(out,n,"%.1f km",metres/1000);
}
void draw(uint32_t now,bool text) {
    const auto &g=live::gps;
    bool here=arsenal::current(g,now);
    double far=500;
    if (here) for (int i=0;i<count;++i) if (list[i].located) far=std::max(far,arsenal::distance(g.lat,g.lon,list[i].lat,list[i].lon));
    fx::Blip b[Max];
    int trouble=0, doubted=0;
    for (int i=0;i<count;++i) {
        auto &d=list[i];
        trouble+=d.emergency; doubted+=d.emergency && d.spoof;
        b[i]=here && d.located
            ? compass(arsenal::bearing(g.lat,g.lon,d.lat,d.lon),arsenal::distance(g.lat,g.lon,d.lat,d.lon)/far,d.emergency || d.spoof?red:gold,true)
            : blip(d.mac,6,arsenal::range(d.rssi),d.emergency || d.spoof?red:gold,d.airborne || d.emergency);
    }
    fx::radar(BoxX,BoxY,Box,sweep(now,3000),{b,count},fresh);
    if (!text) return;
    if (!count) {
        say("Listening for Remote ID");
        empty("Many drones broadcast their ID, position and pilot position. They show up here from Bluetooth and Wi-Fi. With a GPS connected, the display points to them, north up.");
        return;
    }
    char s[60],far1[12];
    distanceText(far1,sizeof(far1),far);
    // An emergency always leads, also a doubtful one.
    if (trouble && doubted==trouble) snprintf(s,sizeof(s),Tight?"%d SOS: spoof?":"%d EMERGENCY, but possibly a spoof",trouble);
    else if (trouble) snprintf(s,sizeof(s),Tight?"%d in EMERGENCY":trouble==1?"%d drone reports an EMERGENCY":"%d drones report an EMERGENCY",trouble);
    else if (alike) snprintf(s,sizeof(s),Tight?"%d alike: spoof?":"%d equally strong: possible spoof",alike);
    else if (made) snprintf(s,sizeof(s),Tight?"%d too strong: spoof?":"%d too strong for its place: spoof?",made);
    else if (here) snprintf(s,sizeof(s),Tight?"%d heard, edge %s":"%d heard. North up, edge %s",count,far1);
    else snprintf(s,sizeof(s),Tight?"%d heard":"%d heard. Angle is not a direction",count);
    say(s,trouble || made?red:sand); warn(trouble+(made>0));
    // Emergencies first, then in the order they were heard.
    for (int i=0;i<count;++i) order[i]=i;
    std::stable_sort(order,order+count,[](int a,int b) { return list[a].emergency && !list[b].emergency; });
    paged(count);
    for (int i=0;i<Cards;++i) {
        int k=offset+i;
        if (k>=count) { card(i,nullptr); continue; }
        auto &d=list[order[k]]; Card c{};
        if (d.id[0]) snprintf(c.title,sizeof(c.title),"%s",d.id); else { macText(d.mac,c.title); }
        snprintf(c.badge,sizeof(c.badge),"%d",d.rssi);
        if (view==1) {
            if (d.located) snprintf(c.note,sizeof(c.note),"At %.5f, %.5f",d.lat,d.lon);
            else snprintf(c.note,sizeof(c.note),"Position not sent yet");
        } else if (view==2) {
            if (d.pilot) snprintf(c.note,sizeof(c.note),"Pilot %.5f, %.5f",d.pilotLat,d.pilotLon);
            else snprintf(c.note,sizeof(c.note),"Pilot position not sent");
        } else if (view==3) {
            static const char *how[]={"Bluetooth","Wi-Fi","Long-range Bluetooth"}, *brief[]={"BT","Wi-Fi","BT long range"};
            if (d.text[0]) snprintf(c.note,sizeof(c.note),"\"%s\"",d.text);
            else snprintf(c.note,sizeof(c.note),Tight?"No message  %s":"No message. Heard over %s",(Tight?brief:how)[d.link]);
        } else if (d.emergency) {
            snprintf(c.note,sizeof(c.note),Tight?"SOS %s%s":"EMERGENCY  %s%s",d.spoof?Tight?"spoof? ":"Spoof?  ":"",d.text);
        } else {
            char where[24]="",part[12];
            if (here && d.located) {
                distanceText(part,sizeof(part),arsenal::distance(g.lat,g.lon,d.lat,d.lon));
                snprintf(where,sizeof(where),"%s %s  ",part,arsenal::compass(arsenal::bearing(g.lat,g.lon,d.lat,d.lon)));
            }
            int n=snprintf(c.note,sizeof(c.note),"%s%s%s",d.spoof?"Spoof?  ":"",where,d.faulty?"Remote ID fault":!d.airborne?"On the ground":Tight && where[0]?"":"Flying");
            float up=std::isnan(d.height)?d.alt:d.height;
            if (!std::isnan(up)) n+=snprintf(c.note+n,sizeof(c.note)-n,"  %d m up",int(up));
            if (!std::isnan(d.speed) && !(Tight && (where[0] || (Small && d.spoof)))) snprintf(c.note+n,sizeof(c.note)-n,"  %d km/h",int(d.speed*3.6f));
        }
        c.hot=d.emergency || d.spoof;
        card(i,&c);
    }
}
void turn() {
    static const char *next[]={"Show position","Show pilot","Show message","Show flight"};
    view=(view+1)%4; textAt=0;
    acts[0]=next[view]; button(0,leafing?300:400,acts[0]);
}
}

// ---- Deauth Alarm ----
namespace deauth {
constexpr int Slots=120;                 // half seconds shown on the trace
uint8_t bins[Slots]; int at=0;
uint32_t slotAt=0, before=0, total=0, framesBefore=0;
struct Event { live::Blow b; uint32_t when; live::Ruse r; } events[3]; int logged=0;      // r: when it is no deauth
arsenal::Ploy forged=arsenal::Ploy::None; uint32_t forgedAt=0;
using arsenal::Ploy;
const uint8_t channels[]={1,2,3,4,5,6,7,8,9,10,11,12,13};
bool running=false, silent=false, listed=false;
char word[20];
void open() {
    stop();
    memset(bins,0,sizeof(bins)); logged=0; running=silent=listed=false; word[0]=0;
    forged=Ploy::None; live::ruses.clear(); live::wantTricks=true;
    live::blows.clear(); before=live::kicks; total=0; framesBefore=live::frames; slotAt=millis();
    frame(Page::Deauth,"DEAUTH ALARM",Tool::Deauth);
    button(0,400,"Clear"); button(400,400,"Home");
}
int recent(int slots) { int n=0; for (int i=0;i<slots;++i) n+=bins[(at+Slots-i)%Slots]; return n; }
void log(const Event &e) { memmove(events+1,events,2*sizeof(Event)); events[0]=e; logged=std::min(logged+1,3); }
void note(const live::Ruse &r,uint32_t now) {
    if (r.trick.ploy!=Ploy::Move) { forged=r.trick.ploy; forgedAt=now; }
    // One that goes on keeps its place.
    for (int i=0;i<logged;++i) if (events[i].r.trick.ploy==r.trick.ploy && !memcmp(events[i].r.trick.ap,r.trick.ap,6)) { events[i].r=r; events[i].when=now; return; }
    Event e{}; e.r=r; e.when=now;
    log(e);
}
const char *mood(int busy) {
    if (busy>=10) return "LIKELY ATTACK";
    if (forged==Ploy::Logins) return "LOGIN FLOOD";
    if (forged!=Ploy::None) return "FAKE ORDERS";
    return busy?"DEAUTHS HEARD":"ALL QUIET";
}
void listen(uint32_t now) {
    bool c5=dualband::canListen();
    // With its own sniffer the board covers 2.4 GHz and leaves 5 GHz to the C5.
    if (c5) dualband::setMode(sniff::Native?"SNIFF5":"SNIFF");
    if (sniff::Native && !demo::enabled && !sniff::active() && now-enteredAt>200) { if (openWifi()) sniff::start(channels,sizeof(channels),250); }
    sniff::tick(now);
    running=c5 || sniff::active();
    live::Blow b;
    while (live::blows.take(b)) {
        Event e{}; e.b=b; e.when=now;
        log(e);
    }
    live::Ruse r;
    while (live::ruses.take(r)) note(r,now);
    if (forged!=Ploy::None && now-forgedAt>15000) { forged=Ploy::None; textAt=0; }
    while (now-slotAt>=500) {
        slotAt+=500; at=(at+1)%Slots;
        uint32_t k=live::kicks;
        bins[at]=std::min<uint32_t>(255,k-before);
        total+=k-before; before=k;
    }
}
const char *who(const uint8_t *mac,bool ap,char *buf,size_t n) {
    static const uint8_t all[6]={255,255,255,255,255,255};
    if (!memcmp(mac,all,6)) { snprintf(buf,n,"everyone"); return buf; }
    char text[18]; macText(mac,text);
    for (int i=0;i<count;++i) if (!bluetooth && !strcmp(aps[i].address,text)) { snprintf(buf,n,"%.16s",aps[i].name); return buf; }
    auto maker=ap?makers::ofRadio(mac):makers::find(mac);
    if (maker) snprintf(buf,n,Tight?"%.10s %s":"%.18s %s",maker,text+9);
    else snprintf(buf,n,"%s",Small?text+9:text);
    return buf;
}
void draw(uint32_t now,bool text) {
    const int x=Small?6:30, w=W-2*x, ty=Tiny?34:Small?54:160, th=Tiny?62:Small?68:Large?186:220;
    if (fresh) scope(x,ty,w,th);
    const bool off=!running && now-enteredAt>1500;
    const int y=ty+th+(Small?5:Large?16:22), pitch=Small?26:Large?130:72;
    if (off!=silent) { silent=off; word[0]=0; panel.fillRect(0,y,W,Floor-y,black); text=true; }
    int busy=recent(20);                 // last ten seconds
    float drift=beat(now)/1000.f;
    float into=std::min(1.f,(now-slotAt)/500.f), per=(w-2*Rim)/float(Slots-2);
    fx::trace(x+Rim,ty+Rim,w-2*Rim,th-2*Rim,[&](int px) {
        float s=px/per+into;
        int back=Slots-1-int(s);
        float f=fx::fraction(s), hit=0;
        if (back>=0) {
            int n=bins[(at+Slots-back)%Slots];
            if (n) hit=std::min(.78f,.22f+n*.05f)*std::max(0.f,1-std::fabs(f-.5f)*2.4f);
        }
        return .13f+.035f*std::sin(px*(Small?.13f:.032f)+drift*3)+.02f*std::sin(px*(Small?.31f:.075f)-drift*5)+hit;
    },fx::Even{busy?gold:darkwatch::brass,uint16_t(busy?15:11)});
    if (!text) return;
    const bool alarm=busy>=10 || forged!=Ploy::None;
#ifdef HEXDECK_POCKET
    if (off) empty(noC5()); else warn(alarm);
    {
        const char *now1=off?"NOT LISTENING":mood(busy);
        if (fresh || strcmp(word,now1)) {
            strcpy(word,now1);
            const uint16_t bg=off?wine:alarm?red:busy?wine:panelBlack;
            darkwatch::bevel(4,102,W-8,40,bg,gold,busy || alarm?red:darkwatch::outline);
            darkwatch::center(8,102,W-16,40,word,Title,alarm && !off?light:gold,bg);
        }
        if (off) return;
        char s[60];
        snprintf(s,sizeof(s),"Channel %u,  %lu so far",unsigned(live::channel),(unsigned long)total);
        line(6,146,W-12,s,Fine,sand);
        if (!logged) { empty("No device has been told to leave its network. One or two now and then is normal roaming."); return; }
        paged(logged);
        for (int i=0;i<Cards;++i) {
            if (offset+i>=logged) { card(i,nullptr); continue; }
            auto &e=events[offset+i]; Card c{}; char who1[30],who2[30];
            if (const auto &t=e.r.trick;t.ploy!=Ploy::None) {
                who(t.ap,true,who1,sizeof(who1));
                snprintf(c.title,sizeof(c.title),"%s",who1);
                snprintf(c.badge,sizeof(c.badge),"%lus",(unsigned long)((now-e.when)/1000));
                snprintf(c.note,sizeof(c.note),t.ploy==Ploy::Logins?"Flood of %u logins":t.ploy==Ploy::FakeQuiet?"Fake order: silence":t.ploy==Ploy::FakeMove?"Fake order: channel %u":"Moves to channel %u",t.value);
                c.hot=t.ploy!=Ploy::Move;
                card(i,&c);
                continue;
            }
            who(e.b.kick.from,!memcmp(e.b.kick.from,e.b.kick.bssid,6),who1,sizeof(who1));
            who(e.b.kick.to,!memcmp(e.b.kick.to,e.b.kick.bssid,6),who2,sizeof(who2));
            snprintf(c.title,sizeof(c.title),"%s",who1);
            snprintf(c.badge,sizeof(c.badge),"%lus",(unsigned long)((now-e.when)/1000));
            snprintf(c.note,sizeof(c.note),"Sent %s away",who2);
            card(i,&c);
        }
        return;
    }
#endif
    if (off) {
        if (word[0]) return;
        strcpy(word,"-");
        line(x,Top-(Small?1:4),w,Tight?"NO SNIFFER":"NO SNIFFER CONNECTED",Title,red);
        wrap(x,y,w,noC5(),Body,light);
        return;
    }
    warn(alarm);
    const char *now1=mood(busy);
    if (strcmp(word,now1)) { strcpy(word,now1); line(x,Top-(Small?1:4),w/2,word,Title,alarm?red:gold); }
    char s[90];
    uint32_t heard=live::frames-framesBefore;
    if (Tight) snprintf(s,sizeof(s),"ch %u   %lu deauths",unsigned(live::channel),(unsigned long)total);
    else snprintf(s,sizeof(s),"ch %u   %lu frames   %lu deauths",unsigned(live::channel),(unsigned long)heard,(unsigned long)total);
    line(W/2,Top+(Small?2:8),W/2-x,s,Fine,sand);
    if (logged && !listed) { listed=true; panel.fillRect(0,y,W,Floor-y,black); }
    for (int i=0;i<(Large?2:3);++i) {
        int top=y+i*pitch;
        if (i>=logged) {
            if (!i) {
                fitLine(x,top,w,"No device has been told to leave its network.",light);
                line(x,top+(Small?16:Large?60:44),w,"One or two now and then is normal roaming.",Fine,sand);
            }
            continue;
        }
        char from[30],to[30];
        auto &e=events[i];
        if (const auto &t=e.r.trick;t.ploy!=Ploy::None) {
            who(t.ap,true,from,sizeof(from));
            const bool real=t.ploy==Ploy::Move;
            snprintf(s,sizeof(s),real?"%s moves to channel %u":t.ploy==Ploy::Logins?"Flood of logins at %s":t.ploy==Ploy::FakeMove?"Fake %s says: go to channel %u":"Fake %s says: be silent",from,t.value);
            if (Small) line(x,top,w,s,Fine,i?light:gold); else fitLine(x,top,w,s,i?light:gold);
            char why[40];
            snprintf(why,sizeof(why),real?"normal now and then":t.ploy==Ploy::Logins?"%u WPA3 logins":t.ploy==Ploy::FakeMove?"cuts devices off":"for %u ms",t.value);
            snprintf(s,sizeof(s),"ch %d   %d dBm   %s   %lu s ago",e.r.channel,e.r.rssi,why,(unsigned long)((now-e.when)/1000));
            line(x,top+(Small?12:Large?56:44),w,s,Fine,sand);
            continue;
        }
        who(e.b.kick.from,!memcmp(e.b.kick.from,e.b.kick.bssid,6),from,sizeof(from));
        who(e.b.kick.to,!memcmp(e.b.kick.to,e.b.kick.bssid,6),to,sizeof(to));
        snprintf(s,sizeof(s),"%s told %s to leave",from,to);
        if (Small) line(x,top,w,s,Fine,i?light:gold); else fitLine(x,top,w,s,i?light:gold);
        snprintf(s,sizeof(s),"ch %d   %d dBm   reason %u   %lu s ago",e.b.channel,e.b.rssi,e.b.kick.reason,(unsigned long)((now-e.when)/1000));
        line(x,top+(Small?12:Large?56:44),w,s,Fine,sand);
    }
}
}

// ---- Zigbee Scan ----
namespace zigbee {
struct Net { uint16_t pan, nodes[8]; int seen; uint8_t channel; bool thread; int rssi; uint32_t last; };
constexpr int Max=12;
Net nets[Max]; int count=0;
float tall[16], lit[16]; uint32_t frames[16];
void open() {
    stop();
    count=0; memset(tall,0,sizeof(tall)); memset(lit,0,sizeof(lit));
    for (int i=0;i<16;++i) { dualband::energy[i]={}; frames[i]=0; }
    frame(Page::Zigbee,"ZIGBEE SCAN",Tool::Zigbee);
    controls("Clear list");
    if (!Tiny) for (int i=0;i<16;i+=Tight?3:1) {
        char n[4]; snprintf(n,sizeof(n),"%d",11+i);
        darkwatch::center(BoxX+i*(Box/16),BoxY+Box-(Small?13:Large?46:30),Box/16,Small?12:Large?44:30,n,Fine,sand);
    }
}
void listen(uint32_t now) {
    const bool module=dualband::helpMesh();
    dualband::setAssist(module?"ZIGBEE":"");
    if (dualband::canListen()) dualband::setMode(module?"":"ZIGBEE");
    dualband::Zigbee z;
    while (dualband::meshes.take(z)) {
        int i=0;
        while (i<count && (nets[i].pan!=z.pan || nets[i].channel!=z.channel)) ++i;
        if (i==count) {
            if (count==Max) continue;
            nets[count++]={}; nets[i].pan=z.pan; nets[i].channel=z.channel; nets[i].rssi=z.rssi;
        }
        auto &n=nets[i];
        n.rssi=(n.rssi*3+z.rssi)/4; n.thread|=z.thread; n.last=now;
        int k=0;
        while (k<n.seen && n.nodes[k]!=z.source) ++k;
        if (k==n.seen && k<8 && z.source<0xFFF8) n.nodes[n.seen++]=z.source;
    }
}
void draw(uint32_t now,bool text) {
    bool on=dualband::canMesh();
    int here=live::channel-11;
    for (int i=0;i<16;++i) {
        auto &e=dualband::energy[i];
        float goal=e.at?std::clamp((e.dbm+98)/55.f,.04f,1.f):on?.03f:.10f+.08f*std::sin(beat(now)/600.f+i*.7f);
        tall[i]+=(goal-tall[i])*ease(.25f);
        lit[i]*=1-ease(.10f);
        if (e.frames!=frames[i]) { frames[i]=e.frames; lit[i]=darkwatch::rain::enabled; }
    }
    // Honeycomb columns: height is radio energy, brightness is heard traffic.
    const int cell=Box/16, h=Box-(Tiny?26:Small?16:Large?52:36), row=Small?5:14;
    if (Tiny && fresh) { darkwatch::text(BoxX,BoxY+h+2,"11",Fine,sand); darkwatch::text(BoxX+Box-22,BoxY+h+2,"26",Fine,sand); }
    float shine=fx::fraction(beat(now)/2200.f)*(h+80)-40;
    darkwatch::paint(BoxX,BoxY,cell*16,h,[&](int x,int y)->uint16_t {
        int i=x/cell,u=x%cell,up=h-1-y;
        if (u<1 || u>=cell-(Small?1:3)) return black;
        int k=up/row,v=up%row;
        if (v>=row-(Small?1:3)) return black;
        // Clip the corners of each brick.
        int cx=std::min(u-1,cell-(Small?2:4)-u),cy=std::min(v,row-(Small?2:4)-v);
        if (!Small && cx+cy<3) return black;
        bool full=(k+.5f)*row<tall[i]*h;
        if (!full) return blend(black,darkwatch::outline,i==here && on?5:2);
        uint16_t c=blend(ruby,gold,std::min(15,k*15*row/h+int(lit[i]*8)));
        float d=std::fabs(up-shine);
        return d<30?blend(c,light,unsigned((30-d)/5)):c;
    });
    if (!text) return;
    if (!on) {
        say("No Zigbee radio connected",red);
#if defined(HEXDECK_NO_C5) || defined(HEXDECK_PORTABLE)
        empty(noC5());
#else
        empty("This tool needs a HEXDECK radio add-on: a C5 scanner or an ESP32-H2 module. Connect one and this screen starts by itself.");
#endif
        return;
    }
    char s[60];
    if (!count) {
        snprintf(s,sizeof(s),"Listening on channel %d",std::clamp(here+11,11,26)); say(s);
        empty("Bars show radio energy on channels 11 to 26, Wi-Fi included. Zigbee, Thread and Matter networks appear here when their devices talk.");
        return;
    }
    std::sort(nets,nets+count,[](const Net &a,const Net &b){ return a.rssi>b.rssi; });
    snprintf(s,sizeof(s),"%d network%s heard",count,count==1?"":"s"); say(s);
    paged(count);
    for (int i=0;i<Cards;++i) {
        int k=offset+i;
        if (k>=count) { card(i,nullptr); continue; }
        auto &n=nets[k]; Card c{};
        snprintf(c.title,sizeof(c.title),"%s %04X",n.thread?"Thread":"Zigbee",n.pan);
        snprintf(c.badge,sizeof(c.badge),"%d",n.rssi);
        snprintf(c.note,sizeof(c.note),"Channel %d   %d%s device%s",n.channel,n.seen,n.seen==8?"+":"",n.seen==1?"":"s");
        card(i,&c);
    }
}
}

// ---- Security Check ----
namespace audit {
static_assert(WIFI_AUTH_WPA3_PSK==6 && WIFI_AUTH_OWE==9 && WIFI_AUTH_WPA_ENTERPRISE==16,"arsenal::grade() uses these numbers");
bool pending=false;
uint8_t order[Capacity]; char letter[Capacity]; bool twin[Capacity];
int tally[5], weak=0, copies=0;
int shelf(char c) { return c=='F'?4:c-'A'; }
uint16_t ink(int i) { constexpr uint16_t c[]={light,gold,darkwatch::brass,0xDA45,red}; return c[i]; }
const char *why(int i) { return twin[i]?"Seen open and locked":arsenal::grade(aps[i].security,aps[i].wps).why; }
void start() { pending=true; bluetooth=false; scan(); }
void open() {
    pending=false; offset=0; weak=copies=0;
    memset(tally,0,sizeof(tally));
    for (int i=0;i<count;++i) {
        order[i]=i; twin[i]=false;
        letter[i]=arsenal::grade(aps[i].security,aps[i].wps).letter;
        ++tally[shelf(letter[i])]; weak+=letter[i]>='D';
        for (int k=0;k<count && !twin[i];++k)
            twin[i]=k!=i && strcmp(aps[i].name,"[Hidden]") && !strcmp(aps[i].name,aps[k].name) && arsenal::twins(aps[i].security,aps[k].security);
        copies+=twin[i];
    }
    std::stable_sort(order,order+count,[](int a,int b){ return twin[a]!=twin[b]?twin[a]:letter[a]>letter[b]; });
    frame(Page::Security,"SECURITY CHECK",Tool::Security);
    button(0,160,"Home"); button(160,240,"Rescan"); button(400,200,"Prev page"); button(600,200,"Next page");
    const int pitch=Box/5, size=pitch-(Small?4:14);
#ifdef HEXDECK_POCKET
}
void shields() {
    const int pitch=Box/5, size=pitch-4;
#endif
    for (int i=0;i<5;++i) {
        // A shield per grade.
        int top=BoxY+i*pitch;
        darkwatch::paint(BoxX,top,size,size,[&](int u,int v)->uint16_t {
            int cut=std::max(0,v-size/2);
            int d=std::min({u-cut,size-1-cut-u,v});
            return d<0?black:d<(Small?1:3)?ink(i):blend(black,ink(i),tally[i]?3:1);
        });
        char s[8]; snprintf(s,sizeof(s),"%c","ABCDF"[i]);
        uint16_t c=ink(i), bg=blend(black,c,tally[i]?3:1);
        const Face &grade=Tiny?assets::nav:Large?Body:Title, &number=Tiny?assets::nav:Title;
        darkwatch::text(BoxX+(size-darkwatch::measure(grade,s))/2,top+(size-grade.height)/2-(Small?2:Large?5:6),s,grade,c,bg);
        snprintf(s,sizeof(s),"%d",tally[i]);
        darkwatch::text(BoxX+Box-(Small?20:64),top+(size-number.height)/2,s,number,tally[i]?light:darkwatch::outline);
    }
}
void draw(uint32_t now,bool text) {
    const int pitch=Box/5, size=pitch-(Small?4:14), x0=size+(Small?6:22), w=Box-x0-(Small?24:80), h=Small?8:26;
#ifdef HEXDECK_POCKET
    if (fresh) shields();
    entries=count;
#endif
    int peak=std::max(1,*std::max_element(tally,tally+5));
    float grow=darkwatch::rain::enabled?std::min(1.f,(now-enteredAt)/900.f):1; grow=1-(1-grow)*(1-grow);
    float shine=fx::fraction(beat(now)/2600.f)*1.6f-.3f;
    for (int i=0;i<5;++i) {
        int full=int(w*grow*tally[i]/peak);
        if (tally[i]) full=std::max(full,Small?3:8);
        darkwatch::paint(BoxX+x0,BoxY+i*pitch+(size-h)/2,w,h,[&](int x,int y)->uint16_t {
            int edge=std::min(y,h-1-y);
            if (x>=full) return edge==0 || x==w-1?blend(black,darkwatch::outline,8):black;
            uint16_t c=blend(ruby,ink(i),4+11*x/w);
            c=blend(c,black,edge<(Small?1:4)?5-edge:0);
            float d=std::fabs(x/float(w)-shine-i*.05f);
            return d<.10f?blend(c,light,unsigned((.10f-d)*110)):c;
        });
    }
    if (!text) return;
    char s[70];
    if (failed) { say("Scan failed. Tap Rescan",red); empty("The Wi-Fi radio did not answer."); return; }
    if (!count) { say("No networks heard"); empty("Tap Rescan to listen again."); return; }
    if (copies) snprintf(s,sizeof(s),Tight?"Possible fake copy":"Possible fake copy, see the top");
    else if (weak) snprintf(s,sizeof(s),"%d network%s, %d weak",count,count==1?"":"s",weak);
    else snprintf(s,sizeof(s),"%d network%s, none weak",count,count==1?"":"s");
    say(s,copies?red:sand);
    for (int i=0;i<Cards;++i) {
        int k=offset+i;
        if (k>=count) { card(i,nullptr); continue; }
        int n=order[k]; Card c{};
        snprintf(c.title,sizeof(c.title),"%s",aps[n].name);
        snprintf(c.note,sizeof(c.note),"%s",why(n));
        snprintf(c.badge,sizeof(c.badge),"%c",letter[n]);
        c.hot=twin[n] || letter[n]>='D';
        card(i,&c);
    }
}
void pick(int i) {
    int k=offset+i;
    if (i<0 || k>=count) return;
    focus=order[k]; first=focus-focus%Rows; fieldPage=0;
    stop(); details();
}
}

// ---- Home Guard ----
// Watches over one network the user marked as home: strangers using its name,
// weaker security, WPS turned on, and devices LAN Scan had not met before.
namespace hosts { void open(); }
namespace guard {
ward::Home home;
ward::Known known;
int newcomers=0;                          // unknown devices in the last LAN Scan
struct Sighting { AccessPoint ap; uint8_t mac[6]; ward::Sight what; uint8_t streak; uint32_t last; };
constexpr int Max=12;
constexpr uint32_t Rest=15000, Recheck=3000, Forgotten=120000;
Sighting seen[Max]; int count=0;
bool scanning=false, dual=false, broken=false, sure=false;
uint32_t nextAt=0;
int rounds=0;
int8_t shownAs[Cards];                    // what each card stands for: a sighting, or -1

void save() {
    if (demo::enabled || !prefsReady) return;
    prefs.putBytes("home",&home,sizeof(home));
    prefs.putBytes("known",&known,sizeof(known));
}
void load() {
    home={}; known={}; newcomers=count=0;
    if (!prefsReady) return;
    if (prefs.getBytes("home",&home,sizeof(home))!=sizeof(home) || home.version!=1 || home.count>ward::Radios) home={};
    if (prefs.getBytes("known",&known,sizeof(known))!=sizeof(known) || known.version!=1 || known.count>ward::Devices) known={};
    home.name[32]=0;
}
ward::Sight judge(const AccessPoint &a) {
    uint8_t mac[6];
    return dualband::parseMac(a.address,mac)?ward::judge(home,a.name,mac,a.security,a.wps):ward::Sight::Other;
}
bool nameless(const AccessPoint &a) { return !strcmp(a.name,"[Hidden]"); }
// The button on a network's page, and what it does.
bool replacing=false;
const char *verb(const AccessPoint &a) {
    if (nameless(a)) return "Hidden";
    switch (judge(a)) {
    case ward::Sight::Fine: return "Guarded";
    case ward::Sight::Stranger: return "Trust it";
    case ward::Sight::Wps: case ward::Sight::Weaker: return "Accept";
    default: return replacing?"Replace?":"Set home";
    }
}
void open();
void press(const AccessPoint &a) {
    uint8_t mac[6];
    if (nameless(a) || !dualband::parseMac(a.address,mac)) return;
    auto what=judge(a);
    if (what==ward::Sight::Fine) { open(); return; }
    if (what==ward::Sight::Other) {
        if (home.name[0] && !replacing) { replacing=true; return; }
        home={}; known={}; newcomers=0;
        snprintf(home.name,sizeof(home.name),"%s",a.name);
        // A mesh or dual-band router has one address per radio. Take those that
        // ask for a password too; an open one stays a stranger.
        for (int i=0;i<::count;++i) if (!strcmp(aps[i].name,a.name) && !bluetooth) {
            uint8_t other[6];
            if (dualband::parseMac(aps[i].address,other) && !arsenal::twins(aps[i].security,a.security))
                ward::trust(home,other,aps[i].security,aps[i].wps);
        }
    }
    replacing=false; count=0;
    ward::trust(home,mac,a.security,a.wps);
    save();
}
// One line for a survey that caught something, or nullptr.
const char *notice() {
    bool weaker=false;
    for (int i=0;i<::count;++i) {
        auto s=judge(aps[i]);
        if (s==ward::Sight::Stranger) return "ALERT: an unknown radio uses your home network's name.";
        weaker|=s>ward::Sight::Fine;
    }
    return weaker?"ALERT: your home network is less secure than before.":nullptr;
}
bool alarming(const Sighting &s) { return s.what>ward::Sight::Fine && s.streak>1; }
int alarms() { int n=0; for (int i=0;i<count;++i) n+=alarming(seen[i]); return n; }
void look(const AccessPoint &a,uint32_t now) {
    auto what=judge(a);
    if (what==ward::Sight::Other) return;
    int i=0;
    while (i<count && strcmp(seen[i].ap.address,a.address)) ++i;
    if (i==count) {
        if (count==Max) return;
        ++count; seen[i]={};
        dualband::parseMac(a.address,seen[i].mac);
    }
    auto &s=seen[i];
    s.streak=s.what==what?std::min(s.streak+1,9):1;
    s.what=what; s.ap=a; s.last=now;
}
void open() {
    stop();
    frame(Page::Guard,"HOME GUARD",Tool::Guard);
    controls(fx::brief("Wi-Fi survey","Survey"),fx::brief("Forget home","Forget"));
    scanning=broken=sure=false; nextAt=0; rounds=0; count=0;
}
void listen(uint32_t now) {
    if (!home.name[0]) return;
    if (!scanning) {
        if (now-enteredAt<300 || (nextAt && int32_t(now-nextAt)<0)) return;
        dual=!demo::enabled && dualband::start(BoardName);
        scanning=demo::enabled || dual || (radio::station() && WiFi.scanNetworks(true,true,true,200)==WIFI_SCAN_RUNNING);
        broken=!scanning; nextAt=now+(demo::enabled?2500:Rest);
        return;
    }
    int n;
    if (demo::enabled) {
        if (int32_t(now-nextAt)<0) return;
        n=demo::survey();
        // After a while someone copies the name.
        if (now-enteredAt>12000) {
            auto &a=aps[n++]; a=aps[0];
            snprintf(a.address,sizeof(a.address),"02:C0:CA:7E:66:6D");
            a.security=WIFI_AUTH_OPEN; a.rssi=-52; a.channel=11;
        }
    } else n=dual?dualband::poll():WiFi.scanComplete();
    if (n==WIFI_SCAN_RUNNING) return;
    scanning=false; broken=n<0;
    ++rounds; textAt=0;
    for (int i=0;i<std::min(n,Capacity);++i) {
        if (demo::enabled) { look(aps[i],now); continue; }
        AccessPoint a; readAp(i,dual,a);
        look(a,now);
    }
    if (dual) dualband::release(); else if (!demo::enabled) WiFi.scanDelete();
    // A first bad sighting is checked again soon before it counts.
    bool doubt=false;
    for (int i=0;i<count;) {
        if (now-seen[i].last>Forgotten) { seen[i]=seen[--count]; continue; }
        doubt|=seen[i].what>ward::Sight::Fine && seen[i].streak==1;
        ++i;
    }
    nextAt=now+(doubt?Recheck:demo::enabled?4000:Rest);
}
// Hexagons around the gate. They spread slowly in gold while all is well and
// close in red when it is not. Jewels at the corners are the trusted radios.
void shield(uint32_t now,int alarms) {
    constexpr int R=Box/2, L=R*222/256, dot=Small?5:13;
    static uint16_t tone[L+2];
    static int pulse=0;
    struct Gem { int x,y; uint16_t color; bool lit; };
    static Gem gems[ward::Radios+Max]; static int n=0;
    const bool set=home.name[0];
    // Top and bottom are painted on alternate frames, from one state.
    if (fresh || !(fx::frame&1)) {
        const float p=darkwatch::rain::enabled?fx::fraction(now/(alarms?900.f:3000.f)):.5f;
        const uint16_t wave=alarms?red:set?gold:darkwatch::outline;
        for (int d=0;d<=L+1;++d) {
            uint16_t c=fx::mix(black,alarms?ruby:wine,60+d*(alarms?100:120)/L);
            for (int k=0;k<2;++k) {
                float at=(alarms?1-fx::fraction(p+k*.5f):fx::fraction(p+k*.5f))*(L*1.25f), behind=alarms?d-at:at-d, tail=L*.38f;
                if (behind>=0 && behind<tail) c=blend(c,wave,unsigned((1-behind/tail)*8*std::min(1.f,(1.25f*L-at)/(L*.25f))));
            }
            for (int k=1;k<4;++k) if (abs(d-L*k/4)<(Small?1:2)) c=blend(c,set?darkwatch::bronze:darkwatch::outline,9);
            if (d>L-(Small?3:8)) c=d>L-(Small?1:2)?darkwatch::bronze:d>L-(Small?2:5)?(alarms?light:gold):darkwatch::darkGold;
            tone[d]=c;
        }
        n=0;
        auto heard=[&](const uint8_t *mac) {
            for (int i=0;i<count;++i) if (!memcmp(seen[i].mac,mac,6)) return now-seen[i].last<45000;
            return false;
        };
        for (int i=0;i<home.count;++i) {
            float a=(i*60-90+(i>5?30:0))*.0174533f, r=i>5?R*.62f:R*.80f;
            gems[n++]={int(r*std::cos(a)),int(r*std::sin(a)),gold,heard(home.radio[i].mac)};
        }
        for (int i=0;i<count;++i) if (seen[i].what==ward::Sight::Stranger) {
            float a=(arsenal::hash(seen[i].mac,6)%628)/100.f+beat(now)/5200.f;
            gems[n++]={int(R*.60f*std::cos(a)),int(R*.60f*std::sin(a)),red,true};
        }
        pulse=darkwatch::rain::enabled?fx::heartbeat(now,alarms?700:2600):0;
    }
    constexpr int icon=darkwatch::iconEdge;
    for (int half=0;half<2;++half) {
        if (!fresh && half!=int(fx::frame&1)) continue;
        int top=half*R;
        darkwatch::paint(BoxX,BoxY+top,2*R,R,[&](int x,int y)->uint16_t {
            int dx=x-R,dy=y+top-R,ax=abs(dx),ay=abs(dy);
            int d=std::max(ax,(ax*128+ay*222)>>8);
            if (d>L) return black;
            uint16_t c=tone[d];
            for (int i=0;i<n;++i) {
                int u=dx-gems[i].x,v=dy-gems[i].y;
                if (abs(v)>dot || abs(u)>dot) continue;
                int q=u*u+v*v;
                if (q>dot*dot) continue;
                // A bezel, then a cut stone with its light at the upper left.
                if (q>dot*dot*6/10) return blend(darkwatch::darkGold,gems[i].color,gems[i].lit?13:4);
                if (!gems[i].lit) return blend(black,darkwatch::outline,8);
                int shine=std::clamp((-u-v)*8/dot+4,0,14);
                return blend(gems[i].color==red?red:ruby,light,shine);
            }
            if (ax<icon/2 && ay<icon/2) {
                uint16_t p=darkwatch::iconPixel(int(Tool::Guard),(dy+icon/2)*icon+dx+icon/2);
                if (p) return fx::gem(p,pulse);
            }
            return c;
        });
    }
}
void draw(uint32_t now,bool text) {
    int bad=alarms();
    shield(now,bad);
    if (!text) return;
    char s[70];
    if (!home.name[0]) {
        say("No home network yet");
        empty("Open Wi-Fi Survey, tap your own network and choose Set home. This screen then warns you when something about it changes.");
        return;
    }
    int near=0;
    for (int i=0;i<count;++i) near+=seen[i].what!=ward::Sight::Stranger;
    if (broken) snprintf(s,sizeof(s),"Scan failed, trying again");
    else if (bad) snprintf(s,sizeof(s),"%d warning%s for %s",bad,bad==1?"":"s",home.name);
    else if (!rounds) snprintf(s,sizeof(s),"Looking for %s",home.name);
    else if (!near) snprintf(s,sizeof(s),"%s is not in range",home.name);
    else snprintf(s,sizeof(s),Tight?"%s is safe":"%s is as you left it",home.name);
    say(s,broken||bad?red:near?gold:sand); warn(bad);
    if (!rounds) return;
    std::stable_sort(seen,seen+count,[](const Sighting &a,const Sighting &b){ return alarming(a)!=alarming(b)?alarming(a):a.ap.rssi>b.ap.rssi; });
    // The card about new devices comes last on the first page.
    const int extra=newcomers?std::min(count,Cards-1):-1, all=count+(newcomers>0);
    int slot=0;
    paged(all,true);
    auto put=[&](Card &c,int stands) { shownAs[slot]=stands; card(slot++,&c); };
    for (int k=offset;k<all && slot<Cards;++k) {
        if (k==extra) {
            Card c{}; c.hot=true;
            snprintf(c.title,sizeof(c.title),Tight?"%d new device%s":"%d new device%s inside",newcomers,newcomers==1?"":"s");
            snprintf(c.note,sizeof(c.note),Tight?"Tap for LAN Scan":"Found by LAN Scan. Tap to see");
            put(c,-1);
            continue;
        }
        const int i=k-(extra>=0 && k>extra);
        auto &a=seen[i]; Card c{};
        auto maker=makers::ofRadio(a.mac);
        snprintf(c.badge,sizeof(c.badge),"%d",a.ap.rssi);
        c.hot=alarming(a);
        int saved=ward::find(home,a.mac);
        if (a.what==ward::Sight::Stranger) {
            snprintf(c.title,sizeof(c.title),"%s",c.hot?"Unknown radio":"Checking...");
            snprintf(c.note,sizeof(c.note),a.ap.security==WIFI_AUTH_OPEN?(Tight?"Your name, no lock":"Uses your name, asks for no password"):Tight?"Uses your name":"Uses your name, ch %d",a.ap.channel);
        } else if (a.what==ward::Sight::Weaker) {
            snprintf(c.title,sizeof(c.title),"Weaker security");
            snprintf(c.note,sizeof(c.note),Tight?"Now %s":"Now %s, was %s",security(a.ap.security),security(wifi_auth_mode_t(home.radio[std::max(saved,0)].auth)));
        } else if (a.what==ward::Sight::Wps) {
            snprintf(c.title,sizeof(c.title),"WPS turned on");
            snprintf(c.note,sizeof(c.note),Tight?"PIN can be guessed":"Its PIN can be guessed");
        } else {
            snprintf(c.title,sizeof(c.title),"%s",maker?maker:"Home radio");
            snprintf(c.note,sizeof(c.note),Tight?"ch %d, %s":"Channel %d, %s, as saved",a.ap.channel,security(a.ap.security));
        }
        put(c,i);
    }
    while (slot<Cards) { shownAs[slot]=-2; card(slot++,nullptr); }
}
void pick(int i) {
    if (i<0 || !home.name[0] || !rounds || shownAs[i]<-1) return;
    if (shownAs[i]<0) { hosts::open(); return; }
    if (shownAs[i]>=count) return;
    // Show it like a survey result, where it can be found or trusted.
    AccessPoint a=seen[shownAs[i]].ap;
    stop();
    aps[0]=a; ::count=total=1; focus=first=0; bluetooth=false; failed=false; replacing=false;
    details();
}
bool sureTap() {
    if (!home.name[0]) return false;
    if (!sure) { sure=true; button(leafing?200:270,leafing?200:270,leafing?"Sure?":"Tap to confirm",true); return true; }
    home={}; known={}; newcomers=0; save(); open();
    return true;
}
}
void stopGuard() {
    if (!guard::scanning) return;
    guard::scanning=false;
    if (demo::enabled) return;
    if (guard::dual) { dualband::release(); return; }
    // Cut the scan short, so the next one starts clean.
    esp_wifi_scan_stop();
    uint32_t began=millis();
    while (WiFi.scanComplete()==WIFI_SCAN_RUNNING && millis()-began<1500) delay(10);
    WiFi.scanDelete();
}

// ---- Fake AP ----
namespace fake {
ward::Roster roster;
const uint8_t channels[]={1,6,11,2,7,12,3,8,13,4,9,5,10};
bool running=false, before=false;
uint32_t forgotAt=0;
uint8_t order[ward::Roster::Max];
void open() {
    stop();
    roster.count=0; running=false; offset=0; forgotAt=millis();
    live::calls.clear(); live::forgetNames();
    frame(Page::Fake,"FAKE AP",Tool::Fake);
    controls("Clear list");
}
void listen(uint32_t now) {
    bool c5=dualband::canName();
    // With its own sniffer the board covers 2.4 GHz and leaves 5 GHz to the C5.
    if (c5) dualband::setMode(sniff::Native?"NAMES5":"NAMES");
    if (sniff::Native && !demo::enabled && !sniff::active() && now-enteredAt>200 && openWifi()) {
        live::wantNames=true;
        sniff::start(channels,sizeof(channels),250);
    }
    sniff::tick(now);
    running=c5 || sniff::active();
    if (now-forgotAt>=4000) { forgotAt=now; live::forgetNames(); roster.tidy(now); }
    live::Called c;
    while (live::calls.take(c)) if (roster.hear(c.mac,c.name,c.channel,c.rssi,now)) textAt=0;
}
void draw(uint32_t now,bool text) {
    // Every radio is a dot. A caught one wears its names as a ring of rubies.
    constexpr int Most=ward::Roster::Max+3*ward::Slots;
    static_assert(Most<=int(std::size(dots)),"room for every dot");
    auto &b=dots; int n=0, caught=0;
    for (int i=0;i<roster.count;++i) caught+=roster.list[i].caught();
    for (int pass=0;pass<2;++pass) for (int i=0;i<roster.count;++i) {
        auto &r=roster.list[i];
        if (r.caught()==(pass==0)) continue;
        auto at=blip(r.mac,6,arsenal::range(r.rssi),r.caught()?red:gold,r.caught());
        if (r.caught()) {
            // Keep the ring inside the bezel.
            const float room=Box*.5f*.72f, far=std::sqrt(float(at.x*at.x+at.y*at.y));
            if (far>room) { at.x=int(at.x*room/far); at.y=int(at.y*room/far); }
            for (int k=0;k<r.most && n<Most-1;++k) {
                float a=k*6.2832f/r.most+beat(now)/1800.f, q=Small?13:42;
                b[n++]={at.x+int(q*std::cos(a)),at.y+int(q*std::sin(a)),red,false};
            }
        }
        if (n<Most) b[n++]=at;
    }
    fx::radar(BoxX,BoxY,Box,sweep(now,3200),{b,n},fresh);
    if (!text) return;
    if (!running && now-enteredAt>1500) {
        bool old=dualband::canListen() && !dualband::canName();
        say(old?"Update the C5 scanner":"No sniffer connected",red);
        empty(old?"Fake AP needs C5 scanner version 2.2 or later. Install it from the HEXDECK web installer.":noC5());
        return;
    }
    char s[70];
    if (caught) snprintf(s,sizeof(s),Tight?"%d fake AP%s heard":"%d likely fake access point%s",caught,caught==1?"":"s");
    else if (roster.count) snprintf(s,sizeof(s),Tight?"%d radios, none fake":"%d radios heard, none suspicious",roster.count);
    else snprintf(s,sizeof(s),"Listening on channel %d",std::max<int>(1,live::channel));
    say(s,caught?red:sand); warn(caught);
    if (!roster.count) {
        empty("An honest access point uses one name. A fake one answers to every name phones ask for. A radio that uses three or more names in a minute shows up here in red.");
        return;
    }
    for (int i=0;i<roster.count;++i) order[i]=i;
    std::sort(order,order+roster.count,[](int x,int y) {
        auto &a=roster.list[x],&b=roster.list[y];
        return a.caught()!=b.caught()?a.caught():a.most!=b.most?a.most>b.most:a.rssi>b.rssi;
    });
    paged(roster.count);
    for (int i=0;i<Cards;++i) {
        int k=offset+i;
        if (k>=roster.count) { card(i,nullptr); continue; }
        auto &r=roster.list[order[k]]; Card c{};
        auto maker=makers::ofRadio(r.mac);
        c.hot=r.caught();
        if (c.hot) {
            whoText(r.mac,c.title,sizeof(c.title),maker);
            snprintf(c.badge,sizeof(c.badge),r.most==ward::Slots?"%d+":"%d",r.most);
            unsigned minutes=(now-r.last)/60000;
            if (minutes) snprintf(c.note,sizeof(c.note),"%d names, %u min ago",r.most,minutes);
            else snprintf(c.note,sizeof(c.note),Tight?"%.9s, %.9s":"%s, %s",r.name[0],r.name[1]);
        } else {
            snprintf(c.title,sizeof(c.title),"%s",r.name[0]);
            snprintf(c.badge,sizeof(c.badge),"%d",r.rssi);
            whoText(r.mac,c.note,sizeof(c.note),maker);
        }
        card(i,&c);
    }
}
void pick(int i) {
    if (i<0 || i>=roster.count) return;
    auto r=roster.list[order[i]];
    char mac[18]; macText(r.mac,mac);
    finder::target(r.caught()?"Fake AP":r.name[0],mac,false,false,r.channel,r.rssi);
}
}

// ---- Camera Finder ----
namespace cams {
constexpr int Max=12;
struct Seen { live::Spotted s; float level; uint32_t first,last; } list[Max];
int count=0;
Turns turns;
uint8_t order[Max];
const uint8_t channels[]={11,6,1};        // the cameras search these; three passes fit a turn
const arsenal::SignInfo &info(const Seen &c) { return arsenal::signs[int(c.s.sign)]; }
bool wanted(const live::Advert &a) { return arsenal::cameraAdvert(a.payload,a.length)!=arsenal::Sign::None; }
void open() {
    stop();
    count=0; turns.open(millis());
    live::spots.clear();
    frame(Page::Cams,"CAMERA FINDER",Tool::Camera);
    controls("Clear list");
}
void note(const live::Spotted &s,uint32_t now) {
    int i=0;
    while (i<count && memcmp(list[i].s.mac,s.mac,6)) ++i;
    if (i==count) {
        if (count==Max) {
            // Make room: the oldest unsure one goes first, a likely one only for a likely one.
            int out=-1;
            for (int k=0;k<Max;++k) {
                if (info(list[k]).likely && !arsenal::signs[int(s.sign)].likely) continue;
                if (out<0 || info(list[k]).likely<info(list[out]).likely ||
                    (info(list[k]).likely==info(list[out]).likely && int32_t(list[k].last-list[out].last)<0)) out=k;
            }
            if (out<0) return;
            i=out;
        } else ++count;
        list[i]={s,float(s.rssi),now,now};
        textAt=0;
        return;
    }
    auto &c=list[i];
    c.level+=(s.rssi-c.level)*.25f; c.last=now;
    c.s.rssi=s.rssi; c.s.channel=s.channel;
    // A sure sign is never taken back by a weaker one from the same radio.
    if (arsenal::signs[int(s.sign)].likely && !info(c).likely) { c.s.sign=s.sign; textAt=0; }
}
void listen(uint32_t now) {
    bool c5=dualband::canSpot();
    if (c5) dualband::setMode("CAMS");
    live::wantCameras=true;
    if (turns.bluetooth(now,c5,3000,4600,channels,sizeof(channels),500) && now-enteredAt>200) hearBle(wanted);
    live::Advert a;
    while (live::adverts.take(a)) {
        live::Spotted s{};
        memcpy(s.mac,a.mac,6); s.rssi=a.rssi; s.random=a.random; s.sign=arsenal::cameraAdvert(a.payload,a.length);
        if (s.sign!=arsenal::Sign::None) note(s,now);
    }
    live::Spotted s;
    while (live::spots.take(s)) note(s,now);
}
void draw(uint32_t now,bool text) {
    // A likely camera is a ruby inside a turning ring, like a lens being focused.
    constexpr int Ring=6;
    static_assert(Max*(Ring+1)<=int(std::size(dots)),"room for every dot");
    auto &b=dots; int n=0, likely=0;
    for (int i=0;i<count;++i) {
        auto &c=list[i];
        bool sure=info(c).likely, live=now-c.last<20000;
        likely+=sure;
        auto at=blip(c.s.mac,6,arsenal::range(c.level),sure?red:gold,sure && live);
        if (sure) {
            const float room=Box*.5f*.76f, far=std::sqrt(float(at.x*at.x+at.y*at.y));
            if (far>room) { at.x=int(at.x*room/far); at.y=int(at.y*room/far); }
            float breathe=1+.18f*std::sin(beat(now)/620.f+i);
            for (int k=0;k<Ring;++k) {
                float turn=k*6.2832f/Ring+beat(now)/1500.f, q=(Small?11:34)*breathe;
                b[n++]={at.x+int(q*std::cos(turn)),at.y+int(q*std::sin(turn)),gold,false};
            }
        }
        b[n++]=at;
    }
    fx::radar(BoxX,BoxY,Box,sweep(now,3000),{b,n},fresh);
    if (!text) return;
    char s[70];
    if (likely) snprintf(s,sizeof(s),Tight?"%d likely":"%d likely camera sign%s",likely,likely==1?"":"s");
    else if (count) snprintf(s,sizeof(s),Tight?"%d possible":"%d possible, none likely",count);
    else snprintf(s,sizeof(s),!sniff::Native && !dualband::canSpot()?"Bluetooth only":Tight?"Listening":"Listening for cameras");
    say(s,likely?red:sand); warn(likely);
    if (!count) {
        empty(!sniff::Native && !dualband::canSpot()
            ?
#if defined(HEXDECK_NO_C5)
            "Finds Flock plate cameras and police body cameras. This board hears only their Bluetooth parts, so an empty list does not mean there are none."
#else
            "Finds Flock plate cameras and police body cameras. Connect a C5 scanner with version 2.3 to hear their Wi-Fi too. An empty list does not mean there are none."
#endif
            : "Finds Flock plate cameras, mostly in the US, and police body cameras. They are often silent, so an empty list does not mean there are none.");
        return;
    }
    for (int i=0;i<count;++i) order[i]=i;
    std::sort(order,order+count,[](int x,int y) {
        auto &a=list[x],&b=list[y];
        return info(a).likely!=info(b).likely?info(a).likely:a.level>b.level;
    });
    paged(count);
    for (int i=0;i<Cards;++i) {
        if (offset+i>=count) { card(i,nullptr); continue; }
        auto &c=list[order[offset+i]]; Card k{};
        k.hot=info(c).likely;
        snprintf(k.title,sizeof(k.title),"%s",info(c).what);
        snprintf(k.badge,sizeof(k.badge),"%d",int(std::lround(c.level)));
        unsigned quiet=(now-c.last)/1000;
        if (quiet>=20) snprintf(k.note,sizeof(k.note),quiet<120?"Last heard %u s ago":"Last heard %u min ago",quiet<120?quiet:quiet/60);
        else snprintf(k.note,sizeof(k.note),"%s",info(c).why);
        card(i,&k);
    }
}
void pick(int i) {
    if (i<0 || (i+=offset)>=count) return;
    auto c=list[order[i]];
    char mac[18]; macText(c.s.mac,mac);
    finder::target(info(c).what,mac,c.s.channel==0,c.s.random,c.s.channel,c.s.rssi,true);
}
}

// ---- LAN Scan ----
namespace hosts {
bool atHome=false, judged=false, taught=false;
uint8_t order[arp::Max];
uint32_t gateway() { return demo::enabled?demo::LanRouter:ntohl(uint32_t(WiFi.gatewayIP())); }
uint32_t own() { return demo::enabled?demo::LanOwn:ntohl(uint32_t(WiFi.localIP())); }
bool isNew(const arp::Host &h) { return atHome && guard::known.count && h.ip!=own() && !ward::knows(guard::known,h.mac); }
void open() {
    if (!demo::enabled && WiFi.status()!=WL_CONNECTED) { net::note="Join a network first, then open LAN Scan."; net::menu(); return; }
    stop(); offset=0; judged=taught=false;
    frame(Page::Hosts,"LAN SCAN",Tool::Lan);
    button(0,160,"Home"); button(160,240,"Rescan"); button(400,200,"Prev page"); button(600,200,"Next page");
    if (demo::enabled) { arp::found=arp::next=0; arp::sentAt=0; arp::running=true; atHome=true; }
    else {
        atHome=guard::home.name[0] && !strcmp(guard::home.name,WiFi.SSID().c_str());
        arp::start();
    }
}
int newcomers() { int n=0; for (int i=0;i<arp::found;++i) n+=isNew(arp::hosts[i]); return n; }
void finish() {
    judged=true; textAt=0;
    if (!atHome || arp::found<2) return;
    // The first scan on the home network is the list to compare with.
    if (!guard::known.count) {
        for (int i=0;i<arp::found;++i) if (arp::hosts[i].ip!=own()) ward::learn(guard::known,arp::hosts[i].mac);
        taught=true; guard::save();
    }
    guard::newcomers=newcomers();
}
void draw(uint32_t now,bool text) {
    static_assert(arp::Max<=int(std::size(dots)),"room for every dot");
    auto &b=dots;
    for (int i=0;i<arp::found;++i) {
        // The angle is the last part of the address: .0 at the top, clockwise.
        auto &h=arp::hosts[i];
        int last=h.ip&255;
        bool known=h.ip==gateway() || h.ip==own();
        b[i]=compass(last*360/256.0,.45f+.18f*(last%4),isNew(h)?red:known?light:gold,true);
    }
    // While scanning, the beam points at the address being asked.
    int beam=arp::running?(arp::next+192)&255:sweep(now,7000);
    fx::radar(BoxX,BoxY,Box,beam,{b,arp::found},fresh || arp::next<16);
    if (!text) return;
    if (!arp::running && !judged) finish();
#ifdef HEXDECK_POCKET
    entries=arp::found;
    if (!arp::found) empty("Asking every address on this network who it belongs to.");
#endif
    char s[70];
    int strange=newcomers();
    if (arp::running) snprintf(s,sizeof(s),"%d found, %d%%",arp::found,arp::progress());
    else if (taught) snprintf(s,sizeof(s),Tight?"%d saved as known":"%d devices saved as known",guard::known.count);
    else if (strange) snprintf(s,sizeof(s),Tight?"%d new. Tap to trust":"%d new since last time. Tap to trust",strange);
    else if (Tiny) snprintf(s,sizeof(s),"%d devices on this network",arp::found);
    else snprintf(s,sizeof(s),"%d devices, %d-%d shown",arp::found,offset+1,std::min(offset+Cards,arp::found));
    say(s,strange && !arp::running?red:sand); if (!arp::running) warn(strange);
    // Newcomers first once the scan is over, then by address.
    for (int i=0;i<arp::found;++i) order[i]=i;
    if (!arp::running) std::stable_sort(order,order+arp::found,[](int a,int b){ return isNew(arp::hosts[a]) && !isNew(arp::hosts[b]); });
    for (int i=0;i<Cards;++i) {
        int k=offset+i;
        if (k>=arp::found) { card(i,nullptr); continue; }
        auto &h=arp::hosts[order[k]]; Card c{};
        snprintf(c.title,sizeof(c.title),"%u.%u.%u.%u",unsigned(h.ip>>24),unsigned(h.ip>>16)&255,unsigned(h.ip>>8)&255,unsigned(h.ip)&255);
        const char *role=h.ip==own()?"HEXDECK":h.ip==gateway()?"Router":(h.mac[0]&2)?"Private":nullptr;
        auto maker=makers::find(h.mac);
        if (role && maker && !Small) {
            char mac[18]; macText(h.mac,mac);
            snprintf(c.note,sizeof(c.note),"%s, %s  %s",role,maker,mac+9);
        } else whoText(h.mac,c.note,sizeof(c.note),role?role:maker);
        if (isNew(h)) strcpy(c.badge,"NEW");
        c.hot=h.ip==own() || h.ip==gateway() || isNew(h);
        card(i,&c);
    }
}
void pick(int i) {
    int k=offset+i;
    if (i<0 || k>=arp::found || arp::running) return;
    auto &h=arp::hosts[order[k]];
    if (!isNew(h)) return;
    ward::learn(guard::known,h.mac); guard::save();
    guard::newcomers=newcomers(); textAt=0;
}
}

// ---- GPS ----
namespace gps {
char last[6][48];
void open() {
    stop();
    for (auto &l:last) l[0]=0;
    frame(Page::Gps,"GPS",Tool::Gps);
    button(0,400,"Field Logger"); button(400,400,"Home");
    if (!Small) darkwatch::center(BoxX,BoxY-26,Box,26,"N",Fine,gold);
}
void field(int i,const char *s,const Face &face,uint16_t ink) {
    if (!strcmp(last[i],s)) return;
    snprintf(last[i],sizeof(last[i]),"%s",s);
    static const int y[]={0,1,2,3,4,5};
    int pitch=Small?26:80;
    line(ColX,CardY+y[i]*pitch,ColW,s,face,ink);
}
void draw(uint32_t now,bool text) {
    auto &g=live::gps;
    fx::Blip b[24]; int n=0;
    bool heard=g.heardAt && now-g.heardAt<5000;
    if (heard) for (int i=0;i<g.skyCount;++i) {
        auto &s=g.sky[i];
        b[n++]=compass(s.azimuth,1-std::min<int>(s.elevation,90)/90.f,s.snr>=30?gold:s.snr?darkwatch::brass:darkwatch::outline,s.snr>=30);
    }
    fx::radar(BoxX,BoxY,Box,sweep(now,6000),{b,n},fresh);
    if (!text) return;
    if (!heard) {
        say("No GPS heard yet");
        if (last[0][0]) for (auto &l:last) l[0]=0;
        empty(HEXDECK_GPS_HINT);
        return;
    }
    bool fix=arsenal::current(g,now);
#ifdef HEXDECK_POCKET
    {
        char t[60];
        if (fix) snprintf(t,sizeof(t),"%d of %d satellites",g.used,g.inView); else snprintf(t,sizeof(t),"%d satellites in view",g.inView);
        say(t,fix?gold:sand);
        if (!fix) { empty("No position yet. Stand where the sky is clear. The first fix can take a few minutes."); return; }
        static const char *names[]={"Latitude","Longitude","Above sea level","Speed","UTC","Field Logger saves it"};
        paged(6);
        for (int i=0;i<Cards;++i) {
            Card c{}; const int k=offset+i;
            if (k==0 || k==1) snprintf(c.title,sizeof(c.title),"%.6f",k?g.lon:g.lat);
            else if (k==2) snprintf(c.title,sizeof(c.title),"%d m",int(g.alt));
            else if (k==3) snprintf(c.title,sizeof(c.title),"%.1f km/h  %.2s",g.speed,g.speed>2?arsenal::compass(g.course):"");
            else if (k==4) snprintf(c.title,sizeof(c.title),"%.23s",g.time[0]?g.time:"--");
            else strcpy(c.title,"Position ready");
            snprintf(c.note,sizeof(c.note),"%s",names[k]);
            card(i,&c);
        }
        return;
    }
#endif
    if (shown[0][0]=='=') { panel.fillRect(ColX,CardY,ColW,Floor-CardY,black); shown[0][0]=0; }
    char s[60];
    snprintf(s,sizeof(s),fix?"Fix with %d of %d satellites":"Searching, %d used, %d in view",g.used,g.inView);
    say(s,fix?gold:sand);
    snprintf(s,sizeof(s),fix?"%.6f":"Latitude --",g.lat); field(0,s,Title,light);
    snprintf(s,sizeof(s),fix?"%.6f":"Longitude --",g.lon); field(1,s,Title,light);
    snprintf(s,sizeof(s),fix?"%d m above sea level":"Altitude --",int(g.alt)); field(2,s,Body,gold);
    snprintf(s,sizeof(s),fix?"%.1f km/h  %.2s":"Speed --",g.speed,g.speed>2?arsenal::compass(g.course):""); field(3,s,Body,gold);
    snprintf(s,sizeof(s),"%.23s UTC",g.time[0]?g.time:"--"); field(4,s,Body,sand);
    field(5,fix?"Saved with logger rounds":"Needs a clear view of the sky",Fine,sand);
}
}

// ---- C5 Link ----
// Pairs C5 scanners that sit on USB chargers and talk over Bluetooth, three at
// most. One then takes 2.4 GHz and the others 5 GHz.
#ifdef HEXDECK_LINK_AIR
namespace pairing {
using namespace dualband;
constexpr const char *Keys[]={"airlink","airlink2","airlink3"};
int doomed=-1;                       // tapped once: a second tap forgets it
uint32_t doomedAt=0;
void open() {
    stop();
    air::count=0; air::heard.clear(); doomed=-1;
    for (auto &s:air::slots) { s.tries=0; s.where=0; s.rssi=0; }
    air::looking=!demo::enabled;
    frame(Page::Pair,"C5 LINK",Tool::Zigbee);
    controls(air::paired()?"Forget all":"Search again");
}
void keep() {
    if (!prefsReady) return;
    for (int i=0;i<air::Slots;++i) {
        auto &s=air::slots[i];
        if (s.paired) prefs.putBytes(Keys[i],&s.who,sizeof(s.who)); else prefs.remove(Keys[i]);
    }
}
void load() {
    for (int i=0;i<air::Slots;++i) {
        air::Scanner w{};
        auto &s=air::slots[i];
        s.paired=prefsReady && prefs.getBytes(Keys[i],&w,sizeof(w))==sizeof(w);
        w.name[sizeof(w.name)-1]=0;
        if (s.paired) s.who=w;
    }
}
// The slot behind the k-th card, or -1.
int slotAt(int k) { for (int i=0;i<air::Slots;++i) if (air::slots[i].paired && !k--) return i; return -1; }
void pick(int i) {
    if (demo::enabled || i<0) return;
    i+=offset;
    if (const int s=slotAt(i);s>=0) {
        if (doomed!=s) { doomed=s; doomedAt=millis(); textAt=0; return; }
        air::slots[s].paired=false; keep(); open();
        return;
    }
    i-=air::paired();
    if (i>=air::count) return;
    for (auto &s:air::slots) if (!s.paired) { s.who=air::near[i].who; s.paired=true; keep(); open(); return; }
}
void act() { if (air::paired()) { for (auto &s:air::slots) s.paired=false; keep(); } open(); }
// One line for the settings screen.
const char *summary() {
    static char s[64];
    const int n=air::paired(); int up=0, one=0;
    for (int i=0;i<air::Slots;++i) if (air::slots[i].paired) { one=i; up+=air::slots[i].link==air::Link::Up; }
    if (!n) return "C5 link: none paired. Tap C5 Link to go wireless.";
    if (n>1) snprintf(s,sizeof(s),"C5 link: %d of %d scanners linked over Bluetooth.",up,n);
    else snprintf(s,sizeof(s),up?"C5 link: %s is linked over Bluetooth.":"C5 link: looking for %s.",air::slots[one].who.name);
    return s;
}
// What a linked scanner does for the tools now.
const char *job(int i,uint32_t now) {
    auto &s=air::slots[i];
    if (!dualband::near(i)) return "Waiting for its first words";
    if (wiredAt && now-wiredAt<4000) return Small?"The wired scanner goes first":"Standing by. The wired scanner goes first";
    bool other=false;
    for (int k=0;k<air::Slots;++k) other|=k!=i && dualband::near(k);
    if (const int part=shareOf(i)) {
        const char *const parts[]={"Takes 2.4 GHz","Takes 5 GHz","Takes lower 5 GHz","Takes upper 5 GHz"};
        return !strncmp(mode,"WAVE",4) || !strcmp(mode,"FPV")?"Standing by":parts[part-1];
    }
    if (scannerPort==airPort(i)) return !s.can[5] && other?Small?"Needs newer firmware to share":"Works alone. Needs newer firmware to share":Small?"In use, 2.4 + 5 GHz":"2.4 + 5 GHz tools use it now";
    if (Small) return s.can[5]?"The first needs new firmware":"Needs newer firmware to share";
    return s.can[5]?"Standing by. The first needs newer firmware":"Standing by. Needs newer firmware to share";
}
void draw(uint32_t now,bool text) {
    air::gather(now);
    const int own=air::paired(); int up=0;
    const bool room=own<air::Slots;
    fx::Blip b[air::Most+air::Slots]; int n=0;
    for (auto &s:air::slots) if (s.paired && s.link==air::Link::Up) { ++up; b[n++]=blip(s.who.mac,6,s.rssi?arsenal::range(s.rssi):.35f,gold,true); }
    if (room) for (int i=0;i<air::count;++i) b[n++]=blip(air::near[i].who.mac,6,arsenal::range(air::near[i].rssi),own?ruby:gold,!own && !i);
    fx::radar(BoxX,BoxY,Box,sweep(now,up && !room?5200:2600),{b,n},fresh);
    if (!text) return;
    if (demo::enabled) { say("Demo mode is on"); empty("Turn Demo off in Settings to pair a real scanner."); return; }
    if (doomed>=0 && now-doomedAt>5000) doomed=-1;
    if (!own && !air::count) {
        say("Searching for scanners");
        empty(Small?"Plug a C5 scanner into any USB charger nearby. It shows up here within ten seconds. Tap it to pair."
                   :"Plug a C5 board with HEXDECK scanner 2.7 or later into any USB charger near this screen, such as a T-Dongle-C5. It shows up here within ten seconds. Tap it to pair.");
        return;
    }
    const bool hint=own && room && !air::count;
    paged(own+(room?air::count:0)+hint);
    if (!own) say(air::count==1?"Found one. Tap it to pair":"Tap yours to pair. Closest first");
    else if (own==1) say(up?"Linked. There is room for two more":"Looking for your scanner",up?gold:sand);
    else {
        char s[64];
        if (up<own) snprintf(s,sizeof(s),"%d of %d linked, looking for more",up,own);
        else snprintf(s,sizeof(s),sharing()?"%s scanners share the work":"%s scanners linked",own>2?"Three":"Two");
        say(s,up==own?gold:sand);
    }
    for (int i=0;i<Cards;++i) {
        Card c{};
        int k=offset+i;
        if (const int me=slotAt(k);me>=0) {
            auto &s=air::slots[me];
            const bool on=s.link==air::Link::Up;
            snprintf(c.title,sizeof(c.title),"%s  %02X:%02X",s.who.name,s.who.mac[1],s.who.mac[0]);
            snprintf(c.badge,sizeof(c.badge),"%s",on?"LINKED":"...");
            const char *what=on?job(me,now):Small?"Is it powered and near?":"Is it powered and near? It links by itself";
            if (on && s.rssi && strlen(what)<(Small?20:30)) snprintf(c.note,sizeof(c.note),Small?"%s. %d dBm":"%s. Signal %d",what,int(s.rssi));
            else snprintf(c.note,sizeof(c.note),"%s",what);
            if (!on && s.where) snprintf(c.note,sizeof(c.note),Small?"Try %d: %c%d after %d.%d s":"Try %d, code %c%d after %d.%d s. Trying on",int(s.tries),char(s.where),int(s.code),int(s.lasted)/1000,int(s.lasted)/100%10);
            if (doomed==me) { snprintf(c.note,sizeof(c.note),"Tap again to forget this one"); c.hot=true; }
        } else if (k-=own;room && k<air::count) {
            auto &s=air::near[k];
            snprintf(c.title,sizeof(c.title),"%s  %02X:%02X",s.who.name,s.who.mac[1],s.who.mac[0]);
            snprintf(c.badge,sizeof(c.badge),"%d",s.rssi);
            snprintf(c.note,sizeof(c.note),own?"%s. Tap to add it":"%s. Tap to pair",s.rssi>-50?"Very close":s.rssi>-70?"In this room":"Further away");
        } else if (hint && !k) {
            snprintf(c.title,sizeof(c.title),own>1?"Add a third?":"Add a second?");
            snprintf(c.note,sizeof(c.note),Small?"Plug in another C5":"Plug in another C5. It shows up here");
        } else { card(i,nullptr); continue; }
        card(i,&c);
    }
}
}
#endif

// ---- Spectrum ----
// Everything that transmits in a band, not only Wi-Fi: the C5 scanner measures
// how strong the air is at each frequency. The latest sweep is drawn as a curve
// and the ones before it fall away below, a line each.
namespace spectrum {
constexpr int N=dualband::Levels, Cell=W>=1200?12:W/N, Wide=N*Cell, Left=(W-Wide)/2;
constexpr int CurveY=Small?48:168, CurveH=Small?42:150, FallY=CurveY+CurveH+(Small?3:8);
constexpr int Foot=Small?assets::small.height:assets::data.height, Step=Small?2:5, Lines=std::max(8,(Floor-Foot-4-FallY)/Step);
uint8_t *past=nullptr;               // Lines sweeps, the newest first
int kept=0;
bool five=false, held=false, news=false;
float now_[N], top[N];               // the curve, and the highest level lately
float calm[N], busy[N];              // the level between bursts, and how far above it on average (above 18 if that is lower)
uint16_t heat[64];
void drop() { free(past); past=nullptr; kept=0; }
void colours() {
    for (int v=0;v<64;++v)
        heat[v]=v<14?black:v<24?fx::mix(black,wine,(v-13)*256/11):v<36?fx::mix(wine,red,(v-24)*256/12):      // noise reaches 14 or so
                v<50?fx::mix(red,gold,(v-36)*256/14):fx::mix(gold,light,(v-50)*256/14);
}
// The 20 MHz channel with the most going on, not the one with the tallest spike.
// Steady noise is no traffic. The last answer stays until another is clearly ahead.
int named=0;
int busiest() {
    int best=0; float most=-1, held=-1;
    for (int k=0;k<(five?N/4:13);++k) {
        const int ch=five?dualband::Channels5[k]:k+1, from=five?4*k:(5*k)*5/4, to=five?from+4:std::min(from+25,N);
        float sum=0; for (int i=from;i<to;++i) sum+=busy[i];
        sum/=to-from;
        if (ch==named) held=sum;
        if (sum>most) { most=sum; best=ch; }
    }
    if (held<0 || most>held+1) named=best;
    return named;
}
void buttons() {
    button(0,267,five?"Show 2.4 GHz":"Show 5 GHz");
    button(267,266,held?"Go on":"Hold",held);
    button(533,267,"Home");
}
void open() {
    stop();
    past=static_cast<uint8_t*>(calloc(Lines,N));
    kept=named=0; news=true; held=false;
    for (int i=0;i<N;++i) { now_[i]=top[i]=busy[i]=0; calm[i]=99; }
    colours();
    frame(Page::Spectrum,five?"SPECTRUM 5 GHz":"SPECTRUM 2.4 GHz",Tool::Channel);
    buttons();
    auto mark=[](float at,int channel) {
        char s[8]; snprintf(s,sizeof(s),"%d",channel);
        const Face &f=Small?Fine:Body; const int w=darkwatch::measure(f,s);
        darkwatch::text(std::clamp(int(Left+at*Cell)-w/2,0,W-w),FallY+Lines*Step+4,s,f,sand);
    };
    if (five) { for (int k:{0,4,8,12,16,20,24}) mark(4*k+2,dualband::Channels5[k]); }
    else for (int ch=1;ch<=13;ch+=Small?5:2) mark((5+ch*5)/.8f,ch);
}
void press(int x) {
    if (x<267) { five=!five; open(); }
    else if (x<533) { held=!held; buttons(); }
    else { stop(); home(); }
}
void listen(uint32_t) {
    if (!dualband::canWave()) return;
    dualband::setMode(five?"WAVE5":"WAVE");
    dualband::Sweep s;
    while (dualband::sweeps.take(s)) {
        if (held || !past || s.five!=five || s.video) continue;
        memmove(past+N,past,(Lines-1)*N);
        memcpy(past,s.level,N);
        kept=std::min(kept+1,Lines); news=true;
        for (int i=0;i<N;++i) { top[i]=std::max(top[i]-.35f,float(s.level[i])); calm[i]=std::min(calm[i]+.03f,float(s.level[i])); busy[i]+=(s.level[i]-std::min(calm[i],18.f)-busy[i])*.06f; }
    }
}
void draw(uint32_t now,bool text) {
    if (past) for (int i=0;i<N;++i) now_[i]+=(past[i]-now_[i])*ease(.45f);
    // The curve, filled, with a thin line where the peaks have been.
    auto between=[](const float *v,int x) {
        const int at=std::max(0,x-Cell/2), i=at/Cell; const float f=(at%Cell)/float(Cell);
        return v[i]+(v[std::min(i+1,N-1)]-v[i])*f;
    };
    static int16_t line1[W],line2[W];
    for (int x=0;x<Wide;++x) {
        line1[x]=int16_t(CurveH-1-between(now_,x)*(CurveH-2)/63);
        line2[x]=int16_t(CurveH-1-between(top,x)*(CurveH-2)/63);
    }
    const int glint=darkwatch::rain::enabled?int(now%3400)*(Wide+240)/3400-120:-999;
    darkwatch::paint(Left,CurveY,Wide,CurveH,[&](int x,int y)->uint16_t {
        uint16_t c=y%(Small?14:37)==0?panelBlack:black;
        if (y>=line1[x]) c=darkwatch::blend(black,heat[std::clamp((CurveH-1-y)*63/(CurveH-1),0,63)],y-line1[x]<(Small?1:3)?15:9);
        else if (abs(y-line2[x])<=(Small?0:1)) c=darkwatch::bronze;
        const int d=abs(x-glint);
        return d<90 && y>=line1[x]?fx::mix(c,light,(90-d)*2/3):c;
    });
    if (past && (news || fresh)) {
        news=false;
        darkwatch::paint(Left,FallY,Wide,Lines*Step,[&](int x,int y)->uint16_t {
            const uint8_t *v=past+y/Step*N;
            const int at=std::max(0,x-Cell/2), i=at/Cell, f=at%Cell;
            return heat[(v[i]*(Cell-f)+v[std::min(i+1,N-1)]*f)/Cell];
        });
    }
    if (!text) return;
    char s[96]; uint16_t ink=sand;
    if (!past) { snprintf(s,sizeof(s),"Not enough memory for this screen."); ink=red; }
    else if (!dualband::canWave()) { snprintf(s,sizeof(s),"%s",Tight?"No scanner with spectrum":"Waiting for a C5 scanner that can do this"); ink=red; }
    else if (dualband::waveFault) { snprintf(s,sizeof(s),Tight?"No samples, code %d":"The scanner's radio gave no samples, code %d",dualband::waveFault); ink=red; }
    else if (!kept) snprintf(s,sizeof(s),"%s",Tight?"First sweep...":"Waiting for the first sweep...");
    else {
        const int ch=busiest(), over=int(*std::max_element(top,top+N))-8;
        if (over<8) snprintf(s,sizeof(s),"%s",Tight?"The band is quiet":"The band is quiet: nothing stands out");
        else snprintf(s,sizeof(s),Tight?"Ch %d, %d MHz, +%d dB":"Busiest: channel %d, %d MHz. Peaks %d dB above the quiet",ch,five?5000+5*ch:2407+5*ch,over);
    }
    line(Left,Top+(Small?0:6),Wide,held?"Held. Tap Go on for live sweeps":s,Body,held?gold:ink);
}
}

// ---- FPV Video ----
// Analog 5.8 GHz video, from drones and wireless cameras. The C5 scanner looks for
// a steady signal that moves over several MHz, and then for its picture lines.
// An obelisk stands for each 20 MHz, as tall as the signal there. One that carries
// video burns, with picture lines running down it and waves leaving its tip.
namespace fpv {
constexpr int Stops=sizeof(dualband::ChannelsVideo), Max=12, Gone=15000;
struct Seen { dualband::Video v; float level; uint32_t last; } list[Max];
int count=0;
float tall[Stops], goal[Stops];
bool swept=false;
int centre(int stop) { return 5000+5*dualband::ChannelsVideo[stop]; }
void open() {
    stop();
    count=0; swept=false;
    for (int i=0;i<Stops;++i) tall[i]=goal[i]=0;
    dualband::videos.clear();
    frame(Page::Fpv,"FPV VIDEO",Tool::Fpv);
    controls("Clear list");
}
void note(const dualband::Video &v,uint32_t now) {
    int i=0;
    while (i<count && abs(list[i].v.mhz-v.mhz)>12) ++i;
    if (i==count) {
        if (count==Max) for (int k=i=0;k<Max;++k) if (int32_t(list[k].last-list[i].last)<0) i=k;
        if (count<Max) ++count;
        list[i]={v,float(v.db),now}; textAt=0;
        return;
    }
    auto &s=list[i];
    s.level+=(v.db-s.level)*.5f; s.last=now;
    // Its lines are not found every time, once is enough. The middle moves with the picture.
    if (v.sure && !s.v.sure) textAt=0;
    if (v.sure) { s.v.sure=true; s.v.lines=v.lines; }
    if (abs(s.v.mhz-v.mhz)>3) s.v.mhz=(s.v.mhz+v.mhz)/2;
}
void listen(uint32_t now) {
    if (!dualband::canFpv()) return;
    dualband::setMode("FPV");
    dualband::Sweep s;
    while (dualband::sweeps.take(s)) if (s.video) {
        swept=true;
        for (int i=0;i<Stops;++i) goal[i]=std::clamp((*std::max_element(s.level+4*i,s.level+4*i+4)-8)/38.f,.05f,1.f);
    }
    dualband::Video v;
    while (dualband::videos.take(v)) note(v,now);
}
void draw(uint32_t now,bool text) {
    const bool on=dualband::canFpv();
    int hot[Stops]={};                       // 1 possible, 2 video
    for (int k=0;k<count;++k) if (now-list[k].last<Gone) {
        int best=0; for (int i=1;i<Stops;++i) if (abs(centre(i)-list[k].v.mhz)<abs(centre(best)-list[k].v.mhz)) best=i;
        hot[best]=std::max(hot[best],list[k].v.sure?2:1);
    }
    constexpr int Label=Small?12:Large?44:30, cell=Box/Stops, wide=cell*Stops, h=Box-Label-(Small?3:6), left=BoxX+(Box-wide)/2;
    constexpr int Base=Small?2:5, Room=h-Base-(Small?10:30), half=(cell-(Small?1:4))/2, Point=half*2;
    int top[Stops], tips[Stops], burning=0;
    for (int i=0;i<Stops;++i) {
        const float want=swept && on?goal[i]:.10f+.07f*std::sin(beat(now)/700.f+i*.55f);
        tall[i]+=(want-tall[i])*ease(.22f);
        top[i]=h-Base-Point-int(tall[i]*(Room-Point));
        if (hot[i]==2) tips[burning++]=i;
    }
    const int run=int(beat(now)/(Small?90:45)), line2=Small?4:9;
    const float wave=(beat(now)%2400)/2400.f, reach=Box*.22f;
    constexpr int Sun=Box*27/100, SunY=h*56/100, pitch=Small?5:13;
    darkwatch::paint(left,BoxY,wide,h,[&](int x,int y)->uint16_t {
        const int i=x/cell, d=abs(x%cell-cell/2);
        if (y>=h-Base) return y==h-Base?gold:darkwatch::darkGold;
        const int up=y-top[i];
        // The shaft widens toward the ground, below a small pyramid.
        const int edge=up<0?-1:up<Point?up/2:half-(Small?0:(h-Base-y)*2/h);
        if (d<=edge) {
            const int glow=std::clamp((h-y)*16/h,0,15);
            uint16_t c=hot[i]==2?blend(red,gold,glow):hot[i]?blend(ruby,gold,glow/2):blend(darkwatch::outline,darkwatch::darkGold,std::min(15,glow+4));
            if (up<Point) c=hot[i]?light:gold;
            else if (hot[i]==2 && (y+run)%line2<(Small?1:3)) c=blend(c,black,10);
            const int side=x%cell-cell/2;
            return side<=-edge+(Small?0:1)?blend(c,light,hot[i]?7:4):side>edge/2?blend(c,black,6):c;
        }
        for (int k=0;k<burning;++k) {
            const int dx=x-(tips[k]*cell+cell/2), dy=y-top[tips[k]];
            if (dy>0 || dx*dx+dy*dy>reach*reach) continue;
            const float far=std::sqrt(float(dx*dx+dy*dy))/reach, ring=fx::fraction(far*3-wave*3);
            if (ring<(Small?.22f:.13f)) return blend(black,red,unsigned((1-far)*15));
        }
        if (Large) return black;
        // Behind them a setting sun, in picture lines that sink and widen toward the ground.
        const int sx=x-wide/2, sy=y-SunY;
        if (sx*sx+sy*sy>Sun*Sun) return black;
        const int depth=sy+Sun, gap=1+depth*(Small?3:8)/(2*Sun);
        return (depth+2*pitch-run/3%pitch)%pitch<gap?black:blend(red,black,unsigned(15-7*(2*Sun-depth)/(2*Sun)));
    });
    if (fresh && !Tiny) {
        const Face &f=Fine; const char *a="5500", *b=Tight?"5885":"5885 MHz";
        darkwatch::text(left,BoxY+Box-f.height,a,f,sand);
        darkwatch::text(left+wide-darkwatch::measure(f,b),BoxY+Box-f.height,b,f,sand);
    }
    if (!text) return;
    if (!on) {
        say(Tight?"No video scanner":"No scanner that finds video",red); empty(noC5());
        return;
    }
    char s[70];
    if (dualband::waveFault) { snprintf(s,sizeof(s),"No samples, code %d",dualband::waveFault); say(s,red); }
    int sure=0, live=0;
    for (int i=0;i<count;++i) if (now-list[i].last<Gone) { ++live; sure+=list[i].v.sure; }
    if (!dualband::waveFault) {
        if (sure) snprintf(s,sizeof(s),Tight?"%d on the air":"%d analog video signal%s",sure,sure==1?"":"s");
        else if (live) snprintf(s,sizeof(s),Tight?"%d possible":"%d possible, no picture lines yet",live);
        else snprintf(s,sizeof(s),"%s",!swept?(Tight?"First sweep...":"Waiting for the first sweep..."):Tight?"No video heard":"No analog video on the air");
        say(s,sure?red:sand);
    }
    warn(sure);
    if (!count) {
        empty("Finds analog 5.8 GHz video, as FPV drones and wireless cameras send it, from 5490 to 5895 MHz. Digital video such as DJI's is not found; try Drone ID.");
        return;
    }
    std::sort(list,list+count,[&](const Seen &a,const Seen &b) {
        const bool x=now-a.last<Gone, y=now-b.last<Gone;
        return x!=y?x:a.v.sure!=b.v.sure?a.v.sure:a.level>b.level;
    });
    paged(count);
    for (int i=0;i<Cards;++i) {
        if (offset+i>=count) { card(i,nullptr); continue; }
        auto &e=list[offset+i]; Card c{}; char names[16];
        const unsigned quiet=(now-e.last)/1000;
        c.hot=e.v.sure && quiet<Gone/1000;
        snprintf(c.title,sizeof(c.title),"%u MHz",e.v.mhz);
        snprintf(c.badge,sizeof(c.badge),"+%d",int(std::lround(e.level)));
        const bool known=arsenal::videoNames(e.v.mhz,names,sizeof(names));
        if (quiet>=Gone/1000) snprintf(c.note,sizeof(c.note),quiet<120?"Last heard %u s ago":"Last heard %u min ago",quiet<120?quiet:quiet/60);
        else if (e.v.sure) snprintf(c.note,sizeof(c.note),Tight?"%s  %s":"%s   near channel %s",e.v.lines==525?"NTSC":"PAL",known?names:Tight?"":"none");
        else snprintf(c.note,sizeof(c.note),"%s",Tight?"No picture lines":"Steady and wide, no picture lines");
        card(i,&c);
    }
}
}

// ---- Crowd Alarm ----
// Bluetooth popup spam: one gadget that shows up as dozens of devices. They all
// arrive equally strong, so they light one ring of the radar.
namespace crowd {
arsenal::Crowd here;
uint32_t alarmAt=0, judged=0;
uint8_t heat[64];
const char *const kinds[]={"","Apple popups","Android Fast Pair","Windows Swift Pair","Samsung popups","Item trackers"};
bool wanted(const live::Advert &) { return true; }
void open() {
    stop();
    here.start(millis()); alarmAt=0; judged=0; memset(heat,0,sizeof(heat));
    frame(Page::Crowd,"CROWD ALARM",Tool::Crowd);
    controls("Start over");
}
void listen(uint32_t now) {
    if (now-enteredAt>200) hearBle(wanted);
    live::Advert a;
    while (live::adverts.take(a)) here.hear(arsenal::hash(a.mac,6)*2+a.random,a.rssi,arsenal::popup(a.payload,a.length),now);
    if (now-judged<250) return;
    judged=now;
    here.judge(now);
    if (here.level==2) alarmAt=now?now:1;
    // The ring where the new ones are, brighter the more there are.
    memset(heat,0,sizeof(heat));
    if (here.level) for (int i=0;i<64;++i) {
        const float r=std::sqrt((i+.5f)/64.f), d=std::fabs(r-(.10f+.76f*arsenal::range(here.mid)));
        heat[i]=uint8_t(std::max(0.f,1-d/.17f)*(here.level==2?14:8));
    }
}
void draw(uint32_t now,bool text) {
    constexpr int Most=48;
    static_assert(Most<=int(std::size(dots)),"room for every dot");
    auto &b=dots;
    int n=0;
    // The newest are at the end of the list, and they matter most.
    for (int i=here.count-1;i>=0 && n<Most;--i) {
        auto &o=here.list[i];
        if (now-o.last>20000) continue;
        const bool hot=here.level && here.inside(o,now);
        b[n++]=blip(reinterpret_cast<const uint8_t*>(&o.key),4,arsenal::range(o.rssi),hot?red:gold,hot || arsenal::Crowd::counts(o,now));
    }
    fx::radar(BoxX,BoxY,Box,sweep(now,2600),{b,n},fresh,heat);
    if (!text) return;
    const bool ready=here.settled(now);
    say(here.level==2?"Likely popup spam":here.level?"Possible popup spam":!ready?(Tight?"Learning...":"Learning who is here..."):Tight?"All quiet":"All quiet, no burst of new devices",here.level?red:sand);
    warn(here.level==2);
    if (!here.count) {
        empty("Popup spam makes one gadget look like dozens of new Bluetooth devices. They all arrive equally strong, and that is what sets this alarm off. It only listens.");
        return;
    }
    Card list[5]{}; int cards=0;
    auto add=[&](const char *title,int badge,bool hot)->Card& { auto &c=list[cards++]; snprintf(c.title,sizeof(c.title),"%s",title); snprintf(c.badge,sizeof(c.badge),"%d",badge); c.hot=hot; return c; };
    int top=1;
    for (int k=2;k<arsenal::Popups;++k) if (here.kinds[k]>here.kinds[top]) top=k;
    {
        auto &c=add(Tight?"New in 10 s":"New in 10 seconds",here.fresh,false);
        snprintf(c.note,sizeof(c.note),"%s",!ready?(Tight?"Counting soon":"Counted once it knows who is here"):here.fresh>=12?"More than usual":"A few are normal");
    }
    {
        auto &c=add(Tight?"Same strength":"Equally strong",here.same,here.level);
        if (here.same>1) snprintf(c.note,sizeof(c.note),Tight?"Near %d dBm":"Of the new ones, near %d dBm",here.mid);
        else snprintf(c.note,sizeof(c.note),"%s",Tight?"Many: one sender":"Many would mean one transmitter");
    }
    if (here.level && here.kinds[top]) {
        auto &c=add(kinds[top],here.kinds[top],true);
        snprintf(c.note,sizeof(c.note),"%s",Tight?"What they imitate":"What the new ones pretend to be");
    }
    if (alarmAt && here.level<2) {
        auto &c=add("Last alarm",0,false); const unsigned ago=(now-alarmAt)/1000;
        snprintf(c.badge,sizeof(c.badge),ago<120?"%u s":"%u min",ago<120?ago:ago/60);
        snprintf(c.note,sizeof(c.note),"%s",Tight?"It has stopped":"The burst has stopped");
    }
    {
        auto &c=add("Around you",here.count,false);
        snprintf(c.note,sizeof(c.note),"%s",Tight?"In one minute":"Addresses heard in the last minute");
    }
    // An alarm comes first.
    if (here.level) std::swap(list[0],list[1]);
    paged(cards);
    for (int i=0;i<Cards;++i) card(i,offset+i<cards?&list[offset+i]:nullptr);
}
}

// ---- Gadget Finder ----
// Smart glasses and Flipper Zeros by their Bluetooth adverts, and Pwnagotchis by the
// beacons in which they introduce themselves. A listing stays, since
// glasses only speak up for a moment.
namespace gadgets {
using arsenal::Gadget;
constexpr int Max=12;
struct Seen { uint8_t mac[6]; bool random; Gadget what; float level; uint32_t last; uint8_t channel; } list[Max];     // channel 0: Bluetooth
Turns turns;
const uint8_t channels[]={1,6,11,2,7,12,3,8,13,4,9,5,10};
int count=0;
const arsenal::GadgetInfo &info(const Seen &g) { return arsenal::gadgets[int(g.what)]; }
bool wanted(const live::Advert &a) { return arsenal::gadget(a.payload,a.length)!=Gadget::None; }
void open() {
    stop();
    count=0; turns.open(millis()); live::finds.clear();
    frame(Page::Gadgets,"GADGET FINDER",Tool::Gadget);
    controls("Clear list");
}
void hear(const uint8_t *mac,bool random,Gadget what,int rssi,int channel,uint32_t now) {
    if (what==Gadget::None) return;
    int i=0;
    while (i<count && memcmp(list[i].mac,mac,6)) ++i;
    if (i==count) {
        if (count<Max) ++count;
        else {                            // the oldest goes, a likely one only for a likely one
            i=-1;
            for (int k=0;k<Max;++k) {
                if (info(list[k]).likely && !arsenal::gadgets[int(what)].likely) continue;
                if (i<0 || info(list[k]).likely<info(list[i]).likely || (info(list[k]).likely==info(list[i]).likely && int32_t(list[k].last-list[i].last)<0)) i=k;
            }
            if (i<0) return;
        }
        list[i]=Seen{{},random,what,float(rssi),now,uint8_t(channel)}; memcpy(list[i].mac,mac,6);
        textAt=0;
        return;
    }
    auto &g=list[i];
    g.level+=(rssi-g.level)*.3f; g.last=now; g.channel=channel;
    if (arsenal::gadgets[int(what)].likely && !info(g).likely) { g.what=what; textAt=0; }
}
void listen(uint32_t now) {
    // Mostly Bluetooth: glasses are heard for a moment only, a Pwnagotchi calls all the time.
    const bool c5=dualband::canCheck();
    if (c5) dualband::setMode("ROOM");
    live::wantThings=true;
    if (turns.bluetooth(now,c5,12000,4000,channels,sizeof(channels),300) && now-enteredAt>200) hearBle(wanted);
    live::Advert a;
    while (live::adverts.take(a)) hear(a.mac,a.random,arsenal::gadget(a.payload,a.length),a.rssi,0,now);
    live::Found f;
    while (live::finds.take(f)) if (f.thing==arsenal::Thing::Pwnagotchi) hear(f.mac,false,Gadget::Pwnagotchi,f.rssi,f.channel,now);
}
void draw(uint32_t now,bool text) {
    // Two dots side by side for glasses, one for the rest.
    static_assert(2*Max<=int(std::size(dots)),"room for every dot");
    int n=0, likely=0;
    for (int i=0;i<count;++i) {
        auto &g=list[i];
        const bool sure=info(g).likely;
        likely+=sure;
        auto at=blip(g.mac,6,arsenal::range(int(g.level)),sure?red:gold,now-g.last<20000);
        if (g.what!=Gadget::Flipper && g.what!=Gadget::Pwnagotchi) { auto other=at; other.x+=Small?4:12; at.x-=Small?4:12; dots[n++]=other; }
        dots[n++]=at;
    }
    fx::radar(BoxX,BoxY,Box,sweep(now,3200),{dots,n},fresh);
    if (!text) return;
    char s[60];
    if (likely) snprintf(s,sizeof(s),Tight?"%d likely":"%d likely gadget%s heard",likely,likely==1?"":"s");
    else if (count) snprintf(s,sizeof(s),Tight?"%d possible":"%d possible. Tap one to find it",count);
    else snprintf(s,sizeof(s),"%s",Tight?"Listening":"Listening for gadgets");
    say(s,likely?red:sand); warn(likely);
    if (!count) {
        empty(fx::brief("Smart glasses, Flipper Zeros and Pwnagotchis show up here. Glasses mostly speak up when switched on or taken from their case, so an empty list does not mean there are none.",
            "Smart glasses, Flipper Zeros and Pwnagotchis show up here. Glasses mostly speak up when switched on or taken from their case."));
        return;
    }
    std::sort(list,list+count,[](const Seen &a,const Seen &b) { return info(a).likely!=info(b).likely?info(a).likely:a.level>b.level; });
    paged(count);
    for (int i=0;i<Cards;++i) {
        if (offset+i>=count) { card(i,nullptr); continue; }
        auto &g=list[offset+i]; Card c{};
        c.hot=info(g).likely;
        snprintf(c.title,sizeof(c.title),"%s",info(g).what);
        snprintf(c.badge,sizeof(c.badge),"%d",int(std::lround(g.level)));
        const unsigned quiet=(now-g.last)/1000;
        if (quiet>=20) snprintf(c.note,sizeof(c.note),quiet<120?"Last heard %u s ago":"Last heard %u min ago",quiet<120?quiet:quiet/60);
        else snprintf(c.note,sizeof(c.note),"%s",info(g).why);
        card(i,&c);
    }
}
void pick(int i) {
    if (i<0 || (i+=offset)>=count) return;
    const auto g=list[i];
    char mac[18]; macText(g.mac,mac);
    finder::target(info(g).what,mac,!g.channel,g.random,g.channel,int(g.level),true);
}
}

// ---- Room Check ----
// A walk of two minutes through a room, then a list of what may watch, listen or follow.
namespace room {
using arsenal::Thing;
constexpr int Max=24;
constexpr uint32_t Walk=120000;
struct Seen { uint8_t mac[6]; bool random; uint8_t channel; Thing thing; int8_t brand; const char *name; float level; } list[Max];   // channel 0: Bluetooth
int count=0;
bool walking=false;
uint32_t startedAt=0, endedAt=0, listenedAt=0, covered=0;      // covered: how long a radio for Wi-Fi was there
bool half() { return covered<Walk/2; }
Turns turns;
// So weak even at its strongest that it is hardly in this room.
bool distant(const Seen &s) { return s.level<-85; }
int rank(const Seen &s) {
    const Thing t=s.thing;
    return distant(s)?3:t==Thing::Camera || t==Thing::Recorder?0:t==Thing::MaybeCamera || t==Thing::MaybeGlasses?2:1;
}
// What a Bluetooth advert comes from.
Seen name(const uint8_t *p,int n) {
    Seen s{}; s.brand=-1;
    arsenal::TrackerInfo t;
    if (arsenal::tracker(p,n,t)) { s.thing=Thing::Tracker; s.name=t.name; return s; }
    const auto g=arsenal::gadget(p,n);
    if (g==arsenal::Gadget::Frames) { s.thing=Thing::Glasses; return s; }
    if (g==arsenal::Gadget::Meta || g==arsenal::Gadget::Snap || g==arsenal::Gadget::Vuzix) { s.thing=Thing::MaybeGlasses; return s; }
    s.brand=arsenal::brandOfAdvert(p,n);
    if (s.brand>=0) s.thing=arsenal::brands[s.brand].thing;
    return s;
}
bool wanted(const live::Advert &a) { return name(a.payload,a.length).thing!=Thing::None; }
void start() {
    stop();
    count=0; offset=0; walking=true; covered=0;
    startedAt=listenedAt=millis(); turns.open(startedAt); live::finds.clear(); live::adverts.clear();
    frame(Page::Room,"ROOM CHECK",Tool::Room);
    controls("Start over");
}
// The last result stays for a while, so that one find after the other can be looked for.
void open() {
    if (walking || !endedAt || millis()-endedAt>900000) { start(); return; }
    stop();
    frame(Page::Room,"ROOM CHECK",Tool::Room);
    controls("Start over");
}
void forget() { count=0; walking=false; endedAt=0; }
void note(const Seen &s) {
    int i=0;
    while (i<count && memcmp(list[i].mac,s.mac,6)) ++i;
    if (i==count) {
        if (count==Max) {                 // the least telling and weakest goes, if it is less than this
            auto worse=[](const Seen &a,const Seen &b) { return rank(a)!=rank(b)?rank(a)>rank(b):a.level<b.level; };
            i=0;
            for (int k=1;k<Max;++k) if (worse(list[k],list[i])) i=k;
            if (!worse(list[i],s)) return;
        } else ++count;
        list[i]=s; textAt=0;
        return;
    }
    // The strongest counts: that is how near the walk came to it.
    if (s.level>list[i].level) { list[i].level=s.level; list[i].channel=s.channel; }
}
void listen(uint32_t now) {
    if (!walking) return;
    if (now-startedAt>=Walk) { stop(); walking=false; endedAt=now?now:1; textAt=0; return; }
    const bool c5=dualband::canCheck();
    if (c5) dualband::setMode("ROOM");
    if (c5 || sniff::Native) covered+=now-listenedAt;
    listenedAt=now;
    live::wantThings=true;
    if (turns.bluetooth(now,c5,3000,4600,gadgets::channels,sizeof(gadgets::channels),350) && now-startedAt>200) hearBle(wanted);
    live::Advert a;
    while (live::adverts.take(a)) {
        Seen s=name(a.payload,a.length);
        memcpy(s.mac,a.mac,6); s.random=a.random; s.level=a.rssi;
        if (s.thing!=Thing::None) note(s);
    }
    live::Found f;
    while (live::finds.take(f)) {
        Seen s{}; s.brand=arsenal::brandOf(f.mac);
        memcpy(s.mac,f.mac,6); s.channel=f.channel; s.thing=f.thing; s.level=f.rssi;
        note(s);
    }
}
void title(const Seen &s,char *out,int n) {
    const char *b=s.brand<0?nullptr:arsenal::brands[s.brand].name;
    switch (s.thing) {
    case Thing::Camera: snprintf(out,n,b?"%s camera":"Camera",b); break;
    case Thing::MaybeCamera: snprintf(out,n,"Maybe a camera"); break;
    case Thing::Speaker: snprintf(out,n,b?"%s speaker":"Smart speaker",b); break;
    case Thing::Recorder: snprintf(out,n,b?"%s recorder":"Voice recorder",b); break;
    case Thing::Pwnagotchi: snprintf(out,n,"Pwnagotchi"); break;
    case Thing::Glasses: snprintf(out,n,"Smart glasses"); break;
    case Thing::MaybeGlasses: snprintf(out,n,"Maybe glasses"); break;
    default: snprintf(out,n,"%s",s.name?s.name:"Tracker tag"); break;
    }
}
void why(const Seen &s,char *out,int n) {
    const char *b=s.brand<0?nullptr:arsenal::brands[s.brand].name;
    if (distant(s)) { snprintf(out,n,"Weak: maybe next door"); return; }
    switch (s.thing) {
    case Thing::Camera: snprintf(out,n,s.channel?"On Wi-Fi channel %d":"Over Bluetooth",s.channel); break;
    case Thing::MaybeCamera: snprintf(out,n,b?"%s makes more":"Maker sells more",b); break;
    case Thing::Speaker: snprintf(out,n,"Most have a microphone"); break;
    case Thing::Recorder: snprintf(out,n,"Records what is said"); break;
    case Thing::Pwnagotchi: snprintf(out,n,"Collects Wi-Fi logins"); break;
    case Thing::Glasses: snprintf(out,n,"Many have a camera"); break;
    case Thing::MaybeGlasses: snprintf(out,n,"Or a headset"); break;
    default: snprintf(out,n,"Yours, or a neighbour's?"); break;
    }
}
void draw(uint32_t now,bool text) {
    static_assert(Max<=int(std::size(dots)),"room for every dot");
    int alarming=0;
    for (int i=0;i<count;++i) {
        const auto &s=list[i];
        alarming+=!rank(s);
        dots[i]=blip(s.mac,6,arsenal::range(int(s.level)),rank(s)==0?red:rank(s)==1?light:gold,walking);
    }
    fx::radar(BoxX,BoxY,Box,walking?sweep(now,3000):-1,{dots,count},fresh);
    if (!text) return;
    char s[70];
    if (walking) {
        const unsigned left=(Walk-std::min(now-startedAt,Walk)+999)/1000;
        if (!fx::Large) snprintf(s,sizeof(s),Tight?"%d found  %u:%02u":"%d found. Walk on for %u:%02u",count,left/60,left%60);
        else snprintf(s,sizeof(s),left>60?"%d found. Walk on for 2 minutes":"%d found. Walk on for 1 minute",count);     // e-paper
    } else snprintf(s,sizeof(s),half()?Tight?"%d found, no Wi-Fi":"%d found over Bluetooth, no Wi-Fi":Tight?"%d found. Done":"%d found. Done: tap one to find it",count);
    say(s,alarming?red:sand); warn(alarming);
    if (!count) {
        const bool carry=!sniff::Native && dualband::canCheck();       // the add-on hears the Wi-Fi part
        empty(walking && carry?fx::brief("Walk slowly through the room with the C5 scanner in your hand: it hears the Wi-Fi part. Go close to shelves, lamps and sockets.",
                                "Walk slowly and carry the C5 scanner too: it hears the Wi-Fi part. Go close to lamps and sockets.")
              :walking?fx::brief("Walk slowly through the room, close to shelves, lamps and sockets. Cameras, microphones and trackers that use radio show up here.",
                                "Walk slowly, close to shelves, lamps and sockets. Cameras, microphones and trackers show up here.")
#ifdef HEXDECK_NO_C5
                     :half()?"Nothing heard over Bluetooth. This board cannot check Wi-Fi, and most cameras use it."
#else
                     :half()?fx::brief("Nothing heard over Bluetooth. Wi-Fi was not checked, and most cameras use it: connect a C5 scanner with the newest firmware and start over.",
                                "Nothing over Bluetooth. Wi-Fi was not checked: connect a C5 scanner with the newest firmware.")
#endif
                     :fx::brief("Nothing heard. That is no proof: a camera that is off, wired or only records to a card stays silent, and not every maker is known here.",
                                "Nothing heard. That is no proof: cameras that are off, wired or record to a card stay silent."));
        return;
    }
    std::sort(list,list+count,[](const Seen &a,const Seen &b) { return rank(a)!=rank(b)?rank(a)<rank(b):a.level>b.level; });
    paged(count);
    for (int i=0;i<Cards;++i) {
        if (offset+i>=count) { card(i,nullptr); continue; }
        const auto &f=list[offset+i]; Card c{};
        c.hot=rank(f)==0;
        title(f,c.title,sizeof(c.title)); why(f,c.note,sizeof(c.note));
        snprintf(c.badge,sizeof(c.badge),"%d",int(std::lround(f.level)));
        card(i,&c);
    }
}
void pick(int i) {
    if (i<0 || (i+=offset)>=count) return;
    const auto s=list[i];
    char mac[18], who[33]; macText(s.mac,mac); title(s,who,sizeof(who));
    if (walking) { walking=false; endedAt=millis(); if (!endedAt) endedAt=1; }      // the walk ends here
    finder::target(who,mac,!s.channel,s.random,s.channel,int(s.level),true);
}
}

// ---- dispatch ----
bool open(Page p) {
#ifdef HEXDECK_LINK_AIR
    if (p==Page::Pair) return true;
#endif
    return p==Page::Finder || p==Page::Tracker || p==Page::Drone || p==Page::Deauth ||
           p==Page::Zigbee || p==Page::Security || p==Page::Hosts || p==Page::Gps || p==Page::Guard || p==Page::Fake ||
           p==Page::Cams || p==Page::Spectrum || p==Page::Fpv || p==Page::Crowd || p==Page::Gadgets || p==Page::Room;
}
void tick(uint32_t now) {
    if (demo::enabled) demo::feed(now);
    switch (page) {
    case Page::Finder: if (finder::address[0]) finder::listen(now); break;
    case Page::Tracker: tracker::listen(now); break;
    case Page::Drone: drone::listen(now); break;
    case Page::Deauth: deauth::listen(now); break;
    case Page::Zigbee: zigbee::listen(now); break;
    case Page::Guard: guard::listen(now); break;
    case Page::Fake: fake::listen(now); break;
    case Page::Cams: cams::listen(now); break;
    case Page::Spectrum: spectrum::listen(now); break;
    case Page::Fpv: fpv::listen(now); break;
    case Page::Crowd: crowd::listen(now); break;
    case Page::Gadgets: gadgets::listen(now); break;
    case Page::Room: room::listen(now); break;
    case Page::Hosts: if (demo::enabled) demo::hostsTick(now); else if (arp::tick(now) && !arp::running) textAt=0; break;
    default: break;
    }
    // With Motion off the instruments still follow the data twice a second.
    bool moving=darkwatch::rain::enabled;
    if (moving?!fx::due(now):(drawnAt && now-drawnAt<500)) return;
    if (!moving) fresh=true;
    drawnAt=now?now:1;
#ifdef HEXDECK_POCKET
    settle();
#endif
    bool text=!textAt || now-textAt>=500;
    if (text && page!=Page::Finder) textAt=now?now:1;
    if (moving) {
        fx::ruleTick(now);
        if (darkwatch::markIndex>=0) darkwatch::toolMark(darkwatch::markIndex,0,fx::heartbeat(now,2600));
    }
#ifdef HEXDECK_POCKET
    panel.veil=leaf!=0;
#endif
    switch (page) {
    case Page::Finder: finder::draw(now); break;
    case Page::Tracker: tracker::draw(now,text); break;
    case Page::Drone: drone::draw(now,text); break;
    case Page::Deauth: deauth::draw(now,text); break;
    case Page::Zigbee: zigbee::draw(now,text); break;
    case Page::Security: audit::draw(now,text); break;
    case Page::Hosts: hosts::draw(now,text); break;
    case Page::Gps: gps::draw(now,text); break;
    case Page::Guard: guard::draw(now,text); break;
    case Page::Fake: fake::draw(now,text); break;
    case Page::Cams: cams::draw(now,text); break;
    case Page::Spectrum: spectrum::draw(now,text); break;
    case Page::Fpv: fpv::draw(now,text); break;
    case Page::Crowd: crowd::draw(now,text); break;
    case Page::Gadgets: gadgets::draw(now,text); break;
    case Page::Room: room::draw(now,text); break;
#ifdef HEXDECK_LINK_AIR
    case Page::Pair: pairing::draw(now,text); break;
#endif
    default: break;
    }
#ifdef HEXDECK_POCKET
    compose();
#endif
    fresh=false;
}
void tap(int x,int y) {
    if (page==Page::Spectrum) { if (y>=420) spectrum::press(x); return; }
    if (y<420) {
        int i=cardAt(x,y);
        if (page==Page::Tracker) tracker::pick(i);
        else if (page==Page::Security) audit::pick(i);
        else if (page==Page::Guard) guard::pick(i);
        else if (page==Page::Fake) fake::pick(i);
        else if (page==Page::Cams) cams::pick(i);
        else if (page==Page::Gadgets) gadgets::pick(i);
        else if (page==Page::Room) room::pick(i);
        else if (page==Page::Hosts) hosts::pick(i);
#ifdef HEXDECK_LINK_AIR
        else if (page==Page::Pair) pairing::pick(i);
#endif
        return;
    }
    if (leafing && page==Page::Guard) {              // see controls()
        if (x>=400 && x<600) { turnPage(); return; }
        x=x<200?0:x<400?300:700;
    } else if (leafing && (page==Page::Tracker || page==Page::Pair || page==Page::Drone || page==Page::Zigbee || page==Page::Fake || page==Page::Cams || page==Page::Fpv || page==Page::Crowd || page==Page::Gadgets || page==Page::Room)) {
        if (x>=300 && x<550) { turnPage(); return; }
        x=x<300?0:700;
    }
    switch (page) {
    case Page::Finder:
        if (finder::Sounds && x>=finder::SoundLeft && x<finder::HomeLeft) { finder::turnSound(); finder::keys(); }
        else if (x<finder::SoundLeft) { bluetooth=x>=finder::BleLeft; scan(); }
        else home();
        return;
    case Page::Tracker: if (x<400) { tracker::count=0; textAt=0; } else home(); return;
    case Page::Drone: if (x<400) drone::turn(); else home(); return;
    case Page::Deauth: if (x<400) deauth::open(); else home(); return;
    case Page::Zigbee: if (x<400) zigbee::open(); else home(); return;
    case Page::Fake: if (x<400) fake::open(); else home(); return;
    case Page::Cams: if (x<400) cams::open(); else home(); return;
    case Page::Fpv: if (x<400) fpv::open(); else home(); return;
    case Page::Crowd: if (x<400) crowd::open(); else home(); return;
    case Page::Gadgets: if (x<400) gadgets::open(); else home(); return;
    case Page::Room: if (x<400) room::start(); else home(); return;
#ifdef HEXDECK_LINK_AIR
    case Page::Pair: if (x<400) pairing::act(); else { stop(); home(); } return;
#endif
    case Page::Guard:
        if (x<270) { bluetooth=false; scan(); } else if (x>=540 || !guard::sureTap()) home();
        return;
    case Page::Gps: if (x<400) { stop(); logger::open(); } else home(); return;
    case Page::Security: case Page::Hosts: {
        bool lan=page==Page::Hosts;
        if (x<160) home();
        else if (x<400) { if (lan) hosts::open(); else audit::start(); }
        else page4(lan?arp::found:count,x<600?-1:1);
        return; }
    default: return;
    }
}
// Demo mode starts and ends with nothing on the screens, so real and made-up
// data never mix.
void setDemo(bool on) {
    stop();
    demo::enabled=dualband::pretend=darkwatch::demo=on;
    demo::last=Page::Home;
    live::gps={}; live::adverts.clear(); live::rids.clear(); live::blows.clear(); live::calls.clear(); live::spots.clear(); live::ruses.clear(); live::finds.clear();
    room::forget();
    dualband::heardAt=0; dualband::release();
    finder::address[0]=0; tracker::count=0; arp::found=0;
    count=total=focus=first=0; failed=false; bluetooth=false;
    guard::load();
    if (!on) return;
    count=total=demo::survey();
    guard::home={}; guard::known={};
    snprintf(guard::home.name,sizeof(guard::home.name),"%s",demo::LanName);
    for (int i=0;i<2;++i) { uint8_t mac[6]; dualband::parseMac(aps[i].address,mac); ward::trust(guard::home,mac,aps[i].security,aps[i].wps); }
    for (auto &h:demo::lan) if (h.last!=demo::NewHost) { uint8_t mac[6]; dualband::parseMac(h.mac,mac); ward::learn(guard::known,mac); }
}
}
