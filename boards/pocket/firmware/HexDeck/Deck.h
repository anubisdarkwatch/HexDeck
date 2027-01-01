// Included in main.cpp, inside its namespace, in place of its touch input.
// The pocket HEXDECK shows one thing at a time. main.cpp and Tools.h describe
// each screen on the same 800 x 480 grid as on the big boards; the deck lays
// that out in large type, turns the pages, and hands taps back on that grid.
//
//   swipe left / right   next page / page before; before the first: back
//   NEXT button          next choice, then next page       hold: page before
//   OK button            choose                            hold: Home
namespace deck {
using darkwatch::sheet::Action;
using darkwatch::HeaderH;
using assets::Face;
namespace sheet=darkwatch::sheet;
bool leads(const std::string &s,const char *with) { return s.rfind(with,0)==0; }
constexpr int Body=HeaderH+2, StripH=44, StripY=H-StripH;

// A message in a banner over the foot of the screen.
void toast(const char *s) {
    if (leads(s,"ALERT: ")) s+=7;
    const Face &face=assets::small;
    std::vector<std::string> rows;
    for (std::string t=s;!t.empty() && rows.size()<4;) {
        size_t cut=t.size();
        while (darkwatch::measure(face,t.substr(0,cut).c_str())>W-24) { size_t at=t.rfind(' ',cut-1); if (at==std::string::npos) break; cut=at; }
        rows.push_back(t.substr(0,cut)); t=cut<t.size()?t.substr(cut+1):"";
    }
    const int h=rows.size()*face.height+12, top=H-h;
    panel.bannerBegin(top);
    darkwatch::bevel(0,top,W,h,wine,gold,red,7);
    for (size_t i=0;i<rows.size();++i) darkwatch::center(6,top+6+i*face.height,W-12,face.height,rows[i].c_str(),face,light,wine);
    panel.bannerEnd(millis());
}
struct Rect { int x,y,w,h; };
struct Spot { Rect at; int id; };                 // something to choose on the open page
std::vector<Spot> spots;
int ring=-1;                                      // chosen with the buttons, or -1
enum { ActionId=0, CardId=100, KeyId=200, SettingId=300 };

// ---- what a screen offers ----
bool isBack(const Action &a) {
    if (leads(a.name,"Home") || a.name=="Cancel" || a.name=="Results") return true;
    return a.name=="Back";
}
bool turnsPage(const Action &a) {
    return a.name=="Prev" || a.name=="Prev page" || leads(a.name,"Page ") ||
           (a.name=="Next" && page==Page::Detail) || (a.name=="Next page" && page!=Page::Services);
}
std::vector<Action> choices() {
    std::vector<Action> out;
    for (auto &a:sheet::actions) if (!isBack(a) && !turnsPage(a)) out.push_back(a);
    if (sheet::watch) out.push_back({-1,"Watch",false});
    return out;
}

// ---- text ----
struct Piece { int x; std::string s; const Face *face; uint16_t ink; };
struct Row { int h; std::vector<Piece> pieces; };
std::vector<std::vector<Row>> textPages;
bool blank(const std::string &s) { return s.find_first_not_of(' ')==std::string::npos; }
// Splits at wide gaps and at |, which separate columns on the big screens.
std::vector<std::string> parts(const std::string &s,bool &keyed) {
    std::vector<std::string> out; std::string now; keyed=false;
    for (size_t i=0;i<s.size();) {
        size_t gap=i; while (gap<s.size() && (s[gap]==' ' || s[gap]=='|')) ++gap;
        if (gap-i>=2) {
            if (out.empty() && now.size()<10 && now.find_first_of("0123456789")==std::string::npos && s.substr(i,gap-i).find('|')==std::string::npos) keyed=true;
            if (!now.empty()) out.push_back(now);
            now.clear(); i=gap;
        } else now+=s[i++];
    }
    if (!blank(now)) out.push_back(now);
    if (out.size()==3 && leads(out[2],"Fields 1/1")) out.pop_back();      // everything is on this board's pages
    if (out.size()!=2) keyed=false;
    return out;
}
void flow(std::vector<Row> &rows,const std::string &s,const Face &face,uint16_t ink,int indent=0) {
    constexpr int Left=8;
    size_t i=0;
    while (i<s.size()) {
        size_t n=0,cut=0;
        while (i+n<s.size() && darkwatch::measure(face,s.substr(i,n+1).c_str())<=W-2*Left-indent) {
            ++n;
            if (i+n==s.size() || s[i+n]==' ') cut=n;
        }
        if (!cut) cut=std::max<size_t>(n,1);
        rows.push_back({face.height,{{Left+indent,s.substr(i,cut),&face,ink}}});
        i+=cut;
        while (i<s.size() && s[i]==' ') ++i;
    }
}
int stripTiles(size_t n) { return n && n<=2; }
void layText() {
    auto lines=sheet::lines;
    std::stable_sort(lines.begin(),lines.end(),[](const sheet::Line &a,const sheet::Line &b) { return a.y!=b.y?a.y<b.y:a.x<b.x; });
    // The address is the longest line and the least read.
    if (page==Page::Detail && !bluetooth) std::stable_partition(lines.begin(),lines.end(),[](const sheet::Line &l) { return !leads(l.text,"BSSID"); });
    // What just happened comes first.
    if (page==Page::Lan || page==Page::Network)
        std::stable_partition(lines.begin(),lines.end(),[](const sheet::Line &l) { return net::note.length() && l.text==net::note.c_str(); });
    std::vector<Row> rows;
    for (auto &l:lines) {
        if (blank(l.text)) continue;
        const bool alert=leads(l.text,"ALERT:");
        std::string s=alert?l.text.substr(l.text.find_first_not_of(' ',6)):l.text;
        if (alert && s[0]>='a' && s[0]<='z') s[0]-=32;
        const uint16_t ink=alert?red:l.size==3?gold:light;
        if (l.size==3) {
            const Face &face=darkwatch::measure(assets::bold,s.c_str())<=W-16?assets::bold:assets::data;
            flow(rows,s,face,ink);
            continue;
        }
        bool keyed; auto p=parts(s,keyed);
        int x=8;
        Row row{assets::small.height,{}};
        for (size_t i=0;i<p.size();++i) {
            int w=darkwatch::measure(assets::small,p[i].c_str());
            if (x>8 && x+w>W-8) { rows.push_back(row); row.pieces.clear(); x=8; }
            if (w>W-16) { flow(rows,p[i],assets::small,keyed && !i?sand:ink); continue; }
            row.pieces.push_back({x,p[i],&assets::small,keyed && !i?sand:ink});
            x+=w+(keyed?12:18);
        }
        if (!row.pieces.empty()) rows.push_back(row);
    }
    const int room=(stripTiles(choices().size())?StripY:H)-Body;
    textPages.clear();
    int used=room+1;
    for (auto &r:rows) {
        if (used+r.h>room) { textPages.push_back({}); used=0; }
        textPages.back().push_back(r); used+=r.h;
    }
}
void drawText(int n) {
    if (n>=int(textPages.size())) return;
    const int room=(stripTiles(choices().size())?StripY:H)-Body;
    int used=0; for (auto &r:textPages[n]) used+=r.h;
    // A little air between the lines when there is room.
    const int gap=std::min(5,(room-used)/int(textPages[n].size()));
    int y=Body+gap/2;
    for (auto &r:textPages[n]) {
        for (auto &p:r.pieces) darkwatch::text(p.x,y,p.s.c_str(),*p.face,p.ink);
        y+=r.h+gap;
    }
}

// ---- controls ----
void tile(const Rect &r,const char *name,const char *value,bool on,int id,const Face *type=nullptr) {
    const uint16_t bg=on?wine:panelBlack;
    darkwatch::bevel(r.x,r.y,r.w,r.h,bg,gold,on?gold:darkwatch::brass,7);
    const Face &face=type?*type:darkwatch::measure(assets::data,name)<=r.w-10?assets::data:darkwatch::measure(assets::small,name)<=r.w-8?assets::small:assets::nav;
    const uint16_t ink=on?light:gold;
    if (value && *value) {
        darkwatch::center(r.x+4,r.y+5,r.w-8,28,darkwatch::cut(name,face,r.w-8).c_str(),face,ink,bg);
        const Face &v=darkwatch::measure(assets::small,value)<=r.w-8?assets::small:assets::nav;
        darkwatch::center(r.x+4,r.y+34,r.w-8,26,value,v,sand,bg);
    } else darkwatch::center(r.x+4,r.y+3,r.w-8,r.h-6,darkwatch::cut(name,face,r.w-4).c_str(),face,ink,bg);
    spots.push_back({r,id});
}
// Four to a page. One or two alone get the whole width.
Rect quarter(int i,int n) {
    if (n<=2) return {4,HeaderH+4+i*69,W-8,n==1?135:66};
    return {4+(i%2)*157,HeaderH+4+(i/2)*69,155,66};
}
void tiles(int n) {
    auto c=choices();
    const int most=std::min<int>(c.size(),n*4+4);
    for (int i=n*4;i<most;++i) tile(quarter(i%4,most-n*4),c[i].name.c_str(),nullptr,c[i].on,ActionId+i);
}
void strip() {
    auto c=choices();
    if (!stripTiles(c.size())) return;
    const int n=c.size(), w=(W-8-(n-1)*2)/n;
    for (int i=0;i<n;++i) tile({4+i*(w+2),StripY+1,w,StripH-3},c[i].name.c_str(),nullptr,c[i].on,ActionId+i);
}

// ---- pages of their own ----
bool dimming=true;                                // saved settings of this board
int turning=0;
struct Setting { const char *name; std::string value; bool on; int action; };
std::vector<Setting> settings() {
    static const char *turns[]={"Automatic","Locked","Locked"}, *lights[]={"Low","Medium","Bright","Full"};
    auto secs=[](int s) { return std::to_string(s)+" s"; };
    const int own=dualband::air::paired(); int up=0;
    for (auto &s:dualband::air::slots) up+=s.paired && s.link==dualband::air::Link::Up;
    return {{"Motion",darkwatch::rain::enabled?"On":"Off",darkwatch::rain::enabled,2},
            {"Demo",demo::enabled?"On":"Off",demo::enabled,3},
            {"Light",lights[std::clamp(pocket::bright,1,4)-1],false,11},
            {"Screen rest",dimming?"On":"Off",dimming,12},
            {"Turn",turns[turning],turning>0,10},
            {"C5 link",!own?"None yet":own>1?std::to_string(up)+" of "+std::to_string(own)+" linked":up?"Linked":"Searching",own>0,5},
            {"Update",HEXDECK_VERSION,false,6},
            {"Log every",secs(logTimes[logIndex]),false,0},
            {"Watch every",secs(watchSeconds()),false,1},
            {"Touch test","",false,4}};
}
void apply() { pocket::rests=dimming; pocket::followTurn=turning; }
void change(int action) {
    if (action<10) { settingsAction(action); return; }
    bool saved=false;
    if (action==10) {
        // Automatic, then locked as it is now, then locked the other way up.
        static bool other=false;
        if (!turning) { turning=pocket::turned?2:1; other=false; }
        else if (!other || !pocket::canTurn) { turning=3-turning; other=true; }
        else turning=0;
        saved=prefsReady && prefs.putUChar("turn",turning)==1; }
    if (action==11) { pocket::bright=pocket::bright%4+1; saved=prefsReady && prefs.putUChar("light",pocket::bright)==1; }
    if (action==12) { dimming=!dimming; saved=prefsReady && prefs.putBool("rest",dimming)==1; }
    apply();
    settingsNote=saved?"Saved":"Changed for this session only.";
    settingsScreen();
}
constexpr int KeyGroups=8;
int openGroup=-1;                                 // the five signs being chosen from
Rect keyAt(int i) {
    if (i>=10) return {2+(i-10)*79,130,79,41};
    if (openGroup>=0) return {4+(i%3)*105,34+(i/3)*48,102,46};
    return {2+(i%4)*79,34+(i/4)*48,79,46};
}
void keyboard() {
    std::string typed;
    for (auto &l:sheet::lines) if (l.y==81) typed=l.text;
    panel.fillRect(24,0,W-24,HeaderH-2,black);
    while (typed.size()>1 && darkwatch::measure(assets::small,typed.c_str())>W-34) typed.erase(0,1);
    darkwatch::text(26,0,typed.c_str(),assets::small,light);
    const char *set=net::keys[net::layout];
    const int size=strlen(set);
    if (openGroup>=0) {
        for (int i=0;i<5 && openGroup*5+i<size;++i) {
            char s[2]={set[openGroup*5+i],0};
            tile(keyAt(i),s,nullptr,false,KeyId+20+openGroup*5+i,&assets::bold);
        }
        tile(keyAt(5),"Back",nullptr,false,KeyId+15,&assets::small);
    } else for (int g=0;g<KeyGroups && g*5<size;++g) {
        std::string s(set+g*5,std::min(5,size-g*5));
        tile(keyAt(g),s.c_str(),nullptr,false,KeyId+g,&assets::small);
    }
    tile(keyAt(10),net::layout==0?"ABC":net::layout==1?"#+=":"abc",nullptr,false,KeyId+10,&assets::small);
    tile(keyAt(11),"Space",nullptr,false,KeyId+11,&assets::small);
    tile(keyAt(12),"Delete",nullptr,false,KeyId+12,&assets::small);
    tile(keyAt(13),net::passwordStep?"Join":"Next",nullptr,true,KeyId+14,&assets::small);
}
void entries(int n) {
    first=focus=n*Rows;
    for (int k=0;k<Rows && first+k<count;++k) {
        tools::Card c{};
        const int i=first+k;
        int db;
        if (bluetooth) {
            auto &d=ble::devices[i]; db=d.rssi;
            auto by=d.randomAddress?nullptr:maker(d.address,false);
            snprintf(c.title,sizeof(c.title),"%s",d.name);
            snprintf(c.note,sizeof(c.note),"%s",by?by:d.randomAddress?"Random address":"Public address");
        } else {
            auto &a=aps[i]; db=a.rssi;
            snprintf(c.title,sizeof(c.title),"%s",a.name);
            snprintf(c.note,sizeof(c.note),"Ch %d  %s",a.channel,security(a.security));
        }
        snprintf(c.badge,sizeof(c.badge),"%d",db);
        tools::plate(k,c,db);
        spots.push_back({{4,tools::CardY+k*tools::CardStep,W-8,tools::CardH},CardId+k});
    }
}
// How many pages are drawn by this board rather than laid out from text.
int pictures() {
    if (page==Page::List && !failed) return (count+Rows-1)/Rows;
    if (page==Page::Chart && net::charted) return net::heard5?2:1;
    if (page==Page::Settings) return (settings().size()+3)/4;
    return page==Page::Keyboard;
}
void picture(int n) {
    if (page==Page::List) entries(n);
    else if (page==Page::Chart) net::drawBand(n==1);
    else if (page==Page::Keyboard) keyboard();
    else {
        auto s=settings();
        const int most=std::min<int>(s.size(),n*4+4);
        for (int i=n*4;i<most;++i) tile(quarter(i%4,most-n*4),s[i].name,s[i].value.c_str(),s[i].on,SettingId+s[i].action);
    }
}

// ---- pages ----
bool toolOpen() { return tools::open(page); }
int tilePages() {
    if (page==Page::Settings || page==Page::Keyboard) return 0;
    int n=choices().size();
    if (!toolOpen() && !pictures() && stripTiles(n)) return 0;      // they fit under the text
    return (n+3)/4;
}
int leaves() {
    if (toolOpen()) return 1+tools::listPages()+tilePages();
    return std::max(1,(pictures()?pictures():int(textPages.size()))+tilePages());
}
int leafNow() {
    if (!toolOpen()) return sheet::scroll;
    return tools::leaf==0?0:tools::leaf==1?1+(tools::helping?0:tools::offset/tools::Cards):1+tools::listPages();
}
void ringOff() { ring=-1; panel.ring(0,0,0,0); }
void ringOn(int i) { ring=i; auto &r=spots[i].at; panel.ring(r.x,r.y,r.w,r.h); }
void wipe() { panel.fillRect(0,HeaderH+2,W,H-HeaderH-2,black); }
int shownLeaf=-1, shownLeaves=0;
void go(int leaf,int way) {
    panel.slide(way,millis());
    ringOff();
    if (toolOpen()) {
        const int lists=tools::listPages();
        tools::leaf=!leaf?0:leaf<=lists?1:2;
        tools::offset=tools::leaf==1 && !tools::helping?(leaf-1)*tools::Cards:0;
        tools::fresh=true; tools::drawnAt=tools::textAt=0; tools::forget();
        darkwatch::fx::frameAt=0;
        for (auto &f:tools::filled) f=false;
        spots.clear();
    } else { sheet::scroll=leaf; sheet::stale=true; }
}
// Called by Tools.h before each of its frames.
void toolFrame() {
    const int n=leaves(), at=std::min(leafNow(),n-1);
    if (tools::fresh) {
        wipe(); spots.clear(); shownLeaf=-1;
        if (tools::leaf==1 && !tools::listPages()) tools::leaf=0;
    }
    if (at!=shownLeaf || n!=shownLeaves) { darkwatch::titleRow(sheet::title,at,n); shownLeaf=at; shownLeaves=n; }
    if (tools::leaf==2 && (tools::fresh || sheet::stale)) { spots.clear(); tiles(0); }
    if (tools::leaf==1 && !tools::helping) {
        spots.clear();
        for (int i=0;i<tools::Cards;++i) if (tools::filled[i]) spots.push_back({{4,tools::CardY+i*tools::CardStep,W-8,tools::CardH},CardId+i});
    }
    sheet::stale=false;
}
// Called before each picture is sent: lays out a screen that changed.
void compose() {
    if (page==Page::Home || toolOpen() || darkwatch::boot::moving || !sheet::stale) return;
    sheet::stale=false;
    if (sheet::opened) {
        sheet::opened=false; ringOff(); openGroup=-1;
        if (page==Page::List) {
            sheet::scroll=first/Rows;
            if (auto s=bluetooth?nullptr:tools::guard::notice()) toast(s);
        }
    }
    layText();
    const int n=leaves();
    sheet::scroll=std::clamp(sheet::scroll,0,n-1);
    spots.clear(); wipe();
    darkwatch::titleRow(sheet::title,sheet::scroll,n);
    const int own=pictures(), front=own?own:std::max<int>(1,textPages.size());
    if (sheet::scroll<front) {
        if (own) picture(sheet::scroll); else { drawText(sheet::scroll); strip(); }
    } else tiles(sheet::scroll-front);
    if (sheet::crossX>=0) {
        panel.drawFastHLine(0,sheet::crossY,W,red); panel.drawFastVLine(sheet::crossX,0,H,red);
        panel.drawCircle(sheet::crossX,sheet::crossY,9,gold);
    }
    if (ring>=int(spots.size())) ringOff(); else if (ring>=0) ringOn(ring);
}

// ---- input ----
// Actions of the shared code can end on another screen: come in from the left
// when that leads back.
void press(int x,int y,int way=1) {
    darkwatch::way=way;
    tap(std::clamp(x,0,799),y);
    darkwatch::way=1;
}
void back() {
    ringOff();
    if (page==Page::Keyboard && openGroup>=0) { openGroup=-1; sheet::stale=true; return; }
    if (page==Page::Settings || toolOpen()) { darkwatch::way=-1; home(); darkwatch::way=1; return; }
    const Action *best=nullptr;
    for (auto &a:sheet::actions) if (isBack(a) && (!best || leads(best->name,"Home"))) best=&a;
    if (best) press(best->x,450,-1);
}
void openHere() {
    auto p=darkwatch::carousel::place(darkwatch::carousel::at);
    if (p.group<pages::Groups) { homePage=p.group; openTool(p.tool); }
    else { settingsNote=""; if (darkwatch::fx::fresh) updater::open(); else settingsScreen(); }
}
void type(int id) {
    if (id>=20) { int i=id-20; press((i%10)*80+40,138+(i/10)*65+30); openGroup=-1; }
    else if (id==15) openGroup=-1;
    else if (id>=10) { openGroup=-1; press((id-10)*160+80,450); }
    else openGroup=id;
    ringOff();
    sheet::stale=true;
}
void choose(int id) {
    if (id>=SettingId) { change(id-SettingId); return; }
    if (id>=KeyId) { type(id-KeyId); return; }
    if (id>=CardId) {
        const int k=id-CardId;
        if (toolOpen()) press(700,(tools::CardY+k*tools::CardStep+20)*480/H);
        else press(200,RowTop+k*RowStep+20);
        return;
    }
    auto c=choices();
    if (id>=int(c.size())) return;
    const bool tool=toolOpen(), log=page==Page::Logger;
    if (c[id].x<0) press(700,30); else press(c[id].x,450);
    if (log && page==Page::Logger) sheet::scroll=0;
    // The answer to an action of a tool shows on its first pages.
    if (tool && toolOpen() && tools::leaf==2) {
        auto after=choices();
        bool same=after.size()==c.size();
        for (size_t i=0;same && i<c.size();++i) same=after[i].name==c[i].name;
        if (same) go(0,-1); else sheet::stale=true;
    }
}
void step(int way,bool around=false) {
    if (page==Page::Home) { darkwatch::carousel::turn(way); return; }
    if (page==Page::Keyboard) { type(10); return; }
    const int n=leaves(), next=leafNow()+way;
    if (next<0) { if (!around) back(); return; }
    if (next>=n) { if (around && n>1) go(0,1); return; }
    go(next,way);
}
void watchPages() {
    // Results of an action that is easy to miss are also shown in a banner.
    static String told;
    if (page==Page::Settings && settingsNote.length() && settingsNote!="Saved" && settingsNote!=told) toast(settingsNote.c_str());
    told=page==Page::Settings?settingsNote:String();
}
void tick() {
    using pocket::Move;
    watchPages();
    pocket::feelMotion(millis());
    static uint32_t measured=0;
    if (millis()-measured>5000) { measured=millis(); pocket::measure(); }
    const int next=pocket::pressed(pocket::next,pocket::Next), ok=pocket::pressed(pocket::ok,pocket::Ok);
    if (next==1) {
        if (page==Page::Home) step(1);
        else if (ring+1<int(spots.size())) ringOn(ring+1);
        else if (leaves()>1) step(1,true);
        else if (!spots.empty()) ringOn(0);
    } else if (next==2) { if (page==Page::Home) darkwatch::carousel::jump(1); else step(-1); }
    if (ok==1) {
        if (page==Page::Home) openHere();
        else if (ring>=0 && ring<int(spots.size())) choose(spots[ring].id);
        else if (!spots.empty()) ringOn(0);
        else step(1,true);
    } else if (ok==2 && page!=Page::Home) back();
    if (!touchReady) return;
    const Move m=pocket::gesture();
    if (m==Move::None) return;
    panel.bannerOff();
    if (page!=Page::TouchTest || m==Move::Tap) ringOff();
    if (m==Move::Left) { step(1); return; }
    if (m==Move::Right) { step(-1); return; }
    if (m==Move::Up || m==Move::Down) {
        if (page==Page::Home) darkwatch::carousel::jump(m==Move::Up?1:-1); else if (leafNow()+(m==Move::Up?1:-1)>=0) step(m==Move::Up?1:-1);
        return;
    }
    const int x=pocket::finger.x, y=pocket::finger.y;
    if (page==Page::Home) {
        if (x<80) step(-1); else if (x>=W-80) step(1); else openHere();
        return;
    }
    if (x<60 && y<38) { back(); return; }
    // A fingertip covers a lot here: the nearest thing to choose counts.
    const Spot *hit=nullptr; int best=9;
    for (auto &s:spots) {
        int dx=std::max({s.at.x-x,0,x-(s.at.x+s.at.w-1)}), dy=std::max({s.at.y-y,0,y-(s.at.y+s.at.h-1)});
        if (dx+dy<best) { best=dx+dy; hit=&s; }
    }
    if (hit) { choose(int(hit->id)); return; }
    if (page==Page::TouchTest) { press(x*800/W,std::min(419,y*480/H)); return; }
    if (toolOpen() && tools::leaf==0) step(1);
}
void begin() {
    if (prefsReady) {
        turning=prefs.getUChar("turn",0)%3; pocket::bright=std::clamp<int>(prefs.getUChar("light",3),1,4); dimming=prefs.getBool("rest",true);
    }
    apply();
    pocket::compose=compose; tools::repaint=toolFrame;
}
}
