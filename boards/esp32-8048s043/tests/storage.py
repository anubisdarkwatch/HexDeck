"""Exercise the actual profile and folder functions against a fake card."""
from pathlib import Path
import subprocess
import tempfile

source = (Path(__file__).resolve().parents[1] / 'firmware/HexDeck/main.cpp').read_text()

def function(start, end):
    return source[source.index(start):source.index(end, source.index(start))]

code = r'''
#include <cstdio>
#include <cassert>
#include <cstring>
#include <map>
#include <string>
namespace field { struct Card { bool mount() { return true; } }; }
struct File {
    bool valid;
    std::string text;
    explicit operator bool() const { return valid; }
    size_t size() const { return text.size(); }
    size_t readBytes(char *out,size_t n) {
        assert(n<=size());
        memcpy(out,text.data(),n);
        return n;
    }
};
struct MockSD {
    std::map<std::string,std::string> content;
    bool exists(const char *name) { return content.count(name); }
    bool mkdir(const char *name) { return content.emplace(name,"").second; }
    File open(const char *name,const char *mode) {
        assert(!strcmp(mode,"r"));
        if (!exists(name)) return {false,""};
        return {true,content.at(name)};
    }
} SD;
unsigned esp_random() { static unsigned i=0; return ++i; }
char folder[32]{};
'''
code += function('bool prepareFolder()', 'void readClock()')
code += function('bool readProfile(', '// What the radio reports')
code += r'''
int main() {
    char ssid[33]{}, pass[64]{};
    assert(!readProfile(ssid,pass));
    SD.content["/HEXINK/WIFI.TXT"]="old\r\nabcdefgh\r\n";
    SD.content["/HEXINK/00000001/R000001.CSV"]="unchanged";
    assert(readProfile(ssid,pass) && !strcmp(ssid,"old") && !strcmp(pass,"abcdefgh"));
    assert(prepareFolder() && !strcmp(folder,"/HEXDECK/00000001"));
    assert(prepareFolder() && !strcmp(folder,"/HEXDECK/00000001"));
    assert(readProfile(ssid,pass) && !strcmp(ssid,"old"));
    SD.content["/HEXDECK/WIFI.TXT"]="new\n12345678";
    assert(readProfile(ssid,pass) && !strcmp(ssid,"new") && !strcmp(pass,"12345678"));
    SD.content["/HEXDECK/WIFI.TXT"]="invalid";
    assert(!readProfile(ssid,pass));
    assert(SD.content.at("/HEXINK/00000001/R000001.CSV")=="unchanged");
}
'''
card = (Path(__file__).resolve().parents[1] / 'firmware/HexDeck/FieldCard.h').read_text()
add = card[card.index('inline bool append('):card.index('class Card {')]
growing = r'''
#include <cassert>
#include <map>
#include <string>
#include <vector>
struct Disk { std::map<std::string,std::string> files; size_t room=100000; } disk;
struct File {
    std::string *to=nullptr; bool bad=false;
    explicit operator bool() const { return to; }
    size_t write(const uint8_t *p,size_t n) { size_t k=n<disk.room?n:disk.room; disk.room-=k; to->append(reinterpret_cast<const char*>(p),k); bad|=k<n; return k; }
    void flush() {} int getWriteError() { return bad; } void close() {}
};
struct { bool exists(const char *p) { return disk.files.count(p); }
    File open(const char *p,const char *mode) { assert(!strcmp(mode,"a")); return {disk.room?&disk.files[p]:nullptr}; } } SD;
constexpr char WigleColumns[]="columns";
''' + add + r'''
int main() {
    std::vector<std::string> rows(300,std::string(40,'x')); std::string all="first\ncolumns\n";
    for (auto &r:rows) all+=r+"\n";
    assert(append("/W","first",rows) && disk.files["/W"]==all);
    assert(append("/W","first",{"y"}) && disk.files["/W"]==all+"y\n");
    disk.room=100; assert(!append("/W","first",rows)); assert(!append("/W","first",rows));
}
'''
growing = '#include <cstring>\n#include <cstdint>\n' + growing
with tempfile.TemporaryDirectory() as dest:
    exe = str(Path(dest) / 'growing')
    subprocess.run(['g++','-std=c++17','-x','c++','-','-o',exe], input=growing, text=True, check=True)
    subprocess.run([exe],check=True)
with tempfile.TemporaryDirectory() as dest:
    exe = str(Path(dest) / 'storage')
    subprocess.run(['g++','-std=c++17','-x','c++','-','-o',exe],
                   input=code, text=True, check=True)
    subprocess.run([exe],check=True)
    print('Storage tests passed.')
