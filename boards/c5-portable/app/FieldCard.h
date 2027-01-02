#pragma once
// Field Logger has no microSD card here: each round is offered as a file to keep.
#include "ColorBoard.h"
#include "FieldFormat.h"
struct File { explicit operator bool() const { return false; } size_t size() { return 0; } size_t readBytes(char*,size_t) { return 0; } };
struct { bool exists(const char *p) { return !strcmp(p,"/HEXDECK") || made==p; } bool mkdir(const char *p) { made=p; return true; }
    File open(const char*,const char*) { return {}; } std::string made; } inline SD;
namespace field {
struct Card { bool mount() { return true; } };
// No file to add to here, so each round with a position is one of its own.
inline bool append(const char *path,const std::string &first,const std::vector<std::string> &rows) {
    static unsigned n=0;
    char b[64]; snprintf(b,sizeof(b),"HEXDECK-%.8s-WIGLE-%u.csv",strchr(path+1,'/')+1,++n);
    std::string text=first+"\r\n"+WigleColumns+"\r\n";
    for (auto &r:rows) text+=r+"\r\n";
    port::save(b,text);
    return true;
}
struct RoundFile {
    std::string name, text;
    bool begin(const char *folder,unsigned n) { char b[64]; snprintf(b,sizeof(b),"HEXDECK-%s-R%06u.csv",strrchr(folder,'/')+1,n); name=b; return true; }
    void line(const std::string &s) { text+=s+"\r\n"; }
    bool commit() { port::save(name.c_str(),text); return true; }
};
}
