// Host tests for Home Guard, Fake AP and the maker list.
#include "../firmware/HexDeck/Ward.h"
#include "../firmware/HexDeck/Makers.h"
#include <cassert>
#include <vector>
using namespace ward;
int main() {
    // Home network
    const uint8_t a[6]={0xF4,0xF5,0x0B,1,2,3}, b[6]={0xF4,0xF5,0x0B,1,2,4}, x[6]={2,3,4,5,6,7};
    Home h;
    assert(judge(h,"Home",a,3,false)==Sight::Other);
    snprintf(h.name,sizeof(h.name),"Home");
    trust(h,a,3,false); trust(h,b,6,true);
    assert(judge(h,"Home",a,3,false)==Sight::Fine && judge(h,"Home",a,7,false)==Sight::Fine);
    assert(judge(h,"Home",a,6,false)==Sight::Fine);                 // stronger is fine
    assert(judge(h,"Home",b,7,true)==Sight::Weaker && judge(h,"Home",a,0,false)==Sight::Weaker);
    assert(judge(h,"Home",a,3,true)==Sight::Wps && judge(h,"Home",b,6,true)==Sight::Fine);
    assert(judge(h,"Home",x,3,false)==Sight::Stranger && judge(h,"home",x,3,false)==Sight::Other);
    trust(h,b,7,true); assert(h.count==2 && judge(h,"Home",b,7,true)==Sight::Fine);
    for (int i=0;i<12;++i) { uint8_t m[6]={8,0,0,0,0,uint8_t(i)}; trust(h,m,3,false); }
    assert(h.count==Radios && find(h,a)<0 && h.radio[Radios-1].mac[5]==11);

    // Known devices
    Known k;
    for (int i=0;i<70;++i) { uint8_t m[6]={8,0,0,0,0,uint8_t(i)}; learn(k,m); learn(k,m); }
    uint8_t first[6]={8,0,0,0,0,0}, last[6]={8,0,0,0,0,69};
    assert(k.count==Devices && !knows(k,first) && knows(k,last));

    // Names per radio
    Roster r;
    uint32_t t=0xFFFFF000u;                                         // across the timer's wrap
    assert(!r.hear(x,"One",6,-40,t) && !r.hear(x,"Two",6,-40,t+1000) && !r.hear(x,"One",6,-40,t+2000));
    assert(r.hear(x,"Three",6,-40,t+3000) && r.list[0].caught() && !r.hear(x,"Four",6,-40,t+4000));
    assert(r.list[0].most==4 && !strcmp(r.list[0].name[2],"Three"));
    // The same three names, slowly: a renamed network is no attack.
    assert(!r.hear(a,"One",1,-50,t) && !r.hear(a,"Two",1,-50,t+40000) && !r.hear(a,"Three",1,-50,t+80000));
    for (int i=0;i<200;++i) { char n[8]; snprintf(n,sizeof(n),"n%d",i); r.hear(x,n,6,-40,t+5000+i*10); }
    assert(r.list[0].most==Slots);
    // A crowd never pushes a caught radio out.
    for (int i=0;i<100;++i) { uint8_t m[6]={8,1,0,0,0,uint8_t(i)}; r.hear(m,"Net",1,-60,t+90000+i); }
    assert(r.count==Roster::Max && !memcmp(r.list[0].mac,x,6));
    r.tidy(t+300000); assert(r.count==1);
    r.tidy(t+900000); assert(r.count==0);

    // Names in frames
    std::vector<uint8_t> f(36,0); f[0]=0x50; for (int i=0;i<6;++i) f[16+i]=x[i];
    f.insert(f.end(),{0,4,'C','a','f',0xC3,1,2,0x82,0x84});
    uint8_t mac[6]; char name[33];
    assert(arsenal::announce(f.data(),f.size(),mac,name) && !strcmp(name,"Caf?") && !memcmp(mac,x,6));
    f[0]=0x80; assert(arsenal::announce(f.data(),f.size(),mac,name));
    f[0]=0x40; assert(!arsenal::announce(f.data(),f.size(),mac,name));
    f[0]=0x80; f[37]=0; assert(!arsenal::announce(f.data(),38,mac,name));
    f[37]=33; assert(!arsenal::announce(f.data(),f.size(),mac,name));
    for (size_t n=0;n<=f.size();++n) { std::vector<uint8_t> cut(f.begin(),f.begin()+n); arsenal::announce(cut.data(),n,mac,name); }
    f[37]=4; for (int i=0;i<4;++i) f[38+i]=0;
    assert(!arsenal::announce(f.data(),f.size(),mac,name));

    // Makers
    assert(!strcmp(makers::find(a),"TP-Link") && !makers::find(x));
    const uint8_t pi[6]={0xB8,0x27,0xEB}, twin[6]={0xF6,0xF5,0x0B}, low[6]={0,0,0}, high[6]={0xFC,0xFF,0xFF};
    assert(!strcmp(makers::find(pi),"Raspberry Pi") && !makers::find(twin) && !strcmp(makers::ofRadio(twin),"TP-Link"));
    makers::find(low); makers::find(high);
    int named=0;
    for (uint32_t p=0;p<1u<<24;p+=7) { uint8_t m[3]={uint8_t(p>>16),uint8_t(p>>8),uint8_t(p)}; auto s=makers::find(m); if (s) { ++named; assert(*s && strlen(s)<=20); } }
    assert(named>4000);
    puts("Home Guard, Fake AP and maker tests passed.");
}
