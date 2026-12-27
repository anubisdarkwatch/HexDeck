// The UP, DOWN and OK buttons on the side, and the status line in the menu.
// Included in main.cpp after tap().
//
// UP and DOWN move a frame over everything that can be tapped, OK taps it, and
// holding OK puts the board to sleep.
namespace keys {
struct Spot { int x,y,w,h; };           // 800 x 480 logical space, like taps
Spot spots[64];
int count=0, at=0;
bool shown=false;
Page where=Page::Home;
void gather() {
    count=0;
    auto put=[](int x,int y,int w,int h) { if (count<64) spots[count++]={x,y,w,h}; };
    if (page==Page::Home) {
        for (int i=0;i<pages::groups[homePage].count;++i) { auto b=pages::box(homePage,i); put(b.x,b.y,b.w,b.h); }
        for (int i=0;i<4;++i) put(i*pages::TabW+2,421,pages::TabW-4,56);
        return;
    }
    if (tools::open(page)) {
        for (int i=0;i<tools::Cards;++i) if (tools::shown[i][0]>' ' && tools::shown[i][0]!='=')
            put(tools::ColX*800/W,(tools::CardY+i*tools::CardStep)*480/H,tools::ColW*800/W,tools::CardH*480/H);
    } else if (page==Page::List) {
        for (int i=first;i<std::min(first+Rows,::count);++i) put(8,RowTop+(i-first)*RowStep,784,RowTall);
    } else if (page==Page::Detail) {
        put(602,4,184,48);
    } else if (page==Page::Keyboard) {
        for (int i=0;i<40;++i) put((i%10)*80,138+(i/10)*65,80,65);
    }
    if (page==Page::Settings) for (int i=0;i<SettingCells-1;++i) { auto b=settingBox(i); put(b.x,b.y,b.w,b.h); }
    for (int i=0;i<controls;++i) put(control[i].x+2,421,control[i].w-4,56);
}
void rest() {
    tools::stop();
    logger::automatic=watch::running=false;
    WiFi.disconnect(true,false);
    WiFi.mode(WIFI_OFF);
    darkwatch::asleep();
    sticky::sleep();
}
void tick() {
    if (page!=where) { where=page; at=0; }
    char key=readKey();
    if (key=='H' && !updater::busy()) { rest(); return; }
    // On battery the menu does not stay awake for nothing.
    if ((page==Page::Home || page==Page::Settings) && sticky::idle(600000)) { rest(); return; }
    if (key=='H') key=0;
    if (!key && !shown) { sticky::ring(0,0,0,0); return; }
    gather();
    if (at>=count) at=std::max(0,count-1);
    if (key && count) {
        if (!shown) shown=true;                   // the first press only shows the frame
        else if (key=='U') at=(at+count-1)%count;
        else if (key=='D') at=(at+1)%count;
        else {
            Page before=page;
            tap(spots[at].x+spots[at].w/2,spots[at].y+spots[at].h/2);
            gather();
            if (page!=before) { where=page; at=0; }
            else if (page==Page::Home) at=pages::groups[homePage].count+homePage;
        }
    }
    if (count && at<count) sticky::ring(spots[at].x,spots[at].y,spots[at].w,spots[at].h);
    else sticky::ring(0,0,0,0);
}
}
// Once per loop. Signal Finder needs quick updates; elsewhere the paper rests more.
void inkTick(bool menu,bool quick,bool touch) {
    sticky::gap=quick?700:3000;
    static uint32_t readAt=0; static char last[48]="";
    uint32_t now=millis();
    if (now-readAt<20000 || !menu) return;
    readAt=now;
    sticky::measure();
    if (demo::enabled || !strcmp(last,sticky::tag())) return;
    strcpy(last,sticky::shownTag);
    panel.fillRect(366,0,548,94,black);
    darkwatch::masthead(touch);
}
