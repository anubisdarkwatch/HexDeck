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
static void hello() { char s[80]; snprintf(s,sizeof(s),"HXS1 HELLO %s 2.7.0 2.4+5 modes names cams\n",BoardName); air::link.print(s); }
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
        if (answers && clockMs%1000<20 && air::linked()) hello();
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
    da::mine=da::near[0].who; da::paired=true;
    // The first two connections break at once: it says so and tries again.
    fake::breaks=2; pass(8000); assert(fake::dialled>=2 && da::where=='C' && da::code==574);
    pass(16000); assert(da::link==da::Link::Up && !fake::scanning && !fake::adverts.on);
    assert(got.find("HXS1 HI CrowPanel 5 P4\n")==0 && dualband::present() && dualband::scannerPort==Port::Air && !strcmp(dualband::scanner,"T-Dongle-C5"));
    assert(air::wide && fake::longest>200);
    da::looking=false;
    // Bluetooth tools listen while the link is up.
    assert(ble::listen(nullptr)); pass(1000); assert(da::link==da::Link::Up); ble::unlisten();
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
    got.clear(); dualband::setMode("SNIFF"); pass(100); assert(got.find("HXS1 MODE SNIFF\n")==0 && dualband::canSpot() && !dualband::canFar()); dualband::setMode("");
    // A wired scanner goes first; when it is unplugged the wireless one takes over again.
    auto wire=[] { for (char c:std::string("HXS1 HELLO XIAO-ESP32C5 2.7.0 2.4+5 modes names cams\n")) dualband::feed(dualband::uartLine,c,Port::Uart); };
    for (int i=0;i<5;++i) { wire(); pass(1000); } assert(dualband::scannerPort==Port::Uart && dualband::canFar());
    pass(6000); assert(dualband::scannerPort==Port::Air && dualband::present());
    // Out of range during a survey: it fails at once, and the link comes back by itself.
    assert(dualband::start("x")); fake::inRange=false; fake::drop(); pass(200);
    assert(dualband::poll()==-2 && !dualband::present() && da::link==da::Link::Trying); dualband::release();
    pass(20000); assert(fake::dialled<12);
    // A Bluetooth survey makes the search step aside.
    for (int i=0;i<2000 && !fake::calling;++i) pass(20);
    assert(fake::calling); assert(ble::start()); assert(!fake::calling && fake::scanning); pass(500); assert(!fake::calling); ble_gap_disc_cancel();
    fake::inRange=true; pass(24000); assert(da::link==da::Link::Up && dualband::present());
    // A scanner that stops talking is dropped, then found again.
    int before=fake::dialled; answers=false; pass(14000); assert(fake::dialled==before); pass(4000); assert(fake::dialled>before); answers=true; pass(24000); assert(da::link==da::Link::Up && dualband::present());
    // The scanner's stack never reports the connection, and long packets get lost.
    fake::quiet=fake::shortOnly=true; fake::drop(); pass(24000); assert(da::link==da::Link::Up && dualband::present() && !air::wide);
    assert(dualband::start("x")); pass(200); air::link.print("HXS1 BEGIN 3\nHXS1 AP a4:2b:b0:11:22:33 36 -50 3 41\nHXS1 END 3 1\n"); pass(500); assert(dualband::poll()==1); dualband::release();
    fake::drop(); fake::quiet=fake::shortOnly=false; pass(24000); assert(da::link==da::Link::Up);
    // Forgetting the scanner hangs up.
    da::paired=false; pass(500); assert(!fake::joined && da::link==da::Link::Off); auto shows=[] { for (int i=0;i<500;++i) { pass(20); if (fake::adverts.on) return true; } return false; };
    assert(shows()); wired=true; pass(3000); assert(!shows()); wired=false; assert(shows());      // serving a wire: off the air
    // A phone that connects and says nothing is sent away.
    ble_addr_t a{}; memcpy(a.val,fake::Mac,6); ble_gap_conn_params p{};
    ble_gap_connect(0,&a,0,&p,[](ble_gap_event*,void*) { return 0; },nullptr); fake::air(); assert(fake::joined); answers=false; pass(19000); assert(fake::joined); pass(2000); assert(!fake::joined);
    air::stop(); assert(!air::up); air::start(); assert(shows());
    // Surveys: every channel is heard, with and without a wire, a refused one is skipped, a network heard on two channels counts once.
    auto rounds=[](int n,int ms) { uint32_t from=state.seq; for (int t=0;t<ms && state.seq-from<uint32_t(n);t+=20) pass(20); return state.seq-from>=uint32_t(n); };
    fake::refuse=165;
    for (bool w:{false,true}) { wired=w; assert(rounds(2,60000)); assert(state.count==73 && state.band5==48 && state.band24==25 && state.nets[0].rssi>=state.nets[1].rssi); }
    wired=false; assert(state.refused && !state.late);
    // Wi-Fi hangs: the scanner can still be found, Wi-Fi is restarted and works again.
    fake::revives=false; fake::wifiHangs=true; for (int i=0;i<4;++i) assert(shows()), pass(2500);
    assert(state.late>=3 && state.restarts); fake::revives=true; assert(rounds(2,90000) && state.count==73);
    // And a HEXDECK can link while Wi-Fi hangs for good.
    fake::revives=false; fake::wifiHangs=true; answers=true; da::paired=true; pass(24000); assert(da::link==da::Link::Up);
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
