// The Update screen. Included by main.cpp inside its namespace, after Tools.h.
// Nothing is contacted until the user taps Check.
namespace updater {
#ifdef HEXDECK_OTA
constexpr bool Supported=true;
#else
constexpr bool Supported=false;
#endif
using ota::State;
State shown=State::Idle;
uint32_t drawnAt=0, doneAt=0;
bool online=false;
bool joined() { return WiFi.status()==WL_CONNECTED; }
// On boards with a separate Wi-Fi chip, a second view shows and updates its firmware.
#ifdef HEXDECK_C6
constexpr int ButtonWide=300;
bool chip=false;
c6::State chipShown=c6::State::Idle;
bool chipBusy() { return chip && (chipShown==c6::State::Working || chipShown==c6::State::Done); }
#else
constexpr int ButtonWide=540;
constexpr bool chipBusy() { return false; }
#endif
bool busy() { return page==Page::Update && (chipBusy() || shown==State::Checking || shown==State::Installing || shown==State::Done); }

#ifdef HEXDECK_C6
void chipScreen() {
    page=Page::Update; header("WI-FI CHIP");
    darkwatch::toolMark(5);
    chipShown=c6::state; drawnAt=0;
    uint32_t v[3]; char line[96];
    const bool known=c6::version(v), old=c6::outdated();
    if (!known) snprintf(line,sizeof(line),"No answer");
    else if (!(v[0]|v[1]|v[2])) snprintf(line,sizeof(line),"Very old version");
    else snprintf(line,sizeof(line),"Version %u.%u.%u",(unsigned)v[0],(unsigned)v[1],(unsigned)v[2]);
    label(18,82,line,3);
    switch (chipShown) {
    case c6::State::Working:
        snprintf(line,sizeof(line),"Installing version %u.%u.%u",(unsigned)c6::ImageVersion[0],(unsigned)c6::ImageVersion[1],(unsigned)c6::ImageVersion[2]);
        label(18,150,line); label(18,190,"Keep the power on. It takes a minute or two."); return;
    case c6::State::Done: label(18,150,"Installed. Restarting..."); return;
    case c6::State::Failed: label(18,150,c6::problem); label(18,190,"Switch the power off and on, then try again."); break;
    default:
        label(18,150,!known?"The Wi-Fi chip does not respond.":old?"It is older than this HEXDECK expects.":"It fits this HEXDECK version.");
        if (old) {
            snprintf(line,sizeof(line),"Tap Install for version %u.%u.%u. No network needed.",(unsigned)c6::ImageVersion[0],(unsigned)c6::ImageVersion[1],(unsigned)c6::ImageVersion[2]);
            label(18,190,line);
        }
    }
    if (c6::tried) {
        label(18,270,"Last join");
        snprintf(line,sizeof(line),"Started %s   Asked %s   Code %d",c6::started?"yes":c6::nudged?"late":"no",c6::asked?"yes":"no",c6::code); label(18,308,line);
        snprintf(line,sizeof(line),"Reports %d   Reason %d",c6::events.load(),c6::reason.load()); label(18,346,line);
    }
    if (old) button(0,540,"Install",true); else button(0,540,"Refresh");
    button(540,260,"Back");
}
void chipOpen() {
    chip=true;
#ifdef HEXDECK_LINK_AIR
    airlink::pause();
#endif
    radio::station();
    if (c6::state==c6::State::Failed) c6::state=c6::State::Idle;
    chipScreen();
}
#endif
void screen() {
    page=Page::Update; header("UPDATE");
    darkwatch::toolMark(5);
    shown=ota::state; drawnAt=0; online=joined();
    label(18,82,"HEXDECK " HEXDECK_VERSION,3);
    if (!Supported) {
        label(18,150,"This board updates over USB. Its 4 MB flash");
        label(18,190,"has no room for a second copy of the app.");
        label(18,250,"On a computer, open");
        label(18,290,"anubisdarkwatch.github.io/HexDeck");
        button(0,800,"Back");
        return;
    }
    char line[96];
    switch (shown) {
    case State::Checking: label(18,150,"Asking the update site..."); break;
    case State::Current: label(18,150,"This is the newest version."); break;
    case State::Available:
        snprintf(line,sizeof(line),"Version %s is available.",ota::release.version); label(18,150,line);
        label(18,190,darkwatch::fx::brief("Your settings stay. It takes a few minutes.","This takes a few minutes."));
        break;
    case State::Installing:
        snprintf(line,sizeof(line),"Installing version %s",ota::release.version); label(18,150,line);
        label(18,190,darkwatch::fx::brief("Keep the power on. The screen may flicker.","Keep the power on."));
        break;
    case State::Done: label(18,150,"Installed and checked. Restarting..."); break;
    case State::Failed: label(18,150,ota::problem); break;
    default:
        label(18,150,online?darkwatch::fx::brief("Tap Check to look for a newer version.","Tap Check for a new version."):"Join a Wi-Fi network first.");
        break;
    }
    if (busy()) return;
    if (!online) button(0,ButtonWide,"Join Wi-Fi");
    else if (shown==State::Available) button(0,ButtonWide,"Install",true);
    else button(0,ButtonWide,"Check");
#ifdef HEXDECK_C6
    button(ButtonWide,240,"Wi-Fi chip",c6::outdated());
#endif
    button(540,260,"Back");
}
void open() {
    tools::stop();
#ifdef HEXDECK_C6
    chip=false;
#endif
    if (!busy() && ota::state!=State::Available) ota::state=State::Idle;
    screen();
}
// A gilded bar: a light runs along it while waiting, and it fills while installing.
void bar(uint32_t now,bool waiting,int percent) {
    namespace fx=darkwatch::fx;
    const bool small=fx::Small;
    const int left=ColorDisplay::px(18), top=fx::Tiny?130:ColorDisplay::py(290), w=ColorDisplay::px(595)-left, h=fx::Tiny?30:small?16:36;
    const int rim=small?1:2, inner=w-2*rim-2;
    const int full=waiting?0:inner*percent/100;
    const float head=fx::fraction(now/1500.f)*(waiting?inner:std::max(full,1))*1.25f, wide=small?26:90;
    darkwatch::paint(left,top,w,h,[&](int x,int y)->uint16_t {
        int edge=std::min(std::min(x,w-1-x),std::min(y,h-1-y));
        if (edge<rim) return edge?darkwatch::brass:darkwatch::bronze;
        if (edge<=rim) return black;
        int u=x-rim-1;
        uint16_t c=u<full?darkwatch::blend(red,gold,unsigned(15*u/inner)):panelBlack;
        float d=std::abs(u-head)/wide;
        if (darkwatch::rain::enabled && d<1 && (u<full || !full)) c=fx::mix(c,light,int((1-d)*170));
        return u<full && y<h/3?darkwatch::blend(c,light,3):c;
    });
    if (waiting) return;
    char text[12]; snprintf(text,sizeof(text),"%3d%%",percent);
#ifdef HEXDECK_POCKET
    darkwatch::text(left+w+10,top-2,text,assets::bold,gold);
#else
    label(18,345,text,3);
#endif
}
void tick(uint32_t now) {
    if (!Supported) return;
    const bool draw=!drawnAt || now-drawnAt>=(darkwatch::rain::enabled?70u:500u);
#ifdef HEXDECK_C6
    if (chip) {
        if (c6::state!=chipShown) { chipScreen(); if (chipShown==c6::State::Done) doneAt=now; }
        if (chipBusy() && draw) { drawnAt=now?now:1; bar(now,false,chipShown==c6::State::Done?100:c6::percent.load()); }
        if (chipShown==c6::State::Done && now-doneAt>3000) ESP.restart();
        return;
    }
#endif
    if (ota::state!=shown || (!busy() && online!=joined())) {
        screen();
        if (shown==State::Done) doneAt=now;
    }
    if (busy() && draw) { drawnAt=now?now:1; bar(now,shown==State::Checking,shown==State::Done?100:ota::percent.load()); }
    if (shown==State::Done && now-doneAt>2500) ESP.restart();
}
void tap(int x) {
    if (busy()) return;
#ifdef HEXDECK_C6
    if (chip) {
        if (x>=540) { chip=false; screen(); }
        else if (c6::outdated()) { c6::begin(); chipScreen(); }
        else chipOpen();
        return;
    }
    if (x>=ButtonWide && x<540) { chipOpen(); return; }
#endif
    if (!Supported || x>=540) { settingsScreen(); return; }
#ifdef HEXDECK_OTA
    if (!joined()) { net::note="Join a network, then open Settings, Update."; net::menu(); return; }
    ota::start(ota::state==State::Available?State::Installing:State::Checking);
    screen();
#endif
}
}
