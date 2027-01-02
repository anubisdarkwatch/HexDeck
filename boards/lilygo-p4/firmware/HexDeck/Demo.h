// Demo mode: made-up networks, devices and alerts for filming or showing the
// screens without giving away real names, addresses or places. Included in
// main.cpp after the survey state. While it is on no radio is read, and nothing
// is saved: not logger rounds, not the home network, not known devices.
namespace demo {
inline bool enabled=false;
uint32_t stepAt=0, openedAt=0;
Page last=Page::Home;
int beat=0;                    // steps since the open screen was entered, five a second

struct Net { const char *name, *mac; uint8_t channel, auth; bool wps; int8_t rssi; };
constexpr Net nets[]={
    {"Pharaoh Home","F4:F5:0B:5E:19:C2",6,7,false,-39},     {"Pharaoh Home","F4:F5:0B:5E:19:C3",44,6,false,-46},
    {"Nile Cafe","F4:92:BF:31:7A:04",1,0,false,-51},        {"Nile Cafe","F4:92:BF:31:7A:15",36,3,false,-55},
    {"Sphinx Studio","FC:34:97:80:2D:61",149,6,false,-58},  {"Lotus Guest","F8:BC:0E:4C:90:12",11,9,false,-60},
    {"Oasis Router","F8:E9:03:17:C5:3A",11,3,true,-63},     {"Scarab Mesh","FC:3D:73:0B:66:21",1,3,false,-66},
    {"Scarab Mesh","FC:3D:73:0B:66:25",157,3,false,-69},    {"Papyrus Office","F8:73:94:A2:08:4F",100,5,false,-71},
    {"HP-Print-Cairo","F8:0D:AC:55:71:9E",3,4,false,-73},   {"Obelisk IoT","FC:F5:C4:29:E3:70",11,3,false,-76},
    {"Old Kingdom","E8:FC:AF:93:14:B8",9,2,false,-80},      {"[Hidden]","F4:E2:C6:0D:4A:33",6,3,false,-83},
    {"Karnak Lab","FC:C2:33:6E:52:D7",13,6,false,-86},      {"Delta Cam","FC:75:16:48:BB:09",4,3,false,-89}};
constexpr int Nets=sizeof(nets)/sizeof(*nets);
constexpr uint32_t LanBase=0xC0A83200, LanOwn=LanBase|42, LanRouter=LanBase|1;     // 192.168.50.x
constexpr char LanName[]="Pharaoh Home";
struct Host { uint8_t last; const char *mac; };
constexpr Host lan[]={{1,"F4:F5:0B:5E:19:C1"},{12,"F8:5C:24:20:71:AA"},{23,"FC:FC:48:3B:90:0C"},{37,"DC:A6:32:77:1E:42"},
    {42,"FC:E8:C0:12:34:56"},{57,"FC:E9:D8:66:03:1F"},{64,"D2:4F:81:0A:C7:35"},{101,"F8:0D:AC:55:71:9E"},{118,"F8:B2:2C:9D:40:E8"},
    {140,"EC:C4:0D:28:6B:91"},{163,"90:09:D0:4E:12:7C"},{188,"F8:95:C7:B3:05:DA"},{204,"CC:3B:FB:71:C8:26"},{231,"FC:F5:C4:F0:9A:17"}};
constexpr int NewHost=231;                              // not among the known devices

int wobble(int size) { return int(darkwatch::fx::scramble(beat*31+stepAt)%(2*size+1))-size; }
// Fills the survey list and returns how many networks it holds.
int survey() {
    int n=0;
    for (auto &d:nets) {
        auto &a=aps[n++];
        a={};
        snprintf(a.name,sizeof(a.name),"%s",d.name);
        snprintf(a.address,sizeof(a.address),"%s",d.mac);
        a.rssi=d.rssi+int(darkwatch::fx::scramble(millis()/1000+n*77)%5)-2;
        a.channel=d.channel; a.security=wifi_auth_mode_t(d.auth); a.wps=d.wps;
    }
    return n;
}
int adverts() {
    struct Item { const char *name, *mac; bool random; int8_t rssi; uint8_t size, data[24]; };
    static const Item items[]={
        {"Nefertiti Buds","4C:11:AE:20:5D:31",true,-47,12,{2,1,6,3,3,0x2C,0xFE,4,9,'B','u','d'}},
        {"[Unnamed]","5B:7E:02:94:C3:1A",true,-56,13,{2,1,0x1A,9,0xFF,0x4C,0,0x10,5,1,0x18,0x3C,0x2A}},
        {"Anubis Watch","E1:33:70:0F:6B:92",true,-61,11,{2,1,6,3,3,0x0D,0x18,3,0x19,0xC1,0}},
        {"Tomb Sensor 3","FC:F5:C4:08:77:E0",false,-68,14,{2,1,6,10,0x16,0x1A,0x18,0x64,0x0A,0xD7,0x08,0x5C,0x01,0x40}},
        {"Sphinx Speaker","F8:5C:24:9A:13:6D",false,-74,7,{2,1,6,3,3,0x0B,0x11}},
        {"[Unnamed]","71:C0:5E:88:4D:02",true,-82,11,{2,1,6,7,0xFF,6,0,1,9,0x20,0x02}}};
    int n=0;
    for (auto &d:items) {
        if (n==int(sizeof(ble::devices)/sizeof(*ble::devices))) break;
        auto &b=ble::devices[n++];
        b={};
        snprintf(b.name,sizeof(b.name),"%s",d.name);
        snprintf(b.address,sizeof(b.address),"%s",d.mac);
        b.rssi=d.rssi+int(darkwatch::fx::scramble(millis()/1000+n*55)%5)-2;
        b.randomAddress=d.random; b.connectable=d.size!=13;
        b.length=d.size; memcpy(b.payload,d.data,d.size);
    }
    return n;
}

// ---- what the live tools hear ----
void scannerSays(const char *format,...) __attribute__((format(printf,1,2)));
void scannerSays(const char *format,...) {
    char text[120];
    va_list args; va_start(args,format); vsnprintf(text,sizeof(text),format,args); va_end(args);
    dualband::parseLive(text);
}
void gpsSays(const char *body) {
    uint8_t sum=0;
    for (auto p=body;*p;++p) sum^=uint8_t(*p);
    char text[96]; snprintf(text,sizeof(text),"$%s*%02X",body,sum);
    arsenal::nmea(live::gps,text,millis());
}
void satellites() {                       // the pyramids of Giza
    unsigned s=beat/5;
    char text[90];
    snprintf(text,sizeof(text),"GNRMC,09%02u%02u,A,2958.75%02u,N,03108.05%02u,E,001.6,042.0,010126,,,A",(s/60)%60,s%60,(s*3)%100,(s*2)%100); gpsSays(text);
    gpsSays("GNGGA,090000,2958.7500,N,03108.0500,E,1,09,0.8,62.0,M,15.0,M,,");
    gpsSays("GPGSV,3,1,11,01,40,083,46,02,17,308,41,12,07,344,18,14,62,228,45");
    gpsSays("GPGSV,3,2,11,15,28,140,39,17,75,040,48,19,12,190,,22,33,265,33");
    gpsSays("GAGSV,1,1,03,31,55,120,44,33,21,020,28,36,48,310,36");
}
void tags() {
    struct Tag { int from, every, rssi; bool company; uint8_t id0, id1, data[3]; };
    static const Tag all[]={{2,3,-49,true,0x4C,0,{0x12,0x19,0x10}},{14,4,-67,false,0xED,0xFE,{2,0,0}},
        {30,5,-74,false,0x5A,0xFD,{0x12,0,0}},{52,6,-81,false,0xAA,0xFE,{0x41,0,0}}};
    int k=0;
    for (auto &t:all) {
        ++k;
        if (beat<t.from || beat%t.every) continue;
        live::Advert a{};
        for (int i=0;i<6;++i) a.mac[i]=0xC0+k*29+i*17;
        a.random=true; a.rssi=t.rssi+wobble(3); a.length=31;
        a.payload[0]=30; a.payload[1]=t.company?0xFF:0x16; a.payload[2]=t.id0; a.payload[3]=t.id1;
        memcpy(a.payload+4,t.data,3);
        live::offer(a);
    }
}
void drones() {
    auto put=[](uint8_t *p,int32_t v) { for (int i=0;i<4;++i) p[i]=uint32_t(v)>>(8*i); };
    for (int k=0;k<3;++k) {
        if (beat<4+k*18 || (beat+k)%4) continue;
        live::Rid r{};
        for (int i=0;i<6;++i) r.mac[i]=k*40+i*13+2;
        r.link=k==2?live::LongRange:live::Wifi; r.rssi=-56-k*11+wobble(2);
        r.message[0]=0x02; r.message[1]=0x12;
        snprintf(reinterpret_cast<char*>(r.message+2),21,"DEMO5FH%dC00%d",k+3,k*37+201);
        live::rids.put(r);
        // Slow circles around the pyramids.
        float a=beat*.012f*(k==1?-1:1)+k*2.1f, far=.0012f+.0011f*k;
        memset(r.message,0,sizeof(r.message));
        r.message[0]=0x12; r.message[1]=k==2?0x10:k==1 && beat>50?0x30:0x20; r.message[2]=90; r.message[3]=k==2?0:36+8*k;
        put(r.message+5,int32_t((29.9792+far*std::sin(a))*1e7)); put(r.message+9,int32_t((31.1342+far*std::cos(a))*1e7));
        int up=2*(1000+(k==2?0:58+30*k)); r.message[17]=up; r.message[18]=up>>8;
        live::rids.put(r);
        memset(r.message,0,sizeof(r.message));
        static const char *said[][2]={{"Roof survey","Roof survey"},{"Filming the pyramids","Low battery, landing"},{"Test flight","Test flight"}};
        r.message[0]=0x32; snprintf(reinterpret_cast<char*>(r.message+2),23,"%s",said[k][beat>50]);
        live::rids.put(r);
        memset(r.message,0,sizeof(r.message));
        r.message[0]=0x42; put(r.message+2,int32_t(299770000+k*4000)); put(r.message+6,int32_t(311310000+k*7000));
        live::rids.put(r);
    }
    // After half a minute a gadget makes up six more, all from one spot.
    for (int k=0;k<6;++k) if (beat>150 && (beat+k)%5==0) {
        live::Rid r{};
        for (int i=0;i<6;++i) r.mac[i]=k*31+i*7+90;
        r.link=live::Wifi; r.rssi=-47+wobble(1); r.message[0]=0x02; r.message[1]=0x12;
        snprintf(reinterpret_cast<char*>(r.message+2),21,"FAKE%d%05d",k+1,k*7919%99991);
        live::rids.put(r);
    }
}
// People pass by; then a gadget floods the air with popups for a while.
void crowd() {
    auto say=[](uint32_t who,int rssi,std::initializer_list<int> bytes) {
        live::Advert a{}; const uint32_t m[2]={darkwatch::fx::scramble(who),darkwatch::fx::scramble(who+77)};
        memcpy(a.mac,m,6); a.mac[0]|=0xC0; a.random=true; a.rssi=rssi;
        for (int b:bytes) a.payload[a.length++]=b;
        live::offer(a);
    };
    for (int k=0;k<18;++k) if ((beat+k)%7==0) say(100+k,-48-int(darkwatch::fx::scramble(k+5)%46)+wobble(2),{2,1,6,3,3,0x2C,0xFE});
    if (beat%14==0) say(1000+beat,-60-int(darkwatch::fx::scramble(beat)%34),{2,1,6,5,0xFF,0x4C,0,0x10,1});
    if (beat%220>45 && beat%220<140) for (int k=0;k<2;++k) {
        if (beat%5) say(5000+beat*2+k,-46+wobble(2),{2,1,6,7,0xFF,0x4C,0,0x0F,5,0xC1,k});
        else say(5000+beat*2+k,-46+wobble(2),{2,1,6,6,0x16,0x2C,0xFE,0xCD,k,1});
    }
}
void gadgets() {
    struct Item { int from, every, rssi; uint8_t size, data[12]; };
    static const Item items[]={{6,3,-54,8,{2,1,6,3,3,0x82,0x30,0}},{24,6,-63,9,{2,1,6,5,0xFF,0x53,0x0D,1,2}},{44,5,-77,9,{2,1,6,5,0xFF,0xAB,0x01,2,1}}};
    int k=0;
    for (auto &d:items) {
        ++k;
        if (beat<d.from || beat%d.every) continue;
        live::Advert a{};
        for (int i=0;i<6;++i) a.mac[i]=0xC0+k*23+i*19;
        a.random=true; a.rssi=d.rssi+wobble(3); a.length=d.size; memcpy(a.payload,d.data,d.size);
        live::offer(a);
    }
}
void things() {
    struct Item { int from, every, rssi, channel; arsenal::Thing thing; const char *mac; uint8_t size, data[9]; };
    using arsenal::Thing;
    static const Item items[]={{15,5,-71,6,Thing::Camera,"EC:71:DB:20:4E:91",0,{}},{30,7,-58,11,Thing::MaybeCamera,"10:5A:17:33:0C:E8",0,{}},
        {45,6,-64,0,Thing::Speaker,"34:7E:5C:81:AA:02",9,{2,1,6,5,0xFF,0xA7,0x05,1,2}},{60,9,-77,0,Thing::Tracker,"C4:19:60:2B:E7:05",5,{4,0x16,0x5A,0xFD,0x15}},
        {90,6,-49,6,Thing::Camera,"BC:51:FE:07:7D:36",0,{}}};
    for (auto &d:items) {
        if (beat<d.from || beat%d.every) continue;
        if (d.channel) {
            live::Found f{}; dualband::parseMac(d.mac,f.mac);
            f.rssi=d.rssi+wobble(4); f.channel=d.channel; f.thing=d.thing;
            live::finds.put(f);
            continue;
        }
        live::Advert a{}; dualband::parseMac(d.mac,a.mac);
        a.random=d.thing==Thing::Tracker; a.rssi=d.rssi+wobble(4); a.length=d.size; memcpy(a.payload,d.data,d.size);
        live::offer(a);
    }
}
void kicks() {
    if (beat%2) return;
    int t=(beat/2)%80, n=t==9||t==47?1:t>=20&&t<34?6+t%4:0;
    scannerSays("STAT %d %d %d",t%3?6:44,34+wobble(9),n);
    if (n && t%2) scannerSays("DEAUTH 6 %d D F4:F5:0B:5E:19:C2 F4:F5:0B:5E:19:C2 %s 7",-44+wobble(4),t%3?"ff:ff:ff:ff:ff:ff":"FC:FC:48:3B:90:0C");
    if (t==5) scannerSays("TRICK 4 36 -55 F4:92:BF:31:7A:15 149");           // an access point that really moves
    if (t>=52 && t<68 && t%5==2) scannerSays("TRICK 1 1 -48 F4:92:BF:31:7A:04 %d",120+(t-52)*31);
    if (t>=62 && t<72 && t%5==2) scannerSays("TRICK 2 11 -50 F8:BC:0E:4C:90:12 3");
}
void meshes() {
    int i=beat%16;
    scannerSays("ZB %d %d -%d",11+i,(i==4||i==9)?7:i==14?2:0,i==4?48:i==9?57:i==14?70:84+wobble(8));
    if (i==4) scannerSays("ZN 1a62 15 %x -58 Z",beat/16);
    if (i==9) scannerSays("ZN f00d 20 %x -66 T",(beat/16)&3);
    if (i==14 && beat>40) scannerSays("ZN 8c11 25 0 -81 Z");
}
void names() {
    static const char *asked[]={"Airport Free WiFi","Hotel Lobby","Nile Cafe","Pharaoh Home","Coffee Corner","Office Guest"};
    if (!(beat%5)) scannerSays("STAT %d %d 0",1+(beat/5)%13,60+wobble(20));
    auto call=[](const char *mac,const char *name,int channel,int rssi) {
        live::Called c{};
        dualband::parseMac(mac,c.mac); snprintf(c.name,sizeof(c.name),"%s",name);
        c.channel=channel; c.rssi=rssi;
        live::calls.put(c);
    };
    auto &n=nets[beat%Nets];
    if (strcmp(n.name,"[Hidden]")) call(n.mac,n.name,n.channel,n.rssi+wobble(2));
    if (beat>40 && !(beat%9)) call("02:C0:CA:7E:66:6D",asked[(beat/9)%6],6,-43+wobble(3));
}
void cameras() {
    struct Eye { int from, every, rssi, channel; arsenal::Sign sign; const char *mac; };
    static const Eye eyes[]={{8,3,-58,6,arsenal::Sign::Maker,"B4:1E:52:0A:7C:13"},{26,5,-71,0,arsenal::Sign::Battery,"C8:3F:26:91:0D:55"},
        {40,7,-83,11,arsenal::Sign::Search,"14:5A:FC:62:18:E0"},
        {60,6,-66,0,arsenal::Sign::Police,"DA:31:7C:08:42:6F"}};
    for (auto &e:eyes) {
        if (beat<e.from || beat%e.every) continue;
        live::Spotted s{};
        dualband::parseMac(e.mac,s.mac); s.rssi=e.rssi+wobble(3); s.channel=e.channel; s.random=!e.channel; s.sign=e.sign;
        live::spots.put(s);
    }
}
// Routers on 1, 6 and 11 and a microwave oven that comes and goes; on 5 GHz a
// wide channel at 36 and two others. Bluetooth hops over 2.4 GHz.
void spectrum() {
    const bool five=!strcmp(dualband::mode,"WAVE5");
    if (strncmp(dualband::mode,"WAVE",4)) return;
    auto hill=[](float d,float w) { return std::clamp((w-std::fabs(d))/1.6f,0.f,1.f); };
    const uint32_t dice=darkwatch::fx::scramble(beat*977+13);
    char text[dualband::Levels+1];
    for (int i=0;i<dualband::Levels;++i) {
        float v=9+wobble(1)+darkwatch::fx::scramble(beat*131+i)%4;
        auto on=[&](float at,float wide,float db,int bit) { if (dice>>bit&1) v=std::max(v,db*hill(i-at,wide)+darkwatch::fx::scramble(beat*31+i*7)%6); };
        if (five) { on(7.5f,8.5f,46,0); on(7.5f,8.5f,40,1); on(33.5f,2.6f,26,2); on(81.5f,4.4f,37,3); on(97.5f,2.6f,22,4); }
        else {
            on(12.5f,12,34,0); on(43.7f,12,50,1); on(43.7f,12,46,2); on(75,12,29,3);
            if (beat%90>45 && beat&1) v=std::max(v,40*hill(i-70-6*std::sin(beat*.21f),9));
            for (int k=0;k<2;++k) if (abs(i-int(darkwatch::fx::scramble(beat*7+k)%100))<1) v=std::max(v,31.f);
        }
        text[i]=char('0'+std::clamp(int(v),1,63));
    }
    text[dualband::Levels]=0;
    scannerSays("WV %c 40 %s",five?'5':'2',text);
}
// A racing drone on R5 that comes closer, a wireless camera further down, and Wi-Fi.
void video() {
    if (strcmp(dualband::mode,"FPV") || beat%4) return;
    char text[dualband::Levels+1];
    const bool drone=beat>20;
    const float near=30+9*std::sin(beat*.05f);
    for (int i=0;i<dualband::Levels;++i) {
        float v=i<80?7+wobble(1)+darkwatch::fx::scramble(beat*131+i)%4:0;
        auto on=[&](float at,float wide,float db) { v=std::max(v,8+db*std::clamp((wide-std::fabs(i-at))/2,0.f,1.f)); };
        if (drone) on(61.6f,3.5f,near);
        if (beat>60) on(33,3,17);
        if (beat%12<8) on(49.5f,3,22+wobble(3));
        text[i]=char('0'+std::clamp(int(v),0,63));
    }
    text[dualband::Levels]=0;
    scannerSays("WV V 40 %s",text);
    if (drone) scannerSays("FPV %d %d %d 525",5806+wobble(1),int(near),beat>28?2:1);
    if (beat>60) scannerSays("FPV %d 17 %d 625",5665+wobble(1),beat>90?2:1);
}
// The signal of whatever Signal Finder is after: a walk there and back.
int approach(uint32_t now) { return int(-66+24*std::sin((now-openedAt)/6500.f-1.2f)+2*std::sin(now/410.f)); }

void hostsTick(uint32_t now) {
    if (!arp::running || (arp::sentAt && now-arp::sentAt<70)) return;
    arp::sentAt=now?now:1;
    for (auto &h:lan) if (h.last>=arp::next && h.last<arp::next+arp::Batch) {
        uint8_t mac[6]; dualband::parseMac(h.mac,mac);
        arp::add(LanBase|h.last,mac);
    }
    arp::next+=arp::Batch;
    if (arp::next>=512) arp::running=false;
}
// Feeds the open tool. Everything goes through the same parsers as real data.
void feed(uint32_t now) {
    if (page!=last || int32_t(now-openedAt)<0) { last=page; openedAt=stepAt=now; beat=0; }
    if (now-stepAt<200) return;
    stepAt=now; ++beat;
    if (!(beat%5) || beat==1) satellites();
    switch (page) {
    case Page::Tracker: tags(); break;
    case Page::Drone: drones(); break;
    case Page::Deauth: kicks(); break;
    case Page::Zigbee: meshes(); break;
    case Page::Fake: names(); break;
    case Page::Cams: cameras(); break;
    case Page::Spectrum: spectrum(); break;
    case Page::Fpv: video(); break;
    case Page::Crowd: crowd(); break;
    case Page::Gadgets:
        gadgets();
        if (beat>70 && beat%4==1) { live::Found f{{0xDE,0xAD,0xBE,0xEF,0xDE,0xAD},int8_t(-69+wobble(3)),uint8_t(1+beat%11),arsenal::Thing::Pwnagotchi}; live::finds.put(f); }
        break;
    case Page::Room: things(); break;
    default: break;
    }
}
}
