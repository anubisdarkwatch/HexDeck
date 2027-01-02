// Runs the pocket HEXDECK's real main.cpp on a PC: opens every screen with the
// touch panel and the buttons, on made-up data, and checks that nothing is drawn
// off the glass and that what the display received is what was drawn.
#include "main.cpp"
#include <set>
static int shots=0; static bool saving=false;
static void run(uint32_t ms) { for (uint32_t end=fake::now+ms;fake::now<end;) loop(); assert(!SPI.wrong); }
static void shoot(const std::string &name,bool settle=true) {
    if (settle) run(400);
    assert(!panel.outside);
    if (panel.outside) { printf("%s: %d pixels off the panel\n",name.c_str(),panel.outside); panel.outside=0; }
    ++shots;
    if (!saving) return;
    FILE *f=fopen((name+".ppm").c_str(),"wb"); fprintf(f,"P6\n%d %d\n255\n",W,H);
    for (auto c:SPI.glass) { fputc((c>>11)*255/31,f); fputc(((c>>5)&63)*255/63,f); fputc((c&31)*255/31,f); }
    fclose(f);
}
static void at(int x,int y) { fake::fx=pocket::turned?H-1-y:y; fake::fy=pocket::turned?W-1-x:x; }
static void touch(int x,int y) { at(x,y); fake::finger=true; run(90); fake::finger=false; run(420); }
static void swipe(int x0,int y0,int x1,int y1) {
    fake::finger=true;
    for (int k=0;k<=6;++k) { at(x0+(x1-x0)*k/6,y0+(y1-y0)*k/6); run(16); }
    fake::finger=false; run(420);
}
static void nextPage() { swipe(240,90,90,92); }
static void prevPage() { swipe(90,90,240,92); }
static void push(int pin,int ms=80) { fake::pins[pin]=0; run(ms); fake::pins[pin]=1; run(420); }
static void hit(const char *name) {
    for (auto &s:deck::spots) if (s.id<100) { auto c=deck::choices(); if (c[s.id].name==name) { touch(s.at.x+s.at.w/2,s.at.y+s.at.h/2); return; } }
    printf("no control %s\n",name); assert(false);
}
static void toHome() { for (int i=0;i<9 && page!=Page::Home;++i) touch(12,14); assert(page==Page::Home); }
static void openTile(Tool t) {
    toHome();
    while (darkwatch::carousel::place(darkwatch::carousel::at).tool!=t) push(pocket::Next);
    run(500); touch(160,80);
}
// Every page of the open screen.
static void pagesOf(const std::string &name) {
    int n=deck::leaves(); assert(n>0);
    for (int i=0;i<deck::leaves();++i) {
        assert(deck::leafNow()==i);
        shoot(name+(i?"-"+std::to_string(i+1):""));
        if (i+1<deck::leaves()) nextPage();
    }
    for (int i=0;i<20 && deck::leafNow();++i) prevPage();
}
int main(int argc,char **) {
    saving=argc>1;
    // The opening, twenty pictures a second.
    fake::waited=[] { static uint32_t next=0; if (darkwatch::boot::moving && fake::now>=next) { next=fake::now+50; char n[24]; snprintf(n,sizeof(n),"opening-%05u",unsigned(fake::now)); shoot(n,false); } };
    setup(); fake::waited=nullptr; assert(ready && touchReady && pocket::canTurn && page==Page::Home);
    run(900); shoot("home");
    // The menu: swipes, taps at the side, the buttons.
    int was=darkwatch::carousel::at;
    nextPage(); assert(darkwatch::carousel::at==was+1); prevPage(); touch(300,90); assert(darkwatch::carousel::at==was+1);
    touch(10,90); assert(darkwatch::carousel::at==was);
    swipe(160,140,160,60); shoot("home-group"); swipe(160,140,160,60); shoot("home-defense"); swipe(160,140,160,60); shoot("home-field"); for (int i=0;i<3;++i) swipe(160,60,160,140); assert(darkwatch::carousel::at==was);
    fake::finger=true; at(160,80); run(60); shots=0;
    fake::finger=false; run(500); assert(page!=Page::Home); toHome();

    // Without data every tool explains itself.
    struct { Tool t; const char *n; } all[]={{Tool::Wifi,"wifi"},{Tool::Ble,"ble"},{Tool::Channel,"channel"},{Tool::Security,"security"},{Tool::Finder,"finder"},{Tool::Tracker,"tracker"},
        {Tool::Drone,"drone"},{Tool::Camera,"camera"},{Tool::Fpv,"fpv"},{Tool::Crowd,"crowd"},{Tool::Gadget,"gadget"},{Tool::Room,"room"},{Tool::Deauth,"deauth"},{Tool::Zigbee,"zigbee"},{Tool::Guard,"guard"},{Tool::Fake,"fake"},{Tool::Lan,"lan"},{Tool::Gps,"gps"},
        {Tool::Watch,"watch"},{Tool::Logger,"logger"},{Tool::Network,"network"}};
    assert(int(std::size(all))+1==darkwatch::carousel::Count);
    for (auto &a:all) { openTile(a.t); run(3500); pagesOf(std::string("none-")+a.n); }
    toHome();

    // Settings: every choice, and demo mode on.
    while (darkwatch::carousel::place(darkwatch::carousel::at).tool!=Tool::Settings) push(pocket::Next);
    run(400); shoot("home-settings"); touch(160,80); assert(page==Page::Settings);
    touch(230,70); assert(demo::enabled); pagesOf("settings");
    nextPage(); bool before=pocket::turned;
    touch(80,70); touch(80,70); assert(pocket::turned!=before); shoot("turned"); touch(80,70);
    nextPage(); touch(160,60); assert(page==Page::Settings); touch(160,130); assert(page==Page::TouchTest); touch(200,90); assert(touchCount==1); shoot("touch"); touch(12,14); assert(page==Page::Settings);
    toHome();

    // The same with demo data.
    for (auto &a:all) { openTile(a.t); run(a.t==Tool::Tracker || a.t==Tool::Deauth?16000:9000); pagesOf(a.n); }
    openTile(Tool::Wifi); run(3000); assert(page==Page::List);
    touch(160,60); assert(page==Page::Detail && focus==0); pagesOf("ap");
    for (int i=1;i<deck::leaves();++i) nextPage();
    hit("Find"); assert(page==Page::Finder); run(9000); pagesOf("finding"); toHome();
    openTile(Tool::Wifi); run(3000); touch(160,60); for (int i=1;i<deck::leaves();++i) nextPage();
    hit("Watch"); assert(page==Page::Watch); run(1000); pagesOf("watching"); toHome();
    openTile(Tool::Ble); run(3000); touch(160,60); assert(page==Page::Detail); pagesOf("advert"); touch(12,14); assert(page==Page::List); toHome();

    // Typing a network name and password in two taps a sign.
    openTile(Tool::Network); assert(page==Page::Lan); pagesOf("lan"); toHome();
    tools::setDemo(false); openTile(Tool::Network); assert(page==Page::Network);
    while (deck::leafNow()+1<deck::leaves()) nextPage();
    hit("Type Wi-Fi"); assert(page==Page::Keyboard); shoot("keys");
    auto sign=[](char c) {
        const char *set=net::keys[net::layout]; int i=strchr(set,c)-set;
        auto a=deck::keyAt(i/5); touch(a.x+a.w/2,a.y+a.h/2); if (c=='q') shoot("keys-open"); a=deck::keyAt(i%5); touch(a.x+a.w/2,a.y+a.h/2);
    };
    for (char c:std::string("qu4y_")) sign(c);
    assert(!strcmp(net::typedSSID,"qu4y_"));
    auto low=[](int i) { auto a=deck::keyAt(10+i); touch(a.x+a.w/2,a.y+a.h/2); };
    low(2); low(1); assert(!strcmp(net::typedSSID,"qu4y ")); low(0); sign('N'); assert(!strcmp(net::typedSSID,"qu4y N")); shoot("keys-typed");
    low(3); assert(net::passwordStep); touch(12,14); assert(page==Page::Network); toHome();

    // Joining from the survey, and what is said when it fails.
    AccessPoint ap{}; snprintf(ap.name,sizeof(ap.name),"Nile"); ap.security=WIFI_AUTH_WPA2_PSK; ap.channel=40;
    auto dropped=[](int reason) { arduino_event_info_t e{}; e.wifi_sta_disconnected.reason=reason; WiFi.told(ARDUINO_EVENT_WIFI_STA_DISCONNECTED,e); };
    auto join=[&] { net::joinAp(ap); assert(page==Page::Keyboard && net::passwordStep && !strcmp(net::typedSSID,"Nile")); strcpy(net::typedPass,"papyrus1"); run(100); shoot("join-password"); low(3); assert(page==Page::Join); };
    bluetooth=false; count=0;
    join(); dropped(8); run(500); assert(!net::joinTries);           // that was this side
    dropped(15); run(500); assert(page==Page::Join); shoot("join-again"); dropped(15); dropped(15); run(7000);
    assert(page==Page::Network && strstr(net::note.c_str(),"password") && strstr(net::note.c_str(),"(15)")); pagesOf("join-password-wrong"); toHome();
    count=1; aps[0]=ap; join(); assert(!net::joinTries && net::joinOnly5); dropped(201); run(31000);
    assert(page==Page::Network && strstr(net::note.c_str(),"5 GHz")); toHome();
    aps[0].channel=6; join(); assert(!net::joinOnly5); WiFi.told(ARDUINO_EVENT_WIFI_STA_CONNECTED,{}); run(31000);
    assert(page==Page::Network && strstr(net::note.c_str(),"IP address")); toHome();
    WiFi.STA.asks=0; join(); WiFi.link=0; run(12000); assert(WiFi.STA.asks==2 && page==Page::Join);    // silence: asked once more
    run(20000); assert(WiFi.STA.asks==2 && strstr(net::note.c_str(),"No answer") && !net::joinPass[0]); toHome();
    WiFi.STA.refuse=true; join(); run(4000); assert(page==Page::Network && strstr(net::note.c_str(),"did not start")); toHome(); WiFi.STA.refuse=false;
    snprintf(ap.name,sizeof(ap.name),"[Hidden]"); net::joinAp(ap); assert(page==Page::Keyboard && !net::passwordStep && !net::typedSSID[0]);
    touch(12,14); toHome(); count=0;

    // A scanner that lets a survey down: its link breaks, it goes quiet, or it stops halfway.
    using dualband::Port;
    auto say=[](const char *s) { for (;*s;++s) dualband::feed(dualband::uartLine,*s,Port::Uart); };
    auto survey=[&] { say("HXS1 HELLO T-Dongle-C5 2.7.0 2.4+5\n"); bluetooth=false; scan(); assert(page==Page::Scanning && dualband::active()); };
    survey(); say("HXS1 STEP 15 38\n"); run(200); shoot("survey-step"); dualband::lost(Port::Uart); run(300);
    assert(page==Page::Scanning && !dualband::active()); run(2000); assert(page==Page::List && !failed && strstr(surveyNote,"broke")); shoot("survey-alone"); toHome();
    survey(); run(23000); assert(page==Page::List && !failed && strstr(surveyNote,"No answer")); toHome();
    survey(); { char l[90]; snprintf(l,sizeof(l),"HXS1 BEGIN %u\nHXS1 AP 00:00:00:00:00:01 36 -40 3 41\n",(unsigned)dualband::seq); say(l); }
    dualband::lost(Port::Uart); run(300); assert(page==Page::List && !failed && surveyPart && count==1 && aps[0].channel==36); shoot("survey-part"); toHome(); count=0;

    // Pairing a wireless scanner: none near, one found, linked, forgotten.
    namespace da=dualband::air;
    auto link=[&] { toHome(); while (darkwatch::carousel::place(darkwatch::carousel::at).tool!=Tool::Settings) push(pocket::Next);
        run(400); touch(160,80); assert(page==Page::Settings); nextPage(); shoot(da::paired()?"settings-linked":"settings-none"); touch(240,70); assert(page==Page::Pair && da::looking); };
    link(); run(600); pagesOf("pair-none");
    da::Seen s{}; for (int i=0;i<6;++i) s.who.mac[i]=0x21+i; strcpy(s.who.name,"C5-Zero"); s.rssi=-52; s.at=millis(); da::heard.put(s);
    run(900); assert(da::count==1); pagesOf("pair-found"); s.at=millis(); da::heard.put(s);
    touch(160,80); assert(deck::leafNow()==1); touch(160,60); assert(da::paired()==1 && !strcmp(da::slots[0].who.name,"C5-Zero") && page==Page::Pair);
    auto hears=[](const char *l) { for (;*l;++l) dualband::feed(da::slots[0].line,*l,Port::Air); };
    const char *hello="HXS1 HELLO ESP32-C5-DevKitC-1 2.10.0 2.4+5 modes names cams wave fpv share\n";
    da::slots[0].link=da::Link::Trying; run(900); pagesOf("pair-trying"); da::slots[0].tries=3; da::slots[0].where=char(66); da::slots[0].code=13; da::slots[0].lasted=10000; run(900); nextPage(); shoot("pair-code"); prevPage();
    da::slots[0].link=da::Link::Up; da::slots[0].rssi=-58; hears(hello); run(900); assert(dualband::present()); pagesOf("pair-linked");
    link(); toHome(); assert(!da::looking);
    bluetooth=false; hears(hello); scan(); assert(page==Page::Scanning); hears("HXS1 STEP 15 38\n"); run(200); shoot("survey-air");
    { char l[90]; snprintf(l,sizeof(l),"HXS1 BEGIN %u\nHXS1 AP 00:00:00:00:00:01 36 -40 3 41\nHXS1 END %u\n",(unsigned)dualband::seq,(unsigned)dualband::seq); hears(l); }
    run(300); assert(page==Page::List && !failed && count==1 && aps[0].channel==36); toHome(); count=0;
    assert(!tools::drone::ownFar());                                   // long range would end the link
    link(); da::slots[0].link=da::Link::Up; run(600); nextPage(); touch(160,60); run(600); assert(da::paired()==1); shoot("pair-forget"); touch(160,60); assert(!da::paired()); toHome();
    dualband::lost(Port::Air);
    // Two and three of them: Signal Finder keeps its own picture here.
    for (int n=2;n<=3;++n) {
        auto all=[&] { for (int i=0;i<n;++i) { auto &o=da::slots[i]; o.who.mac[0]=i; snprintf(o.who.name,sizeof(o.who.name),"C5 %d",i+1); o.paired=true; o.link=da::Link::Up;
            for (const char *l=hello;*l;++l) dualband::feed(o.line,*l,dualband::airPort(i)); } };
        all(); assert(dualband::team()==n);
        if (n==3) { link(); pagesOf("pair-three"); toHome(); }
        bluetooth=false; count=1; aps[0]={}; snprintf(aps[0].name,sizeof(aps[0].name),"Nile"); snprintf(aps[0].address,sizeof(aps[0].address),"02:00:00:00:00:01"); aps[0].channel=36; aps[0].security=WIFI_AUTH_WPA2_PSK; focus=0;
        tools::findSelected(); assert(page==Page::Finder);
        for (int k=0;k<12;++k) { all(); for (int i=0;i<n;++i) { const auto t="HXS1 TRK "+std::to_string(-50-9*i)+"\n"; for (char c:t) dualband::feed(da::slots[i].line,c,dualband::airPort(i)); } run(400); }
        pagesOf("finding-with-"+std::to_string(n)); toHome(); count=0;
    }
    for (int i=0;i<da::Slots;++i) { da::slots[i].paired=false; da::slots[i].link=da::Link::Off; dualband::lost(dualband::airPort(i)); }

    // Auto-check: turn it on after joining, and it asks from the menu.
    snprintf(ap.name,sizeof(ap.name),"Nile"); join(); WiFi.link=WL_CONNECTED; WiFi.ip=1; run(200); assert(page==Page::Lan);
    settingsScreen(); run(50); updater::open(); run(300); pagesOf("auto-off");
    updater::tap(updater::ButtonWide); run(300); assert(updater::automatic()); pagesOf("auto-on");
    updater::Login kept{}; assert(updater::stored(kept) && !strcmp(kept.name,"Nile") && !strcmp(kept.pass,"papyrus1"));
    toHome(); run(300); assert(ota::state==ota::State::Checking);
    ota::state=ota::State::Current; run(100); assert(ota::state==ota::State::Idle && WiFi.link);
    WiFi.link=0; WiFi.STA.asks=0; updater::quiet::soon(); run(200); assert(WiFi.STA.asks==1 && page==Page::Home);
    WiFi.link=WL_CONNECTED; run(100); assert(ota::state==ota::State::Checking);
    ota::release={}; snprintf(ota::release.version,sizeof(ota::release.version),"9.9.9"); ota::state=ota::State::Available;
    run(100); assert(!WiFi.link && darkwatch::fx::fresh && !net::joinName[0]);
    while (darkwatch::carousel::place(darkwatch::carousel::at).tool!=Tool::Settings) push(pocket::Next);
    run(400); shoot("home-update"); touch(160,80); assert(page==Page::Update);
    // The stored login joins from here, and the offer is still there after it.
    updater::tap(0); run(100); assert(page==Page::Join); WiFi.link=WL_CONNECTED; run(300);
    assert(page==Page::Update && ota::state==ota::State::Available);
    updater::tap(updater::ButtonWide); assert(!updater::automatic());
    // Opening a tool in the middle of a check frees the radio.
    ota::state=ota::State::Idle; updater::tap(updater::ButtonWide); WiFi.link=0; toHome(); run(200);
    assert(updater::quiet::step==updater::quiet::Step::Join);
    openTool(Tool::Wifi); assert(!updater::quiet::busy() && page==Page::Scanning); run(2500); toHome();
    prefs.remove(updater::LoginKey); updater::reread=true; WiFi.ip=0;

    // Updating.
    tools::setDemo(true); WiFi.link=WL_CONNECTED;
    settingsScreen(); run(50); updater::open(); run(300); pagesOf("update");
    ota::release={}; snprintf(ota::release.version,sizeof(ota::release.version),"9.9.9"); ota::state=ota::State::Available; run(300); shoot("update-new");
    ota::state=ota::State::Installing; ota::percent=62; run(600); shoot("update-run"); ota::state=ota::State::Idle;
    ota::tell({ota::Trail::Mark,ota::Stage::Download,37},"crash",ota::lastTry); updater::open(); run(300); shoot("update-crashed"); ota::lastTry=ota::Last{}; toHome();

    // The two buttons alone: open a tool, step through a list, choose, go home.
    while (darkwatch::carousel::place(darkwatch::carousel::at).tool!=Tool::Wifi) push(pocket::Next);
    push(pocket::Ok); run(3000); assert(page==Page::List && deck::ring<0);
    push(pocket::Next); assert(deck::ring==0); push(pocket::Next); assert(deck::ring==1); shoot("ring");
    push(pocket::Next); assert(deck::leafNow()==1 && deck::ring<0); push(pocket::Next,700); assert(deck::leafNow()==0);
    push(pocket::Next); push(pocket::Ok); assert(page==Page::Detail);
    push(pocket::Ok,700); assert(page==Page::List); push(pocket::Ok,700); assert(page==Page::Home);

    // An alarm, the screen resting, waking by touch without choosing, and turning over.
    pocket::alarm(); run(230); assert(panel.ringing); shoot("alarm",false); run(5000); assert(!panel.ringing);
    run(100000); assert(pocket::dark()); touch(160,80); assert(page==Page::Home && !pocket::dark()); run(300);
    fake::tilt[0]=16000; run(1500); assert(pocket::turned); int now=darkwatch::carousel::at; fake::finger=true; at(300,90); run(60); fake::finger=false; run(110); shoot("sliding",false); run(400); assert(darkwatch::carousel::at==now+1);
    fake::tilt[0]=-16000; run(1500); assert(!pocket::turned);
    // Motion off still shows every screen.
    darkwatch::rain::enabled=false; for (auto &a:all) { openTile(a.t); run(4000); shoot(std::string("still-")+a.n); } toHome(); run(6000);
    assert(pocket::charge(4200)==100 && pocket::charge(3000)==0 && pocket::charge(3820)==50);
    printf("%d screens ok\n",shots);
}
