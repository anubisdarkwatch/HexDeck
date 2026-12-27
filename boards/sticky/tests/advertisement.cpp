#include "../firmware/HexDeck/Advertisement.h"
#include <cassert>
#include <random>

int main() {
    const uint8_t beacon[] = {2,1,6, 3,8,'A','B', 4,9,'L','a','b',
                              5,3,0x0d,0x18,0x0f,0x18, 2,10,0xf4,
                              5,0xff,0x4c,0,0xaa,0xbb};
    auto r=adv::decode(beacon,sizeof(beacon));
    assert(r.name=="Lab");
    assert((r.lines==std::vector<std::string>{"Flags  0x06","Service UUID  180D","Service UUID  180F",
                                              "TX power  -12 dBm","Company ID  0x004C","Mfr data  AABB"}));
    const uint8_t custom[]={17,7,0xff,0xee,0xdd,0xcc,0xbb,0xaa,0x99,0x88,0x77,0x66,0x55,0x44,0x33,0x22,0x11,0};
    assert(adv::decode(custom,sizeof(custom)).lines[0]=="Service UUID  00112233-4455-6677-8899-AABBCCDDEEFF");
    const uint8_t service[]={6,0x20,0x78,0x56,0x34,0x12,0xab};
    assert((adv::decode(service,sizeof(service)).lines==std::vector<std::string>{"Service data  12345678","Data  AB"}));
    const uint8_t partial[]={4,9,'x'};
    assert(adv::decode(partial,3).lines[0]=="Incomplete advertising field");
    assert(adv::decode(nullptr,0).name.empty());
    std::mt19937 rng(7);
    uint8_t data[31];
    for (int n=0;n<32;++n) for (int i=0;i<1000;++i) {
        for (auto &v:data) v=rng();
        adv::decode(data,n);
    }
}
