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
bool busy() { return page==Page::Update && (shown==State::Checking || shown==State::Installing || shown==State::Done); }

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
    if (!online) button(0,540,"Join Wi-Fi");
    else if (shown==State::Available) button(0,540,"Install",true);
    else button(0,540,"Check");
    button(540,260,"Back");
}
void open() {
    tools::stop();
    if (!busy() && ota::state!=State::Available) ota::state=State::Idle;
    screen();
}
// A gilded bar: a light runs along it while waiting, and it fills while installing.
void bar(uint32_t now) {
    namespace fx=darkwatch::fx;
    const bool small=fx::Small;
    const int left=ColorDisplay::px(18), top=fx::Tiny?130:ColorDisplay::py(290), w=ColorDisplay::px(595)-left, h=fx::Tiny?30:small?16:36;
    const int rim=small?1:2, inner=w-2*rim-2;
    const int full=shown==State::Checking?0:shown==State::Done?inner:inner*ota::percent.load()/100;
    const float head=fx::fraction(now/1500.f)*(shown==State::Checking?inner:std::max(full,1))*1.25f, wide=small?26:90;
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
    if (shown==State::Checking) return;
    char text[12]; snprintf(text,sizeof(text),"%3d%%",shown==State::Done?100:ota::percent.load());
#ifdef HEXDECK_POCKET
    darkwatch::text(left+w+10,top-2,text,assets::bold,gold);
#else
    label(18,345,text,3);
#endif
}
void tick(uint32_t now) {
    if (!Supported) return;
    if (ota::state!=shown || (!busy() && online!=joined())) {
        screen();
        if (shown==State::Done) doneAt=now;
    }
    if (busy() && (!drawnAt || now-drawnAt>=(darkwatch::rain::enabled?70u:500u))) { drawnAt=now?now:1; bar(now); }
    if (shown==State::Done && now-doneAt>2500) ESP.restart();
}
void tap(int x) {
    if (busy()) return;
    if (!Supported || x>=540) { settingsScreen(); return; }
#ifdef HEXDECK_OTA
    if (!joined()) { net::note="Join a network, then open Settings, Update."; net::menu(); return; }
    ota::start(ota::state==State::Available?State::Installing:State::Checking);
    screen();
#endif
}
}
