#pragma once
// The home pages: which tools they hold and where their tiles sit. Tile boxes
// are in the 800 x 480 logical space, so drawing and touch share one layout.
#include <cstdint>
enum class Tool : uint8_t { Wifi, Ble, Network, Watch, Logger, Settings, Channel, Finder, Drone,
                            Zigbee, Security, Tracker, Deauth, Lan, Gps, Guard, Fake, Camera, Fpv, Crowd, None };   // order of ToolIcons.h
namespace pages {
struct Entry { Tool tool; const char *title, *note1, *note2; };
struct Group { const char *name; int count; Entry tools[6]; };
constexpr int Groups=4;
constexpr Group groups[Groups]={
    {"SURVEY",5,{{Tool::Wifi,"WI-FI SURVEY","",""},{Tool::Ble,"BLE EXPLORER","",""},{Tool::Channel,"CHANNEL MAP","",""},
                 {Tool::Finder,"SIGNAL FINDER","Walk toward one","network or device"},{Tool::Zigbee,"ZIGBEE SCAN","Smart home and","Thread networks"}}},
    {"DETECT",4,{{Tool::Drone,"DRONE ID","Position and pilot,","and spoofed drones"},{Tool::Fpv,"FPV VIDEO","Analog 5.8 GHz","pictures on the air"},
                 {Tool::Tracker,"TRACKER FINDER","AirTags and others","that travel with you"},{Tool::Camera,"CAMERA FINDER","Roadside cameras","that read plates"}}},
    {"DEFENSE",6,{{Tool::Security,"SECURITY CHECK","",""},{Tool::Guard,"HOME GUARD","",""},
                  {Tool::Fake,"FAKE AP","",""},{Tool::Crowd,"CROWD ALARM","",""},
                  {Tool::Deauth,"DEAUTH ALARM","",""},{Tool::Watch,"WATCH MODE","",""}}},
    {"FIELD",4,{{Tool::Network,"NETWORK TOOLS","Join, ping and","look up names"},{Tool::Lan,"LAN SCAN","Who else is on","this network"},
                {Tool::Logger,"FIELD LOGGER","Saves survey rounds","to microSD"},{Tool::Gps,"GPS","Satellites, position","and log tagging"}}}
};
struct Box { int x,y,w,h; };
// Three small tiles in a row, or two wide ones with a line of explanation: a page
// of six has small ones, one of five a row of each, and one of four wide ones.
constexpr int firstWide(int group) { return groups[group].count==4?0:groups[group].count==5?3:groups[group].count; }
constexpr bool wide(int group,int i) { return i>=firstWide(group); }
constexpr Box box(int group,int i) {
    const int k=i-firstWide(group), row=firstWide(group)/3;
    return k<0?Box{15+(i%3)*260,82+(i/3)*168,250,160}:Box{15+(k%2)*390,82+(row+k/2)*168,380,160};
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
constexpr int TabY=420, TabW=160;
}
