// The Web UI screen. Included by main.cpp inside its namespace, after Tools.h.
namespace webscreen {
constexpr char PassKey[]="webpass";
bool shownOn=false, shownWatched=false;
// Dark on papyrus with a wide margin: cameras do not read light codes on black.
void code(int left,int top,const char *text) {
    constexpr int dot=9, edge=(qr::Size+8)*dot;
    constexpr uint16_t paper=0xF77A;
    static qr::Code c;
    if (!qr::write(text,c)) return;
    darkwatch::bevel(left-8,top-8,edge+16,edge+16,paper,gold,red,10);
    darkwatch::paint(left,top,edge,edge,[&](int x,int y)->uint16_t {
        const int i=x/dot-4, j=y/dot-4;
        return i>=0 && j>=0 && i<qr::Size && j<qr::Size && c.dark[j][i]?black:paper;
    });
}
void put(int x,int y,const char *s,const darkwatch::Face &face,uint16_t ink) { darkwatch::text(x,y,s,face,ink); }
int column() { return webui::mode==webui::Mode::Own?870:450; }    // where the text stands
void state(uint32_t now) {
    shownWatched=webui::watched(now);
    panel.fillRect(column(),128,400,40,black);
    put(column(),128,shownWatched?"Browser connected":"Waiting",assets::title,shownWatched?gold:sand);
}
void screen() {
    page=Page::Web; header("WEB UI");
    shownOn=webui::on();
    if (!shownOn) {
        darkwatch::toolMark(5);
        label(18,82,"Use this HEXDECK from a phone or computer",3);
        label(18,145,"A browser shows this screen, and taps control it.");
        label(18,190,WiFi.status()==WL_CONNECTED?"It will be on the Wi-Fi this HEXDECK has joined.":"The HEXDECK opens its own Wi-Fi network for it.");
        label(18,235,"It stays on until you turn it off or restart.");
        label(18,298,webui::problem[0]?webui::problem:"Prototype: the picture pauses during scans.");
        button(0,400,"Turn on"); button(400,400,"Back");
        return;
    }
    char text[72];
    const bool own=webui::mode==webui::Mode::Own;
    int x=44;
    if (own) {
        put(x-8,128,"1  Join its Wi-Fi",assets::title,light);
        snprintf(text,sizeof(text),"WIFI:T:WPA;S:%s;P:%s;;",webui::name,webui::pass); code(x,184,text);
        put(x-8,540,webui::name,assets::data,gold);
        put(x-8,580,webui::pass,assets::data,gold);
        x+=413;
    }
    put(x-8,128,own?"2  Open the page":"Open the page",assets::title,light);
    snprintf(text,sizeof(text),"http://%s/?k=%s",webui::host,webui::key); code(x,184,text);
    snprintf(text,sizeof(text),"%s/",webui::host); put(x-8,540,text,assets::data,gold);
    snprintf(text,sizeof(text),"?k=%s",webui::key); put(x-8,580,text,assets::data,gold);
    const char *const mine[]={"Scan code 1, then code 2","with the phone's camera.","","No internet there: if the","phone asks, stay connected.","","Whoever has both codes","can use this HEXDECK."};
    const char *const joined[]={"Scan the code with a phone on the same Wi-Fi:","","","It ends when the HEXDECK leaves","that network.","","Whoever has the link and the Wi-Fi","password can use this HEXDECK."};
    int y=200;
    for (int i=0;i<8;++i,y+=own?36:44) {
        const char *s=own?mine[i]:joined[i];
        const bool net=!own && i==1;
        put(column(),y,net?webui::name:s,own?assets::small:assets::data,net?gold:sand);
    }
    state(millis());
    button(0,400,"Turn off",true); button(400,400,"Home");
}
void turn() {
    if (webui::on()) webui::stop();
    else {
        label(18,298,"Starting...                                              ");
        bool kept=prefsReady && prefs.getBytes(PassKey,webui::pass,sizeof(webui::pass))==sizeof(webui::pass) && !webui::pass[10] && strlen(webui::pass)==10;
        if (!kept) {
            memset(webui::pass,0,sizeof(webui::pass)); webui::word(webui::pass,10,esp_random);
            if (prefsReady) prefs.putBytes(PassKey,webui::pass,sizeof(webui::pass));
        }
        webui::start();
    }
    screen();
}
void tick(uint32_t now) {
    if (webui::on()!=shownOn) { screen(); return; }
    if (shownOn && webui::watched(now)!=shownWatched) state(now);
}
void tap(int x) { if (x<400) turn(); else if (webui::on()) home(); else settingsScreen(); }
}
