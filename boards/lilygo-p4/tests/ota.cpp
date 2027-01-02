// The update list parser, version order and download offset, plus the published
// list itself: every board's entry must match the app inside its firmware file.
#include "../firmware/HexDeck/Ota.h"
#include "../firmware/HexDeck/Version.h"
#include <cassert>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
using namespace ota;
int main() {
    assert(newer("2.1.1","2.1.0") && newer("2.10.0","2.9.9") && newer("3.0.0","2.9.9"));
    assert(!newer("2.1.0","2.1.0") && !newer("2.0.9","2.1.0"));
    for (const char *bad:{"","2.1","2.1.0-x","2.1.0.1","v2.1.0","-2.1.0","9999.0.0"}) assert(!newer(bad,"0.0.1"));

    const std::string sha(64,'a'), head=ListHeader;
    auto row=[&](std::string key,std::string v,std::string n,std::string h,std::string f) { return key+" "+v+" "+n+" "+h+" "+f+"\n"; };
    Release r{};
    std::string list=head+row("s34","9.9.9","2000000",sha,"wrong.bin")+row("s3","2.2.0","2000000",sha,"HexDeck-S3-v2.2.0.bin");
    assert(find(list.c_str(),"s3",r) && !strcmp(r.version,"2.2.0") && r.size==2000000 && !strcmp(r.file,"HexDeck-S3-v2.2.0.bin"));
    assert(!find(list.c_str(),"tab",r) && !find(list.c_str(),"s",r));
    assert(!find("<!DOCTYPE html>\ns3 2.2.0 2000000 x y.bin\n","s3",r));       // a login page, not a list
    auto refused=[&](std::string line) { Release none{}; return !find((head+line).c_str(),"s3",none) && !none.size; };
    assert(refused(row("s3","2.2","2000000",sha,"a.bin")));
    assert(refused(row("s3","2.2.0","100",sha,"a.bin")));
    assert(refused(row("s3","2.2.0","99000000",sha,"a.bin")));
    assert(refused(row("s3","2.2.0","2000000",sha.substr(1),"a.bin")));
    assert(refused(row("s3","2.2.0","2000000",std::string(64,'A'),"a.bin")));
    assert(refused(row("s3","2.2.0","2000000",sha,"../../evil.bin")));
    assert(refused(row("s3","2.2.0","2000000",sha,"a.bin?x=1")));
    assert(refused(row("s3","2.2.0","2000000",sha,"a.txt")));
    assert(refused("s3 2.2.0 2000000"));
    // Cut off anywhere, a list is either refused or gives the complete entry.
    for (size_t n=0;n<list.size();++n) {
        Release part{};
        if (find(list.substr(0,n).c_str(),"s3",part)) assert(n>=list.size()-1 && !strcmp(part.file,"HexDeck-S3-v2.2.0.bin"));
    }

    // Whatever the chunk sizes, the same bytes are kept after the offset.
    for (size_t chunk:{1u,7u,4096u,65536u,70000u}) {
        Skip skip{AppOffset}; size_t at=0, kept=0; const size_t total=AppOffset+5000;
        while (at<total) {
            size_t n=std::min(chunk,total-at), drop=skip(n);
            if (n>drop) { if (!kept) assert(at+drop==AppOffset); kept+=n-drop; }
            at+=n;
        }
        assert(kept==5000);
    }

    // What a restart leaves behind.
    Last l{};
    tell({Trail::Mark,Stage::Download,37},"crash",l); assert(l.crashed && !strcmp(l.what,"Last try: crash, download 37%"));
    tell({Trail::Mark,Stage::Write,255},"it hung",l); assert(!strcmp(l.what,"Last try: it hung, writing 100%"));
    tell({Trail::Mark,Stage::Check,0},"low power",l); assert(!strcmp(l.what,"Last check: low power"));
    for (Trail t:{Trail{0,Stage::Check,0},Trail{Trail::Mark,Stage::None,0},Trail{Trail::Mark,Stage(9),0}}) { tell(t,"crash",l); assert(!l.crashed && !l.what[0]); }
    tell({Trail::Mark,Stage::Check,0},nullptr,l); assert(!l.crashed);        // the power went off, or a normal start

    std::ifstream in("../../../docs/ota.txt");
    std::string published((std::istreambuf_iterator<char>(in)),{});
    assert(published.size()<2047);         // the boards read it into 2 KB
    for (const char *key:{"s3","s5","s7","tab","lily-prev3","lily-v3","crow-prev3","crow-v3","sticky","pocket","core2","cores3"}) {
        assert(find(published.c_str(),key,r) && !strcmp(r.version,HEXDECK_VERSION));
        std::ifstream f("../../../docs/firmware/"+std::string(r.file),std::ios::binary|std::ios::ate);
        assert(f && size_t(f.tellg())==AppOffset+r.size);
        f.seekg(AppOffset); assert(f.get()==0xE9);
    }
    assert(!find(published.c_str(),"cyd",r));
    puts("Update list, versions and download offset passed.");
}
