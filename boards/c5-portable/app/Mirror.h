// Tells a portable C5 that has a screen of its own (the T-Dongle) what this app
// shows. Included after main.cpp, whose state it reads. The frames are listed in
// host/Port.h; the C5 reads them in Phone.h.
#include <map>
namespace mirror {
enum Kind : uint8_t { Plain, Sweeping, List, Watching, Needle, Waves, Waves5, Video, Mesh };
bool on=false;                                  // the C5 says that it has a screen
std::map<uint8_t,std::vector<uint8_t>> last;    // what it was told, by letter
uint32_t at=0, wavesAt=0;
void begin() { on=true; last.clear(); at=wavesAt=0; }
void end() { on=false; }
bool tell(const std::vector<uint8_t> &f) {
    auto &was=last[f[0]];
    if (was==f) return false;
    was=f; port::send(f.data(),f.size());
    return true;
}
void put(std::vector<uint8_t> &f,const char *s,size_t most) {
    const size_t n=strnlen(s,most);
    f.push_back(uint8_t(n));
    for (size_t i=0;i<n;++i) f.push_back(uint8_t(s[i]<32 || s[i]>126?'?':s[i]));
}
const char *title() {
    switch (page) {
    case Page::Scanning: case Page::List: case Page::Detail: return bluetooth?"BLE EXPLORER":"WI-FI SURVEY";
    case Page::Logger: return "FIELD LOGGER";
    case Page::Network: case Page::Join: case Page::Lan: case Page::Ping: case Page::Services: case Page::Keyboard: case Page::Hosts: return "NETWORK TOOLS";
    case Page::Chart: return "CHANNEL MAP";
    case Page::Watch: return "WATCH MODE";
    case Page::Settings: case Page::TouchTest: case Page::Update: case Page::Web: return "SETTINGS";
    case Page::Finder: return "SIGNAL FINDER";
    case Page::Tracker: return "TRACKER FINDER";
    case Page::Drone: return "DRONE ID";
    case Page::Deauth: return "DEAUTH ALARM";
    case Page::Zigbee: return "ZIGBEE SCAN";
    case Page::Security: return "SECURITY CHECK";
    case Page::Gps: return "GPS";
    case Page::Guard: return "HOME GUARD";
    case Page::Fake: return "FAKE AP WATCH";
    case Page::Cams: return "CAMERA FINDER";
    case Page::Pair: return "C5 LINK";
    case Page::Spectrum: return tools::spectrum::five?"SPECTRUM 5":"SPECTRUM 2.4";
    case Page::Fpv: return "FPV VIDEO";
    case Page::Crowd: return "CROWD ALARM";
    case Page::Gadgets: return "GADGET FINDER";
    case Page::Room: return "ROOM CHECK";
    case Page::Home: break;
    }
    return "";
}
Kind kind() {
    switch (page) {
    case Page::Scanning: return bluetooth?Watching:Sweeping;
    case Page::List: case Page::Detail: return List;
    case Page::Finder: return Needle;
    case Page::Spectrum: return tools::spectrum::five?Waves5:Waves;
    case Page::Fpv: return Video;
    case Page::Zigbee: return Mesh;
    case Page::Pair: case Page::Gps: case Page::Security: return Plain;
    default: return tools::open(page)?Watching:Plain;
    }
}
// The first part of a card, and whether it is a warning.
void cards(std::vector<uint8_t> &f) {
    int n=0; const size_t where=f.size();
    f.push_back(0);
    if (tools::open(page)) for (const char *s:tools::shown) {
        const char *end=strchr(s,'|');
        if (s[0]=='=' || !end || n==3) continue;
        const std::string name(s,end);
        f.push_back(s[strlen(s)-1]=='1'); put(f,name.c_str(),20); ++n;
    }
    f[where]=uint8_t(n);
}
void tick(uint32_t now) {
    if (!on || now-at<250) return;
    at=now;
    const Kind k=kind();
    int level=-128;
    if (k==Needle && tools::finder::heardAt && now-tools::finder::heardAt<6000) level=int(std::lround(tools::finder::level));
    // d: kind, warnings, level, survey channel by number, title, status, cards
    int ch=0;
    if (k==Sweeping && dualband::active() && dualband::channelsAll) ch=std::clamp(dualband::channelNow*38/dualband::channelsAll,1,38);
    std::vector<uint8_t> f{'d',k,uint8_t(tools::open(page)?std::min(tools::warnings,255):0),uint8_t(int8_t(std::clamp(level,-128,0))),uint8_t(ch)};
    put(f,title(),20);
    put(f,k==Needle?tools::finder::name:tools::open(page) && tools::status[0]!=1?tools::status:k==Watching?"Listening...":"",60);
    cards(f);
    tell(f);
    if (k==List) {
        // n: how many in all (2), then channel (0 is Bluetooth), strength, name; names for the strongest only
        const int most=std::min(count,Capacity);
        f={'n',uint8_t(most),uint8_t(most>>8)};
        for (int i=0;i<most;++i) {
            f.push_back(uint8_t(bluetooth?0:aps[i].channel)); f.push_back(uint8_t(int8_t(std::clamp(bluetooth?ble::devices[i].rssi:aps[i].rssi,-127,0))));
            put(f,i>=8?"":bluetooth?ble::devices[i].name:aps[i].name,24);
        }
        tell(f);
    } else if ((k==Waves || k==Waves5) && tools::spectrum::past && tools::spectrum::kept) {
        f.assign(1,'v'); f.insert(f.end(),tools::spectrum::past,tools::spectrum::past+tools::spectrum::N);
        tell(f);
    } else if (k==Video && tools::fpv::swept) {
        // v: MHz (2), dB, 1 possible | 2 certain, lines / 10, then 20 stops
        const tools::fpv::Seen *best=nullptr;
        for (int i=0;i<tools::fpv::count;++i) { auto &s=tools::fpv::list[i]; if (now-s.last<tools::fpv::Gone && (!best || s.v.sure>best->v.sure || (s.v.sure==best->v.sure && s.level>best->level))) best=&s; }
        const dualband::Video v=best?best->v:dualband::Video{};
        f={'v',uint8_t(v.mhz),uint8_t(v.mhz>>8),v.db,uint8_t(best?1+v.sure:0),uint8_t(v.lines/10)};
        for (float g:tools::fpv::goal) f.push_back(uint8_t(8+g*38));
        tell(f);
    } else if (k==Mesh) {
        // v: channel, networks, frames heard (2), 16 levels in dBm
        uint32_t many=0; for (auto &e:dualband::energy) many+=e.frames;
        many=std::min<uint32_t>(many,65535);
        f={'v',live::channel,uint8_t(tools::zigbee::count),uint8_t(many),uint8_t(many>>8)};
        for (auto &e:dualband::energy) f.push_back(uint8_t(e.at?e.dbm:int8_t(-100)));
        tell(f);
    }
}
}
