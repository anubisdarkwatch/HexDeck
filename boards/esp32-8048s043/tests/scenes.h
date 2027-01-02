// Fills each 2.0 tool with sample data and draws it. shoot(name) saves a frame.
#pragma once
#include <functional>
static void sentence(const char *body) {
    uint8_t sum=0; for (auto p=body;*p;++p) sum^=*p;
    char s[96]; snprintf(s,sizeof(s),"$%s*%02X",body,sum);
    assert(arsenal::nmea(live::gps,s,clockMs));
}
#ifdef HEXDECK_INK
constexpr bool Moves=false;      // e-paper boards never animate
#else
constexpr bool Moves=true;
#endif
static void scenes(std::function<void(const char*)> shoot) {
    darkwatch::rain::enabled=Moves;
    auto run=[&](uint32_t ms) { for (uint32_t end=clockMs+ms;clockMs<end;clockMs+=35) tools::tick(clockMs);
        // The top and bottom of a picture are drawn in turn: end on a whole one.
        if (!(fx::frame&1)) { tools::tick(clockMs); clockMs+=35; } };
    clockMs=1000000;

    // Without data or a C5 every screen explains itself.
    tools::finder::open(); run(2000); shoot("finder-empty");
    tools::tracker::open(); run(2000); shoot("tracker-empty");
    tools::drone::open(); run(2000); shoot("drone-empty");
    tools::deauth::open(); run(2500); shoot("deauth-noc5");
    tools::zigbee::open(); run(2000); shoot("zigbee-noc5");
    tools::gps::open(); run(2000); shoot("gps-empty");

    auto renewed=[&] { char s[]="HXS1 HELLO XIAO-ESP32C5 2.3.0 2.4+5 modes names cams"; dualband::handle(s,dualband::Port::Uart); };
    auto hello=[&] { char s[]="HXS1 HELLO XIAO-ESP32C5 2.0.0 2.4+5 modes"; dualband::handle(s,dualband::Port::Uart); };
    // Signal Finder closing in on a network
    tools::finder::target("HomeNet","A4:2B:B0:11:22:33",false,false,40,-78);
    for (int i=0;i<150;++i) {
        hello();
        char s[24]; snprintf(s,sizeof(s),"HXS1 TRK %d",-80+i/4+(i*7)%5); dualband::handle(s,dualband::Port::Uart);
        run(200);
    }
    shoot("finder");
    assert(!strncmp(dualband::mode,"TRACK A4:2B",11));
#ifdef HEXDECK_TONE
    // Off until asked for, then faster and higher the nearer it is, and silent
    // when the signal, the switch or the screen goes.
    {
        auto at=[&](int rssi,unsigned &hz) {
            for (int i=0;i<20;++i) { tools::finder::sample(rssi,clockMs); run(200); }
            const unsigned before=tones;
            for (int i=0;i<20;++i) { tools::finder::sample(rssi,clockMs); run(200); }
            hz=toneHz; return tones-before;
        };
        unsigned low=0, high=0;
        assert(!tones); tools::tap(530,450); assert(page==Page::Finder && tools::finder::sound);
        const unsigned far=at(-88,low), near=at(-45,high);
        printf("finder beeps in 4 s: %u at %u Hz far, %u at %u Hz near\n",far,low,near,high);
        assert(far>=3 && far<=8 && near>=16 && near<=45 && high>low*2);
        shoot("finder-sound");
        run(4000); unsigned n=tones; run(4000); assert(tones==n);              // not heard any more
        at(-60,low); n=tones; const unsigned ends=toneEnds;
        tools::tap(530,450); assert(!tools::finder::sound && toneEnds==ends+1); at(-60,low); assert(tones==n);
        tools::tap(530,450); at(-60,low); tools::finder::open(); assert(toneEnds==ends+2 && tools::finder::sound);
        tools::tap(530,450);
    }
#endif

    // Trackers, one of them close for twelve minutes
    tools::tracker::open(); run(400);
    auto tag=[&](int k,int rssi,std::initializer_list<int> bytes) {
        live::Advert a{}; for (int i=0;i<6;++i) a.mac[i]=0xC0+k*29+i*17; a.random=true; a.rssi=rssi;
        for (int b:bytes) a.payload[a.length++]=b;
        if (bytes.size()>6) a.length=31;
        live::offer(a);
    };
    for (int t=0;t<140;++t) {
        tag(1,-52-t%3,{0x1E,0xFF,0x4C,0x00,0x12,0x19,0x10});
        if (t>90) tag(2,-71,{0x04,0x16,0xED,0xFE,0x02});
        if (t>120) { tag(3,-84,{0x04,0x16,0x5A,0xFD,0x12}); tag(4,-90,{0x04,0x16,0xAA,0xFE,0x41}); tag(5,-66,{0x1E,0xFF,0x4C,0x00,0x12,0x19,0x20}); }
        clockMs+=5000; run(120);
    }
    run(1500); assert(tools::tracker::count==5); shoot("tracker");

    // GPS sky
    auto sky=[&] {
        sentence("GNRMC,101500.00,A,5130.0000,N,00007.5000,W,002.4,084.4,221226,,,A");
        sentence("GNGGA,101500,5130.0000,N,00007.5000,W,1,11,0.9,35.0,M,46.9,M,,");
        sentence("GPGSV,3,1,11,01,40,083,46,02,17,308,41,12,07,344,18,14,62,228,45");
        sentence("GPGSV,3,2,11,15,28,140,39,17,75,040,48,19,12,190,,22,33,265,33");
        sentence("GAGSV,1,1,03,31,55,120,44,33,21,020,28,36,48,310,36");
    };
    sky(); tools::gps::open(); for (int i=0;i<6;++i) { sky(); run(500); } shoot("gps");

    // Drones with position, over Wi-Fi and Bluetooth
    tools::drone::open(); run(400);
    auto put32=[](uint8_t *p,int32_t v) { for (int i=0;i<4;++i) p[i]=uint32_t(v)>>(8*i); };
    for (int t=0;t<8;++t) {
        hello(); sky();
        for (int k=0;k<3;++k) {
            live::Rid r{}; for (int i=0;i<6;++i) r.mac[i]=k*40+i*13+2; r.rssi=-58-k*11; r.link=k==1?live::LongRange:live::Wifi;
            r.message[0]=0x02; r.message[1]=0x12; snprintf(reinterpret_cast<char*>(r.message+2),21,"1581F5FH%dC00%d",k+3,k*37+201);
            live::rids.put(r);
            if (k<2) {
                memset(r.message,0,25); r.message[0]=0x12; r.message[1]=0x20; r.message[2]=90; r.message[3]=48;
                put32(r.message+5,515000000+k*90000-30000); put32(r.message+9,-1250000+k*140000-60000);
                int h=2*(1000+82-k*40); r.message[17]=h; r.message[18]=h>>8; live::rids.put(r);
            }
        }
        run(400);
    }
    assert(tools::drone::count==3 && !strcmp(dualband::mode,"RID")); shoot("drone");
    tools::drone::turn(); run(600); shoot("drone-position");
    {   // One reports an emergency: it goes to the top, in ruby.
        live::Rid r{}; for (int i=0;i<6;++i) r.mac[i]=40+i*13+2;
        r.rssi=-69; r.message[0]=0x32; memcpy(r.message+2,"Motor out, landing",18); live::rids.put(r);
        memset(r.message,0,25); r.message[0]=0x12; r.message[1]=0x30; r.message[3]=8; put32(r.message+5,515060000); put32(r.message+9,-1170000); live::rids.put(r);
        run(900); assert(tools::drone::list[tools::drone::order[0]].emergency && tools::drone::order[1]==0); shoot("drone-sos");
        tools::drone::turn(); tools::drone::turn(); run(600); shoot("drone-message");
        tools::drone::turn(); assert(!tools::drone::view);
        renewed(); run(200); assert(!strcmp(dualband::mode,"RIDL"));
        // The same drone from another address is still one drone, with all it said.
        for (auto &b:r.mac) b^=0x55;
        memset(r.message,0,25); r.message[0]=0x02; r.message[1]=0x12; snprintf(reinterpret_cast<char*>(r.message+2),21,"1581F5FH4C00238"); live::rids.put(r);
        run(200); assert(tools::drone::count==3 && tools::drone::list[tools::drone::order[0]].text[0]);
        // With a radio module the C5 stays on Wi-Fi and the module listens far.
        auto module=[&]{ dualband::helperAt=clockMs; dualband::helperMesh=dualband::helperFar=true; };
        module(); renewed(); run(200); assert(!strcmp(dualband::mode,"RID") && !strcmp(dualband::assist,"RIDL"));
        tools::zigbee::open(); assert(!dualband::assist[0]);
        module(); renewed(); run(200); assert(!dualband::mode[0] && !strcmp(dualband::assist,"ZIGBEE"));
        dualband::heardAt=0; module(); run(200); assert(dualband::canMesh() && !dualband::canListen());
        tools::stop(); dualband::helperAt=0;
    }

    // Eight made-up drones from one spot
    dualband::heardAt=0; live::gps={}; tools::drone::open(); run(400);
    for (int t=0;t<6;++t) {
        for (int k=0;k<8;++k) {
            live::Rid r{}; for (int i=0;i<6;++i) r.mac[i]=k*31+i*7; r.rssi=-48-(k+t)%3; r.link=live::Wifi;
            r.message[0]=0x02; r.message[1]=0x12; if (k%3) { snprintf(reinterpret_cast<char*>(r.message+2),21,"FAKE%d%d",k,k*7919); live::rids.put(r); }
            memset(r.message,0,25); r.message[0]=0x12; r.message[1]=0x10; live::rids.put(r);
            run(70);
        }
    }
    run(900); assert(tools::drone::count==8 && tools::drone::alike==8 && tools::warnings==1); shoot("drone-spoof");
    for (int i=0;i<8;++i) assert(tools::drone::list[i].mac[0]==i*31);       // the order they came in

    // One of them reports an emergency: first in the list, and still doubted
    { live::Rid r{}; for (int i=0;i<6;++i) r.mac[i]=5*31+i*7; r.rssi=-48; r.link=live::Wifi; r.message[0]=0x12; r.message[1]=0x30; live::rids.put(r); }
    run(900); assert(tools::drone::list[tools::drone::order[0]].emergency && tools::drone::list[5].spoof && tools::warnings==2); shoot("drone-spoof-sos");

    // Crowd Alarm: nobody, a street, a flood of popups, and after it
    tools::crowd::open(); run(2500); shoot("crowd-empty");
    auto passer=[&](uint32_t who,int rssi,bool asks) {
        live::Advert a{}; uint32_t m[2]={fx::scramble(who),fx::scramble(who+5000)}; memcpy(a.mac,m,6); a.random=true; a.rssi=rssi;
        const uint8_t bytes[]={2,1,6,7,0xFF,0x4C,0,0x0F,5,0xC1,3};
        a.length=asks?11:3; memcpy(a.payload,bytes,a.length);
        live::offer(a);
    };
    int step=0;
    auto street=[&](int steps,bool flood) {
        for (int e=step+steps;step<e;++step) {
            for (int k=0;k<4;++k) passer((step*4+k)%26,-45-int(fx::scramble((step*4+k)%26)%50),false);
            if (step%20==0) passer(100+step,-50-step%40,false);
            if (flood) passer(9000+step,-48-step%4,true);
            run(200);
        }
    };
    tools::crowd::open(); run(400); street(10,false); shoot("crowd-learning"); street(60,false);
    assert(!tools::crowd::here.level && tools::crowd::here.count>25 && !tools::warnings); shoot("crowd-quiet");
    street(45,true); assert(tools::crowd::here.level==2 && tools::warnings==1); run(300); shoot("crowd");
    street(70,false); assert(!tools::crowd::here.level && tools::crowd::alarmAt && !tools::warnings); shoot("crowd-after");
    tools::tap(100,440); assert(!tools::crowd::here.count && !tools::crowd::alarmAt); tools::stop();

    // Camera finder: nothing, then sure and unsure signs
    dualband::heardAt=0; tools::cams::open(); run(2500); shoot("camera-empty");
    auto spot=[&](arsenal::Sign s,int channel,int rssi,int k) {
        live::Spotted e{}; for (int i=0;i<6;++i) e.mac[i]=k*41+i*7; e.sign=s; e.channel=channel; e.rssi=rssi; live::spots.put(e);
    };
    for (int t=0;t<12;++t) {
        renewed();
        spot(arsenal::Sign::Search,1,-50,1); spot(arsenal::Sign::Pattern,6,-61,2); spot(arsenal::Sign::Battery,0,-74,3); spot(arsenal::Sign::Search,11,-88,4);
        run(300);
    }
    assert(!strcmp(dualband::mode,"CAMS") && tools::cams::count==4 && tools::cams::list[tools::cams::order[0]].s.sign==arsenal::Sign::Pattern); shoot("camera");
    spot(arsenal::Sign::Search,6,-61,2); run(200); assert(tools::cams::info(tools::cams::list[1]).likely);
    for (int k=5;k<30;++k) { spot(arsenal::Sign::Search,6,-70,k); run(40); }
    assert(tools::cams::count==tools::cams::Max); int sure=0; for (auto &c:tools::cams::list) sure+=tools::cams::info(c).likely; assert(sure==2);
    run(600); tools::tap(600,120); assert(page==Page::Finder && !tools::finder::isBle && tools::finder::client && tools::finder::channel==6);
    renewed(); run(400); assert(!strncmp(dualband::mode,"TRACK ",6));

    // Gadget Finder: nothing, glasses that may be something else, and a Flipper Zero
    dualband::heardAt=0; tools::gadgets::open(); run(2500); shoot("gadget-empty");
    auto gadget=[&](int k,int rssi,std::initializer_list<int> bytes) {
        live::Advert a{}; for (int i=0;i<6;++i) a.mac[i]=0xC0+k*31+i*17; a.random=true; a.rssi=rssi;
        for (int b:bytes) a.payload[a.length++]=b;
        live::offer(a);
    };
    for (int t=0;t<6;++t) { gadget(1,-48,{2,1,6,5,0xFF,0xAB,0x01,2,1}); gadget(5,-60,{2,1,6}); run(300); }
    assert(tools::gadgets::count==1 && !tools::warnings); shoot("gadget-maybe");
    for (int t=0;t<6;++t) { gadget(2,-63,{2,1,6,3,3,0x82,0x30}); gadget(3,-71,{2,1,6,5,0xFF,0x53,0x0D,1,2}); gadget(4,-82,{3,0xFF,0xC2,0x03}); run(300); }
    assert(tools::gadgets::count==4 && tools::warnings==2 && tools::gadgets::list[0].what==arsenal::Gadget::Flipper); shoot("gadget");
    clockMs+=200000; run(600); shoot("gadget-later"); assert(tools::gadgets::count==4);
    for (int k=5;k<30;++k) gadget(k,-70,{3,3,0x5F,0xFD}),run(40);
    assert(tools::gadgets::count==tools::gadgets::Max); { int sure=0; for (auto &g:tools::gadgets::list) sure+=tools::gadgets::info(g).likely; assert(sure==2); }
    run(600); tools::tap(600,120); assert(page==Page::Finder && tools::finder::isBle);

    // A Pwnagotchi calls over Wi-Fi, and its address is no Bluetooth one.
    auto thing=[&](arsenal::Thing t,int channel,int rssi,std::initializer_list<int> mac) { live::Found f{}; int i=0; for (int b:mac) f.mac[i++]=b; f.rssi=rssi; f.channel=channel; f.thing=t; live::finds.put(f); };
    tools::gadgets::open(); run(400); gadget(4,-82,{3,0xFF,0xC2,0x03});
    thing(arsenal::Thing::Camera,6,-40,{0xEC,0x71,0xDB,1,2,3}); thing(arsenal::Thing::Pwnagotchi,11,-66,{0xDE,0xAD,0xBE,0xEF,0xDE,0xAD}); run(600);
    assert(tools::gadgets::count==2 && tools::warnings==1 && tools::gadgets::list[0].what==arsenal::Gadget::Pwnagotchi); shoot("gadget-pwn");
    tools::tap(600,120); assert(page==Page::Finder && !tools::finder::isBle && tools::finder::channel==11);

    // Room Check: an empty room without a radio for Wi-Fi, then a room with much in it
    { using arsenal::Thing;
    dualband::heardAt=0; tools::room::open(); run(2500); shoot("room-empty"); assert(tools::room::walking);
    run(tools::room::Walk); assert(!tools::room::walking && !tools::room::count && !tools::warnings); shoot("room-none");
    tools::room::start(); run(400);
    for (int t=0;t<400;++t) {
        char now[]="HXS1 HELLO XIAO-ESP32C5 2.12.0 2.4+5 modes names cams wave fpv share room"; dualband::handle(now,dualband::Port::Uart);
        if (t%4==0) { thing(Thing::MaybeCamera,11,-44,{0x10,0x5A,0x17,1,2,3}); gadget(8,-52,{2,1,6,5,0xFF,0xAB,0x01,2,1}); }
        if (t%5==0) { thing(Thing::Camera,6,t==150?-51:-72,{0xEC,0x71,0xDB,1,2,3}); gadget(9,-60,{5,0xFF,0xA7,0x05,1,2}); }
        if (t%7==0) { gadget(7,-77,{4,0x16,0x5A,0xFD,0x15}); gadget(5,-60,{2,1,6}); gadget(6,-80,{5,0xFF,0xB2,0x0F,1,2}); }
        run(300);
        if (t==100) { shoot("room-walk"); assert(!strcmp(dualband::mode,"ROOM")); }
    }
    run(900); assert(!tools::room::walking && !tools::room::half() && tools::room::count==6 && tools::warnings==2); shoot("room");
    auto &l=tools::room::list;
    assert(l[0].thing==Thing::Camera && std::lround(l[0].level)==-51 && !strcmp(arsenal::brands[l[0].brand].name,"Reolink") && l[1].thing==Thing::Recorder && l[2].thing==Thing::Speaker && l[5].thing==Thing::MaybeGlasses);
    tools::tap(600,120); assert(page==Page::Finder && !tools::finder::isBle && tools::finder::channel==6);
    tools::room::open(); run(600); assert(!tools::room::walking && tools::room::count==6);      // the list is still there
    tools::tap(100,440); assert(tools::room::walking && !tools::room::count);
    for (int k=0;k<40;++k) { thing(Thing::MaybeCamera,1,-90+k,{0x10,0x5A,0x17,1,2,k}); run(40); }
    thing(Thing::Camera,1,-80,{0xEC,0x71,0xDB,1,2,3}); run(700);
    assert(tools::room::count==tools::room::Max && l[0].thing==Thing::Camera && l[1].mac[5]==39);
    // More than one page: a third control turns them on every screen
    if (!tools::Tiny) {
        const int pages=(tools::room::Max+tools::Cards-1)/tools::Cards; shoot("room-pages"); assert(tools::leafing);
        tools::tap(420,440); run(700); assert(tools::offset==tools::Cards && page==Page::Room); shoot("room-page2");
        for (int i=1;i<pages;++i) { tools::tap(420,440); run(700); } assert(!tools::offset);
    }
    tools::room::start(); run(400); thing(Thing::Camera,1,-98,{0x00,0xB4,0x63,1,2,3}); run(700);
    assert(tools::room::count==1 && !tools::warnings && tools::leafing==tools::Large); shoot("room-far"); tools::stop(); }

    // A burst of deauths heard by the C5
    snprintf(aps[0].name,33,"HomeNet"); snprintf(aps[0].address,18,"AA:BB:CC:00:11:22"); count=1;
    tools::deauth::open();
    for (int t=0;t<90;++t) {
        hello();
        char s[96]; int n=t%31==9?4:t>68&&t<80?9:0;
        snprintf(s,sizeof(s),"HXS1 STAT %d 41 %d",t%2?36:6,n); dualband::handle(s,dualband::Port::Uart);
        if (n) { snprintf(s,sizeof(s),"HXS1 DEAUTH 36 -%d D aa:bb:cc:00:11:22 aa:bb:cc:00:11:22 %s 7",40+t%9,t%3?"ff:ff:ff:ff:ff:ff":"02:11:22:33:44:55"); dualband::handle(s,dualband::Port::Uart); }
        run(500);
        if (t==30) shoot("deauth-quiet");
    }
    shoot("deauth");
    // The other three attacks, and a real change of channel
    tools::deauth::open();
    auto trick=[&](const char *what) { hello(); char s[96]; snprintf(s,sizeof(s),"HXS1 STAT 6 41 0"); dualband::handle(s,dualband::Port::Uart); snprintf(s,sizeof(s),"HXS1 TRICK %s",what); dualband::handle(s,dualband::Port::Uart); run(600); };
    trick("4 36 -61 a4:2b:b0:44:55:66 149"); run(600); assert(!tools::warnings && !strcmp(tools::deauth::word,"ALL QUIET")); shoot("deauth-move");
    trick("1 6 -47 aa:bb:cc:00:11:22 220"); run(600); assert(tools::warnings==1 && !strcmp(tools::deauth::word,"LOGIN FLOOD"));
    trick("1 6 -47 aa:bb:cc:00:11:22 410"); assert(tools::deauth::logged==2);
    trick("2 6 -47 aa:bb:cc:00:11:22 11"); trick("3 6 -49 aa:bb:cc:00:11:22 65535"); run(600); assert(tools::deauth::logged==3 && !strcmp(tools::deauth::word,"FAKE ORDERS")); shoot("deauth-orders");
    for (int i=0;i<40;++i) { hello(); char s[]="HXS1 STAT 6 41 0"; dualband::handle(s,dualband::Port::Uart); run(450); }
    assert(!tools::warnings && !strcmp(tools::deauth::word,"ALL QUIET"));

    // Zigbee and Thread
    tools::zigbee::open();
    for (int t=0;t<200;++t) {
        hello(); char s[64]; int i=t%16;
        snprintf(s,sizeof(s),"HXS1 ZB %d %d -%d",11+i,(i==4||i==9)?7:i==14?2:0,i==4?48:i==9?57:i==14?70:88-(i*37)%19); dualband::handle(s,dualband::Port::Uart);
        if (i==4) { snprintf(s,sizeof(s),"HXS1 ZN 1a62 15 %x -58 Z",t); dualband::handle(s,dualband::Port::Uart); }
        if (i==9) { snprintf(s,sizeof(s),"HXS1 ZN f00d 20 %x -66 T",t&3); dualband::handle(s,dualband::Port::Uart); }
        if (i==14) { char z[]="HXS1 ZN 8c11 25 0 -81 Z"; dualband::handle(z,dualband::Port::Uart); }
        run(100);
    }
    assert(tools::zigbee::count==3); shoot("zigbee");

    // Spectrum: no scanner, an old one, no samples, then sweeps that can be held
    dualband::heardAt=0; tools::spectrum::five=false; tools::spectrum::open(); run(1500); shoot("spectrum-noc5");
    auto waving=[&] { char s[]="HXS1 HELLO T-Dongle-C5 2.8.0 2.4+5 modes names cams wave"; dualband::handle(s,dualband::Port::Uart); };
    renewed(); run(600); assert(!dualband::mode[0]);
    waving(); run(200); assert(!strcmp(dualband::mode,"WAVE"));
    { char s[]="HXS1 WVERR 3"; dualband::handle(s,dualband::Port::Uart); run(700); shoot("spectrum-fault"); }
    auto swept=[&](char band,int hump) {
        char s[128]; int n=snprintf(s,sizeof(s),"HXS1 WV %c 40 ",band);
        for (int i=0;i<100;++i) s[n+i]=char('0'+std::clamp(48-(i-hump)*(i-hump)/6,9+(i*7+int(clockMs/200))%4,63));
        s[n+100]=0; dualband::handle(s,dualband::Port::Uart);
    };
    for (int t=0;t<20;++t) { waving(); swept('2',44); swept('5',10); run(200); }
    assert(tools::spectrum::kept==20 && tools::spectrum::busiest()==6);
    // Bursts on channel 11 count for more than a taller spike on channel 1 and steady noise on 1 to 7.
    tools::spectrum::open(); waving(); run(200);
    for (int k=0;k<90;++k) {
        char s[130]; int n=snprintf(s,sizeof(s),"HXS1 WV 2 40 ");
        for (int i=0;i<100;++i) s[n++]=char('0'+(k%3==0 && i==6?60:k%3 && i>=63 && i<87?26:i<55?22+(i+k)%3:8));
        s[n]=0; dualband::handle(s,dualband::Port::Uart); tools::spectrum::listen(millis());
    }
    assert(tools::spectrum::busiest()==11);
    { const int had=tools::spectrum::kept; tools::tap(400,440); swept('2',44); run(200); assert(tools::spectrum::held && tools::spectrum::kept==had); }
    tools::tap(400,440); tools::tap(100,440); waving(); run(200); assert(!strcmp(dualband::mode,"WAVE5") && !tools::spectrum::kept && !tools::spectrum::held);
    tools::stop(); assert(!tools::spectrum::past && !dualband::mode[0]);

    // FPV video: no scanner, one that cannot do it, a quiet band, then a drone and something unsure
    dualband::heardAt=0; tools::fpv::open(); run(1500); shoot("fpv-noc5");
    waving(); run(600); assert(!dualband::mode[0]); shoot("fpv-old");
    auto seeing=[&] { char s[]="HXS1 HELLO T-Dongle-C5 2.8.0 2.4+5 modes names cams wave fpv"; dualband::handle(s,dualband::Port::Uart); };
    seeing(); run(200); assert(!strcmp(dualband::mode,"FPV"));
    auto video=[&](int drone,int other) {
        char s[128]; int n=snprintf(s,sizeof(s),"HXS1 WV V 40 ");
        for (int i=0;i<100;++i) s[n++]=char('0'+(i>=80?0:std::max({6+(i*7+int(clockMs/200))%5,drone?8+drone-6*std::max(0,abs(i-61)-3):0,other?8+other-6*std::max(0,abs(i-33)-2):0})));
        s[n]=0; dualband::handle(s,dualband::Port::Uart);
        if (drone) { snprintf(s,sizeof(s),"HXS1 FPV %d %d 2 525",5805+int(clockMs/200)%3,drone); dualband::handle(s,dualband::Port::Uart); }
        if (other) { snprintf(s,sizeof(s),"HXS1 FPV 5665 %d 1 0",other); dualband::handle(s,dualband::Port::Uart); }
        run(400);
    };
    for (int t=0;t<8;++t) { seeing(); video(0,0); } assert(tools::fpv::swept && !tools::fpv::count); shoot("fpv-quiet");
    for (int t=0;t<4;++t) { seeing(); video(0,14); } assert(tools::fpv::count==1 && !tools::warnings); shoot("fpv-possible");
    for (int t=0;t<12;++t) { seeing(); video(36,14); } assert(tools::fpv::count==2 && tools::warnings==1 && tools::fpv::list[0].v.lines==525); shoot("fpv");
    { char s[]="HXS1 FPV 9999 20 2 525"; dualband::handle(s,dualband::Port::Uart); char u[]="HXS1 FPV 5800 20"; dualband::handle(u,dualband::Port::Uart); run(200); assert(tools::fpv::count==2); }
    for (int t=0;t<45;++t) { seeing(); video(0,14); } assert(tools::fpv::count==2 && !tools::fpv::list[0].v.sure && tools::fpv::list[1].v.sure); shoot("fpv-gone");
    tools::tap(100,440); assert(!tools::fpv::count); tools::stop(); assert(!dualband::mode[0]);

    // Security grades, with a copy-cat network
    struct { const char *n; int a; bool w; } nets[]={{"HomeNet",6,false},{"Office Mesh",7,false},{"Cafe Guest",0,false},{"Cafe Guest",3,false},
        {"NETGEAR-5G-ext",3,true},{"Printer",4,false},{"OldRouter",2,false},{"Lab",3,false},{"Upstairs",3,false},{"IoT",3,false},{"Tower",5,false},{"[Hidden]",3,false}};
    count=0; for (auto &x:nets) { auto &a=aps[count]; snprintf(a.name,33,"%s",x.n); a.security=wifi_auth_mode_t(x.a); a.wps=x.w; a.rssi=-40-3*count++; }
    tools::audit::open(); run(2300); assert(tools::audit::copies==2); shoot("security");
    tools::tap(700,450); run(600); assert(tools::offset==tools::Cards);

    // Home Guard: nothing saved, all well, then a stranger, weaker security and WPS
    tools::guard::load(); tools::guard::open(); run(2000); shoot("guard-empty");
    auto ap=[](const char *name,const char *mac,int rssi,int channel,int auth,bool wps=false) {
        AccessPoint a{}; snprintf(a.name,33,"%s",name); snprintf(a.address,18,"%s",mac);
        a.rssi=rssi; a.channel=channel; a.security=wifi_auth_mode_t(auth); a.wps=wps; return a;
    };
    air={ap("HomeNet","F4:F5:0B:11:22:33",-41,6,7),ap("HomeNet","F4:F5:0B:11:22:34",-52,44,6),ap("HomeNet","02:C0:CA:00:00:01",-60,1,0),ap("Cafe","FC:34:97:01:02:03",-70,11,0)};
    count=0; for (auto &a:air) aps[count++]=a;
    assert(!strcmp(tools::guard::verb(aps[0]),"Set home"));
    tools::guard::press(aps[0]);
    assert(tools::guard::home.count==2 && !strcmp(tools::guard::verb(aps[1]),"Guarded") && !strcmp(tools::guard::verb(aps[2]),"Trust it"));
    assert(tools::guard::notice() && prefs.kept["home"].size()==sizeof(ward::Home));
    tools::guard::press(aps[3]); assert(!strcmp(tools::guard::verb(aps[3]),"Replace?") && !strcmp(tools::guard::home.name,"HomeNet"));
    tools::guard::load(); assert(tools::guard::home.count==2);
    dualband::heardAt=0;                       // on the board's own radio
    air.erase(air.begin()+2); WiFi.finds=air.size();
    tools::guard::open(); run(4000); assert(tools::guard::rounds==1 && !tools::guard::alarms()); shoot("guard");
    air.push_back(ap("HomeNet","02:C0:CA:00:00:01",-60,1,0)); air[0].wps=true; air[1].security=wifi_auth_mode_t(3); WiFi.finds=air.size();
    run(13000); assert(tools::guard::rounds==2 && !tools::guard::alarms());      // not on one sighting
    run(4000); assert(tools::guard::rounds==3 && tools::guard::alarms()==3); shoot("guard-alarm");
    tools::tap(300,440); assert(tools::guard::home.name[0]); tools::tap(300,440); assert(!tools::guard::home.name[0]);
    // Fake AP
    tools::fake::open(); run(2500); shoot("fake-noc5");
    auto renew=[&] { char s[]="HXS1 HELLO XIAO-ESP32C5 2.2.0 2.4+5 modes names"; dualband::handle(s,dualband::Port::Uart); };
    hello(); tools::fake::open(); run(2500); shoot("fake-old");
    tools::fake::open();
    auto called=[&](int channel,int rssi,const char *mac,const char *name) {
        char hex[67]="",s[120];
        for (int i=0;name[i];++i) sprintf(hex+2*i,"%02x",uint8_t(name[i]));
        snprintf(s,sizeof(s),"HXS1 NAME %d %d %s %s",channel,rssi,mac,hex); dualband::handle(s,dualband::Port::Uart);
    };
    for (int t=0;t<60;++t) {
        renew();
        auto &d=demo::nets[t%demo::Nets];
        called(d.channel,d.rssi,d.mac,d.name); run(200);
    }
    assert(!strncmp(dualband::mode,"NAMES",5)); shoot("fake-quiet");
    for (auto n:{"Hotel","Airport","Cafe","Lobby","Guest"}) { renew(); called(6,-47,"02:C0:CA:7E:66:6D",n); run(300); }
    run(1200); assert(tools::fake::roster.list[tools::fake::order[0]].most==5); shoot("fake");

    // LAN scan
    snprintf(tools::guard::home.name,33,"HomeNet");
    tools::hosts::open(); arp::found=0; arp::running=true; arp::next=0;
    const int ends[]={1,12,23,42,57,64,101,140,143,188,220,251};
    for (int k=0;k<512;k+=8) {
        for (int e:ends) if (k<256 && e>=k && e<k+8) { uint8_t m[6]={uint8_t(e%3?0xA4:0x3E),0x2B,0xB0,uint8_t(e),0x22,0x33}; arp::add(0xC0A80100|e,m); }
        arp::next=k+8; run(110);
        if (k==200) shoot("lan-running");
    }
    arp::running=false; run(1500); assert(tools::guard::known.count==11 && !tools::guard::newcomers); shoot("lan");
    // A device joins; a tap makes it known.
    auto rescan=[&] { tools::hosts::open(); for (int e:ends) { uint8_t m[6]={uint8_t(e%3?0xA4:0x3E),0x2B,0xB0,uint8_t(e),0x22,0x33}; arp::add(0xC0A80100|e,m); }
        uint8_t m[6]={0xFC,0xF5,0xC4,9,9,9}; arp::add(0xC0A801C8,m); };
    rescan(); run(1500); assert(tools::guard::newcomers==1); shoot("lan-new");
    tools::guard::home.count=1; dualband::heardAt=0; tools::guard::open(); run(4000); shoot("guard-new");
    rescan(); run(1500);
    tools::tap(600,170); run(600); assert(!tools::guard::newcomers && tools::guard::known.count==12);

    // Demo mode runs every tool by itself, ignores the real scanner and saves nothing.
    auto kept=prefs.kept;
    tools::setDemo(true);
    renew(); assert(!dualband::heardAt);
    struct { const char *name; void (*open)(); int ms; } tour[]={{"demo-finder",[]{ focus=2; tools::findSelected(); },14000},
        {"demo-tracker",tools::tracker::open,20000},{"demo-drone",tools::drone::open,14000},{"demo-zigbee",tools::zigbee::open,20000},
        {"demo-deauth",tools::deauth::open,16000},{"demo-fake",tools::fake::open,24000},{"demo-guard",tools::guard::open,28000},
        {"demo-lan",tools::hosts::open,9000},{"demo-security",tools::audit::open,3000},{"demo-gps",tools::gps::open,3000},{"demo-camera",tools::cams::open,46000},
        {"demo-spectrum",[]{ tools::spectrum::five=false; tools::spectrum::open(); },14000},{"demo-spectrum5",[]{ tools::spectrum::five=true; tools::spectrum::open(); },14000},
        {"demo-crowd",tools::crowd::open,18000},{"demo-gadget",tools::gadgets::open,16000},{"demo-room",tools::room::open,30000},{"demo-orders",tools::deauth::open,28000}};
    for (auto &t:tour) { t.open(); run(t.ms); shoot(t.name); }
    assert(tools::tracker::count==4 && tools::drone::count==3 && tools::zigbee::count==3 && tools::guard::newcomers==1);
    assert(tools::crowd::here.level==2);
    assert(tools::guard::alarms()==1 && tools::fake::roster.list[tools::fake::order[0]].most==6 && demo::adverts()==6 && tools::cams::count==4 && tools::room::count==5);
    tools::setDemo(false);
    assert(kept==prefs.kept && !count && !arp::found && !live::gps.valid && !dualband::canListen());

    // Motion off still draws every screen once.
    darkwatch::rain::enabled=false; tools::audit::open(); run(600); tools::hosts::open(); run(600); shoot("lan-still");
    darkwatch::rain::enabled=Moves; tools::stop();
    // Update screens
    ota::release={HEXDECK_VERSION,"","",2900000};
    auto update=[&](const char *name,ota::State st,int done,int link) {
        page=Page::Settings; WiFi.link=link; ota::state=st; ota::percent=done; ota::problem="The download stopped. Nothing was changed.";
        updater::shown=st; updater::screen();
        for (int i=0;i<12;++i) { clockMs+=80; if (updater::busy()) updater::bar(clockMs,updater::shown==ota::State::Checking,ota::percent); }
        shoot(name);
    };
    update("update-join",ota::State::Idle,0,0);
    update("update-ask",ota::State::Checking,0,WL_CONNECTED);
    update("update-offer",ota::State::Available,0,WL_CONNECTED);
    update("update-run",ota::State::Installing,62,WL_CONNECTED);
    update("update-failed",ota::State::Failed,0,WL_CONNECTED);

    ota::tell({ota::Trail::Mark,ota::Stage::Download,37},"Wi-Fi chip lost",ota::lastTry);
    strcpy(ota::lastTry.code[0],"sdio_read_task 480a1b2c 4ff0c1d2 c5 v0");
    for (int i=1;i<3;++i) strcpy(ota::lastTry.code[i],"480a1b2c 480a1b2c 480a1b2c 480a1b2c 480a1b2c 480a1b2c");
    update("update-crashed",ota::State::Idle,0,WL_CONNECTED);
    ota::lastTry=ota::Last{};

    // Auto-check: nothing goes out before it is on, one check a day after that.
    using updater::quiet::Step;
    auto &stage=updater::quiet::step;
    auto tick=[&](uint32_t ms,bool home=true) { clockMs+=ms; updater::quiet::tick(clockMs,home); };
    ota::state=ota::State::Idle; WiFi.link=0; demo::enabled=false; net::slips=0;
    for (int i=0;i<200;++i) tick(3600000);
    assert(!net::slips && prefs.kept["autocheck"].empty());
    auto press=[] { page=Page::Update; updater::tap(updater::ButtonWide+5); };
    press(); assert(!updater::automatic());                        // no network, nothing to store
    WiFi.link=WL_CONNECTED; press(); assert(updater::automatic());
    update("update-auto",ota::State::Idle,0,WL_CONNECTED);
    ota::state=ota::State::Idle; page=Page::Home;
    auto upTo=[&](Step s) { for (int i=0;i<10 && stage!=s;++i) tick(15); assert(stage==s); };
    // Already on a network: it asks, and stays on that network.
    int left=net::leaves;
    upTo(Step::Ask); assert(!net::slips && ota::state==ota::State::Checking);
    ota::state=ota::State::Current; tick(15); assert(stage==Step::Rest && ota::state==ota::State::Idle && net::leaves==left && WiFi.link);
#ifdef HEXDECK_INK
    assert(updater::quiet::today()); updater::quiet::current=0;
#endif
    // The next day it joins by itself, and leaves.
    WiFi.link=0;
    for (int i=0;i<23;++i) tick(3600000);
    assert(stage==Step::Rest && !net::slips);
    tick(3600000); upTo(Step::Join); assert(net::slips==1);
    WiFi.link=WL_CONNECTED; upTo(Step::Ask);
    ota::state=ota::State::Available; tick(15); assert(stage==Step::Rest && !WiFi.link && net::leaves==left+1);
    tick(15); assert(darkwatch::fx::fresh);
    darkwatch::menu(0,true); shoot("home-update");
    ota::state=ota::State::Idle; tick(15); assert(!darkwatch::fx::fresh);
    // Opening a tool takes the radio back, also in the middle of a request.
    updater::quiet::soon(); upTo(Step::Join); updater::quiet::stop(); assert(stage==Step::Rest && net::leaves==left+2);
    updater::quiet::soon(); upTo(Step::Join); WiFi.link=WL_CONNECTED; upTo(Step::Ask); tick(15,false);
    assert(stage==Step::Rest && !WiFi.link && ota::state==ota::State::Checking);
    updater::quiet::soon(); tick(15); assert(stage==Step::Rest);     // never two at once
    ota::state=ota::State::Failed; tick(15,false); assert(ota::state==ota::State::Idle);
    // No such network here: try again in an hour, not at once.
    upTo(Step::Join); tick(26000); assert(stage==Step::Rest); int tries=net::slips; tick(3500000); assert(net::slips==tries);
    tick(200000); upTo(Step::Join); assert(net::slips==tries+1); updater::quiet::stop();
    // After a crash in a check it stays quiet, until a check by hand went well.
    assert(ota::stageNow==ota::Stage::None);
    ota::lastTry.crashed=true; updater::quiet::soon(); for (int i=0;i<50;++i) tick(3600000); assert(stage==Step::Rest && net::slips==tries+1);
    ota::lastTry.crashed=false; upTo(Step::Join); assert(ota::stageNow==ota::Stage::Check);
    updater::quiet::stop(); assert(ota::stageNow==ota::Stage::None);
    // Off again: the login is gone.
    press(); assert(!updater::automatic() && prefs.kept["autocheck"].empty());
    updater::quiet::soon(); for (int i=0;i<9;++i) tick(15);
    assert(stage==Step::Rest); WiFi.link=WL_CONNECTED; page=Page::Settings;
}
