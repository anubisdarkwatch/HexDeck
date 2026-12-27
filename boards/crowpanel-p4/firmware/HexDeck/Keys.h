#pragma once
// The controls on the open screen, for boards that also have buttons on the
// side. main.cpp notes each control it draws, and KeyPad.h steps through them.
#ifndef HEXDECK_ALARM
#define HEXDECK_ALARM() ((void)0)      // boards with a buzzer define it
#endif
namespace keys {
inline int controls=0;
#ifdef HEXDECK_KEYS
struct Control { int x,w; };
inline Control control[8];
inline void add(int x,int w) {
    int i=0;
    while (i<controls && control[i].x!=x) ++i;
    if (i==8) return;
    control[i]={x,w};
    if (i==controls) ++controls;
}
#else
inline void add(int,int) {}
#endif
}
