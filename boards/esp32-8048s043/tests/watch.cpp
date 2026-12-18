#include "../firmware/HexDeck/Monitor.h"
#include <cassert>
int main() {
    WatchHistory h;
    h.observe(true,6,-50,100);
    for (int i=0;i<3;++i) h.observe(false,0,0,200+i);
    assert(h.missed==3 && h.lastSeen==100 && h.signal==-50 && h.channel==6);
    h.observe(true,11,-45,500);
    assert(h.checks==5 && h.missed==0 && h.channelChanges==1 && h.oldChannel==6);
    h.observe(true,11,-48,800);
    assert(h.channelChanges==1 && h.signal==-48);
    assert(!timeDue(0xfffffff0u,32) && timeDue(32,32) && timeDue(33,32));
}
