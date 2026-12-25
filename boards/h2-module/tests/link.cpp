// Runs the module's firmware against the host's link code, wired together.
#include "stubs/Arduino.h"
#include "../firmware/HexRadioH2/main.cpp"
#include "../../crowpanel-p4/firmware/HexDeck/DualBand.h"
#include <cassert>
uint32_t clockMs=5000;
int radioOn=0, radioChannel=0;
Stream Serial, Serial0;
static void toHost() { for (char c:Serial0.out) dualband::feed(dualband::slotLine,c,dualband::Port::Slot); Serial0.out.clear(); }
static void run(int ms) { for (uint32_t end=clockMs+ms;clockMs<end;) { loop(); toHost(); } }
int main() {
    setup(); run(1200);
    assert(dualband::helping() && dualband::helpMesh() && !strcmp(dualband::helper,"ESP32-H2") && !dualband::present());
    // Boot text in front of the request must not hide it.
    Serial0.in="ESP-ROM:esp32h2\r\nx HXS1 ASSIST ZIGBEE\n"; run(300);
    assert(radioOn==1 && job==Job::Zigbee);
    // A Zigbee data frame: short addresses, PAN 1A62, source 0F3C, on every channel.
    uint8_t frame[]={14, 0x61,0x88,7, 0x62,0x1A, 0,0, 0x3C,0x0F, 0x08,0,0, 0,0};
    for (int i=0;i<20;++i) { esp_ieee802154_frame_info_t info{-61}; esp_ieee802154_receive_done(frame,&info); run(230); }
    for (int i=0;i<16;++i) assert(dualband::energy[i].at && dualband::energy[i].dbm==-90+11+i);
    dualband::Zigbee z; int heard=0;
    while (dualband::meshes.take(z)) { ++heard; assert(z.pan==0x1A62 && z.source==0x0F3C && z.rssi==-61 && !z.thread); }
    assert(heard>=8);
    // Nobody asks any more: the radio goes off, the greeting goes on.
    run(11000); assert(radioOn==0 && job==Job::Off && dualband::helping());
    Serial.in="HXS1 ASSIST ZIGBEE\n"; run(50); assert(radioOn==1 && host==&Serial);
    Serial.in="HXS1 ASSIST OFF\n"; run(50); assert(radioOn==0);
    // This build has no Bluetooth: the job is refused and no longer offered.
    Serial0.in="HXS1 ASSIST RIDL\n"; run(1200); assert(job==Job::Off && !dualband::helpFar());
    puts("H2 module and host link test passed.");
}
