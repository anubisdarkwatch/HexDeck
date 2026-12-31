// The T-Dongle's screen on a PC: phone OUT [frames] renders its screens as PPM.
// The frames are what browser.js saw the app send, in hex, one a line. Broken
// frames must be refused, not crash. See run.sh.
#define HEXSCREEN_HEAP
#include "Phone.h"
#include <cassert>
#include <string>
#include <vector>
ScanState state;
static std::string dir, name;
void SPIClass::writePixels(const void *,uint32_t) {
    if (dir.empty() || name.empty()) return;
    FILE *f=fopen((dir+"/"+name+".ppm").c_str(),"wb"); if (!f) return;
    fprintf(f,"P6 %d %d 255\n",screen::W,screen::H);
    for (int i=0;i<screen::W*screen::H;++i) { const uint16_t p=screen::fb[i]; uint8_t c[3]={uint8_t((p>>11)*255/31),uint8_t(((p>>5)&63)*255/63),uint8_t((p&31)*255/31)}; fwrite(c,1,3,f); }
    fclose(f);
}
using Bytes=std::vector<uint8_t>;
static void words(Bytes &f,const std::string &s) { f.push_back(uint8_t(s.size())); f.insert(f.end(),s.begin(),s.end()); }
static Bytes tool(int kind,int warnings,int level,const char *title,const char *text,std::vector<std::pair<bool,std::string>> cards={}) {
    Bytes f{'d',uint8_t(kind),uint8_t(warnings),uint8_t(level),0};
    words(f,title); words(f,text); f.push_back(uint8_t(cards.size()));
    for (auto &c:cards) { f.push_back(c.first); words(f,c.second); }
    return f;
}
static bool hear(const Bytes &f) { return phone::heard(f.data(),f.size()); }
static phone::Now c{"HEXDONGLE-12AB","hexdeck-setup",false,false,false,false,0,0,0};
static void run(const char *as,int ms=1500) {
    name.clear();
    for (int i=0;i<ms/40;++i) phone::tick(c,fakeNow+=40);
    name=as; phone::tick(c,fakeNow+=400); name.clear();
}
int main(int argc,char **argv) {
    if (argc>1) dir=argv[1];
    // With the scanner's firmware in the other slot, BOOT changes to it, but only during the intro.
    fakeTwin=true; fakeNow=1; free(screen::fb); phone::begin(); run("00-both",4500); phone::press(fakeNow); assert(fakeBoot==1 && fakeRestarts==1);
    run("",3000); phone::press(fakeNow); assert(fakeRestarts==1);
    fakeTwin=false; fakeNow=1; free(screen::fb); phone::begin(); phone::press(fakeNow); assert(fakeRestarts==1); phone::other=false; phone::codeAt=0; phone::dim=0;
    fakeNow=1; free(screen::fb); phone::begin(); run("00-intro",2500); run("01-join",1200); c.why="R1 W15 43k"; run("01b-refused"); c.why=""; const int first=fakeLight; assert(first>800); phone::press(fakeNow); run(""); assert(fakeLight>first); phone::press(fakeNow); phone::press(fakeNow); run(""); assert(fakeLight==first);
    c.joined=true; run("02-page"); c.saved=true; run("03-saved"); c.saved=c.joined=false; c.own=true; c.pass="my own:password"; run("04-own");
    assert(!fakeLight); phone::press(fakeNow); run("05-own-code"); assert(fakeLight==first); run("",21000); assert(!fakeLight); c.pass="a password that is far too long for the small code, really"; phone::press(fakeNow); run("06-too-long");
    c.why="P999 J12 C14"; c.browser=true; c.links=1; run("07-dropped"); c.why=""; c.browser=false; c.links=0;
    c.joined=c.browser=true; run("10-home"); c.links=2;
    assert(hear(tool(phone::Plain,0,-128,"SETTINGS",""))); run("11-settings");
    phone::other=false; c.links=0; c.channel=44; assert(hear(tool(phone::Sweeping,0,-128,"WI-FI SURVEY",""))); run("12-sweep"); c.channel=0;
    Bytes n{'n',40,0}; const char *names[]={"Pharaoh 5G","Pharaoh 2G","Oasis Cafe","","Sphinx","Nile Guest","Cairo","Ra"}; const int on[]={36,6,11,149,1,44,100,6};
    for (int i=0;i<40;++i) { n.push_back(uint8_t(i<8?on[i]:i%3?1+i%13:screen::ch5[i%25])); n.push_back(uint8_t(-40-i)); words(n,i<8?names[i]:""); }
    assert(hear(tool(phone::List,0,-128,"WI-FI SURVEY","")) && hear(n)); assert(state.count==40 && state.nets[0].channel==36 && !strcmp(state.nets[2].ssid,"Oasis Cafe"));
    run("13-survey"); phone::press(fakeNow); run("14-strongest"); phone::press(fakeNow);
    Bytes b{'n',2,0}; for (int i=0;i<2;++i) { b.push_back(0); b.push_back(uint8_t(-50-9*i)); words(b,i?"[Unnamed]":"Scarab Buds"); }
    assert(hear(tool(phone::List,0,-128,"BLE EXPLORER","")) && hear(b)); run("15-ble");
    assert(hear(tool(phone::Watching,0,-128,"TRACKER FINDER","Listening for tags"))); run("16-listening");
    c.links=3; assert(hear(tool(phone::Watching,1,-128,"DRONE ID","2 drones, 1 looks made up",{{true,"1581F4XB00000000"},{false,"HELIOPOLIS-7"}}))); run("17-warning");
    assert(hear(tool(phone::Needle,0,-52,"SIGNAL FINDER","Pharaoh 5G"))); run("18-finder");
    assert(hear(tool(phone::Waves,0,-128,"SPECTRUM 2.4","")));
    for (int k=0;k<40;++k) { Bytes v{'v'}; for (int i=0;i<100;++i) v.push_back(uint8_t(k%3 && abs(i-40)<11?30+(i*7+k)%9:4+(i*13+k*5)%9)); assert(hear(v)); run("19-spectrum",200); }
    assert(hear(tool(phone::Video,1,-128,"FPV VIDEO","1 analog video signal")));
    Bytes v{'v',5806&255,5806>>8,34,2,52}; for (int i=0;i<20;++i) v.push_back(i==15?45:8+i%4); assert(hear(v)); run("20-video");
    assert(hear(tool(phone::Mesh,0,-128,"ZIGBEE SCAN","2 networks heard")));
    v={'v',15,2,200,1}; for (int i=0;i<16;++i) v.push_back(uint8_t(i==4?-46:i==9?-60:-95)); assert(hear(v)); run("21-zigbee");
    c.held=3000; run("22-hold",100); c.held=0;
    // Cut short anywhere, or with any byte changed.
    for (const Bytes &f:{tool(phone::Watching,3,-1,"DRONE ID","words",{{true,"one"},{false,"two"}}),n,b,v}) {
        for (size_t k=0;k<f.size();++k) { Bytes x(f.begin(),f.begin()+k); assert(!hear(x)); }
        for (size_t k=1;k<f.size();++k) for (int to:{0,1,7,40,127,200,255}) { Bytes x=f; x[k]=uint8_t(to); hear(x); assert(state.count<=MaxNets); if (k<12) run("",120); }
    }
    phone::forget(); c.links=1;
    if (argc>2) {                                                  // the app's own words
        FILE *f=fopen(argv[2],"r"); assert(f); char line[4096]; int many=0; std::string seen;
        while (fgets(line,sizeof(line),f)) {
            Bytes x; for (char *p=line;p[0]>' ' && p[1]>' ';p+=2) { char two[3]={p[0],p[1],0}; x.push_back(uint8_t(strtoul(two,nullptr,16))); }
            assert(hear(x)); ++many; char as[40]; snprintf(as,sizeof(as),"app-%02d",many); run(as,300); if (x[0]=='d' && seen.find(phone::told.title)==std::string::npos) seen+=std::string(phone::told.title)+", ";
        }
        fclose(f); assert(many>5); printf("dongle screen: %d frames from the app: %s\n",many,seen.c_str());
    }
    puts("dongle screen ok");
}
