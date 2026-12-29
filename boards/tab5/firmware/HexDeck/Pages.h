#pragma once
// The home pages: which tools they hold and where their tiles sit. Tile boxes
// are in the 800 x 480 logical space, so drawing and touch share one layout.
#include <cstdint>
enum class Tool : uint8_t { Wifi, Ble, Network, Watch, Logger, Settings, Channel, Finder, Drone,
                            Zigbee, Security, Tracker, Deauth, Lan, Gps, Guard, Fake, Camera, Fpv, None };   // order of ToolIcons.h
namespace pages {
struct Entry { Tool tool; const char *title, *note1, *note2; };
struct Group { const char *name; int count; Entry tools[6]; };
constexpr int Groups=3;
constexpr Group groups[Groups]={
    {"SURVEY",6,{{Tool::Wifi,"WI-FI SURVEY","",""},{Tool::Ble,"BLE EXPLORER","",""},
                 {Tool::Channel,"CHANNEL MAP","",""},{Tool::Finder,"SIGNAL FINDER","",""},
                 {Tool::Drone,"DRONE ID","",""},{Tool::Zigbee,"ZIGBEE SCAN","",""}}},
    {"DEFENSE",6,{{Tool::Security,"SECURITY CHECK","",""},{Tool::Guard,"HOME GUARD","",""},
                  {Tool::Fake,"FAKE AP","",""},{Tool::Tracker,"TRACKER FINDER","",""},
                  {Tool::Deauth,"DEAUTH ALARM","",""},{Tool::Watch,"WATCH MODE","",""}}},
    {"FIELD",6,{{Tool::Network,"NETWORK TOOLS","",""},{Tool::Lan,"LAN SCAN","",""},{Tool::Camera,"CAMERA FINDER","",""},
                {Tool::Logger,"FIELD LOGGER","Saves survey rounds","to microSD"},
                {Tool::Gps,"GPS","Satellites, position","and log tagging"},{Tool::Fpv,"FPV VIDEO","",""}}}
};
struct Box { int x,y,w,h; };
// Three small tiles in a row, or two wide ones with a line of explanation.
constexpr bool wide(int group,int i) { return i>=3 && groups[group].count==5; }
constexpr Box box(int group,int i) {
    return !wide(group,i) ? Box{15+(i%3)*260,82+(i/3)*168,250,160}
                                  : Box{15+(i-3)*390,250,380,160};
}
// The tile under a tap, or Tool::None.
constexpr Tool hit(int group,int x,int y) {
    for (int i=0;i<groups[group].count;++i) {
        Box b=box(group,i);
        if (x>=b.x && x<b.x+b.w && y>=b.y && y<b.y+b.h) return groups[group].tools[i].tool;
    }
    return Tool::None;
}
// Bottom row on the home pages: one tab per page, then Settings.
constexpr int TabY=420, TabW=200;
}
