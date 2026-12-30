// Host test of the Bluetooth link: AirLink.h on this side and the C5 scanner's
// Air.h on the other, joined by the made-up stack in nimble/.
#include "nimble/fake.h"
static uint32_t clockMs=3000;
uint32_t millis() { return clockMs; }
void delay(int ms) { clockMs+=ms; }
#define HEXDECK_LINK_AIR
#define HEXSCAN_TDONGLE 1
#include "../firmware/HexDeck/AirLink.h"
#include "../../c5-scanner/firmware/HexScanC5/Survey.h"
ScanState state;
using dualband::Port;

static std::string got;                                  // the scanner's side: lines it was sent
static bool wired=false;
static std::string boxHello="HXS1 HELLO XIAO-ESP32C5 2.9.0 2.4+5 modes names cams wave fpv share\n";
static std::string hello3="HXS1 HELLO ESP32-C5-DevKitC-1 2.9.0 2.4+5 modes names cams wave fpv share\n";
static void hello() { char s[80]; snprintf(s,sizeof(s),"HXS1 HELLO %s 2.7.0 2.4+5 modes names cams wave fpv share\n",BoardName); air::link.print(s);
    fake::box.say(boxHello); fake::box3.say(hello3); }
static bool answers=true, screenBusy=false;
// The scanner's radio, run by the real survey.
static void sharedRadio() {
    if (fake::hearing) assert(!fake::adverts.on);
    const bool idle=!fake::hearing;
    survey::tick(clockMs,wired);
    if (idle && fake::hearing && air::linked()) assert(air::greeted || clockMs-air::joinedAt>=air::Patience);
}
static void pass(int ms) {
    for (uint32_t end=clockMs+ms;clockMs<end;clockMs+=20) {
        fake::air();
        while (air::link.available()) { got+=char(air::link.read()); if (got.size()>=10 && !got.compare(got.size()-10,10,"HXS1 WIDE\n")) { air::wide=true; got.resize(got.size()-10); } }
        if (answers && clockMs%1000<20) { if (air::linked()) hello(); else { fake::box.say(boxHello); fake::box3.say(hello3); } }
        sharedRadio(); air::tick(clockMs);
        if (screenBusy) continue;
        dualband::service();
        airlink::tick(clockMs,true,"CrowPanel 5 P4");
    }
}
int main() {
    namespace da=dualband::air;
    airlink::begin(); air::start();
    pass(3000); assert(!fake::scanning && !fake::dialled);         // nothing paired: the host is silent
    assert(fake::adverts.raw.size()<=31);
    da::looking=true; pass(9000); da::gather(clockMs);
    assert(fake::scanning && da::count==1 && !strcmp(da::near[0].who.name,"T-Dongle") && da::near[0].rssi==-44);
    // Another device's advert is not taken for a scanner, and a broken one is harmless.
    da::Seen s{}; const uint8_t other[]={2,1,6,5,9,'A','B','C','D'}, broken[]={30,7,1,2}; assert(!da::advert(other,9,s) && !da::advert(broken,4,s));
    da::slots[0].who=da::near[0].who; da::slots[0].paired=true;
    // The first two connections break at once: it says so and tries again.
    fake::breaks=2; pass(8000); assert(fake::dialled>=2 && da::slots[0].where=='C' && da::slots[0].code==574);
    pass(16000); assert(da::slots[0].link==da::Link::Up && !fake::adverts.on);
    assert(got.find("HXS1 HI CrowPanel 5 P4\n")==0 && dualband::present() && dualband::scannerPort==Port::Air && !strcmp(dualband::scanner,"T-Dongle-C5"));
    assert(air::wide && fake::longest>200);
    da::looking=false; pass(40); assert(!fake::scanning);
    // Bluetooth tools listen while the link is up.
    assert(ble::listen(nullptr)); pass(1000); assert(da::slots[0].link==da::Link::Up); ble::unlisten();
    // A survey of 128 networks with the longest names, while the screen is busy for a second.
    got.clear(); assert(dualband::start("CrowPanel 5 P4")); pass(40); assert(got.find("HXS1 SCAN 1 CrowPanel 5 P4\n")!=std::string::npos);
    pass(6000);
    air::link.print("HXS1 BEGIN 1\n");
    for (int i=0;i<128;++i) { char l[140]; int n=snprintf(l,sizeof(l),"HXS1 AP a4:2b:b0:11:22:%02x 149 -%d 3 ",i,40+i%50); for (int k=0;k<32;++k) n+=snprintf(l+n,sizeof(l)-n,"%02x",'A'+(i+k)%26); snprintf(l+n,sizeof(l)-n," w\n"); air::link.print(l); }
    air::link.print("HXS1 END 1 128\n");
    screenBusy=true; pass(1000); screenBusy=false; pass(3000);
    assert(dualband::poll()==128 && dualband::results[127].wps && strlen(dualband::results[127].name)==32 && dualband::results[127].channel==149);
    dualband::release();
    // Modes travel too, and long-range drones are left to others.
    got.clear(); dualband::setMode("SNIFF"); pass(100); assert(got.find("HXS1 SHARE 0\nHXS1 MODE SNIFF\n")==0 && dualband::canSpot() && !dualband::canFar()); dualband::setMode("");
    // A wired scanner goes first; when it is unplugged the wireless one takes over again.
    auto wire=[] { for (char c:std::string("HXS1 HELLO XIAO-ESP32C5 2.7.0 2.4+5 modes names cams\n")) dualband::feed(dualband::uartLine,c,Port::Uart); };
    for (int i=0;i<5;++i) { wire(); pass(1000); } assert(dualband::scannerPort==Port::Uart && dualband::canFar());
    pass(6000); assert(dualband::scannerPort==Port::Air && dualband::present());
    // Out of range during a survey: it fails at once, and the link comes back by itself.
    assert(dualband::start("x")); fake::inRange=false; fake::drop(); pass(200);
    assert(dualband::poll()==-2 && !dualband::present() && da::slots[0].link==da::Link::Trying); dualband::release();
    pass(20000); assert(fake::dialled<12);
    // A Bluetooth survey makes the search step aside.
    for (int i=0;i<2000 && !fake::calling;++i) pass(20);
    assert(fake::calling); assert(ble::start()); assert(!fake::calling && fake::scanning); pass(500); assert(!fake::calling); ble_gap_disc_cancel();
    fake::inRange=true; pass(24000); assert(da::slots[0].link==da::Link::Up && dualband::present());
    // A scanner that stops talking is dropped, then found again.
    int before=fake::dialled; answers=false; pass(14000); assert(fake::dialled==before); pass(4000); assert(fake::dialled>before); answers=true; pass(24000); assert(da::slots[0].link==da::Link::Up && dualband::present());
    // The scanner's stack never reports the connection, and long packets get lost.
    fake::quiet=fake::shortOnly=true; fake::drop(); pass(24000); assert(da::slots[0].link==da::Link::Up && dualband::present() && !air::wide);
    assert(dualband::start("x")); pass(200); air::link.print("HXS1 BEGIN 3\nHXS1 AP a4:2b:b0:11:22:33 36 -50 3 41\nHXS1 END 3 1\n"); pass(500); assert(dualband::poll()==1); dualband::release();
    fake::drop(); fake::quiet=fake::shortOnly=false; pass(24000); assert(da::slots[0].link==da::Link::Up);
    // Forgetting the scanner hangs up.
    da::slots[0].paired=false; pass(500); assert(!fake::joined && da::slots[0].link==da::Link::Off); auto shows=[] { for (int i=0;i<500;++i) { pass(20); if (fake::adverts.on) return true; } return false; };
    assert(shows()); wired=true; pass(3000); assert(!shows()); wired=false; assert(shows());      // serving a wire: off the air
    // A phone that connects and says nothing is sent away.
    ble_addr_t a{}; memcpy(a.val,fake::Mac,6); ble_gap_conn_params p{};
    ble_gap_connect(0,&a,0,&p,[](ble_gap_event*,void*) { return 0; },nullptr); fake::air(); assert(fake::joined); answers=false; pass(19000); assert(fake::joined); pass(2000); assert(!fake::joined);
    air::stop(); assert(!air::up); air::start(); assert(shows());
    // Two scanners: they are linked one after the other, share the work, and one goes on without the other.
    answers=true; da::looking=true; da::slots[0].paired=true; fake::box.there=true; pass(40000);
    assert(da::slots[0].link==da::Link::Up && !dualband::sharing()); da::heard.clear(); da::count=0; pass(1000); da::gather(clockMs);
    assert(da::count==1 && da::near[0].rssi==-61);                // the paired one is not offered again
    da::slots[1].who=da::near[0].who; da::slots[1].paired=true; pass(12000); da::looking=false; pass(40);
    assert(da::slots[1].link==da::Link::Up && dualband::sharing() && dualband::scannerPort==Port::Air && !fake::scanning);
    assert(fake::box.got.find("HXS1 HI CrowPanel 5 P4\n")!=std::string::npos && !strcmp(dualband::who(),"2 scanners"));
    auto has=[](const std::string &s,const char *w) { return s.find(w)!=std::string::npos; };
    pass(4000); assert(has(got,"HXS1 SHARE 1\n") && has(fake::box.got,"HXS1 SHARE 2\n"));
    auto survey2=[&](const char *a,const char *b) {
        got.clear(); fake::box.got.clear(); assert(dualband::start("x")); pass(100);
        assert(got.find("HXS1 SHARE 1\nHXS1 SCAN ")==0 && fake::box.got.find("HXS1 SHARE 2\nHXS1 SCAN ")==0);
        char l[400]; const unsigned q=dualband::seq;
        if (a) { snprintf(l,sizeof(l),"HXS1 BEGIN %u\n%sHXS1 END %u 2\n",q,a,q); air::link.print(l); }
        if (b) { snprintf(l,sizeof(l),"HXS1 BEGIN %u\n%sHXS1 END %u 2\n",q,b,q); fake::box.say(l); }
    };
    const char *low="HXS1 AP a4:2b:b0:11:22:33 6 -50 3 41\nHXS1 AP a4:2b:b0:11:22:34 11 -60 3 42\n", *high="HXS1 AP a4:2b:b0:11:22:35 36 -55 3 41\nHXS1 AP a4:2b:b0:11:22:33 6 -40 3 41\n";
    survey2(low,nullptr); pass(400); assert(dualband::poll()==-1);           // not without the other half
    fake::box.say("HXS1 STEP 5 25\n"); pass(100); assert(dualband::channelNow==5 && dualband::channelsAll==25);
    { char l[400]; snprintf(l,sizeof(l),"HXS1 BEGIN %u\n%sHXS1 END %u 2\n",unsigned(dualband::seq),high,unsigned(dualband::seq)); fake::box.say(l); }
    pass(200); assert(dualband::poll()==3 && dualband::results[0].rssi==-40); dualband::release();      // each network once, the stronger
    survey2(nullptr,high); pass(200); assert(dualband::poll()==-1); fake::drop(); pass(100);             // the first one is lost
    assert(dualband::poll()==-2 && dualband::resultCount==2 && dualband::present() && dualband::scannerPort==Port::Air2 && !dualband::sharing()); dualband::release();
    fake::box.got.clear(); dualband::setMode("SNIFF"); pass(100); assert(fake::box.got.find("HXS1 SHARE 0\nHXS1 MODE SNIFF\n")==0);
    pass(45000); assert(dualband::sharing() && dualband::scannerPort==Port::Air2);                      // it is back, and helps
    got.clear(); fake::box.got.clear(); pass(3500); assert(has(got,"HXS1 SHARE 1\nHXS1 MODE SNIFF\n") && has(fake::box.got,"HXS1 SHARE 2\nHXS1 MODE SNIFF\n"));
    // Both report. The channel shown is the leading one's.
    live::frames=live::kicks=0; air::link.print("HXS1 STAT 6 10 1\n"); fake::box.say("HXS1 STAT 36 5 2\n"); pass(200); assert(live::frames==15 && live::kicks==3 && live::channel==36);
    dualband::setMode("TRACK a4:2b:b0:11:22:33 36"); pass(100); air::link.print("HXS1 TRK -44\n"); pass(100); fake::box.say("HXS1 TRK -70\n"); pass(100);
    assert(dualband::trackRssi==-44 && da::slots[0].track==-44 && da::slots[1].track==-70);
    got.clear(); fake::box.got.clear(); dualband::setMode("FPV"); pass(100); assert(has(fake::box.got,"HXS1 MODE FPV\n") && has(got,"HXS1 MODE SCAN\n") && !has(got,"FPV"));
    dualband::setMode("");
    // One with older firmware cannot share: the leading one works alone.
    boxHello="HXS1 HELLO XIAO-ESP32C5 2.8.0 2.4+5 modes names cams wave fpv\n"; pass(1500); assert(!dualband::sharing() && dualband::present());
    got.clear(); assert(dualband::start("x")); pass(100); assert(!dualband::both()); dualband::release();
    boxHello="HXS1 HELLO XIAO-ESP32C5 2.9.0 2.4+5 modes names cams wave fpv share\n"; pass(1500); assert(dualband::sharing());
    // The updater hangs both up; they come back.
    airlink::pause(); assert(!fake::joined && !fake::box.joined); pass(40); assert(!dualband::present()); pass(60000); assert(dualband::sharing());
    // A Bluetooth tool can listen next to both.
    assert(ble::listen(nullptr)); pass(1000); assert(dualband::sharing()); ble::unlisten();
    // A third one. One takes 2.4 GHz, the others half of 5 GHz each.
    fake::box3.there=true; memcpy(da::slots[2].who.mac,fake::box3.mac,6); da::slots[2].paired=true; pass(60000);
    assert(fake::joined && fake::box.joined && fake::box3.joined && dualband::team()==3 && !strcmp(dualband::who(),"3 scanners"));
    got.clear(); fake::box.got.clear(); fake::box3.got.clear(); assert(dualband::start("x")); pass(100);
    assert(has(got,"SHARE 1\nHXS1 SCAN") && has(fake::box.got,"SHARE 3\nHXS1 SCAN") && has(fake::box3.got,"SHARE 4\nHXS1 SCAN"));
    {   auto part=[&](const char *ap) { static char l[300]; const unsigned q=dualband::seq; snprintf(l,sizeof(l),"HXS1 BEGIN %u\nHXS1 AP %s\nHXS1 END %u 1\n",q,ap,q); return l; };
        air::link.print(part("a4:2b:b0:11:22:33 6 -50 3 41")); fake::box3.say(part("a4:2b:b0:11:22:35 149 -50 3 41")); pass(300); assert(dualband::poll()==-1);
        fake::box.say(part("a4:2b:b0:11:22:34 36 -50 3 41")); pass(300); assert(dualband::poll()==3); dualband::release(); }
    dualband::setMode("TRACK a4:2b:b0:11:22:33 36"); pass(100); assert(has(fake::box3.got,"MODE TRACK a4"));
    air::link.print("HXS1 TRK -60\n"); fake::box.say("HXS1 TRK -50\n"); pass(50); fake::box3.say("HXS1 TRK -70\n"); pass(50); assert(dualband::trackRssi==-50 && da::slots[2].track==-70);
    dualband::setMode(""); assert(ble::listen(nullptr)); pass(1000); assert(dualband::team()==3); ble::unlisten();
    // Losing one: the others share anew. It comes back.
    fake::box.drop(); fake::box.there=false; pass(300); assert(dualband::team()==2 && dualband::shareOf(0)==1 && dualband::shareOf(2)==2);
    got.clear(); fake::box3.got.clear(); pass(3500); assert(has(got,"SHARE 1\n") && has(fake::box3.got,"SHARE 2\n"));
    fake::box.there=true; pass(80000); assert(dualband::team()==3);
    airlink::pause(); assert(!fake::joined && !fake::box.joined && !fake::box3.joined); pass(90000); assert(dualband::team()==3);
    da::slots[2].paired=false; fake::box3.there=false; pass(500); assert(!fake::box3.joined && dualband::team()==2);
    da::slots[1].paired=false; pass(500); assert(!fake::box.joined && fake::joined && !dualband::sharing() && dualband::scannerPort==Port::Air);
    da::slots[0].paired=false; fake::box.there=false; pass(500); assert(!fake::joined);
    // Half a survey each, and the whole again.
    {   auto round=[&] { uint32_t s0=state.seq; while (state.seq==s0) survey::tick(clockMs+=20,true); };
        fake::refuse=0; survey::share(1); round(); assert(state.band24==25 && !state.band5); const uint32_t quick=state.lastDuration;
        survey::share(2); round(); assert(!state.band24 && state.band5==50); round(); assert(!state.band24);
        survey::share(3); round(); assert(!state.band24 && state.band5==26); survey::share(4); round(); assert(!state.band24 && state.band5==24);
        survey::share(0); round(); assert(state.band24==25 && state.band5==50 && state.lastDuration>quick*2); }
    // Surveys: every channel is heard, with and without a wire, a refused one is skipped, a network heard on two channels counts once.
    auto rounds=[](int n,int ms) { uint32_t from=state.seq; for (int t=0;t<ms && state.seq-from<uint32_t(n);t+=20) pass(20); return state.seq-from>=uint32_t(n); };
    fake::refuse=165;
    for (bool w:{false,true}) { wired=w; assert(rounds(2,60000)); assert(state.count==73 && state.band5==48 && state.band24==25 && state.nets[0].rssi>=state.nets[1].rssi); }
    wired=false; assert(state.refused && !state.late);
    // Wi-Fi hangs: the scanner can still be found, Wi-Fi is restarted and works again.
    fake::revives=false; fake::wifiHangs=true; for (int i=0;i<4;++i) assert(shows()), pass(2500);
    assert(state.late>=3 && state.restarts); fake::revives=true; assert(rounds(2,90000) && state.count==73);
    // And a HEXDECK can link while Wi-Fi hangs for good.
    fake::revives=false; fake::wifiHangs=true; answers=true; da::slots[0].paired=true; pass(24000); assert(da::slots[0].link==da::Link::Up);
    // A channel whose beacons were lost: a second turn in the same survey, or the last survey's networks once.
    fake::wifiHangs=false; fake::refuse=0;
    auto whole=[&] { while (state.scanning) survey::tick(clockMs+=20,true); do survey::tick(clockMs+=20,true); while (!state.scanning); int s=0; while (state.scanning) { survey::tick(clockMs+=20,true); s=std::max(s,survey::step); } return s; };
    auto on=[](int ch,bool old) { int n=0; for (int i=0;i<state.count;++i) n+=state.nets[i].channel==ch && state.nets[i].old==old; return n; };
    whole(); const int all=state.count;
    fake::deaf=11; fake::misses=1; assert(whole()==survey::Channels+1 && state.count==all && on(11,false)==2);
    fake::deaf=40; fake::misses=2; whole(); assert(state.count==all && on(40,true)==2 && on(40,false)==0);
    fake::misses=4; whole(); assert(on(40,true)==0 && on(40,false)==0 && state.count==all-2);     // gone for good
    fake::misses=0; whole(); assert(state.count==all); fake::wifiHangs=true;
    while (!fake::hearing) survey::tick(clockMs+=20,true);
    // A mode does not wait for a hung channel for long.
    int waited=0; while (!survey::halt(clockMs)) { clockMs+=20; waited+=20; } assert(waited<=1000 && !state.scanning);
    puts("Bluetooth link checks passed.");
    return 0;
}
