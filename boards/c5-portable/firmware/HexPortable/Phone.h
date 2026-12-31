#pragma once
// The T-Dongle's own screen while it is a portable. First the codes that bring a
// phone here: one joins the Wi-Fi network, one opens the page. Then what the phone
// has open, as the app tells it (app/Mirror.h), drawn with the scanner's instruments.
#include <cstring>
#include <vector>
#include "Screen.h"
#include "Qr.h"
namespace phone {
using namespace screen;
enum Kind : uint8_t { Plain, Sweeping, List, Watching, Needle, Waves, Waves5, Video, Mesh, Kinds };
struct Card { bool hot; char name[21]; };
struct Told { uint8_t kind=Plain, warnings=0, step=0; int8_t level=-128; char title[21]="", words[61]=""; int cards=0; Card card[3]{}; };
inline Told told;
// What the C5 knows by itself.
struct Now { const char *ssid, *pass; bool own, joined, browser, saved; int links, channel; uint32_t held; const char *why=""; };

// ---- frames from the app ----
struct Reader {
    const uint8_t *p; size_t left; bool ok=true;
    uint8_t byte() { if (!left) { ok=false; return 0; } --left; return *p++; }
    template<size_t N> void words(char (&to)[N]) {
        const size_t n=byte();
        if (n>left || n>=N) { ok=false; return; }
        for (size_t i=0;i<n;++i) to[i]=p[i]<32 || p[i]>126?'?':char(p[i]);
        to[n]=0; p+=n; left-=n;
    }
};
inline void forget() { told=Told{}; state.count=state.band24=state.band5=0; ++state.seq; state.waves=state.meshCount=state.videoMhz=0; state.videoSure=0; }
inline Mode modeOf(int kind) {
    switch (kind) { case Needle: return Mode::Track; case Waves: return Mode::Waves; case Waves5: return Mode::Waves5; case Video: return Mode::Video; case Mesh: return Mode::Zigbee; default: return Mode::Scan; }
}
inline bool heard(const uint8_t *p,size_t n) {
    if (n<2) return false;
    Reader r{p+1,n-1};
    if (p[0]=='d') {
        Told t;
        t.kind=r.byte(); t.warnings=r.byte(); t.level=int8_t(r.byte()); t.step=r.byte();
        r.words(t.title); r.words(t.words); t.cards=r.byte();
        if (t.kind>=Kinds || t.cards>3) return false;
        for (int i=0;i<t.cards;++i) { t.card[i].hot=r.byte(); r.words(t.card[i].name); }
        if (!r.ok) return false;
        if (t.kind!=told.kind) { state.waves=0; state.videoMhz=0; state.videoSure=0; memset(state.wave,0,sizeof(state.wave)); }
        // Networks of the last survey stay while the next one runs, but not a list of Bluetooth devices.
        if (t.kind==Sweeping && state.count && !state.nets[0].channel) { state.count=state.band24=state.band5=0; ++state.seq; }
        told=t; state.mode=modeOf(t.kind); state.trackRssi=t.level;
        return true;
    }
    if (p[0]=='n') {
        int many=r.byte(); many|=r.byte()<<8;
        if (many>MaxNets) return false;
        std::vector<Net> fresh(MaxNets);       // large enough to land in the PSRAM
        int low=0, high=0;
        for (int i=0;i<many;++i) {
            Net &x=fresh[i]; x=Net{};
            x.channel=r.byte(); x.rssi=int8_t(r.byte()); r.words(x.ssid);
            if (x.channel>14) ++high; else ++low;
        }
        if (!r.ok) return false;
        memcpy(state.nets,fresh.data(),many*sizeof(Net));
        state.count=many; state.band24=low; state.band5=high; ++state.seq;
        return true;
    }
    if (p[0]=='v') {
        if ((told.kind==Waves || told.kind==Waves5) && n==101) {
            for (int i=0;i<100;++i) state.wave[i]=std::min<int>(p[1+i],63);
            ++state.waves; return true;
        }
        if (told.kind==Video && n==26) {
            state.videoMhz=p[1]|p[2]<<8; state.videoDb=p[3]; state.videoSure=std::min<int>(p[4],2); state.videoLines=p[5];
            if (!state.videoSure) state.videoMhz=0;
            for (int i=0;i<80;++i) state.wave[i]=std::min<int>(p[6+i/4],63);
            ++state.waves; return true;
        }
        if (told.kind==Mesh && n==21) {
            state.channel=p[1]>=11 && p[1]<=26?p[1]:11; state.meshCount=std::min<int>(p[2],12);
            state.heard=p[3]|p[4]<<8; memcpy(state.level,p+5,16);
            return true;
        }
    }
    return false;
}

// ---- pieces ----
inline void centred(int y,const char *s,const assets::Face &f,uint16_t ink) { text(std::max(1,(W-width(f,s))/2),y,s,f,ink); }
// Words in lines of at most w pixels. Returns the y below the last one.
inline int wrapped(int x,int y,int w,const char *s,uint16_t ink,int most) {
    while (*s && most--) {
        char line[40]; int n=0, cut=0;
        for (;s[n] && n<39;++n) {
            line[n]=s[n]; line[n+1]=0;
            if (width(assets::tiny,line)>w) break;
            if (s[n+1]==' ' || !s[n+1]) cut=n+1;
        }
        if (!cut) cut=std::max(n,1);
        line[cut]=0;
        text(x,y,line,assets::tiny,ink); y+=12;
        for (s+=cut;*s==' ';) ++s;
    }
    return y;
}
// The name of the tool, and a mark for every scanner that is linked.
inline void bar(const char *title,int links) {
    text(2,0,title,assets::tiny,Gold);
    for (int i=0;i<3;++i) fill(W-8-7*(2-i),3,5,5,i<links?Red:DeepRed);
    fill(0,11,W,1,DarkGold);
}
inline void wordmark(int y0) {
    const auto &m=assets::wordmark;
    const int x0=(W-m.w)/2;
    fill(x0-4,y0-3,m.w+8,m.h+6,Black,200);
    for (int j=0;j<m.h;++j) for (int i=0;i<m.w;++i) if (const uint16_t p=m.pixels[j*m.w+i]) { uint16_t &q=fb[(y0+j)*W+x0+i]; q=lighter(q,p); }
}
// A phone's camera overexposes a small bright code. So the backlight goes down for
// it, and the words beside it are dark on light: black there made the camera open
// up even more. BOOT tries the other levels.
constexpr uint16_t Paper=rgb(208,208,208), DarkRed=rgb(130,10,8);
constexpr int CodeLight[]={12,4,35}, Full=100; // percent
inline int dim=0;
inline bool coded=false;                       // a code is on the screen
inline void backlight(int percent) {
    static int is=-1;
    if (is==percent) return;
    is=percent; ledcWrite(lcd::Backlight,1023-1023*percent/100);      // on when low
}
// HTTP://192.168.4.1 as a QR code of 21 x 21, small enough for three pixels a dot.
constexpr uint32_t PageCode[21]={0x1fd37f,0x104b41,0x17515d,0x17445d,0x174f5d,0x105f41,0x1fd57f,0x000100,0x146825,0x1798d5,0x005fca,
                                 0x1a38ba,0x1deb9b,0x0017ab,0x1fd7e7,0x104dae,0x174972,0x174b44,0x175527,0x104f4d,0x1fd703};
inline void pageCode() {
    coded=true; fill(0,0,W,H,Paper);
    for (int y=0;y<21;++y) for (int x=0;x<21;++x) if (PageCode[y]>>(20-x)&1) fill(8+3*x,8+3*y,3,3,Black);
}
// The login for the Wi-Fi network. False if the password is too long for it.
inline bool wifiCode(const char *ssid,const char *pass) {
    static char made[96]=""; static bool good=false; static qr::Code code;
    char s[160]="WIFI:T:WPA;S:"; size_t n=strlen(s);
    for (const char *part:{ssid,";P:",pass}) for (const char *c=part;*c && n<sizeof(s)-4;++c) {
        if (part!=ssid && part!=pass) { s[n++]=*c; continue; }
        if (strchr("\\;,\":",*c)) s[n++]='\\';
        s[n++]=*c;
    }
    strcpy(s+n,";;");
    if (strlen(s)>qr::Most) return false;
    if (strcmp(s,made)) { strcpy(made,s); good=qr::write(s,code); }
    if (!good) return false;
    coded=true; fill(0,0,W,H,Paper);
    for (int y=0;y<qr::Size;++y) for (int x=0;x<qr::Size;++x) if (code.dark[y][x]) fill(11+2*x,11+2*y,2,2,Black);
    return true;
}

// ---- views ----
inline bool other=false;                       // BOOT: the other picture of a survey
inline uint32_t codeAt=0;                      // BOOT: the login code of the user's own password, for a while
inline void waiting(const Now &c,uint32_t now,uint32_t frame) {
    if (c.saved) { rain(120,frame); wordmark(12); centred(44,"Password saved.",assets::tiny,Light); centred(58,"Join again with it.",assets::tiny,Gold); return; }
    if (c.joined) {
        pageCode();
        text(86,2,"OPEN PAGE",assets::small,DarkRed);
        wrapped(86,18,W-87,"Scan the code, or type",Black,2);
        text(86,42,"http://",assets::tiny,Black); text(86,53,"192.168.4.1",assets::tiny,DarkRed);
        text(86,67,c.why[0]?c.why:"BOOT: dimmer",assets::tiny,Black);
        return;
    }
    const bool reveal=codeAt && now-codeAt<20000;
    if ((!c.own || reveal) && wifiCode(c.ssid,c.pass)) {
        text(86,2,"JOIN WIFI",assets::small,DarkRed);
        wrapped(86,18,W-87,"Scan the code, or join",Black,2);
        text(86,43,c.ssid,assets::tiny,DarkRed);
        if (!c.own) text(86,55,c.pass,assets::tiny,DarkRed);
        text(86,67,c.why[0]?c.why:"BOOT: dimmer",assets::tiny,Black);
        return;
    }
    rain(120,frame); wordmark(8);
    fill(0,36,W,44,Black,170);
    centred(38,reveal?"Password too long for a code":"Join this Wi-Fi network:",assets::tiny,Light);
    centred(51,c.ssid,assets::small,Gold);
    centred(67,c.why[0]?c.why:"BOOT shows a code",assets::tiny,Dim);
}
inline void mirror(const Now &c,uint32_t now,uint32_t frame) {
    const bool blue=state.count && !state.nets[0].channel;
    // The alarm rings of the radar repeat for as long as the phone shows a warning.
    static uint32_t pulse=0;
    if (told.warnings && now-pulse>1700) pulse=now;
    state.alertAt=told.warnings?(pulse?pulse:1):0;
    strcpy(state.host,"PHONE"); state.linkAt=now;
    state.scanning=told.kind==Sweeping;
    if (told.kind==Sweeping) state.channel=c.channel?c.channel:told.step?told.step<=13?told.step:ch5[std::min<int>(told.step-14,Slots5-1)]:1;
    switch (told.kind) {
    case Sweeping: screen::live(now,frame); return;
    case List:
        if (blue) strongest(now,frame,"BLE EXPLORER","seen"); else if (other) strongest(now,frame); else screen::live(now,frame);
        return;
    case Plain:
        rain(110,frame); wordmark(10);
        fill(0,40,W,40,Black,150);
        centred(42,told.title[0]?told.title:"PHONE CONNECTED",assets::small,Gold);
        if (c.links) { char s[32]; snprintf(s,sizeof(s),"%d scanner%s linked",c.links,c.links==1?"":"s"); centred(60,s,assets::tiny,Light); }
        else centred(60,"2.4 + 5 GHz + Bluetooth",assets::tiny,Light);
        if (c.why[0]) centred(70,c.why,assets::tiny,Dim);
        return;
    default: break;
    }
    rain(40,frame); bar(told.title,c.links);
    switch (told.kind) {
    case Needle:
        needle(); clipLeft=84; clipRight=W;
        text(84,17,told.words,assets::tiny,Gold); clipLeft=0;
        break;
    case Waves: case Waves5: if (state.waves) waterfall(); else centred(34,"Waiting for a sweep",assets::tiny,Light); break;
    case Video: obelisks(now); break;
    case Mesh: honeycomb(); break;
    default: {
        radar(now);
        int y=wrapped(76,15,W-77,told.words,told.warnings?Red:Light,told.cards?2:5);
        clipRight=W-1;
        for (int i=0;i<told.cards && y<=67;++i,y+=13) { if (told.card[i].hot) fill(75,y+1,W-76,11,DeepRed); text(77,y,told.card[i].name,assets::tiny,Gold); }
        clipRight=W;
    }
    }
}
inline void begin() {
    introLine="PORTABLE"; twinLine="BOOT: change to SCANNER"; screen::begin();
    ledcAttach(lcd::Backlight,10000,10); backlight(Full);
}
// BOOT, pressed for a short time.
inline void press(uint32_t now) {
    if (changeFirmware(now)) return;
    if (coded) { dim=(dim+1)%3; if (codeAt) codeAt=now; return; }
    other=!other; codeAt=now?now:1;
}
inline void tick(const Now &c,uint32_t now) {
    static uint32_t last=0, frame=0;
    // The same core serves the page, so fewer frames once a phone is here.
    if (now-last<(coded?400u:c.joined?66u:40u)) return;       // a code stands still
    last=now; ++frame; coded=false;
    std::fill(fb,fb+W*H,Black);
    const uint32_t t=now-introStart;
    if (t<introLength()) intro(t,frame);
    else if (c.browser && !c.saved) mirror(c,now,frame);
    else waiting(c,now,frame);
    if (c.held>900) {
        coded=false; fill(0,24,W,32,Black); fill(0,24,W,1,Gold); fill(0,55,W,1,Gold);
        centred(27,"Hold on to forget everything",assets::tiny,Light);
        fill(10,43,140,6,DeepRed); fill(10,43,int(std::min<uint32_t>(c.held,5000)*140/5000),6,Red);
    }
    if (coded) backlight(CodeLight[dim]);       // down before a code appears, up after it has gone
    push();
    if (!coded) backlight(Full);
}
}
