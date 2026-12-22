#pragma once
// The home pages: which tools they hold and where their tiles sit. Tile boxes
// are in the 800 x 480 logical space, so drawing and touch share one layout.
#include <cstdint>
enum class Tool : uint8_t { Wifi, Ble, Network, Watch, Logger, Settings, Channel, Finder, Drone,
                            Zigbee, Security, Tracker, Deauth, Lan, Gps, None };   // order of ToolIcons.h
namespace pages {
struct Entry { Tool tool; const char *title, *note1, *note2; };
struct Group { const char *name; int count; Entry tools[6]; };
constexpr int Groups=3;
constexpr Group groups[Groups]={
    {"SURVEY",6,{{Tool::Wifi,"WI-FI SURVEY","",""},{Tool::Ble,"BLE EXPLORER","",""},
                 {Tool::Channel,"CHANNEL MAP","",""},{Tool::Finder,"SIGNAL FINDER","",""},
                 {Tool::Drone,"DRONE ID","",""},{Tool::Zigbee,"ZIGBEE SCAN","",""}}},
    {"DEFENSE",4,{{Tool::Security,"SECURITY CHECK","Grades every network","it hears, A to F"},
                  {Tool::Tracker,"TRACKER FINDER","AirTags, Tiles and","tags that stay near"},
                  {Tool::Deauth,"DEAUTH ALARM","Warns when devices","are kicked offline"},
                  {Tool::Watch,"WATCH MODE","Keeps an eye on one","network or device"}}},
    {"FIELD",4,{{Tool::Network,"NETWORK TOOLS","Join Wi-Fi, ping,","find services"},
                {Tool::Lan,"LAN SCAN","Lists the devices on","a network you joined"},
                {Tool::Logger,"FIELD LOGGER","Saves survey rounds","to microSD"},
                {Tool::Gps,"GPS","Satellites, position","and log tagging"}}}
};
struct Box { int x,y,w,h; };
constexpr Box box(int group,int i) {
    return groups[group].count==6 ? Box{15+(i%3)*260,82+(i/3)*168,250,160}
                                  : Box{15+(i%2)*390,82+(i/2)*168,380,160};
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
