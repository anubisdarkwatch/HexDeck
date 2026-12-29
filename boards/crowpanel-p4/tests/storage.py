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
with tempfile.TemporaryDirectory() as dest:
    exe = str(Path(dest) / 'storage')
    subprocess.run(['g++','-std=c++17','-x','c++','-','-o',exe],
                   input=code, text=True, check=True)
    subprocess.run([exe],check=True)
    print('Storage tests passed.')
