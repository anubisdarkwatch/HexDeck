// What the browser gives the app, and the frames it trades with the portable C5.
// The tests on a PC bring their own versions of the port:: functions.
#pragma once
#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>
namespace port {
double now();                                       // ms
void rest(int ms);                                  // lets the browser work meanwhile
void draw(const uint16_t *canvas,int top,int rows); // canvas rows that changed
void send(const uint8_t *p,size_t n);               // one frame to the C5
std::string stored(const char *key);                // "" if there is none
void store(const char *key,const std::string &hex); // "" forgets it
void save(const char *name,const std::string &text); // offers a file to keep
void clock(char *to,size_t n);                      // the phone's own date and time
}
// Frames begin with a letter. From the C5:
//   B  adverts, each: address (6), 1 random | 2 connectable, rssi, length, payload
//   W  0 done | 1 failed, part of the result: networks, each: address (6), channel, rssi, security, wps, length, name
//      'w' is the same with more to come
//   L  slot, the bytes a scanner sent
//   S  three slots: paired, link, where, code (2), tries, lasted (2), rssi, address (6), type, name (12);
//      then the scanners nearby, each: address (6), type, name (12), rssi
//   D  it has a screen of its own, and wants d, n and v
// To the C5:
//   t  the ticket from GET /ticket, before anything else (page.html)
//   b  1 on | 0 off             Bluetooth adverts
//   w  channel or 0, ms (2), 1 only this one | 0, address (6)     a Wi-Fi survey;  x  stops it
//   l  slot, a line for a scanner
//   p  three slots: paired, address (6), type, name (12)
//   k  1 | 0                    list the scanners nearby
//   d  the open tool;  n  the survey list;  v  a spectrum, video or Zigbee levels: see Mirror.h
namespace port { inline void tell(std::initializer_list<uint8_t> b) { std::vector<uint8_t> v(b); send(v.data(),v.size()); } }
