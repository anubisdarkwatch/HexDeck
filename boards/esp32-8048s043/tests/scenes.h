// Fills each 2.0 tool with sample data and draws it. shoot(name) saves a frame.
#pragma once
#include <functional>
static void sentence(const char *body) {
    uint8_t sum=0; for (auto p=body;*p;++p) sum^=*p;
    char s[96]; snprintf(s,sizeof(s),"$%s*%02X",body,sum);
    assert(arsenal::nmea(live::gps,s,clockMs));
}
static void scenes(std::function<void(const char*)> shoot) {
    darkwatch::rain::enabled=true;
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

    auto hello=[&] { char s[]="HXS1 HELLO XIAO-ESP32C5 2.0.0 2.4+5 modes"; dualband::handle(s,false); };
    // Signal Finder closing in on a network
    tools::finder::target("HomeNet","A4:2B:B0:11:22:33",false,false,40,-78);
    for (int i=0;i<150;++i) {
        hello();
        char s[24]; snprintf(s,sizeof(s),"HXS1 TRK %d",-80+i/4+(i*7)%5); dualband::handle(s,false);
        run(200);
    }
    shoot("finder");
    assert(!strncmp(dualband::mode,"TRACK A4:2B",11));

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
            live::Rid r{}; for (int i=0;i<6;++i) r.mac[i]=k*40+i*13+2; r.rssi=-58-k*11; r.wifi=true;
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

    // A burst of deauths heard by the C5
    snprintf(aps[0].name,33,"HomeNet"); snprintf(aps[0].address,18,"AA:BB:CC:00:11:22"); count=1;
    tools::deauth::open();
    for (int t=0;t<90;++t) {
        hello();
        char s[96]; int n=t%31==9?4:t>68&&t<80?9:0;
        snprintf(s,sizeof(s),"HXS1 STAT %d 41 %d",t%2?36:6,n); dualband::handle(s,false);
        if (n) { snprintf(s,sizeof(s),"HXS1 DEAUTH 36 -%d D aa:bb:cc:00:11:22 aa:bb:cc:00:11:22 %s 7",40+t%9,t%3?"ff:ff:ff:ff:ff:ff":"02:11:22:33:44:55"); dualband::handle(s,false); }
        run(500);
        if (t==30) shoot("deauth-quiet");
    }
    shoot("deauth");

    // Zigbee and Thread
    tools::zigbee::open();
    for (int t=0;t<200;++t) {
        hello(); char s[64]; int i=t%16;
        snprintf(s,sizeof(s),"HXS1 ZB %d %d -%d",11+i,(i==4||i==9)?7:i==14?2:0,i==4?48:i==9?57:i==14?70:88-(i*37)%19); dualband::handle(s,false);
        if (i==4) { snprintf(s,sizeof(s),"HXS1 ZN 1a62 15 %x -58 Z",t); dualband::handle(s,false); }
        if (i==9) { snprintf(s,sizeof(s),"HXS1 ZN f00d 20 %x -66 T",t&3); dualband::handle(s,false); }
        if (i==14) { char z[]="HXS1 ZN 8c11 25 0 -81 Z"; dualband::handle(z,false); }
        run(100);
    }
    assert(tools::zigbee::count==3); shoot("zigbee");

    // Security grades, with a copy-cat network
    struct { const char *n; int a; bool w; } nets[]={{"HomeNet",6,false},{"Office Mesh",7,false},{"Cafe Guest",0,false},{"Cafe Guest",3,false},
        {"NETGEAR-5G-ext",3,true},{"Printer",4,false},{"OldRouter",2,false},{"Lab",3,false},{"Upstairs",3,false},{"IoT",3,false},{"Tower",5,false},{"[Hidden]",3,false}};
    count=0; for (auto &x:nets) { auto &a=aps[count]; snprintf(a.name,33,"%s",x.n); a.security=wifi_auth_mode_t(x.a); a.wps=x.w; a.rssi=-40-3*count++; }
    tools::audit::open(); run(2300); assert(tools::audit::copies==2); shoot("security");
    tools::tap(700,450); run(600); assert(tools::offset==4);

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
    auto renew=[&] { char s[]="HXS1 HELLO XIAO-ESP32C5 2.2.0 2.4+5 modes names"; dualband::handle(s,false); };
    hello(); tools::fake::open(); run(2500); shoot("fake-old");
    tools::fake::open();
    auto called=[&](int channel,int rssi,const char *mac,const char *name) {
        char hex[67]="",s[120];
        for (int i=0;name[i];++i) sprintf(hex+2*i,"%02x",uint8_t(name[i]));
        snprintf(s,sizeof(s),"HXS1 NAME %d %d %s %s",channel,rssi,mac,hex); dualband::handle(s,false);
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
        {"demo-lan",tools::hosts::open,9000},{"demo-security",tools::audit::open,3000},{"demo-gps",tools::gps::open,3000}};
    for (auto &t:tour) { t.open(); run(t.ms); shoot(t.name); }
    assert(tools::tracker::count==4 && tools::drone::count==3 && tools::zigbee::count==3 && tools::guard::newcomers==1);
    assert(tools::guard::alarms()==1 && tools::fake::roster.list[tools::fake::order[0]].most==6 && demo::adverts()==6);
    tools::setDemo(false);
    assert(kept==prefs.kept && !count && !arp::found && !live::gps.valid && !dualband::canListen());

    // Motion off still draws every screen once.
    darkwatch::rain::enabled=false; tools::audit::open(); run(600); tools::hosts::open(); run(600); shoot("lan-still");
    darkwatch::rain::enabled=true; tools::stop();
    // Update screens
    ota::release={"2.3.0","","",2900000};
    auto update=[&](const char *name,ota::State st,int done,int link) {
        page=Page::Settings; WiFi.link=link; ota::state=st; ota::percent=done; ota::problem="The download stopped. Nothing was changed.";
        updater::shown=st; updater::screen();
        for (int i=0;i<12;++i) { clockMs+=80; if (updater::busy()) updater::bar(clockMs); }
        shoot(name);
    };
    update("update-join",ota::State::Idle,0,0);
    update("update-ask",ota::State::Checking,0,WL_CONNECTED);
    update("update-offer",ota::State::Available,0,WL_CONNECTED);
    update("update-run",ota::State::Installing,62,WL_CONNECTED);
    update("update-failed",ota::State::Failed,0,WL_CONNECTED);
}
