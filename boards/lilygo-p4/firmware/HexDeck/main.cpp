#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <Preferences.h>
#include <ESPmDNS.h>
#include <ping/ping_sock.h>
#include "Monitor.h"
#include "ColorBoard.h"
#include "Radio.h"
#include "LongRange.h"
#include <esp_random.h>
#include "FieldCard.h"
#include "DualBand.h"
#ifdef HEXDECK_LINK_AIR
#include "AirLink.h"
#endif
#ifdef HEXDECK_WEB
#include "Qr.h"
#include "WebUi.h"
#endif
#ifdef HEXDECK_C6
#include "C6Radio.h"
#endif
#include "Ota.h"
#include "Join.h"
#include "Makers.h"
#include "Ward.h"
#include <cstdarg>
#include <algorithm>


namespace {
ColorDisplay display;
constexpr int Capacity = 128;
#ifdef HEXDECK_INK
constexpr int Rows = 4, RowTop = 104, RowStep = 78, RowTall = 73, RowWide = 800;
#elif defined(HEXDECK_POCKET)
constexpr int Rows = 2, RowTop = 104, RowStep = 150, RowTall = 140, RowWide = 800;
#else
constexpr int Rows = 5, RowTop = 138, RowStep = 55, RowTall = 50, RowWide = 548;
#endif
enum class Page { Home, Scanning, List, Detail, TouchTest, Logger, Network, Keyboard, Join, Lan, Ping, Services, Chart, Watch, Settings, Update,
                  Finder, Tracker, Drone, Deauth, Zigbee, Security, Hosts, Gps, Guard, Fake, Cams, Pair, Spectrum, Fpv, Crowd, Gadgets, Room, Web };
Page page = Page::Home;
bool bluetooth = false;
int fieldPage = 0, fieldPages = 1, homePage = 0;
uint32_t scanStart = 0;
struct AccessPoint {
    char name[33], address[18];
    int rssi, channel;
    wifi_auth_mode_t security;
    bool wps;
};
AccessPoint aps[Capacity];
int total = 0, count = 0, focus = 0, first = 0;
bool ready = false, touchReady = false, failed = false;
const char *security(wifi_auth_mode_t s) {
    switch (s) {
    case WIFI_AUTH_OPEN: return "Open";
    case WIFI_AUTH_WEP: return "WEP";
    case WIFI_AUTH_WPA_PSK: return "WPA";
    case WIFI_AUTH_WPA2_PSK: return "WPA2";
    case WIFI_AUTH_WPA_WPA2_PSK: return "WPA/WPA2";
    case WIFI_AUTH_WPA3_PSK: case WIFI_AUTH_WPA3_EXT_PSK: return "WPA3";
    case WIFI_AUTH_WPA3_EXT_PSK_MIXED_MODE: return "WPA3 mixed";
    case WIFI_AUTH_WPA2_WPA3_PSK: return "WPA2/WPA3";
    case WIFI_AUTH_ENTERPRISE: return "WPA2 Enterprise";
    case WIFI_AUTH_WPA_ENTERPRISE: return "WPA Enterprise";
    case WIFI_AUTH_WPA3_ENTERPRISE: return "WPA3 Enterprise";
    case WIFI_AUTH_WPA2_WPA3_ENTERPRISE: return "WPA2/3 Enterprise";
    case WIFI_AUTH_WPA3_ENT_192: return "WPA3 Ent. 192";
    case WIFI_AUTH_OWE: return "Enhanced Open";
    case WIFI_AUTH_DPP: return "DPP";
    case WIFI_AUTH_WAPI_PSK: return "WAPI";
    default: return "Unknown";
    }
}
using darkwatch::fx::brief;
void label(int x,int y,const char *value,int size=2) {
#ifdef HEXDECK_POCKET
    darkwatch::sheet::put(x,y,value,size);      // laid out later, a page at a time
    return;
#endif
    int left=ColorDisplay::px(x),top=ColorDisplay::py(y);
#ifdef HEXDECK_INK
    // The largest face that fits beside the tool artwork; long texts wrap.
    uint16_t ink=!strncmp(value,"ALERT:",6)?red:size==3?gold:light;
    top-=8;
    int room=(darkwatch::markIndex>=0 && top+56>darkwatch::markTop && top<darkwatch::markTop+244?986:W-4)-left;
    if (size==3 && darkwatch::measure(assets::bold,value)<=room) { darkwatch::text(left,top-4,value,assets::bold,ink); return; }
    if (darkwatch::measure(assets::data,value)<=room) { darkwatch::text(left,top,value,assets::data,ink); return; }
    for (size_t most=std::max(1,room/assets::small.width);*value;top+=assets::small.height) {
        size_t n=std::min(most,strlen(value));
        if (value[n]) for (size_t k=n;k>most/2;--k) if (value[k]==' ') { n=k; break; }
        darkwatch::text(left,top+4,std::string(value,n).c_str(),assets::small,ink);
        value+=n;
        while (*value==' ') ++value;
    }
    return;
#else
    auto &face=(size==1 || strlen(value)*18+left>W-4)?assets::small:assets::data;
    uint16_t color=size==3?gold:light;
    if (!strncmp(value,"ALERT:",6)) color=red;
    if (size==3 && darkwatch::measure(assets::bold,value)+left<W-4) {
        darkwatch::text(left,top-4,value,assets::bold,color);
        return;
    }
    int width=(W-left-2)/face.width;
    if (width<=0) return;
    for (int i=0;value[i];) {
        std::string line(value+i,std::min<size_t>(width,strlen(value+i)));
        darkwatch::text(left,top-4,line.c_str(),face,color);
        top+=face.height;
        i+=line.size();
    }
#endif
}
Preferences prefs;
bool prefsReady=false;
uint8_t logIndex=1,watchIndex=1;
const int logTimes[]={30,60,120,300},watchTimes[]={10,30,60,120};
int watchSeconds(){return watchTimes[watchIndex];}
#include "Keys.h"
void header(const char *title) {
    keys::controls=0;
    darkwatch::heading(title,page==Page::Detail);
}
void button(int x,int width,const char *name,bool selected=false) {
    keys::add(x,width);
    int left=ColorDisplay::px(x);
    darkwatch::control(left,ColorDisplay::px(x+width)-left,name,selected);
}
#include "Demo.h"
// Who made a radio, from its printed address, or nullptr.
const char *maker(const char *address,bool ap=true) {
    uint8_t mac[6];
    if (!dualband::parseMac(address,mac)) return nullptr;
    return ap?makers::ofRadio(mac):makers::find(mac);
}
#ifdef HEXDECK_INK
#include "InkPages.h"
#else
#include "Results.h"
#endif
namespace tools { void stop(); void findSelected(); namespace guard { extern bool replacing; const char *verb(const AccessPoint &); const char *notice(); } }
void home() {
    tools::stop();
    page=Page::Home;
    darkwatch::menu(homePage,touchReady);
}
char surveyNote[80]{};                // why this board did the survey instead of the scanner
bool surveyPart=false;               // the scanner stopped halfway
void showList() {
    page = Page::List;
    header(bluetooth ? "BLE EXPLORER" : "WI-FI SURVEY");
    char info[96];
    if (failed) snprintf(info,sizeof(info),"C6 radio error. Retry or check ESP-Hosted firmware.");
    else if (!bluetooth && surveyNote[0]) snprintf(info,sizeof(info),brief("%s %d APs on 2.4 GHz by this board","%s 2.4 GHz only"),surveyNote,total);
    else if (!bluetooth && surveyPart) snprintf(info,sizeof(info),brief("The scanner stopped halfway: %d APs, not all","Stopped halfway: %d APs"),total);
    else if (!count) snprintf(info,sizeof(info),"No %s heard. Tap Rescan.",bluetooth?"advertisers":"access points");
    else if (auto alert=bluetooth?nullptr:tools::guard::notice()) snprintf(info,sizeof(info),"%s",alert);
    else if (bluetooth) snprintf(info,sizeof(info),brief("%d advertisers%s  |  %d-%d  |  strongest first","%d devices%s, %d-%d, strongest first"),count,count==ble::Limit?" (limit)":"",first+1,std::min(first+Rows,count));
    else snprintf(info,sizeof(info),brief("%d APs heard  |  %d-%d of %d  |  strongest first","%d heard, %d-%d of %d, strongest first"),
                  total, first+1, std::min(first+Rows,count), count);
    label(15,72,info);
    surveyRows();
    button(0,160,"Home");
    button(160,240,"Rescan");
    button(400,200,"Prev page");
    button(600,200,"Next page");

}
void details() {
    page = Page::Detail;
    if (bluetooth) {
        const auto &d=ble::devices[focus];
        auto fields=adv::decode(d.payload,d.length);
        fields.lines.push_back(d.length ? "Raw  "+adv::hex(d.payload,d.length) : "No advertising payload");
        constexpr int perPage=darkwatch::fx::Tiny?32:darkwatch::fx::Large?3:5, pitch=darkwatch::fx::Large?66:39;
        fieldPages=(fields.lines.size()+perPage-1)/perPage;
        header("BLE ADVERTISEMENT");
        label(16,75,d.name,3);
        char line[100];
        auto by=d.randomAddress?nullptr:maker(d.address,false);
        snprintf(line,sizeof(line),brief("%s  |  %s  |  %d dBm","%s  %.18s  %d dBm"),d.address,d.randomAddress?"Random address":by?by:"Public address",d.rssi);
        label(16,126,line);
        snprintf(line,sizeof(line),"%s  |  %u bytes  |  Fields %d/%d",d.connectable?"Connectable":"Non-connectable",d.length,fieldPage+1,fieldPages);
        label(16,165,line);
        for (size_t i=fieldPage*perPage;i<fields.lines.size() && i<size_t((fieldPage+1)*perPage);++i) {
            const auto &text=fields.lines[i];
            label(16,214+pitch*(i%perPage),text.c_str(),text.size()>63?1:2);
        }
        button(0,160,"Results"); button(160,160,brief("Prev fields","Prev"));
        button(320,160,brief("Next fields","Next")); button(480,160,brief("Find signal","Find")); button(640,160,"Home");
        return;
    }
    auto &ap = aps[focus];
    header("ACCESS POINT");
    darkwatch::toolMark(0);
    label(18,95,ap.name,3);
    char line[80];
    snprintf(line,sizeof(line),"BSSID     %s",ap.address); label(18,154,line);
    auto by=maker(ap.address);
    snprintf(line,sizeof(line),"Maker     %s",by?by:"Not listed"); label(18,204,line);
    snprintf(line,sizeof(line),"Channel   %d   /   %s GHz",ap.channel,ap.channel>14?"5":"2.4"); label(18,254,line);
    snprintf(line,sizeof(line),"Signal    %d dBm",ap.rssi); label(18,304,line);
    snprintf(line,sizeof(line),"Security  %s",security(ap.security)); label(18,354,line);
    auto verb=tools::guard::verb(ap);
    button(0,160,"Results"); button(160,160,brief("Find signal","Find")); button(320,160,verb,!strcmp(verb,"Guarded")); button(480,160,"Join"); button(640,160,"Home");

}
void scan();
namespace logger {
bool active=false, automatic=false;
uint32_t nextRound=0, sessionStart=0, elapsed=0;
unsigned saved=0, wifiCount=0;
int lastWifi=0,lastBle=0,added=0,missing=0,mapped=0;       // mapped: rows for wigle.net
char folder[32]{},stamp[24]{},message[90]{};
std::vector<field::Key> previous;
void screen() {
    page=Page::Logger;
    header("FIELD LOGGER");
    darkwatch::toolMark(4);
    label(18,82,message[0]?message:"Save Wi-Fi and BLE observations together.");
    char line[96];
    if (saved) {
        snprintf(line,sizeof(line),"%s/R%06u.CSV",folder,saved); label(18,142,line);
        snprintf(line,sizeof(line),brief("Last saved: %d Wi-Fi APs   %d BLE advertisers","Saved: %d Wi-Fi, %d BLE"),lastWifi,lastBle);
        label(18,198,line);
        if (saved==1) label(18,252,brief("Baseline saved. Scan again to compare.","Baseline saved. Scan again."));
        else {
            snprintf(line,sizeof(line),brief("%d new   |   %d not seen this round","%d new, %d not seen"),added,missing);
            label(18,252,line);
        }
    } else {
#ifdef HEXDECK_PORTABLE
        label(18,152,"The browser saves each round as a file.");
#else
        label(18,152,"Insert a FAT32 microSD card.");
#endif
        label(18,211,brief("First round sets the comparison baseline.","First round: the baseline."));
        label(18,270,arsenal::current(live::gps,millis())?brief("GPS position is saved, and a file for wigle.net.","GPS: position and WiGLE file."):brief("With a GPS: positions, and a file for wigle.net.","Later rounds show changes."));
    }
    snprintf(line,sizeof(line),brief("Auto interval: %d s after save   |   %s","Auto: %d s after each save, %s"),logTimes[logIndex],automatic?"Running":"Manual"); label(18,340,line);
    button(0,300,"Scan + save"); button(300,280,automatic?"Auto: on":"Auto: off",automatic);
    button(580,220,"Home");
}
void open() {
    saved=0; previous.clear(); folder[0]=message[0]=0;
    active=automatic=false; sessionStart=millis(); screen();
}
void error(const char *s) {
    active=automatic=false; snprintf(message,sizeof(message),"%s",s); screen();
}
bool prepareFolder() {
    field::Card card;
    if (!card.mount()) return false;
    if (*folder) return SD.exists(folder);
    if (!SD.exists("/HEXDECK") && !SD.mkdir("/HEXDECK")) return false;
    char candidate[32];
    for (int i=0;i<8;++i) {
        snprintf(candidate,sizeof(candidate),"/HEXDECK/%08lX",(unsigned long)esp_random());
        if (!SD.exists(candidate) && SD.mkdir(candidate)) {
            strcpy(folder,candidate); return true;
        }
    }
    return false;
}
void readClock() {
    stamp[0]=0;
    lily::clock(stamp,sizeof(stamp));
}
void start() {
    if (demo::enabled) { error("Demo mode is on. Nothing is saved."); return; }
    if (!prepareFolder()) { error("SD unavailable. Check FAT32 card and session folder."); return; }
    if (saved>=999999) { error("Session full. Go Home and open a new session."); return; }
    active=true; readClock(); elapsed=(millis()-sessionStart)/1000;
    bluetooth=false; scan();
}
void toggle() {
    automatic=!automatic;
    if (automatic) start(); else screen();
}
// Rows for wigle.net, or -1 when they could not be written. Only with a position
// and the time from the satellites: a map has no use for the rest.
int wigle(int bleCount) {
    const auto &gps=live::gps;
    if (!arsenal::current(gps,millis()) || !gps.time[0]) return 0;
    field::Spot spot{{},gps.lat,gps.lon,gps.alt,std::min(gps.hdop*5,500.f)};
    memcpy(spot.time,gps.time,sizeof(spot.time));
    std::vector<std::string> rows;
    rows.reserve(wifiCount+bleCount);
    for (unsigned i=0;i<wifiCount;++i) {
        const auto &ap=aps[i];
        if (!field::wigleSkips(ap.name)) rows.push_back(field::wigleWifi(spot,ap.address,ap.name,field::wigleLock(int(ap.security),ap.wps),ap.channel,ap.rssi));
    }
    for (int i=0;i<bleCount;++i) {
        const auto &d=ble::devices[i];
        if (!field::passing(d.address,d.randomAddress)) rows.push_back(field::wigleBle(spot,d.address,d.name,d.rssi,field::wigleMaker(d.payload,d.length)));
    }
    if (rows.empty()) return 0;
    char path[48]; snprintf(path,sizeof(path),"%s/WIGLE.CSV",folder);
    return field::append(path,field::wigleHeader(HEXDECK_VERSION,BoardName),rows)?int(rows.size()):-1;
}
bool save(int bleCount) {
    field::Card card;
    if (!card.mount() || !SD.exists(folder)) return false;
    field::RoundFile file;
    if (!file.begin(folder,saved+1)) return false;
    file.line("round,rtc_local,elapsed_s,radio,status,address,address_type,name,rssi_dbm,channel,security,advertisement_hex,latitude,longitude,altitude_m,satellites");
    char place[64]=",,,,";
    const auto &gps=live::gps;
    if (arsenal::current(gps,millis())) snprintf(place,sizeof(place),",%.6f,%.6f,%.1f,%d",gps.lat,gps.lon,gps.alt,gps.used);
    std::string prefix=std::to_string(saved+1)+","+stamp+","+std::to_string(elapsed)+",";
    file.line(prefix+"session,complete,,,,,,,"+place);
    std::vector<field::Key> current;
    current.reserve(wifiCount+bleCount);
    int fresh=0,gone=0;
    auto row=[&](char kind,const char *address,const char *name,int rssi,const std::string &tail) {
        field::Key key{}; key.kind=kind; snprintf(key.address,sizeof(key.address),"%s",address);
        bool seen=field::contains(previous,key);
        if (!field::contains(current,key)) { current.push_back(key); if (!seen && saved) ++fresh; }
        const char *type=kind=='W'?"bssid":kind=='P'?"public":"random";
        file.line(prefix+(kind=='W'?"wifi,":"ble,")+field::change(!saved,seen)+","+address+","+type+","+
                  field::quotedName(name)+","+std::to_string(rssi)+","+tail+place);
    };
    for (unsigned i=0;i<wifiCount;++i) {
        const auto &ap=aps[i];
        row('W',ap.address,ap.name,ap.rssi,std::to_string(ap.channel)+","+security(ap.security)+",");
    }
    for (int i=0;i<bleCount;++i) {
        const auto &d=ble::devices[i];
        row(d.randomAddress?'R':'P',d.address,d.name,d.rssi,",,"+adv::hex(d.payload,d.length));
    }
    for (const auto &key:previous) if (!field::contains(current,key)) {
        ++gone;
        const char *type=key.kind=='W'?"bssid":key.kind=='P'?"public":"random";
        file.line(prefix+(key.kind=='W'?"wifi,":"ble,")+"not_seen,"+key.address+","+type+",,,,,"+place);
    }
    if (!file.commit()) return false;
    previous.swap(current); ++saved; added=fresh; missing=gone; lastWifi=wifiCount; lastBle=bleCount;
    mapped=wigle(bleCount);
    return true;
}
void finish(int n) {
    if (n<0) { error("BLE scan failed. Round was not saved. Tap to retry."); return; }
    active=false;
    if (!save(n)) { error("SD save failed. Check card. Tap to retry."); return; }
    if (mapped>0) snprintf(message,sizeof(message),brief("Round %u saved and verified. WIGLE.CSV: %d more rows.","Round %u saved. WiGLE: +%d"),saved,mapped);
    else snprintf(message,sizeof(message),mapped?brief("Round %u saved, but WIGLE.CSV could not be written.","Round %u saved, WiGLE failed"):"Round %u saved and verified.",saved);
    nextRound=millis()+logTimes[logIndex]*1000u; screen();
}
}

namespace watch {
char address[18]{},name[33]{};
bool isBle=false,random=false,running=false,inScan=false,leave=false;
uint32_t due=0;
WatchHistory history;
void screen() {
    page=Page::Watch; header("WATCH MODE");
    darkwatch::toolMark(3);
    if (!address[0]) {
        label(18,95,brief("Choose a Wi-Fi AP or BLE advertiser to watch.","Choose a network or device to watch."));
        label(18,153,brief("Open a result and tap Watch in its detail screen.","Open a result, then tap WATCH."));
    } else {
        char line[100];
        label(18,83,name,3);
        snprintf(line,sizeof(line),"%s   %s",isBle?"BLE":"Wi-Fi",address); label(18,136,line);
        if (history.missed>=3) label(18,190,brief("ALERT: missed in 3 or more checks","ALERT: missed 3+ checks"),3);
        else if (history.missed) label(18,190,"Waiting for another sighting",3);
        else label(18,190,"Seen",3);
        if (history.missed==3) HEXDECK_ALARM();
        snprintf(line,sizeof(line),brief("Last signal %d dBm   |   %lu s since last seen","%d dBm, seen %lu s ago"),
                 history.signal,(unsigned long)((millis()-history.lastSeen)/1000)); label(18,246,line);
        if (isBle) label(18,293,random?"Random address; it may rotate.":"Public BLE address");
        else {
            snprintf(line,sizeof(line),brief("Channel %d   |   Changes %u   |   Previous %d","Ch %d, %u changes, before %d"),history.channel,history.channelChanges,history.oldChannel);
            label(18,293,line,strlen(line)>52?1:2);
        }
        snprintf(line,sizeof(line),brief("%s   |   %u checks   |   %u consecutive misses","%s, %u checks, %u missed in a row"),running?"Auto on":"Paused",history.checks,history.missed);
        label(18,352,line);
    }
    button(0,200,brief("Wi-Fi target","Pick Wi-Fi")); button(200,200,brief("BLE target","Pick BLE"));
    button(400,200,running?"Pause":"Resume",running); button(600,200,"Home");
}
void target() {
    isBle=bluetooth;
    const auto &d=ble::devices[isBle?focus:0];
    const auto &a=aps[isBle?0:focus];
    snprintf(address,sizeof(address),"%s",isBle?d.address:a.address);
    snprintf(name,sizeof(name),"%s",isBle?d.name:a.name);
    random=isBle && d.randomAddress;
    history={}; history.signal=isBle?d.rssi:a.rssi; history.channel=isBle?0:a.channel;
    history.lastSeen=millis(); running=true; leave=false; due=millis()+watchSeconds()*1000u;
    screen();
}
void complete(int n) {
    inScan=false;
    if (leave) { leave=running=false; home(); return; }
    if (n<0) {
        running=false; screen();
        display.fillRect(0,333,800,79,black);
        label(18,351,"Scan error. Paused; Resume to retry.");  return;
    }
    int idx=0;
    for (;idx<n;++idx) {
        if (isBle && ble::devices[idx].randomAddress!=random) continue;
        if (!strcmp(address,isBle?ble::devices[idx].address:aps[idx].address)) break;
    }
    const bool found=idx<n;
    history.observe(found,found&&!isBle?aps[idx].channel:0,
                    found?(isBle?ble::devices[idx].rssi:aps[idx].rssi):0,millis());
    due=millis()+watchSeconds()*1000u; screen();
}
void action(int item) {
    if (item<2) { running=false; bluetooth=item==1; scan(); return; }
    if (item==3) { running=false; home(); return; }
    if (address[0]) { running=!running; due=millis(); screen(); }
}
void tick() {
    if (running && timeDue(millis(),due)) {
        inScan=true; leave=false; bluetooth=isBle; scan();
    }
}
}

namespace updater { void open(); }
namespace net {
void forgetJoin();
bool mdns=false,chartPending=false;
uint32_t since=0;
String note, joinNote;                  // joinNote: a second line, after a failed join
int serviceType=0,serviceCount=0,serviceFirst=0;
const char *types[]={"http","ipp","airplay"};
void disconnect() {
    if (mdns) { MDNS.end(); mdns=false; }
    WiFi.disconnect(false,false);
    forgetJoin();
}
void menu() {
    page=Page::Network; header("NETWORK TOOLS");
    darkwatch::toolMark(2);
    label(18,82,Bands,3);
#ifdef HEXDECK_PORTABLE
    label(18,145,"The portable C5 runs its own Wi-Fi for this page.");
    label(18,198,"It cannot join another one at the same time,");
    label(18,238,"so the LAN tools stay off here.");
#else
    label(18,145,brief("For LAN tools, type Wi-Fi or use an SD profile.","LAN tools need a Wi-Fi login."));
    label(18,198,"On microSD: /HEXDECK/WIFI.TXT");
    label(18,238,brief("Line 1: exact SSID   Line 2: Wi-Fi password","Line 1: name, line 2: password"));
#endif
    label(18,joinNote.length()?290:313,note.c_str());
    if (joinNote.length()) label(18,336,joinNote.c_str());
    joinNote="";
    button(0,200,brief("Channel map","Channels")); button(200,200,"Type Wi-Fi"); button(400,200,"SD profile"); button(600,200,"Home");
}
#include "ChannelMap.h"
void lan() {
    page=Page::Lan; header("LOCAL NETWORK");
    if (demo::enabled) {
        label(18,83,demo::LanName,3);
        label(18,155,"IP 192.168.50.42   Mask 255.255.255.0");
        label(18,214,"Gateway 192.168.50.1   DNS 192.168.50.1");
        label(18,270,"Channel 6    Signal -39 dBm");
    } else if (WiFi.status()==WL_CONNECTED) {
        label(18,83,WiFi.SSID().c_str(),3);
        char line[100];
        snprintf(line,sizeof(line),"IP %s   Mask %s",WiFi.localIP().toString().c_str(),WiFi.subnetMask().toString().c_str()); label(18,155,line);
        snprintf(line,sizeof(line),"Gateway %s   DNS %s",WiFi.gatewayIP().toString().c_str(),WiFi.dnsIP().toString().c_str()); label(18,214,line);
        snprintf(line,sizeof(line),"Channel %d    Signal %d dBm",WiFi.channel(),(int)WiFi.RSSI()); label(18,270,line);
    }
    label(18,345,note.c_str());
    button(0,160,"Ping"); button(160,160,brief("LAN scan","Scan")); button(320,160,"Services"); button(480,160,brief("Disconnect","Leave")); button(640,160,"Home");
}
bool readProfile(char *ssid,char *pass) {
    field::Card card;
    if (!card.mount()) return false;
    // Use the old card as-is until the user adds a HEXDECK profile.
    const char *path=SD.exists("/HEXDECK/WIFI.TXT") ? "/HEXDECK/WIFI.TXT" : "/HEXINK/WIFI.TXT";
    File f=SD.open(path,"r");
    if (!f || f.size()>102) return false;
    char buf[103]{}; size_t length=f.size();
    if (!length || f.readBytes(buf,length)!=length || memchr(buf,0,length)) return false;
    char *nl=strchr(buf,'\n');
    if (!nl) return false;
    *nl=0; char *second=nl+1;
    if (nl!=buf && nl[-1]=='\r') nl[-1]=0;
    char *end=strchr(second,'\n');
    if (end && end[1]) return false;
    if (end) *end=0;
    size_t size=strlen(second);
    if (size && second[size-1]=='\r') second[--size]=0;
    if (!buf[0] || strlen(buf)>32 || size>63 || (size && size<8)) return false;
    strcpy(ssid,buf); strcpy(pass,second); return true;
}
// What the radio reports while joining. Written by the network task.
std::atomic<int> joinReason{0},joinTries{0};
std::atomic<bool> joinLinked{false};
std::atomic<uint32_t> joinBroke{0};
bool joinOnly5=false;
int joinShown=0;
void watchJoin() {
    static bool watching=false;
    if (watching) return;
    watching=true;
    WiFi.onEvent([](arduino_event_id_t id,arduino_event_info_t info) {
        if (id==ARDUINO_EVENT_WIFI_STA_CONNECTED) { joinLinked=true; return; }
        if (id!=ARDUINO_EVENT_WIFI_STA_DISCONNECTED) return;
        const int reason=info.wifi_sta_disconnected.reason;
#ifdef HEXDECK_C6
        c6::events=c6::events+1; c6::reason=reason;
#endif
        if (reason==joining::Left) return;
        joinLinked=false; joinReason=reason; joinBroke=millis(); joinTries=joinTries+1;
    });
}
char joinName[33]{},joinPass[64]{};
bool joinAsked=false,joinAgain=false;
bool toUpdate=false;                    // the Update screen asked for the network
void forgetJoin() { memset(joinName,0,sizeof(joinName)); memset(joinPass,0,sizeof(joinPass)); }
// The login in use, for as long as the network is joined.
bool login(char *ssid,char *pass) {
    strcpy(ssid,joinName); strcpy(pass,joinPass);
    return joinName[0];
}
// Hands the login to the radio. plain: without the extra wishes, for a second try.
void askJoin(bool plain) {
    if (WiFi.scanComplete()==WIFI_SCAN_RUNNING) {        // a login cannot start during a scan
        esp_wifi_scan_stop();
        for (int i=0;i<150 && WiFi.scanComplete()==WIFI_SCAN_RUNNING;++i) delay(10);
        WiFi.scanDelete();
    }
    WiFi.setScanMethod(plain?WIFI_FAST_SCAN:WIFI_ALL_CHANNEL_SCAN);       // the strongest access point, not the first
    WiFi.setMinSecurity(!joinPass[0]?WIFI_AUTH_OPEN:plain?WIFI_AUTH_WPA_PSK:WIFI_AUTH_WPA2_PSK);
#ifdef HEXDECK_C6
    c6::wake();
#endif
    joinAsked=WiFi.STA.begin() && WiFi.STA.connect(joinName,joinPass[0]?joinPass:nullptr);
#ifdef HEXDECK_C6
    c6::answered(joinAsked);
#endif
}
// Joins without a screen, for Auto-check.
void slipIn(const char *ssid,const char *pass) {
#ifdef HEXDECK_LINK_AIR
    airlink::pause();
#endif
    snprintf(joinName,sizeof(joinName),"%s",ssid); snprintf(joinPass,sizeof(joinPass),"%s",pass);
    askJoin(false);
}
#ifdef HEXDECK_PORTABLE
// The browser version's C5 runs the network that the browser is on.
bool stays() {
    if (demo::enabled) return false;
    note=""; menu();
    return true;
}
#endif
void connectProfile(const char *ssid,const char *pass,bool update=false) {
#ifdef HEXDECK_PORTABLE
    if (stays()) return;
#endif
    toUpdate=update;
    page=Page::Join; header("JOIN WI-FI"); label(18,124,ssid,3);
    label(18,202,"Waiting for an IPv4 address..."); button(0,800,"Cancel");
    present();
    // This radio is 2.4 GHz only. Did the last survey hear the name there?
    bool low=false,high=false;
    if (!bluetooth) for (int i=0;i<count;++i) if (!strcmp(aps[i].name,ssid)) (aps[i].channel>14?high:low)=true;
    joinOnly5=high && !low;
    if (!radio::station()) { note="Wi-Fi initialization failed."; menu(); return; }
#ifdef HEXDECK_LINK_AIR
    airlink::pause();                    // the link to the C5 scanner shares the radio
#endif
    watchJoin();
    joinReason=joinTries=joinShown=0; joinLinked=false; joinBroke=0; joinNote="";
#ifdef HEXDECK_C6
    c6::fresh();
#endif
    snprintf(joinName,sizeof(joinName),"%s",ssid); snprintf(joinPass,sizeof(joinPass),"%s",pass);
    joinAgain=false;
    askJoin(false);
    since=millis();
}
void join() {
    if (demo::enabled) { note="Connected"; lan(); return; }
#ifdef HEXDECK_PORTABLE
    if (stays()) return;
#endif
    char ssid[33]{},pass[64]{};
    if (!readProfile(ssid,pass)) { note="Check card and the two-line WIFI.TXT profile."; menu(); return; }
    connectProfile(ssid,pass);
    memset(pass,0,sizeof(pass));
}
char typedSSID[33]{},typedPass[64]{};
bool passwordStep=false,showPass=false;
unsigned layout=0;
const char *keys[] = {
    "1234567890qwertyuiopasdfghjkl-zxcvbnm.,_",
    "1234567890QWERTYUIOPASDFGHJKL-ZXCVBNM.,_",
    "1234567890!@#$%^&*()[]{}<>;:'\",.?/\\|+=~`"
};
void wipeInput() {
    showPass=false; memset(typedPass,0,sizeof(typedPass)); memset(typedSSID,0,sizeof(typedSSID));
}
void editLine() {
    display.fillRect(0,60,800,74,black);
    if (passwordStep) {
        // Tap the line to see the password. A long one shows its end.
#ifdef HEXDECK_POCKET
        showPass=true;                   // no line to tap, and typing is slow there
#endif
        char text[80]; const size_t n=strlen(typedPass), most=darkwatch::fx::Tiny?22:40;
        if (showPass && n) snprintf(text,sizeof(text),"%s%s",n>most?"...":"",typedPass+(n>most?n-most:0));
        else snprintf(text,sizeof(text),n?brief("Password: %u characters. Tap here to show","%u characters. Tap to show"):"Type the password",(unsigned)n);
        label(16,81,text);
    } else label(16,81,typedSSID[0]?typedSSID:"Type the network name",2);
}
void keyboard() {
#ifdef HEXDECK_PORTABLE
    if (stays()) return;
#endif
    page=Page::Keyboard;
    header(passwordStep?"NETWORK / PASSWORD":"NETWORK / SSID");
    editLine();
    for (int i=0;keys[layout][i];++i) {
        int x=(i%10)*80,y=138+(i/10)*65;
        display.drawRect(x,y,80,65,ruby);
        char text[]={keys[layout][i],0}; label(x+28,y+17,text,3);
    }
    button(0,160,layout==0?"ABC":layout==1?"Symbols":"abc");
    button(160,160,"Space"); button(320,160,"Delete"); button(480,160,"Cancel");
    button(640,160,passwordStep?"Join":"Next");
}
void editTap(int x,int y) {
    char *value=passwordStep?typedPass:typedSSID;
    size_t n=strlen(value),limit=passwordStep?63:32;
    char add=0;
    if (passwordStep && y>=60 && y<134) { showPass=!showPass; editLine(); return; }
    if (y>=138 && y<398) {
        size_t i=(y-138)/65*10+x/80;
        if (i<strlen(keys[layout])) add=keys[layout][i];
    } else if (y>=420) {
        switch (x/160) {
        case 0: layout=(layout+1)%3; keyboard(); return;
        case 1: add=' '; break;
        case 2: if (n) value[n-1]=0; break;
        case 3: wipeInput(); note="Cancelled."; menu(); return;
        case 4:
            if (!passwordStep && n) { passwordStep=true; layout=0; keyboard(); return; }
            if (passwordStep && demo::enabled) { wipeInput(); join(); return; }
            if (passwordStep && (!n || n>=8)) { connectProfile(typedSSID,typedPass); wipeInput(); return; }
            display.fillRect(0,60,800,74,black);
            label(16,81,passwordStep?"Use 8-63 characters, or leave blank for open Wi-Fi.":"Enter an SSID first.");
            return;
        }
    } else return;
    if (add && n<limit) { value[n]=add; value[n+1]=0; }
    editLine();
}
void tickJoin() {
    const uint32_t now=millis();
    const int tries=joinTries, reason=joinReason;
    const auto kind=joining::kind(reason,joinLinked,joinOnly5,joinAsked);
    if (WiFi.status()==WL_CONNECTED && uint32_t(WiFi.localIP())!=0) {
        note="Connected";
        if (toUpdate) updater::open(); else lan();
    } else if (now-since>=30000 || (joinAgain && !joinAsked) || (tries>=3 && now-since>=6000 && kind==joining::Kind::Password)) {
        disconnect(); forgetJoin();
        char line[64];
        if (reason) snprintf(line,sizeof(line),"%s (%d)",joining::what(kind),reason);
        else snprintf(line,sizeof(line),"%s",joining::what(kind));
        note=line; joinNote=joining::advice(kind);
#ifdef HEXDECK_C6
        if (kind==joining::Kind::Silent || kind==joining::Kind::Stuck || kind==joining::Kind::Weak)
            joinNote=c6::outdated()?"Old Wi-Fi chip firmware: Settings, Update.":"Details: Settings, Update, Wi-Fi chip.";
#endif
#ifdef HEXDECK_POCKET
        note=String(line)+" "+joining::advice(kind); joinNote="";       // text flows there
#endif
        menu();
    } else {
        if (tries!=joinShown) {
            joinShown=tries;
            char line[64]; snprintf(line,sizeof(line),"%s (%d)",joining::what(kind),reason);
            display.fillRect(0,250,800,110,black);
            label(18,262,line); label(18,306,"Trying again...");
        }
        // Not a word from the radio: start over once, as simply as possible.
        if (!tries && !joinLinked && !joinAgain && now-since>=(joinAsked?9000u:1500u)) {
            display.fillRect(0,250,800,110,black);
            label(18,306,"Trying again...");
            joinAgain=true; WiFi.disconnect(false,false); delay(150);
            askJoin(true);
        }
        // Some failures are not retried by the radio itself.
        if (tries && !joinLinked && now-joinBroke>4000) { joinBroke=now; WiFi.reconnect(); }
    }
}
// From the survey: the name is known, only the password is left to type.
void joinAp(const AccessPoint &ap) {
    wipeInput(); note=joinNote="";
    snprintf(typedSSID,sizeof(typedSSID),"%s",ap.name);
    if (!strcmp(ap.name,"[Hidden]") || strchr(ap.name,'?')) {          // to be typed: "?" may stand for another sign
        if (ap.name[0]=='[') typedSSID[0]=0;
        passwordStep=false; layout=0; keyboard();
    } else if (ap.security==WIFI_AUTH_OPEN) connectProfile(typedSSID,"");
    else { passwordStep=true; layout=0; keyboard(); }
}
std::atomic<bool> pingBusy{false};
std::atomic<int> pingMs{-1};
void pingOk(esp_ping_handle_t h,void*) {
    uint32_t ms=0; esp_ping_get_profile(h,ESP_PING_PROF_TIMEGAP,&ms,sizeof(ms)); pingMs.store(ms);
}
void pingEnd(esp_ping_handle_t h,void*) { esp_ping_delete_session(h); pingBusy.store(false); }
void ping() {
    if (demo::enabled) { note="Gateway replied in 4 ms"; lan(); return; }
    if (pingBusy.load()) return;
    esp_ping_config_t cfg=ESP_PING_DEFAULT_CONFIG();
    auto addr=WiFi.gatewayIP().toString();
    if (!ipaddr_aton(addr.c_str(),&cfg.target_addr) || uint32_t(WiFi.gatewayIP())==0) { note="Gateway address unavailable."; lan(); return; }
    cfg.count=1; cfg.timeout_ms=1500;
    esp_ping_callbacks_t cb{}; cb.on_ping_success=pingOk; cb.on_ping_end=pingEnd;
    esp_ping_handle_t h=nullptr;
    if (esp_ping_new_session(&cfg,&cb,&h)!=ESP_OK) { note="Could not start gateway ping."; lan(); return; }
    pingMs.store(-1); pingBusy.store(true);
    if (esp_ping_start(h)!=ESP_OK) {
        esp_ping_delete_session(h); pingBusy.store(false); note="Ping start failed."; lan(); return;
    }
    page=Page::Ping; header("GATEWAY PING"); label(18,150,addr.c_str(),3);
}
void services(bool query) {
    page=Page::Services;
    if (query) {
        header("LOCAL SERVICES"); label(18,140,"Querying multicast DNS...");
        if (demo::enabled) serviceCount=3;
        else {
            if (!mdns) mdns=MDNS.begin("hexdeck");
            serviceCount=mdns?std::max(0,MDNS.queryService(types[serviceType],"tcp")):0;
        }
        serviceFirst=0;
    }
    header("LOCAL SERVICES"); char line[100];
    snprintf(line,sizeof(line),"_%s._tcp   |   %d responses",types[serviceType],serviceCount); label(18,80,line);
    if (demo::enabled) {
        static const char *made[]={"cairo-printer   192.168.50.101:80","oasis-hub   192.168.50.231:80","sphinx-speaker   192.168.50.12:80"};
        for (int i=0;i<3;++i) label(18,140+i*48,made[i]);
    } else if (!mdns) label(18,140,"mDNS initialization failed.");
    else if (!serviceCount) label(18,140,"No matching service advertised during this query.");
    if (!demo::enabled) for (int i=serviceFirst;i<std::min(serviceCount,serviceFirst+5);++i) {
        String host=MDNS.hostname(i); if (!host.length()) host=MDNS.instanceName(i);
        snprintf(line,sizeof(line),brief("%.33s   %s:%u","%.28s  %s:%u"),host.c_str(),MDNS.address(i).toString().c_str(),MDNS.port(i));
        label(18,140+(i-serviceFirst)*48,line);
    }
    button(0,200,"Next type"); button(200,200,"Refresh"); button(400,200,"Next page"); button(600,200,"Back");
}
void lanScan();
void action(int item) {
    if (page==Page::Network) {
        if (item==0) { startChart(); }
        else if (item==1) { wipeInput(); passwordStep=false; layout=0; keyboard(); }
        else if (item==2) join();
        else home();
    } else if (page==Page::Chart) { chartAction(item); }
    else if (page==Page::Join) { disconnect(); forgetJoin(); note="Join cancelled."; menu(); }
    else if (page==Page::Lan) {
        if (item==4) home();
        else if (item==3) { disconnect(); note="Disconnected."; menu(); }
        else if (item==2) { serviceType=0; services(true); }
        else if (item==1) lanScan();
        else ping();
    } else if (page==Page::Services) {
        if (!item) { serviceType=(serviceType+1)%3; services(true); }
        if (item==1) services(true);
        if (item==2) { serviceFirst=serviceFirst+5<serviceCount?serviceFirst+5:0; services(false); }
        if (item==3) lan();
    }
}
}
void readAp(int i,bool dual,AccessPoint &ap);
#include "Tools.h"
void net::spectrum() { tools::spectrum::open(); }
void net::lanScan() { tools::hosts::open(); }

// One network of a finished scan, from the C5 scanner or this board's radio.
void readAp(int i,bool dual,AccessPoint &ap) {
    if (dual) {
        const auto &r = dualband::results[i];
        snprintf(ap.name,sizeof(ap.name),"%s",r.name[0] ? r.name : "[Hidden]");
        snprintf(ap.address,sizeof(ap.address),"%s",r.address);
        ap.rssi = r.rssi;
        ap.channel = r.channel;
        ap.security = (wifi_auth_mode_t)r.auth;
        ap.wps = r.wps;
    } else {
        String ssid = WiFi.SSID(i);
        snprintf(ap.name,sizeof(ap.name),"%s",ssid.length() ? ssid.c_str() : "[Hidden]");
        WiFi.BSSIDstr(i).toCharArray(ap.address,sizeof(ap.address));
        ap.rssi = WiFi.RSSI(i);
        ap.channel = WiFi.channel(i);
        ap.security = WiFi.encryptionType(i);
        auto *record = static_cast<wifi_ap_record_t*>(WiFi.getScanInfoByIndex(i));
        ap.wps = record && record->wps;
    }
    for (char *p = ap.name; *p; ++p)
        if ((unsigned char)*p < 32 || (unsigned char)*p > 126) *p = '?';
}
// A scanner that did not deliver does not cost the survey: this board's radio
// takes over. Watching and logging compare rounds, so there it stays an error.
void ownScan();
void finishScan(int n) {
    if (n<0 && dualband::active() && !demo::enabled && !net::chartPending && !tools::audit::pending && !watch::inScan && !logger::active) {
        if (dualband::resultCount) { surveyPart=true; finishScan(dualband::resultCount); return; }
        dualband::release();
        snprintf(surveyNote,sizeof(surveyNote),"%s",dualband::trouble);
        header("WI-FI SURVEY"); darkwatch::toolMark(0);
        ownScan();
        return;
    }
    failed = n < 0;
    total = std::max(0,n);
    count = std::min(total,Capacity);
    const bool dual = dualband::active();   // results came from a C5 scanner
    // In demo mode the list is already filled.
    if (!demo::enabled) for (int i = 0; i < count; ++i) readAp(i,dual,aps[i]);
    std::sort(aps,aps+count,[](const AccessPoint &a,const AccessPoint &b) { return a.rssi > b.rssi; });
    if (dual) dualband::release();
    else if (!demo::enabled) WiFi.scanDelete();
    first = focus = 0;
    tools::guard::replacing = false;
    if (net::chartPending) { net::chart(!failed); return; }
    if (tools::audit::pending) { tools::audit::open(); return; }
    if (watch::inScan) { watch::complete(failed?-1:count); return; }
    if (logger::active) {
        if (failed) { logger::error("Wi-Fi scan failed. Round was not saved. Tap to retry."); return; }
        logger::wifiCount=count;
        bluetooth=true;
        scan();
    } else showList();
}
void finishBle(int n) {
    if (watch::inScan) { watch::complete(n); return; }
    if (logger::active) { logger::finish(n); return; }
    failed=n<0; count=total=std::max(n,0); first=focus=0;
    showList();
}
void scan() {
    surveyNote[0]=0; surveyPart=false;
    tools::stop();
    page = Page::Scanning;
    if (watch::inScan) header("WATCH CHECK");
    else if (logger::active) header(bluetooth ? "FIELD LOGGER / 2 OF 2: BLE" : "FIELD LOGGER / 1 OF 2: WI-FI");
    else if (tools::audit::pending) header("SECURITY CHECK");
    else header(bluetooth ? "BLE EXPLORER" : "WI-FI SURVEY");
    darkwatch::toolMark(bluetooth?1:tools::audit::pending?10:0);
    if (watch::inScan) button(0,800,"Home after check");
    if (demo::enabled) {
        label(18,165,bluetooth?brief("Listening for BLE advertisements...","Listening for Bluetooth..."):dualband::Bands,3);
        label(18,232,bluetooth?"6-second passive scan":"Passive scan in progress...");
        scanStart=millis();
        return;
    }
    if (bluetooth) {
        label(18,165,brief("Listening for BLE advertisements...","Listening for Bluetooth..."),3);
        label(18,232,"6-second passive scan");

        present();
        if (!ble::start()) { finishBle(-1); return; }
        scanStart=millis();
        return;
    }
    if (dualband::present()) {
        char line[64];
        snprintf(line,sizeof(line),"Dual-band scan by %s...",dualband::who());
        label(18,165,dualband::Bands,3);
        label(18,232,line);
        present();
        if (dualband::start(BoardName)) return;
    }
    ownScan();
}
// With this board's radio.
void ownScan() {
    label(18,165,Bands,3);
    label(18,232,"Passive scan in progress...");

    present();
    int result = radio::station() ? WiFi.scanNetworks(true,true,true,300) : WIFI_SCAN_FAILED;
    if (result != WIFI_SCAN_RUNNING) finishScan(result);
}
// A signal trace under the text while a scan runs.
void scanTick(uint32_t now) {
    if (!darkwatch::rain::enabled || now-darkwatch::fx::frameAt<darkwatch::fx::frameMs) return;
    constexpr bool small=darkwatch::fx::Small;
    const int left=small?6:30, w=W-left-(small?6:320), top=ColorDisplay::py(darkwatch::fx::Tiny?320:282), h=ColorDisplay::py(darkwatch::fx::Tiny?145:120);
    const float t=now/1000.f;
    darkwatch::fx::trace(left,top,w,h,[&](int x) {
        float u=x/float(w), rise=std::sin(u*3.1416f), v=.12f;
        for (int k=0;k<4;++k) {
            float at=darkwatch::fx::fraction(k*.27f+t*(.05f+.02f*k)), d=(u-at)*(small?16:22);
            v+=(.30f+.22f*std::sin(t*2+k*1.7f))*rise/(1+d*d);
        }
        return v+.03f*std::sin(u*140+t*9);
    },darkwatch::fx::Pulse{int(darkwatch::fx::fraction(t*.42f)*w),w});
}
unsigned touchCount = 0;
void testScreen(int x=-1,int y=-1) {
    page = Page::TouchTest;
    header("TOUCH TEST");
    char line[100];
    if (touchReady) snprintf(line,sizeof(line),"%s",TouchName);
    else snprintf(line,sizeof(line),"Touch unavailable.");
    label(20,80,line);
    label(20,125,darkwatch::fx::Tiny?"Tap anywhere: the cross should follow.":brief("Tap above the controls to check alignment.","Tap anywhere above the button."));
    snprintf(line,sizeof(line),"Taps: %u",touchCount); label(20,170,line);
    if (x>=0) {
        snprintf(line,sizeof(line),"Canvas pixel: X %d   Y %d",ColorDisplay::px(x),ColorDisplay::py(y)); label(20,208,line);
        display.mark(x,y);
    }
    button(400,400,"Back");
}
void openTest() { touchCount=0; testScreen(); }
String settingsNote;
#if defined(HEXDECK_WEB)
constexpr int SettingsKeys=9;
#elif defined(HEXDECK_INK) || defined(HEXDECK_LINK_AIR)
constexpr int SettingsKeys=8;
#else
constexpr int SettingsKeys=7;
#endif
void settingsScreen() {
    page=Page::Settings; header("SETTINGS");
#ifdef HEXDECK_INK
    settingsGrid(settingsNote.c_str(),logTimes[logIndex],watchSeconds());
    button(0,800,"Home");
#else
    darkwatch::toolMark(5);
    char text[90];
    snprintf(text,sizeof(text),"Logger interval    %d seconds after each save",logTimes[logIndex]); label(18,90,text);
    snprintf(text,sizeof(text),"Watch interval     %d seconds between checks",watchSeconds()); label(18,140,text);
    snprintf(text,sizeof(text),"Motion             %s",darkwatch::rain::enabled?"On: glyph rain and screen effects":"Off"); label(18,190,text);
    snprintf(text,sizeof(text),"Demo               %s",demo::enabled?"On: all data is made up":"Off"); label(18,240,text);
#ifdef HEXDECK_LINK_AIR
    label(18,298,settingsNote.length()?settingsNote.c_str():tools::pairing::summary());
#else
    label(18,298,settingsNote.length()?settingsNote.c_str():"Tap a control below to change the setting.");
#endif
    label(18,348,"HEXDECK " HEXDECK_VERSION "  /  T-Display-P4 AMOLED  /  Anubis Darkwatch");
#if defined(HEXDECK_WEB)
    // Nine keys of 88 or 89.
    const struct { const char *name; bool on; } keys[]={{"Logger",false},{"Watch",false},{"Motion",darkwatch::rain::enabled},{"Demo",demo::enabled},{"Touch",false},
        {"C5 Link",dualband::air::paired()>0},{"Web UI",webui::on()},{"Update",false},{"Home",false}};
    for (int i=0;i<9;++i) button(i*800/9,(i+1)*800/9-i*800/9,keys[i].name,keys[i].on);
#elif defined(HEXDECK_LINK_AIR)
    button(0,100,"Logger");
    button(100,100,"Watch");
    button(200,100,"Motion",darkwatch::rain::enabled);
    button(300,100,"Demo",demo::enabled);
    button(400,100,"Touch");
    button(500,100,"C5 Link",dualband::air::paired()>0);
    button(600,100,"Update");
    button(700,100,"Home");
#else
    button(0,114,"Logger");
    button(114,114,"Watch");
    button(228,114,"Motion",darkwatch::rain::enabled);
    button(342,116,"Demo",demo::enabled);
    button(458,114,"Touch");
    button(572,114,"Update");
    button(686,114,"Home");
#endif
#endif
}
#include "Updater.h"
#ifdef HEXDECK_WEB
#include "WebScreen.h"
#endif
void settingsAction(int i) {
#ifdef HEXDECK_INK
    // Eight controls here: paper and sound take the place of motion.
    if (i==2 || i==3) {
        bool &on=i==2?night:sound; on=!on;
        bool saved=prefsReady && prefs.putBool(i==2?"night":"sound",on)==1;
        settingsNote=saved?"Saved":"Changed for this session only.";
        settingsScreen();
        if (i==3) chirp();
        return;
    }
    if (i>3) --i;
#elif defined(HEXDECK_LINK_AIR)
    if (i==5) { settingsNote=""; tools::pairing::open(); return; }
#ifdef HEXDECK_WEB
    if (i==6) { webui::problem=""; webscreen::screen(); return; }
    if (i>5) --i;
#endif
    if (i>5) --i;
#endif
    if (i>=6) { home(); return; }
    if (i==5) { updater::open(); return; }
    if (i==4) { openTest(); return; }
    if (i==3) {
        tools::setDemo(!demo::enabled);
        logger::automatic=watch::running=false; watch::address[0]=0; net::note="";
        settingsNote=demo::enabled?"Real radio data is ignored and nothing is saved.":"Demo is off. The screens show real data again.";
        settingsScreen();
        return;
    }
    if (i==2) {
        darkwatch::rain::enabled=!darkwatch::rain::enabled;
        bool saved=prefsReady && prefs.putBool("glyphRain",darkwatch::rain::enabled)==1;
        settingsNote=saved?"Saved":"Motion changed for this session only.";
        settingsScreen();
        return;
    }
    auto &index=i==0?logIndex:watchIndex;
    uint8_t next=(index+1)%4;
    if (prefsReady && prefs.putUChar(i==0?"logger":"watch",next)==1) {
        index=next; settingsNote="Saved";
    } else settingsNote="Could not save setting.";
    settingsScreen();
}
void openTool(Tool tool) {
    updater::quiet::stop();
    switch (tool) {
    case Tool::Wifi: case Tool::Ble: bluetooth=tool==Tool::Ble; scan(); break;
    case Tool::Channel: net::startChart(); break;
    case Tool::Network:
        net::note="";
        if (demo::enabled || WiFi.status()==WL_CONNECTED) net::lan(); else net::menu();
        break;
    case Tool::Watch: watch::screen(); break;
    case Tool::Logger: logger::open(); break;
    case Tool::Finder: tools::finder::open(); break;
    case Tool::Drone: tools::drone::open(); break;
    case Tool::Zigbee: tools::zigbee::open(); break;
    case Tool::Security: tools::audit::start(); break;
    case Tool::Tracker: tools::tracker::open(); break;
    case Tool::Deauth: tools::deauth::open(); break;
    case Tool::Lan: tools::hosts::open(); break;
    case Tool::Gps: tools::gps::open(); break;
    case Tool::Guard: tools::guard::open(); break;
    case Tool::Fake: tools::fake::open(); break;
    case Tool::Camera: tools::cams::open(); break;
    case Tool::Fpv: tools::fpv::open(); break;
    case Tool::Crowd: tools::crowd::open(); break;
    case Tool::Gadget: tools::gadgets::open(); break;
    case Tool::Room: tools::room::open(); break;
    default: break;
    }
}
void tap(int x,int y) {
    if (x < 0 || x >= 800 || y < 0 || y >= 480) return;
    if (page == Page::Home) {
        if (y>=pages::TabY) {
            int tab=x/pages::TabW;
            if (tab==pages::Groups) { settingsNote=""; if (darkwatch::fx::fresh) updater::open(); else settingsScreen(); }
            else if (tab!=homePage) { homePage=tab; home(); }
            return;
        }
        openTool(pages::hit(homePage,x,y));
    } else if (tools::open(page)) {
        tools::tap(x,y);
    } else if (page==Page::Scanning && watch::inScan && y>=420) {
        watch::leave=true;
    } else if (page==Page::Logger && y>=420) {
        if (x<300) logger::start();
        else if (x<580) logger::toggle();
        else { logger::automatic=false; home(); }
    } else if (page==Page::Detail && x>=600 && y<58) {
        watch::target();
#ifdef HEXDECK_INK
    } else if (page==Page::Settings) {
        int cell=y>=420?SettingsKeys-1:settingAt(x,y);
        if (cell>=0) settingsAction(cell);
#endif
    } else if (y>=420 && (page==Page::Settings || page==Page::Watch || page==Page::Services)) {
        int item=x/200;
        if (page==Page::Settings) settingsAction(x*SettingsKeys/800);
        else if (page==Page::Watch) watch::action(item);
        else net::action(item);
    } else if (y>=420 && page==Page::Update) { updater::tap(x);
#ifdef HEXDECK_WEB
    } else if (y>=420 && page==Page::Web) { webscreen::tap(x);
#endif
    } else if (page==Page::Keyboard) { net::editTap(x,y);
    } else if (y>=420 && page==Page::Network) { net::action(x/200);
    } else if (y>=420 && page==Page::Lan) { net::action(x/160);
    } else if (y>=420 && page==Page::Chart) { net::action(x*net::chartKeys/800);
    } else if (y>=420 && page==Page::Join) { net::action(0);
    } else if (page==Page::TouchTest) {
        if (y>=420 && x>=400) { settingsScreen(); return; }
        ++touchCount; testScreen(x,y);
    } else if (page == Page::Detail && y >= 420) {
        int item=bluetooth?x/160:x<160?0:x<320?3:x<480?5:x<640?6:4;
        if (item==0) showList();
        else if (item==5) { tools::guard::press(aps[focus]); if (page==Page::Detail) details(); }
        else if (item==3) tools::findSelected();
        else if (item==4) home();
        else if (item==6) net::joinAp(aps[focus]);
        else {
            int next=fieldPage+(item==1?-1:1);
            if (next>=0 && next<fieldPages) { fieldPage=next; details(); }
        }
    } else if (page == Page::List) {
        if (y >= 420) {
            if (x < 160) home();
            else if (x < 400) scan();
            else {
                int next = first + (x < 600 ? -Rows : Rows);
                if (next >= 0 && next < count) { first = focus = next; showList(); }
            }
        } else if (x>=RowWide) {
            if (count && y>=101 && y<411) { fieldPage=0; details(); }
        } else if (y >= RowTop && y < RowTop+Rows*RowStep && (y-RowTop)%RowStep < RowTall) {
            int index = first+(y-RowTop)/RowStep;
            if (index < count) { focus = index; fieldPage=0; details(); }
        }
    }
}
#ifdef HEXDECK_KEYS
#include "KeyPad.h"
#endif
#ifdef HEXDECK_POCKET
#include "Deck.h"
void input() { deck::tick(); }
#else
void input() {
    int x,y;
#ifdef HEXDECK_KEYS
    keys::tick();
#endif
#ifdef HEXDECK_WEB
    if (webui::next(x,y)) { tap(x*800/W,y*480/H); return; }
#endif
    if (touchReady && readTouch(x,y)) {
#ifdef HEXDECK_KEYS
        keys::shown=false;
#endif
        tap(x*800/W,y*480/H);
    }
}
#endif
} // namespace

void setup() {
    ready=beginPanel();
    if (!ready) { ota::undo(); return; }
    prefsReady=prefs.begin("hexink",false);
    if (prefsReady) {
        logIndex=prefs.getUChar("logger",1)%4;
        watchIndex=prefs.getUChar("watch",1)%4;
        darkwatch::rain::enabled=prefs.getBool("glyphRain",true);
#ifdef HEXDECK_INK
        night=prefs.getBool("night",false); sound=prefs.getBool("sound",true);
#endif
    }
#ifdef HEXDECK_INK
    darkwatch::rain::enabled=false;      // paper holds still
#endif
#ifdef HEXDECK_POCKET
    deck::begin();
#endif
    tools::guard::load();
#ifdef HEXDECK_LINK_AIR
    tools::pairing::load();
    airlink::begin();
#endif
    darkwatch::boot::begin();
    present();
    touchReady=beginTouch();
    // Reading touch takes a moment on some panels, so it only gets some of the passes.
    for (unsigned pass=0;darkwatch::boot::tick(millis());++pass) {
        int x,y;
        if (touchReady && pass%16==0 && readTouch(x,y)) break;
        present();
        delay(1);
    }
    WiFi.setPins(18,19,14,15,16,17,lily::resetToken);
    darkwatch::boot::end();
    WiFi.persistent(false);
    WiFi.setAutoReconnect(false);
    WiFi.setScanTimeout(25000);
    dualband::begin();
    home();
    present();
}
void loop() {
    if (ready) {
        ota::settle(millis());
        dualband::service();
#ifdef HEXDECK_LINK_AIR
        airlink::tick(millis(),page!=Page::Scanning && page!=Page::Join && page!=Page::Update && !updater::quiet::busy(),BoardName);
#endif
        input();
#ifdef HEXDECK_WEB
        webui::tick(millis());
        updater::quiet::tick(millis(),page==Page::Home && !webui::on());
#else
        updater::quiet::tick(millis(),page==Page::Home);
#endif
#ifdef HEXDECK_INK
        inkTick(page==Page::Home,page==Page::Finder,touchReady);
#endif
        if (page==Page::Home) darkwatch::homeTick(homePage,millis());
        else if (tools::open(page)) tools::tick(millis());
        else {
            if (page==Page::Scanning) scanTick(millis());
            if (page==Page::Update) updater::tick(millis());
#ifdef HEXDECK_WEB
            if (page==Page::Web) webscreen::tick(millis());
#endif
            darkwatch::ambient(millis());
        }
        if (page==Page::Watch) watch::tick();
        if (page==Page::Join) net::tickJoin();
        if ((page==Page::Lan || page==Page::Services) && !demo::enabled && WiFi.status()!=WL_CONNECTED) {
            net::disconnect(); net::note="Wi-Fi link lost. Reconnect from Network Tools."; net::menu();
        }
        if (page==Page::Ping && !net::pingBusy.load()) {
            int ms=net::pingMs.load();
            net::note=ms<0?String("No ICMP echo reply from gateway."):String("Gateway replied in ")+ms+" ms";
            net::lan();
        }
        if (page==Page::Logger && logger::automatic &&
            int32_t(millis()-logger::nextRound)>=0) logger::start();
        if (page==Page::Scanning && demo::enabled) {
            if (millis()-scanStart>2200) {
                if (bluetooth) finishBle(demo::adverts()); else finishScan(demo::survey());
            }
        } else if (page==Page::Scanning && bluetooth) {
            if (ble::reason.load()!=ble::Pending) finishBle(ble::finish());
            else if (millis()-scanStart>12000) {
                ble::cancel();
                finishBle(-1);
            }
        } else if (page == Page::Scanning) {
            int n = dualband::active() ? dualband::poll() : WiFi.scanComplete();
#ifndef HEXDECK_INK
            static int told=0;
            if (dualband::active() && dualband::channelNow!=told) {
                told=dualband::channelNow;
                char line[64]; if (darkwatch::fx::Small) snprintf(line,sizeof(line),"Channel %d of %d",told,dualband::channelsAll);
                else snprintf(line,sizeof(line),"%s: channel %d of %d",dualband::who(),told,dualband::channelsAll);
                if (told) { display.fillRect(0,226,600,44,black); label(18,232,line); }
            }
#endif
            if (n != WIFI_SCAN_RUNNING) finishScan(n);
        }
        present();
    }
    delay(15);
}
