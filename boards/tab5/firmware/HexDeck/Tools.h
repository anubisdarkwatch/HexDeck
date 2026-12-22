// Included in main.cpp after the network tools. The tools added in HEXDECK 2.0:
// Signal Finder, Drone ID, Zigbee Scan, Security Check, Tracker Finder, Deauth
// Alarm, LAN Scan and GPS. All of them listen only; LAN Scan asks ARP questions
// on a network the user joined.
//
// Every screen has an instrument on the left and a column of text or cards on
// the right, sized from the panel, so the four board families share this file.
namespace tools {
namespace fx=darkwatch::fx;
using darkwatch::blend;
using assets::Face;
constexpr bool Small=fx::Small;
constexpr int Top=Small?34:104, Floor=Small?207:626;         // drawing area, panel pixels
constexpr int Box=Small?168:480, BoxX=Small?5:34, BoxY=Small?36:120;
constexpr int ColX=Small?180:560, ColW=W-ColX-(Small?4:24);
constexpr int Cards=4, CardY=Small?51:152, CardStep=Small?39:119, CardH=CardStep-(Small?3:9);
const Face &Title=assets::bold, &Body=Small?assets::small:assets::data, &Fine=assets::small;

uint32_t enteredAt=0, textAt=0, drawnAt=0;
bool fresh=true;           // paint the whole instrument on the next frame
int offset=0;              // first card shown

// ---- text ----
// One line of at most w pixels, cut with ".." if needed; clears what is left of w.
void line(int x,int y,int w,const char *s,const Face &face,uint16_t ink,uint16_t bg=black) {
    char buf[96];
    snprintf(buf,sizeof(buf),"%s",s);
    int n=strlen(buf);
    if (darkwatch::measure(face,buf)>w) {
        while (n>1 && (buf[n]=0,darkwatch::measure(face,buf)+darkwatch::measure(face,"..")>w)) --n;
        if (n<int(sizeof(buf))-3) strcat(buf,"..");
    }
    int used=darkwatch::measure(face,buf);
    darkwatch::text(x,y,buf,face,ink,bg);
    if (used<w) panel.fillRect(x+used,y,w-used,face.height,bg);
}
// Wraps between words. Returns the y below the last line.
int wrap(int x,int y,int w,const char *s,const Face &face,uint16_t ink) {
    while (*s && y+face.height<=Floor) {
        char buf[96];
        int n=0,cut=0;
        for (;s[n] && n<int(sizeof(buf))-1;++n) {
            buf[n]=s[n]; buf[n+1]=0;
            if (darkwatch::measure(face,buf)>w) break;
            if (s[n+1]==' ' || !s[n+1]) cut=n+1;
        }
        if (!cut) cut=std::max(n,1);
        buf[cut]=0;
        line(x,y,w,buf,face,ink);
        y+=face.height+(Small?1:4);
        s+=cut;
        while (*s==' ') ++s;
    }
    return y;
}
void macText(const uint8_t *m,char *out) {
    sprintf(out,"%02X:%02X:%02X:%02X:%02X:%02X",m[0],m[1],m[2],m[3],m[4],m[5]);
}

// ---- the card column ----
struct Card { char title[40], note[56], badge[12]; bool hot; };
char shown[Cards][112];
char status[80];
void forget() { for (auto &s:shown) s[0]=1; status[0]=1; status[1]=0; }
void say(const char *s,uint16_t ink=sand) {
    if (!strcmp(s,status)) return;
    snprintf(status,sizeof(status),"%s",s);
    line(ColX,Top,ColW,s,Body,ink);
}
void card(int slot,const Card *c) {
    if (shown[0][0]=='=') {               // help text is showing: clear it first
        panel.fillRect(ColX,CardY,ColW,Floor-CardY,black);
        for (auto &s:shown) s[0]=0;
    }
    char key[112]="";
    if (c) snprintf(key,sizeof(key),"%s|%s|%s|%d",c->title,c->note,c->badge,c->hot);
    if (!strcmp(key,shown[slot])) return;
    strcpy(shown[slot],key);
    int y=CardY+slot*CardStep;
    if (!c) { panel.fillRect(ColX,y,ColW,CardH,black); return; }
    uint16_t bg=c->hot?wine:panelBlack;
    darkwatch::bevel(ColX,y,ColW,CardH,bg,c->hot?gold:darkwatch::darkGold,c->hot?red:darkwatch::outline,Small?4:12);
    const int pad=Small?6:20;
    int badge=darkwatch::measure(Body,c->badge), room=ColW-2*pad-badge-(badge?pad:0);
    line(ColX+pad,y+(Small?4:16),room,c->title,Body,c->hot?gold:light,bg);
    if (badge) darkwatch::text(ColX+ColW-pad-badge,y+(Small?4:16),c->badge,Body,c->hot?light:gold,bg);
    line(ColX+pad,y+(Small?19:64),ColW-2*pad,c->note,Fine,sand,bg);
}
// Text in place of cards while there is nothing to list.
void empty(const char *s) {
    char key[112];
    snprintf(key,sizeof(key),"=%s",s);
    if (!strcmp(key,shown[0])) return;
    panel.fillRect(ColX,CardY,ColW,Floor-CardY,black);
    forget();
    snprintf(shown[0],sizeof(shown[0]),"%s",key);
    for (int i=1;i<Cards;++i) shown[i][0]=0;
    wrap(ColX,CardY+(Small?2:14),ColW,s,Body,light);
}
int cardAt(int x,int y) {
    int px=ColorDisplay::px(x),py=ColorDisplay::py(y);
    if (px<ColX || py<CardY) return -1;
    int i=(py-CardY)/CardStep;
    return i<Cards?i:-1;
}
void page4(int count,int step) {
    int next=offset+step*Cards;
    if (next>=0 && next<count) { offset=next; textAt=0; }
}

// ---- shared pieces ----
int sweep(uint32_t now,unsigned period=3600) {
    return darkwatch::rain::enabled?int((now%period)*256/period):-1;
}
fx::Blip blip(const uint8_t *key,int n,float r,uint16_t color,bool strong) {
    // Radios here cannot tell direction: the angle only keeps marks apart.
    float a=(arsenal::hash(key,n)%628)/100.f, R=Box*.5f*(.10f+.76f*r);
    return {int(R*std::cos(a)),int(R*std::sin(a)),color,strong};
}
fx::Blip compass(double degrees,float r,uint16_t color,bool strong) {
    float a=float(degrees-90)*.0174533f, R=Box*.5f*(.10f+.80f*r);
    return {int(R*std::cos(a)),int(R*std::sin(a)),color,strong};
}
void frame(Page p,const char *name,Tool art) {
    page=p; fresh=true; enteredAt=millis(); textAt=0; drawnAt=0;
    forget();
    header(name);
    if (Small) darkwatch::toolMark(int(art));
}
// Gilded frame around a scope; the trace is drawn inside it.
constexpr int Rim=Small?4:12;
void scope(int x,int y,int w,int h) {
    darkwatch::paint(x,y,w,h,[&](int u,int v) { return darkwatch::framePixel(u,v,w,h); });
}
void stopFinder();
// Ends whatever the open tool was listening to.
void stop() {
    stopFinder();
    ble::unlisten();
    sniff::stop();
    arp::running=false;
    if (dualband::mode[0]) dualband::setMode("");
    fx::polar.drop();
}
// The sniffer needs Wi-Fi started but not joined to a network.
bool openWifi() {
    if (!radio::station()) return false;
    if (WiFi.status()==WL_CONNECTED) { net::disconnect(); net::note="Left the network to listen."; }
    return true;
}
const char *noC5() {
#if defined(HEXDECK_NO_C5)
    return "This tool needs the HEXDECK C5 scanner add-on, and this board has no free port for it.";
#else
    return "This tool needs the HEXDECK C5 scanner add-on with version 2.0 or later. Connect it and this screen starts by itself.";
#endif
}

// ---- Signal Finder ----
namespace finder {
char name[33]="", address[18]="";
uint8_t mac[6];
bool isBle=false, random=false, scanning=false;
int channel=0;
constexpr int History=96, ScopeY=Small?70:206, ScopeH=Small?100:300;
int8_t past[History]; int points=0;
float level=-100, best=-100, slow=-100;
uint32_t heardAt=0, pointAt=0, trackSeen=0;
float shown=0;
int number=0;
char feel[24]="";
void sample(int rssi,uint32_t now) {
    if (now-heardAt>5000 || !heardAt) level=slow=rssi;
    level+=(rssi-level)*.35f;
    slow+=(rssi-slow)*.07f;
    best=std::max(best,level);
    heardAt=now;
}
void open() {
    stop();
    frame(Page::Finder,"SIGNAL FINDER",Tool::Finder);
    button(0,260,"Wi-Fi target"); button(260,260,"BLE target"); button(520,280,"Home");
    number=1; feel[0]=0;
    if (!address[0]) return;
    scope(ColX,ScopeY,ColW,ScopeH);
    line(ColX,Top,ColW,name,Small?assets::nav:Title,gold);
    char text[60];
    if (isBle) snprintf(text,sizeof(text),"%s  %s",address,random?"random":"public");
    else snprintf(text,sizeof(text),"%s  ch %d",address,channel);
    line(ColX,Top+(Small?16:52),ColW,text,Fine,sand);
}
void target(const char *who,const char *where,bool bt,bool isRandom,int ch,int rssi) {
    snprintf(name,sizeof(name),"%s",who);
    snprintf(address,sizeof(address),"%s",where);
    dualband::parseMac(address,mac);
    isBle=bt; random=isRandom; channel=ch;
    points=0; heardAt=0; best=-100; shown=0;
    sample(rssi,millis());
    open();
}
bool wanted(const live::Advert &a) { return a.random==random && !memcmp(a.mac,mac,6); }
void listen(uint32_t now) {
    if (isBle) {
        if (!ble::listening && now-enteredAt>200) ble::listen(wanted);
        live::Advert a;
        while (live::adverts.take(a)) sample(a.rssi,now);
        return;
    }
    if (channel>14) {
        // Only the C5 hears 5 GHz.
        if (!dualband::canListen()) return;
        char mode[40]; snprintf(mode,sizeof(mode),"TRACK %s %d",address,channel);
        dualband::setMode(mode);
        if (dualband::trackAt && dualband::trackAt!=trackSeen) { trackSeen=dualband::trackAt; sample(dualband::trackRssi,now); }
        return;
    }
    if (scanning) {
        int n=WiFi.scanComplete();
        if (n==WIFI_SCAN_RUNNING) return;
        scanning=false;
        if (n>0) sample(WiFi.RSSI(0),now);
        WiFi.scanDelete();
    }
    if (radio::station())
        scanning=WiFi.scanNetworks(true,true,true,120,channel,nullptr,mac)==WIFI_SCAN_RUNNING;
}
void draw(uint32_t now) {
    if (!address[0]) {
        empty("Walk toward a signal. Pick a Wi-Fi network or a Bluetooth device, then tap Find signal on its page.");
        fx::gauge(BoxX,BoxY+(Small?20:60),Box,.5f+.45f*std::sin(now/900.f),-1,fx::fraction(now/2400.f));
        return;
    }
    bool lost=now-heardAt>6000;
    float value=lost?0:std::clamp((level+100)/65.f,.02f,1.f);
    shown+=(value-shown)*.3f;
    fx::gauge(BoxX,BoxY,Box,shown,std::clamp((best+100)/65.f,0.f,1.f),fx::fraction(now/1600.f)*1.3f);
    int db=lost?0:int(std::lround(level));
    if (db!=number) {
        number=db;
        char text[12]; snprintf(text,sizeof(text),db?"%d":"--",db);
        fx::bigText(BoxX,BoxY+Box/2+(Small?4:14),Box,text,Title,Small?2.f:2.6f,light);
    }
    const char *word="Hold steady";
    if (lost) word=now-enteredAt<6000?"Listening...":"Signal lost";
    else if (level>-42) word="Right here";
    else if (level-slow>2.2f) word="Getting warmer";
    else if (level-slow<-2.2f) word="Getting colder";
    if (strcmp(word,feel)) {
        snprintf(feel,sizeof(feel),"%s",word);
        int y=BoxY+Box/2+(Small?46:150);
        panel.fillRect(BoxX,y,Box,Title.height,black);
        darkwatch::center(BoxX,y,Box,Title.height,word,Title,lost?sand:level>slow?gold:red);
    }
    if (now-pointAt>=250) {
        pointAt=now;
        if (points==History) memmove(past,past+1,--points);
        past[points++]=lost?-100:int8_t(level);
    }
    const int tw=ColW-2*Rim;
    float step=tw/float(History-1);
    fx::trace(ColX+Rim,ScopeY+Rim,tw,ScopeH-2*Rim,[&](int x) {
        float u=x/step;
        int i=points-History+int(u);
        if (i<0) return 0.f;
        float f=fx::fraction(u), a=past[i], b=past[std::min(i+1,points-1)];
        return (a+(b-a)*f+100)/65.f;
    },fx::Even{gold,14});
    char text[40];
    snprintf(text,sizeof(text),"Best %d dBm",int(std::lround(best)));
    if (now-textAt>500) { textAt=now; line(ColX,ScopeY+ScopeH+(Small?6:18),ColW,text,Body,sand); }
    if (channel>14 && !isBle && !dualband::canListen()) say("5 GHz: connect the C5 scanner",red);
}
}
void stopFinder() {
    if (!finder::scanning) return;
    // The next scan must not pick up this one's single network.
    uint32_t began=millis();
    while (WiFi.scanComplete()==WIFI_SCAN_RUNNING && millis()-began<1500) delay(10);
    WiFi.scanDelete();
    finder::scanning=false;
}
void findSelected() {
    if (bluetooth) { auto &d=ble::devices[focus]; finder::target(d.name,d.address,true,d.randomAddress,0,d.rssi); }
    else { auto &a=aps[focus]; finder::target(a.name,a.address,false,false,a.channel,a.rssi); }
}

// ---- Tracker Finder ----
namespace tracker {
struct Tag { uint8_t mac[6]; bool random, away, placed, moved; const char *name; float rssi; uint32_t first,last; double lat,lon; };
constexpr int Max=16;
Tag tags[Max]; int count=0;
bool wanted(const live::Advert &a) { arsenal::TrackerInfo t; return arsenal::tracker(a.payload,a.length,t); }
bool hot(const Tag &t) { return t.moved || t.last-t.first>=600000; }
void open() {
    stop();
    frame(Page::Tracker,"TRACKER FINDER",Tool::Tracker);
    button(0,400,"Clear list"); button(400,400,"Home");
}
void hear(const live::Advert &a,uint32_t now) {
    arsenal::TrackerInfo info;
    if (!arsenal::tracker(a.payload,a.length,info)) return;
    int i=0;
    while (i<count && memcmp(tags[i].mac,a.mac,6)) ++i;
    if (i==count) {
        if (count==Max) for (int k=i=0;k<Max;++k) if (int32_t(tags[k].last-tags[i].last)<0) i=k;
        if (count<Max) ++count;
        tags[i]={}; memcpy(tags[i].mac,a.mac,6);
        tags[i].random=a.random; tags[i].rssi=a.rssi; tags[i].first=now;
    }
    Tag &t=tags[i];
    t.name=info.name; t.away=info.away; t.last=now;
    t.rssi+=(a.rssi-t.rssi)*.3f;
    if (arsenal::current(live::gps,now)) {
        if (!t.placed) { t.placed=true; t.lat=live::gps.lat; t.lon=live::gps.lon; }
        else if (arsenal::distance(t.lat,t.lon,live::gps.lat,live::gps.lon)>300) t.moved=true;
    }
}
void listen(uint32_t now) {
    if (!ble::listening && now-enteredAt>200) ble::listen(wanted);
    live::Advert a;
    while (live::adverts.take(a)) hear(a,now);
    for (int i=0;i<count;) if (now-tags[i].last>180000) tags[i]=tags[--count]; else ++i;
}
void draw(uint32_t now,bool text) {
    fx::Blip b[Max];
    for (int i=0;i<count;++i)
        b[i]=blip(tags[i].mac,6,arsenal::range(int(tags[i].rssi)),hot(tags[i])?red:gold,tags[i].away);
    fx::radar(BoxX,BoxY,Box,sweep(now),{b,count},fresh);
    if (!text) return;
    if (!count) {
        say("Listening for tags");
        empty("AirTags, Find My items, Tiles, SmartTags and Find Hub tags show up here. The closer to the middle, the stronger the signal. The angle is not a direction.");
        return;
    }
    std::sort(tags,tags+count,[](const Tag &a,const Tag &b){ return hot(a)!=hot(b)?hot(a):a.rssi>b.rssi; });
    int near=0, moved=0;
    for (int i=0;i<count;++i) { near+=hot(tags[i]); moved+=tags[i].moved; }
    char s[60];
    // Only a GPS can tell a tag that follows from one that lives here.
    if (moved) snprintf(s,sizeof(s),"%d may be travelling with you",moved);
    else if (near) snprintf(s,sizeof(s),Small?"%d near for 10 min":"%d near you for over 10 min",near);
    else snprintf(s,sizeof(s),"%d tag%s near. Tap one to find it",count,count==1?"":"s");
    say(s,near?red:sand);
    for (int i=0;i<Cards;++i) {
        if (i>=count) { card(i,nullptr); continue; }
        auto &t=tags[i]; Card c{};
        snprintf(c.title,sizeof(c.title),"%s",t.name);
        snprintf(c.badge,sizeof(c.badge),"%d",int(std::lround(t.rssi)));
        unsigned minutes=(t.last-t.first)/60000;
        if (t.moved) snprintf(c.note,sizeof(c.note),"Moved with you, %u min",minutes);
        else if (minutes) snprintf(c.note,sizeof(c.note),"Near you %u min%s",minutes,t.away && !Small?", away from its owner":"");
        else snprintf(c.note,sizeof(c.note),"%s",t.away?"Away from its owner":"Just appeared");
        c.hot=hot(t);
        card(i,&c);
    }
}
void pick(int i) {
    if (i<0 || i>=count) return;
    char mac[18]; macText(tags[i].mac,mac);
    finder::target(tags[i].name,mac,true,tags[i].random,0,int(tags[i].rssi));
}
}

// ---- Drone ID ----
namespace drone {
constexpr int Max=8;
arsenal::Drone list[Max]; int count=0, view=0;
bool onWifi=false;
uint32_t turnAt=0;
const uint8_t channels[]={6};
bool wanted(const live::Advert &a) { return arsenal::bleRemoteId(a.payload,a.length)!=nullptr; }
void open() {
    stop();
    count=0; onWifi=false; turnAt=millis();
    frame(Page::Drone,"DRONE ID",Tool::Drone);
    button(0,400,"Show position"); button(400,400,"Home");
}
void message(const uint8_t *mac,int rssi,bool wifi,const uint8_t *m,uint32_t now) {
    int i=0;
    while (i<count && memcmp(list[i].mac,mac,6)) ++i;
    if (i==count) {
        if (count==Max) for (int k=i=0;k<Max;++k) if (int32_t(list[k].seen-list[i].seen)<0) i=k;
        if (count<Max) ++count;
        list[i]={}; memcpy(list[i].mac,mac,6); list[i].rssi=rssi;
    }
    auto &d=list[i];
    arsenal::remoteId(d,m);
    d.rssi=(d.rssi*3+rssi)/4; d.wifi=wifi; d.seen=now;
    // One drone may send over both Bluetooth and Wi-Fi: keep the newer entry.
    if (d.id[0]) for (int k=0;k<count;++k)
        if (k!=i && !strcmp(list[k].id,d.id)) { list[k]=d; list[i]=list[--count]; break; }
}
void listen(uint32_t now) {
    bool c5=dualband::canListen();
    if (c5) dualband::setMode("RID");
    // One radio: 4 s of Bluetooth, then 3 s of Wi-Fi channel 6, unless a C5 covers Wi-Fi.
    if (sniff::Native && !c5 && now-turnAt>(onWifi?3000u:4000u)) {
        turnAt=now; onWifi=!onWifi;
        if (onWifi) { ble::unlisten(); if (!openWifi() || !sniff::start(channels,1,1000)) onWifi=false; }
        else sniff::stop();
    }
    if (c5 && onWifi) { onWifi=false; sniff::stop(); }
    if (!onWifi && !ble::listening && now-enteredAt>200) ble::listen(wanted);
    live::Advert a;
    while (live::adverts.take(a))
        if (auto m=arsenal::bleRemoteId(a.payload,a.length)) message(a.mac,a.rssi,false,m,now);
    live::Rid r;
    while (live::rids.take(r)) message(r.mac,r.rssi,true,r.message,now);
    for (int i=0;i<count;) if (now-list[i].seen>60000) list[i]=list[--count]; else ++i;
}
void distanceText(char *out,size_t n,double metres) {
    if (metres<1000) snprintf(out,n,"%d m",int(metres)); else snprintf(out,n,"%.1f km",metres/1000);
}
void draw(uint32_t now,bool text) {
    const auto &g=live::gps;
    bool here=arsenal::current(g,now);
    double far=500;
    if (here) for (int i=0;i<count;++i) if (list[i].located) far=std::max(far,arsenal::distance(g.lat,g.lon,list[i].lat,list[i].lon));
    fx::Blip b[Max];
    for (int i=0;i<count;++i) {
        auto &d=list[i];
        b[i]=here && d.located
            ? compass(arsenal::bearing(g.lat,g.lon,d.lat,d.lon),arsenal::distance(g.lat,g.lon,d.lat,d.lon)/far,red,true)
            : blip(d.mac,6,arsenal::range(d.rssi),gold,d.airborne);
    }
    fx::radar(BoxX,BoxY,Box,sweep(now,3000),{b,count},fresh);
    if (!text) return;
    if (!count) {
        say("Listening for Remote ID");
        empty("Many drones broadcast their ID, position and pilot position. They show up here from Bluetooth and Wi-Fi. With a GPS connected, the display points to them, north up.");
        return;
    }
    char s[60],far1[12];
    distanceText(far1,sizeof(far1),far);
    if (here) snprintf(s,sizeof(s),Small?"%d heard, edge %s":"%d heard. North up, edge %s",count,far1);
    else snprintf(s,sizeof(s),Small?"%d heard":"%d heard. Angle is not a direction",count);
    say(s);
    for (int i=0;i<Cards;++i) {
        if (i>=count) { card(i,nullptr); continue; }
        auto &d=list[i]; Card c{};
        if (d.id[0]) snprintf(c.title,sizeof(c.title),"%s",d.id); else { macText(d.mac,c.title); }
        snprintf(c.badge,sizeof(c.badge),"%d",d.rssi);
        if (view==1) {
            if (d.located) snprintf(c.note,sizeof(c.note),"At %.5f, %.5f",d.lat,d.lon);
            else snprintf(c.note,sizeof(c.note),"Position not sent yet");
        } else if (view==2) {
            if (d.pilot) snprintf(c.note,sizeof(c.note),"Pilot %.5f, %.5f",d.pilotLat,d.pilotLon);
            else snprintf(c.note,sizeof(c.note),"Pilot position not sent");
        } else {
            char where[24]="",part[12];
            if (here && d.located) {
                distanceText(part,sizeof(part),arsenal::distance(g.lat,g.lon,d.lat,d.lon));
                snprintf(where,sizeof(where),"%s %s  ",part,arsenal::compass(arsenal::bearing(g.lat,g.lon,d.lat,d.lon)));
            }
            int n=snprintf(c.note,sizeof(c.note),"%s%s",where,!d.airborne?"On the ground":Small && where[0]?"":"Flying");
            float up=std::isnan(d.height)?d.alt:d.height;
            if (!std::isnan(up)) n+=snprintf(c.note+n,sizeof(c.note)-n,"  %d m up",int(up));
            if (!std::isnan(d.speed) && !(Small && where[0])) snprintf(c.note+n,sizeof(c.note)-n,"  %d km/h",int(d.speed*3.6f));
        }
        c.hot=d.airborne;
        card(i,&c);
    }
}
void turn() {
    view=(view+1)%3; textAt=0;
    button(0,400,view==0?"Show position":view==1?"Show pilot":"Show flight");
}
}

// ---- Deauth Alarm ----
namespace deauth {
constexpr int Slots=120;                 // half seconds shown on the trace
uint8_t bins[Slots]; int at=0;
uint32_t slotAt=0, before=0, total=0, framesBefore=0;
struct Event { live::Blow b; uint32_t when; } events[3]; int logged=0;
const uint8_t channels[]={1,2,3,4,5,6,7,8,9,10,11,12,13};
bool running=false, silent=false, listed=false;
char word[20];
void open() {
    stop();
    memset(bins,0,sizeof(bins)); logged=0; running=silent=listed=false; word[0]=0;
    live::blows.clear(); before=live::kicks; total=0; framesBefore=live::frames; slotAt=millis();
    frame(Page::Deauth,"DEAUTH ALARM",Tool::Deauth);
    button(0,400,"Clear"); button(400,400,"Home");
}
int recent(int slots) { int n=0; for (int i=0;i<slots;++i) n+=bins[(at+Slots-i)%Slots]; return n; }
void listen(uint32_t now) {
    bool c5=dualband::canListen();
    // With its own sniffer the board covers 2.4 GHz and leaves 5 GHz to the C5.
    if (c5) dualband::setMode(sniff::Native?"SNIFF5":"SNIFF");
    if (sniff::Native && !sniff::active() && now-enteredAt>200) { if (openWifi()) sniff::start(channels,sizeof(channels),250); }
    sniff::tick(now);
    running=c5 || sniff::active();
    live::Blow b;
    while (live::blows.take(b)) {
        memmove(events+1,events,2*sizeof(Event));
        events[0]={b,now}; logged=std::min(logged+1,3);
    }
    while (now-slotAt>=500) {
        slotAt+=500; at=(at+1)%Slots;
        uint32_t k=live::kicks;
        bins[at]=std::min<uint32_t>(255,k-before);
        total+=k-before; before=k;
    }
}
const char *who(const uint8_t *mac,char *buf,size_t n) {
    static const uint8_t all[6]={255,255,255,255,255,255};
    if (!memcmp(mac,all,6)) { snprintf(buf,n,"everyone"); return buf; }
    char text[18]; macText(mac,text);
    for (int i=0;i<count;++i) if (!bluetooth && !strcmp(aps[i].address,text)) { snprintf(buf,n,"%.16s",aps[i].name); return buf; }
    snprintf(buf,n,"%s",Small?text+9:text);
    return buf;
}
void draw(uint32_t now,bool text) {
    const int x=Small?6:30, w=W-2*x, ty=Small?54:160, th=Small?68:220;
    if (fresh) scope(x,ty,w,th);
    const bool off=!running && now-enteredAt>1500;
    const int y=ty+th+(Small?5:22), pitch=Small?26:72;
    if (off!=silent) { silent=off; word[0]=0; panel.fillRect(0,y,W,Floor-y,black); text=true; }
    int busy=recent(20);                 // last ten seconds
    float drift=now/1000.f;
    float into=std::min(1.f,(now-slotAt)/500.f), per=(w-2*Rim)/float(Slots-2);
    fx::trace(x+Rim,ty+Rim,w-2*Rim,th-2*Rim,[&](int px) {
        float s=px/per+into;
        int back=Slots-1-int(s);
        float f=fx::fraction(s), hit=0;
        if (back>=0) {
            int n=bins[(at+Slots-back)%Slots];
            if (n) hit=std::min(.78f,.22f+n*.05f)*std::max(0.f,1-std::fabs(f-.5f)*2.4f);
        }
        return .13f+.035f*std::sin(px*(Small?.13f:.032f)+drift*3)+.02f*std::sin(px*(Small?.31f:.075f)-drift*5)+hit;
    },fx::Even{busy?gold:darkwatch::brass,uint16_t(busy?15:11)});
    if (!text) return;
    if (off) {
        if (word[0]) return;
        strcpy(word,"-");
        line(x,Top-(Small?1:4),w,Small?"NO SNIFFER":"NO SNIFFER CONNECTED",Title,red);
        wrap(x,y,w,noC5(),Body,light);
        return;
    }
    const char *now1=!busy?"ALL QUIET":busy<10?"DEAUTHS HEARD":"LIKELY ATTACK";
    if (strcmp(word,now1)) { strcpy(word,now1); line(x,Top-(Small?1:4),w/2,word,Title,busy<10?gold:red); }
    char s[90];
    uint32_t heard=live::frames-framesBefore;
    if (Small) snprintf(s,sizeof(s),"ch %u   %lu deauths",unsigned(live::channel),(unsigned long)total);
    else snprintf(s,sizeof(s),"ch %u   %lu frames   %lu deauths",unsigned(live::channel),(unsigned long)heard,(unsigned long)total);
    line(W/2,Top+(Small?2:8),W/2-x,s,Fine,sand);
    if (logged && !listed) { listed=true; panel.fillRect(0,y,W,Floor-y,black); }
    for (int i=0;i<3;++i) {
        int top=y+i*pitch;
        if (i>=logged) {
            if (!i) {
                line(x,top,w,"No device has been told to leave its network.",Body,light);
                line(x,top+(Small?16:44),w,"One or two now and then is normal roaming.",Fine,sand);
            }
            continue;
        }
        char from[20],to[20];
        auto &e=events[i];
        who(e.b.kick.from,from,sizeof(from)); who(e.b.kick.to,to,sizeof(to));
        snprintf(s,sizeof(s),"%s told %s to leave",from,to);
        line(x,top,w,s,Small?Fine:Body,i?light:gold);
        snprintf(s,sizeof(s),"ch %d   %d dBm   reason %u   %lu s ago",e.b.channel,e.b.rssi,e.b.kick.reason,(unsigned long)((now-e.when)/1000));
        line(x,top+(Small?12:44),w,s,Fine,sand);
    }
}
}

// ---- Zigbee Scan ----
namespace zigbee {
struct Net { uint16_t pan, nodes[8]; int seen; uint8_t channel; bool thread; int rssi; uint32_t last; };
constexpr int Max=12;
Net nets[Max]; int count=0;
float tall[16], lit[16]; uint32_t frames[16];
void open() {
    stop();
    count=0; memset(tall,0,sizeof(tall)); memset(lit,0,sizeof(lit));
    for (int i=0;i<16;++i) { dualband::energy[i]={}; frames[i]=0; }
    frame(Page::Zigbee,"ZIGBEE SCAN",Tool::Zigbee);
    button(0,400,"Clear list"); button(400,400,"Home");
    for (int i=0;i<16;i+=Small?3:1) {
        char n[4]; snprintf(n,sizeof(n),"%d",11+i);
        darkwatch::center(BoxX+i*(Box/16),BoxY+Box-(Small?13:30),Box/16,Small?12:30,n,Fine,sand);
    }
}
void listen(uint32_t now) {
    if (dualband::canListen()) dualband::setMode("ZIGBEE");
    dualband::Zigbee z;
    while (dualband::meshes.take(z)) {
        int i=0;
        while (i<count && (nets[i].pan!=z.pan || nets[i].channel!=z.channel)) ++i;
        if (i==count) {
            if (count==Max) continue;
            nets[count++]={}; nets[i].pan=z.pan; nets[i].channel=z.channel; nets[i].rssi=z.rssi;
        }
        auto &n=nets[i];
        n.rssi=(n.rssi*3+z.rssi)/4; n.thread|=z.thread; n.last=now;
        int k=0;
        while (k<n.seen && n.nodes[k]!=z.source) ++k;
        if (k==n.seen && k<8 && z.source<0xFFF8) n.nodes[n.seen++]=z.source;
    }
}
void draw(uint32_t now,bool text) {
    bool on=dualband::canListen();
    int here=live::channel-11;
    for (int i=0;i<16;++i) {
        auto &e=dualband::energy[i];
        float goal=e.at?std::clamp((e.dbm+98)/55.f,.04f,1.f):on?.03f:.10f+.08f*std::sin(now/600.f+i*.7f);
        tall[i]+=(goal-tall[i])*.25f;
        lit[i]*=.90f;
        if (e.frames!=frames[i]) { frames[i]=e.frames; lit[i]=1; }
    }
    // Honeycomb columns: height is radio energy, brightness is heard traffic.
    const int cell=Box/16, h=Box-(Small?16:36), row=Small?5:14;
    float shine=fx::fraction(now/2200.f)*(h+80)-40;
    darkwatch::paint(BoxX,BoxY,cell*16,h,[&](int x,int y)->uint16_t {
        int i=x/cell,u=x%cell,up=h-1-y;
        if (u<1 || u>=cell-(Small?1:3)) return black;
        int k=up/row,v=up%row;
        if (v>=row-(Small?1:3)) return black;
        // Clip the corners of each brick.
        int cx=std::min(u-1,cell-(Small?2:4)-u),cy=std::min(v,row-(Small?2:4)-v);
        if (!Small && cx+cy<3) return black;
        bool full=(k+.5f)*row<tall[i]*h;
        if (!full) return blend(black,darkwatch::outline,i==here && on?5:2);
        uint16_t c=blend(ruby,gold,std::min(15,k*15*row/h+int(lit[i]*8)));
        float d=std::fabs(up-shine);
        return d<30?blend(c,light,unsigned((30-d)/5)):c;
    });
    if (!text) return;
    if (!on) { say("C5 scanner not connected",red); empty(noC5()); return; }
    char s[60];
    if (!count) {
        snprintf(s,sizeof(s),"Listening on channel %d",std::clamp(here+11,11,26)); say(s);
        empty("Bars show radio energy on channels 11 to 26, Wi-Fi included. Zigbee, Thread and Matter networks appear here when their devices talk.");
        return;
    }
    std::sort(nets,nets+count,[](const Net &a,const Net &b){ return a.rssi>b.rssi; });
    snprintf(s,sizeof(s),"%d network%s heard",count,count==1?"":"s"); say(s);
    for (int i=0;i<Cards;++i) {
        if (i>=count) { card(i,nullptr); continue; }
        auto &n=nets[i]; Card c{};
        snprintf(c.title,sizeof(c.title),"%s %04X",n.thread?"Thread":"Zigbee",n.pan);
        snprintf(c.badge,sizeof(c.badge),"%d",n.rssi);
        snprintf(c.note,sizeof(c.note),"Channel %d   %d%s device%s",n.channel,n.seen,n.seen==8?"+":"",n.seen==1?"":"s");
        card(i,&c);
    }
}
}

// ---- Security Check ----
namespace audit {
static_assert(WIFI_AUTH_WPA3_PSK==6 && WIFI_AUTH_OWE==9 && WIFI_AUTH_WPA_ENTERPRISE==16,"arsenal::grade() uses these numbers");
bool pending=false;
uint8_t order[Capacity]; char letter[Capacity]; bool twin[Capacity];
int tally[5], weak=0, copies=0;
int shelf(char c) { return c=='F'?4:c-'A'; }
uint16_t ink(int i) { constexpr uint16_t c[]={light,gold,darkwatch::brass,0xDA45,red}; return c[i]; }
const char *why(int i) { return twin[i]?"Seen open and locked":arsenal::grade(aps[i].security,aps[i].wps).why; }
void start() { pending=true; bluetooth=false; scan(); }
void open() {
    pending=false; offset=0; weak=copies=0;
    memset(tally,0,sizeof(tally));
    for (int i=0;i<count;++i) {
        order[i]=i; twin[i]=false;
        letter[i]=arsenal::grade(aps[i].security,aps[i].wps).letter;
        ++tally[shelf(letter[i])]; weak+=letter[i]>='D';
        for (int k=0;k<count && !twin[i];++k)
            twin[i]=k!=i && strcmp(aps[i].name,"[Hidden]") && !strcmp(aps[i].name,aps[k].name) && arsenal::twins(aps[i].security,aps[k].security);
        copies+=twin[i];
    }
    std::stable_sort(order,order+count,[](int a,int b){ return twin[a]!=twin[b]?twin[a]:letter[a]>letter[b]; });
    frame(Page::Security,"SECURITY CHECK",Tool::Security);
    button(0,160,"Home"); button(160,240,"Rescan"); button(400,200,"Prev page"); button(600,200,"Next page");
    const int pitch=Box/5, size=pitch-(Small?4:14);
    for (int i=0;i<5;++i) {
        // A shield per grade.
        int top=BoxY+i*pitch;
        darkwatch::paint(BoxX,top,size,size,[&](int u,int v)->uint16_t {
            int cut=std::max(0,v-size/2);
            int d=std::min({u-cut,size-1-cut-u,v});
            return d<0?black:d<(Small?1:3)?ink(i):blend(black,ink(i),tally[i]?3:1);
        });
        char s[8]; snprintf(s,sizeof(s),"%c","ABCDF"[i]);
        uint16_t c=ink(i), bg=blend(black,c,tally[i]?3:1);
        darkwatch::text(BoxX+(size-darkwatch::measure(Title,s))/2,top+(size-Title.height)/2-(Small?2:6),s,Title,c,bg);
        snprintf(s,sizeof(s),"%d",tally[i]);
        darkwatch::text(BoxX+Box-(Small?20:64),top+(size-Title.height)/2,s,Title,tally[i]?light:darkwatch::outline);
    }
}
void draw(uint32_t now,bool text) {
    const int pitch=Box/5, size=pitch-(Small?4:14), x0=size+(Small?6:22), w=Box-x0-(Small?24:80), h=Small?8:26;
    int peak=std::max(1,*std::max_element(tally,tally+5));
    float grow=std::min(1.f,(now-enteredAt)/900.f); grow=1-(1-grow)*(1-grow);
    float shine=fx::fraction(now/2600.f)*1.6f-.3f;
    for (int i=0;i<5;++i) {
        int full=int(w*grow*tally[i]/peak);
        if (tally[i]) full=std::max(full,Small?3:8);
        darkwatch::paint(BoxX+x0,BoxY+i*pitch+(size-h)/2,w,h,[&](int x,int y)->uint16_t {
            int edge=std::min(y,h-1-y);
            if (x>=full) return edge==0 || x==w-1?blend(black,darkwatch::outline,8):black;
            uint16_t c=blend(ruby,ink(i),4+11*x/w);
            c=blend(c,black,edge<(Small?1:4)?5-edge:0);
            float d=std::fabs(x/float(w)-shine-i*.05f);
            return d<.10f?blend(c,light,unsigned((.10f-d)*110)):c;
        });
    }
    if (!text) return;
    char s[70];
    if (failed) { say("Scan failed. Tap Rescan",red); empty("The Wi-Fi radio did not answer."); return; }
    if (!count) { say("No networks heard"); empty("Tap Rescan to listen again."); return; }
    if (copies) snprintf(s,sizeof(s),Small?"Possible fake copy":"Possible fake copy, see the top");
    else if (weak) snprintf(s,sizeof(s),"%d network%s, %d weak",count,count==1?"":"s",weak);
    else snprintf(s,sizeof(s),"%d network%s, none weak",count,count==1?"":"s");
    say(s,copies?red:sand);
    for (int i=0;i<Cards;++i) {
        int k=offset+i;
        if (k>=count) { card(i,nullptr); continue; }
        int n=order[k]; Card c{};
        snprintf(c.title,sizeof(c.title),"%s",aps[n].name);
        snprintf(c.note,sizeof(c.note),"%s",why(n));
        snprintf(c.badge,sizeof(c.badge),"%c",letter[n]);
        c.hot=twin[n] || letter[n]>='D';
        card(i,&c);
    }
}
void pick(int i) {
    int k=offset+i;
    if (i<0 || k>=count) return;
    focus=order[k]; first=focus-focus%Rows; fieldPage=0;
    stop(); details();
}
}

// ---- LAN Scan ----
namespace hosts {
void open() {
    if (WiFi.status()!=WL_CONNECTED) { net::note="Join a network first, then open LAN Scan."; net::menu(); return; }
    stop(); offset=0;
    frame(Page::Hosts,"LAN SCAN",Tool::Lan);
    button(0,160,"Home"); button(160,240,"Rescan"); button(400,200,"Prev page"); button(600,200,"Next page");
    arp::start();
}
void draw(uint32_t now,bool text) {
    static fx::Blip b[arp::Max];
    uint32_t gateway=ntohl(uint32_t(WiFi.gatewayIP())), own=ntohl(uint32_t(WiFi.localIP()));
    for (int i=0;i<arp::found;++i) {
        // The angle is the last part of the address: .0 at the top, clockwise.
        int last=arp::hosts[i].ip&255;
        bool known=arp::hosts[i].ip==gateway || arp::hosts[i].ip==own;
        b[i]=compass(last*360/256.0,.45f+.18f*(last%4),known?light:gold,true);
    }
    // While scanning, the beam points at the address being asked.
    int beam=arp::running?(arp::next+192)&255:sweep(now,7000);
    fx::radar(BoxX,BoxY,Box,beam,{b,arp::found},fresh || arp::next<16);
    if (!text) return;
    char s[70];
    if (arp::running) snprintf(s,sizeof(s),"%d found, %d%%",arp::found,arp::progress());
    else snprintf(s,sizeof(s),"%d devices, %d-%d shown",arp::found,offset+1,std::min(offset+Cards,arp::found));
    say(s);
    for (int i=0;i<Cards;++i) {
        int k=offset+i;
        if (k>=arp::found) { card(i,nullptr); continue; }
        auto &h=arp::hosts[k]; Card c{};
        snprintf(c.title,sizeof(c.title),"%u.%u.%u.%u",unsigned(h.ip>>24),unsigned(h.ip>>16)&255,unsigned(h.ip>>8)&255,unsigned(h.ip)&255);
        char mac[18]; macText(h.mac,mac);
        const char *role=h.ip==own?"HEXDECK":h.ip==gateway?"Router":(h.mac[0]&2)?"Private":"";
        if (Small) snprintf(c.note,sizeof(c.note),"%s %s",*role?role:"MAC",mac+9);
        else snprintf(c.note,sizeof(c.note),"%s  %s",mac,role);
        c.hot=h.ip==own || h.ip==gateway;
        card(i,&c);
    }
}
}

// ---- GPS ----
namespace gps {
char last[6][48];
void open() {
    stop();
    for (auto &l:last) l[0]=0;
    frame(Page::Gps,"GPS",Tool::Gps);
    button(0,400,"Field Logger"); button(400,400,"Home");
    if (!Small) darkwatch::center(BoxX,BoxY-26,Box,26,"N",Fine,gold);
}
void field(int i,const char *s,const Face &face,uint16_t ink) {
    if (!strcmp(last[i],s)) return;
    snprintf(last[i],sizeof(last[i]),"%s",s);
    static const int y[]={0,1,2,3,4,5};
    int pitch=Small?26:80;
    line(ColX,CardY+y[i]*pitch,ColW,s,face,ink);
}
void draw(uint32_t now,bool text) {
    auto &g=live::gps;
    fx::Blip b[24]; int n=0;
    bool heard=g.heardAt && now-g.heardAt<5000;
    if (heard) for (int i=0;i<g.skyCount;++i) {
        auto &s=g.sky[i];
        b[n++]=compass(s.azimuth,1-std::min<int>(s.elevation,90)/90.f,s.snr>=30?gold:s.snr?darkwatch::brass:darkwatch::outline,s.snr>=30);
    }
    fx::radar(BoxX,BoxY,Box,sweep(now,6000),{b,n},fresh);
    if (!text) return;
    if (!heard) {
        say("No GPS heard yet");
        if (last[0][0]) for (auto &l:last) l[0]=0;
        empty(HEXDECK_GPS_HINT);
        return;
    }
    if (shown[0][0]=='=') { panel.fillRect(ColX,CardY,ColW,Floor-CardY,black); shown[0][0]=0; }
    char s[60];
    bool fix=arsenal::current(g,now);
    snprintf(s,sizeof(s),fix?"Fix with %d of %d satellites":"Searching, %d used, %d in view",g.used,g.inView);
    say(s,fix?gold:sand);
    snprintf(s,sizeof(s),fix?"%.6f":"Latitude --",g.lat); field(0,s,Title,light);
    snprintf(s,sizeof(s),fix?"%.6f":"Longitude --",g.lon); field(1,s,Title,light);
    snprintf(s,sizeof(s),fix?"%d m above sea level":"Altitude --",int(g.alt)); field(2,s,Body,gold);
    snprintf(s,sizeof(s),fix?"%.1f km/h  %.2s":"Speed --",g.speed,g.speed>2?arsenal::compass(g.course):""); field(3,s,Body,gold);
    snprintf(s,sizeof(s),"%.23s UTC",g.time[0]?g.time:"--"); field(4,s,Body,sand);
    field(5,fix?"Saved with logger rounds":"Needs a clear view of the sky",Fine,sand);
}
}

// ---- dispatch ----
bool open(Page p) {
    return p==Page::Finder || p==Page::Tracker || p==Page::Drone || p==Page::Deauth ||
           p==Page::Zigbee || p==Page::Security || p==Page::Hosts || p==Page::Gps;
}
void tick(uint32_t now) {
    switch (page) {
    case Page::Finder: if (finder::address[0]) finder::listen(now); break;
    case Page::Tracker: tracker::listen(now); break;
    case Page::Drone: drone::listen(now); break;
    case Page::Deauth: deauth::listen(now); break;
    case Page::Zigbee: zigbee::listen(now); break;
    case Page::Hosts: if (arp::tick(now) && !arp::running) textAt=0; break;
    default: break;
    }
    // With Motion off the instruments still follow the data twice a second.
    bool moving=darkwatch::rain::enabled;
    if (moving?!fx::due(now):(drawnAt && now-drawnAt<500)) return;
    if (!moving) fresh=true;
    drawnAt=now?now:1;
    bool text=!textAt || now-textAt>=500;
    if (text && page!=Page::Finder) textAt=now?now:1;
    if (moving) {
        fx::ruleTick(now);
        if (darkwatch::markIndex>=0) darkwatch::toolMark(darkwatch::markIndex,0,fx::heartbeat(now,2600));
    }
    switch (page) {
    case Page::Finder: finder::draw(now); break;
    case Page::Tracker: tracker::draw(now,text); break;
    case Page::Drone: drone::draw(now,text); break;
    case Page::Deauth: deauth::draw(now,text); break;
    case Page::Zigbee: zigbee::draw(now,text); break;
    case Page::Security: audit::draw(now,text); break;
    case Page::Hosts: hosts::draw(now,text); break;
    case Page::Gps: gps::draw(now,text); break;
    default: break;
    }
    fresh=false;
}
void tap(int x,int y) {
    if (y<420) {
        int i=cardAt(x,y);
        if (page==Page::Tracker) tracker::pick(i);
        else if (page==Page::Security) audit::pick(i);
        return;
    }
    switch (page) {
    case Page::Finder:
        if (x<520) { bluetooth=x>=260; scan(); } else home();
        return;
    case Page::Tracker: if (x<400) { tracker::count=0; textAt=0; } else home(); return;
    case Page::Drone: if (x<400) drone::turn(); else home(); return;
    case Page::Deauth: if (x<400) deauth::open(); else home(); return;
    case Page::Zigbee: if (x<400) zigbee::open(); else home(); return;
    case Page::Gps: if (x<400) { stop(); logger::open(); } else home(); return;
    case Page::Security: case Page::Hosts: {
        bool lan=page==Page::Hosts;
        if (x<160) home();
        else if (x<400) { if (lan) hosts::open(); else audit::start(); }
        else page4(lan?arp::found:count,x<600?-1:1);
        return; }
    default: return;
    }
}
}
