#pragma once
#include "ColorBoard.h"
#if defined(HEXDECK_CARD)
#define SD HEXDECK_CARD      // the board header has its own card, not on SPI
#else
#include <SD.h>
#endif
#include "FieldFormat.h"

namespace field {
// One file that grows by a few lines each round. A round that could not be written
// whole leaves at most a cut last line.
inline bool append(const char *path,const std::string &first,const std::vector<std::string> &rows) {
    const bool begun=SD.exists(path);
    File f=SD.open(path,"a");
    if (!f) return false;
    std::string text;
    bool ok=true;
    auto flush=[&] { ok=ok && f.write(reinterpret_cast<const uint8_t*>(text.data()),text.size())==text.size(); text.clear(); };
    if (!begun) text=first+"\n"+WigleColumns+"\n";
    for (auto &r:rows) { text+=r; text+='\n'; if (text.size()>2000) flush(); }
    flush();
    f.flush(); ok=ok && !f.getWriteError();
    f.close();
    return ok;
}
class Card {
public:
    bool mount() {
#if defined(HEXDECK_CARD)
        mounted=SD.begin();
#else
        mounted=SD.begin(CardCS,SPI,CardClock) && SD.cardType()!=CARD_NONE;
#endif
        if (!mounted) release();
        return mounted;
    }
    ~Card() { if (mounted) release(); }
private:
    bool mounted=false;
    void release() {
        SD.end();
#if !defined(HEXDECK_CARD)
        digitalWrite(CardCS,HIGH);
#endif
    }
};
class RoundFile {
public:
    bool begin(const char *folder,unsigned round) {
        snprintf(path,sizeof(path),"%s/R%06u.CSV",folder,round);
        if (SD.exists(path)) return false;
        // A fresh temp name leaves interrupted writes separate from completed rounds.
        for (int i=0;i<8;++i) {
            snprintf(tmp,sizeof(tmp),"%s/%08lX.TMP",folder,(unsigned long)esp_random());
            if (!SD.exists(tmp)) { f=SD.open(tmp,"w"); return bool(f); }
        }
        return false;
    }
    void line(const std::string &s) {
        if (!ok) return;
        auto bytes=reinterpret_cast<const uint8_t*>(s.data());
        ok=f.write(bytes,s.size())==s.size() && f.write(uint8_t('\n'))==1;
        expected=digest(expected,bytes,s.size());
        const uint8_t lf=10; expected=digest(expected,&lf,1);
        length+=s.size()+1;
    }
    bool commit() {
        f.flush(); ok=ok && !f.getWriteError() && f.size()==length; f.close();
        if (!ok) return false;
        f=SD.open(tmp,"r");
        uint8_t buf[512]; uint32_t h=2166136261u; size_t read=0;
        if (!f) return false;
        while (read<length) {
            int n=f.read(buf,std::min(sizeof(buf),length-read));
            if (n<=0) break;
            h=digest(h,buf,n); read+=n;
        }
        f.close();
        return read==length && h==expected && !SD.exists(path) && SD.rename(tmp,path);
    }
private:
    File f;
    char path[64]{},tmp[64]{};
    size_t length=0;
    bool ok=true;
    uint32_t expected=2166136261u;
};
}
