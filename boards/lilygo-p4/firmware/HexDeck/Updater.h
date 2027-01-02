// The Update screen. Included by main.cpp inside its namespace, after Tools.h.
// Nothing is contacted until the user taps Check, or turns Auto-check on.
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
constexpr int ButtonWide=240, AutoWide=190;
bool chip=false;
c6::State chipShown=c6::State::Idle;
bool chipBusy() { return chip && (chipShown==c6::State::Working || chipShown==c6::State::Done); }
#else
constexpr int ButtonWide=400, AutoWide=200;
constexpr bool chipBusy() { return false; }
#endif
constexpr int AutoEnd=ButtonWide+AutoWide;
#ifdef HEXDECK_C6
constexpr int BackLeft=620;
#else
constexpr int BackLeft=AutoEnd;
#endif
bool busy() { return page==Page::Update && (chipBusy() || shown==State::Checking || shown==State::Installing || shown==State::Done); }

// ---- Auto-check: off unless the user turns it on, which stores one Wi-Fi login ----
struct Login { char name[33], pass[64]; };
constexpr char LoginKey[]="autocheck";
bool stored(Login &l) {
    if (!prefsReady || prefs.getBytes(LoginKey,&l,sizeof(l))!=sizeof(l)) return false;
    return l.name[0] && !l.name[32] && !l.pass[63];
}
bool reread=false;
bool automatic() {
    static int known=-1;
    if (known<0 || reread) { Login l{}; known=stored(l); memset(&l,0,sizeof(l)); reread=false; }
    return known;
}
#ifdef HEXDECK_OTA
// The check behind the home pages: soon after the start, then once a day. It
// joins the stored network, reads the list and leaves again. Whoever opens a
// tool meanwhile gets the radio at once. It never installs anything.
namespace quiet {
enum class Step : uint8_t { Rest, Radio, Join, Ask };
constexpr uint32_t Day=86400000, Hour=3600000;
Step step=Step::Rest;
uint32_t since=0, wait=20000;
bool ours=false;                 // this joined the network, so this leaves it
bool unheard=false;              // a request nobody waits for any more
#ifdef HEXDECK_INK
#ifndef RTC_DATA_ATTR
#define RTC_DATA_ATTR
#endif
RTC_DATA_ATTR time_t current=0;  // e-paper boards restart whenever they wake; this clock runs on
bool today() { auto t=time(nullptr)-current; return current && t>=0 && t<86400; }
#else
constexpr bool today() { return false; }
#endif
bool busy() { return step!=Step::Rest; }
void go(Step s,uint32_t now) { step=s; since=now; }
void rest(uint32_t now,uint32_t ms) {
    if (ours) { ours=false; net::disconnect(); }
    go(Step::Rest,now); wait=ms;
    if (ota::state!=State::Checking) ota::step(ota::Stage::None);
}
void stop() {
    if (!busy()) return;
    const bool left=ours;
    unheard=step==Step::Ask;
    rest(millis(),Hour/6);
    if (left) delay(120);        // a scan cannot start while the radio is still leaving
}
void soon() { since=millis(); wait=0; }
void ask(uint32_t now) { go(Step::Ask,now); ota::start(State::Checking); }
void tick(uint32_t now,bool home) {
    if (unheard && ota::state!=State::Checking) {
        unheard=false;
        if (ota::state!=State::Available) ota::state=State::Idle;
    }
    const bool fresh=ota::state==State::Available;
    if (fresh!=darkwatch::fx::fresh) {
        darkwatch::fx::fresh=fresh;
#ifndef HEXDECK_POCKET
        if (home) ::home();
#endif
    }
    if (!home || demo::enabled) { stop(); return; }
    const uint32_t spent=now-since;
    switch (step) {
    case Step::Rest:
        if (spent<wait || unheard || ota::state!=State::Idle || today() || !automatic()) return;
        if (ota::last().crashed) return;     // never crash again and again by itself
        ota::step(ota::Stage::Check);
        go(Step::Radio,now);
        return;
    case Step::Radio:
        radio::begin(radio::wifi);
        if (radio::wifi.status==radio::State::Failed || spent>20000) rest(now,Hour);
        else if (radio::wifi.status==radio::State::Ready) {
            if (joined()) { ask(now); return; }
            Login l{};
            if (!stored(l)) { rest(now,Day); return; }
            ours=true; go(Step::Join,now);
            net::slipIn(l.name,l.pass);
            memset(&l,0,sizeof(l));
        }
        return;
    case Step::Join:
        if (joined() && uint32_t(WiFi.localIP())) ask(now);
        else if (spent>25000) rest(now,Hour);
        return;
    case Step::Ask:
        if (ota::state==State::Checking) { if (spent>60000) stop(); return; }
        const bool answered=ota::state==State::Current || ota::state==State::Available;
#ifdef HEXDECK_INK
        if (ota::state==State::Current) current=time(nullptr);
#endif
        if (ota::state!=State::Available) ota::state=State::Idle;
        rest(now,answered?Day:Hour);
        return;
    }
}
}
#else
namespace quiet {
constexpr bool busy() { return false; }
inline void stop() {}
inline void tick(uint32_t,bool) {}
}
#endif
const char *autoNote=nullptr;    // why Auto-check could not be changed
#ifdef HEXDECK_OTA
void turnAuto() {
    autoNote=nullptr;
    if (automatic()) prefs.remove(LoginKey);
    else {
        Login l{};
        if (!net::login(l.name,l.pass)) autoNote="Join the network again, then turn it on.";
        else if (!prefsReady || prefs.putBytes(LoginKey,&l,sizeof(l))!=sizeof(l)) autoNote="Could not store the login.";
        else quiet::soon();
        memset(&l,0,sizeof(l));
    }
    reread=true;
}
#endif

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
#ifdef HEXDECK_OTA
        if (ota::last().crashed) {
            label(18,190,ota::last().what);
            if (!darkwatch::fx::Small && !darkwatch::fx::Tiny) for (int i=0;i<3;++i) label(18,328+i*29,ota::last().code[i],1);
        }
#endif
        break;
    }
    if (busy()) return;
    if (shown!=State::Available || !darkwatch::fx::Tiny) {
        using darkwatch::fx::brief;
        if (automatic()) {
            Login l{}; stored(l);
            label(18,250,darkwatch::fx::Tiny?"Checks daily, through":brief("Auto-check is on: once a day, through","Auto-check: once a day, through"));
            label(18,290,demo::enabled?demo::LanName:l.name);
            memset(&l,0,sizeof(l));
        } else if (darkwatch::fx::Tiny) {
            label(18,250,autoNote?autoNote:online?"Auto-check would store this Wi-Fi login.":"Auto-check is off.");
        } else {
            label(18,250,"Auto-check is off.");
            label(18,290,autoNote?autoNote:online?brief("Turning it on stores this Wi-Fi login here.","It would store this login."):"It needs a Wi-Fi network.");
        }
    }
    if (!online) button(0,ButtonWide,"Join Wi-Fi");
    else if (shown==State::Available) button(0,ButtonWide,"Install",true);
    else button(0,ButtonWide,"Check");
#ifdef HEXDECK_C6
    button(AutoEnd,BackLeft-AutoEnd,"Wi-Fi chip",c6::outdated());
#endif
    button(ButtonWide,AutoWide,"Auto-check",automatic());
    button(BackLeft,800-BackLeft,"Back");
}
void open() {
    tools::stop();
#ifdef HEXDECK_C6
    chip=false;
#endif
    autoNote=nullptr;
    // A check that is still under way goes on, and its answer shows here.
    if (!busy() && ota::state!=State::Available && ota::state!=State::Checking) ota::state=State::Idle;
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
    if (x>=AutoEnd && x<BackLeft) { chipOpen(); return; }
#endif
    if (!Supported || x>=BackLeft) { settingsScreen(); return; }
#ifdef HEXDECK_OTA
    if (x>=ButtonWide && (automatic() || joined())) { turnAuto(); screen(); return; }
    if (Login l{}; !joined() && stored(l)) {     // the login is here: join and come back
        net::connectProfile(l.name,l.pass,true);
        memset(&l,0,sizeof(l));
        return;
    }
    if (!joined()) { net::note="Join a network, then open Settings, Update."; net::menu(); return; }
#ifdef HEXDECK_LINK_AIR
    if (ota::state==State::Available) airlink::pause();      // the download gets the radio to itself
#endif
    ota::start(ota::state==State::Available?State::Installing:State::Checking);
    screen();
#endif
}
}
