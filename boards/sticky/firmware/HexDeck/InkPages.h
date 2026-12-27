// The survey list and the settings for e-paper: large type, few items per page.
// Included in main.cpp in place of Results.h. Boxes are in the 800 x 480 space.
void surveyRows() {
    const int left=10, wide=W-20;
    for (int i=first;i<std::min(first+Rows,count);++i) {
        auto &d=ble::devices[bluetooth?i:0];
        auto &a=aps[i];
        const int y=ColorDisplay::py(RowTop+(i-first)*RowStep), tall=ColorDisplay::py(RowTall), db=bluetooth?d.rssi:a.rssi;
        const bool selected=i==focus;
        const uint16_t bg=selected?wine:panelBlack;
        darkwatch::bevel(left,y,wide,tall,bg,selected?gold:darkwatch::darkGold,selected?red:darkwatch::outline,10);
        char name[40], note[80];
        snprintf(name,sizeof(name),"%.27s",bluetooth?d.name:a.name);
        auto by=bluetooth?(d.randomAddress?nullptr:maker(d.address,false)):maker(a.address);
        if (bluetooth) snprintf(note,sizeof(note),"%s  %.16s",d.address,d.randomAddress?"Random":by?by:"Public");
        else snprintf(note,sizeof(note),"Ch %d  %.12s  %.16s",a.channel,security(a.security),by?by:a.address);
        darkwatch::text(left+20,y+5,name,assets::data,selected?gold:light,bg);
        darkwatch::text(left+20,y+61,note,assets::small,sand,bg);
        darkwatch::signalBars(930,y+86,db,bg);
        char level[8]; snprintf(level,sizeof(level),"%d",db);
        darkwatch::text(W-24-darkwatch::measure(assets::bold,level),y+(tall-assets::bold.height)/2,level,assets::bold,gold,bg);
    }
}
constexpr int SettingCells=8;
constexpr pages::Box settingBox(int i) { return {8+(i%2)*396,104+(i/2)*78,388,73}; }
int settingAt(int x,int y) {
    for (int i=0;i<SettingCells-1;++i) {                       // the last one only shows the version
        auto b=settingBox(i);
        if (x>=b.x && x<b.x+b.w && y>=b.y && y<b.y+b.h) return i;
    }
    return -1;
}
void settingsGrid(const char *note,int logEvery,int watchEvery) {
    label(15,68,note[0]?note:"Tap a setting to change it.");
    char every[2][32];
    snprintf(every[0],32,"%d s after each save",logEvery);
    snprintf(every[1],32,"%d s between checks",watchEvery);
    const struct { const char *name, *value; bool on; } cells[SettingCells]={
        {"Logger",every[0],false},{"Watch",every[1],false},
        {night?"Black paper":"White paper","Tap to swap",night},{sound?"Sound on":"Sound off","Beeps on alarms",sound},
        {demo::enabled?"Demo on":"Demo off","Made-up data",demo::enabled},{"Touch test","Check alignment",false},
        {"Update","Over Wi-Fi",false},{"Version " HEXDECK_VERSION,"Hold OK to sleep",false}};
    for (int i=0;i<SettingCells;++i) {
        auto b=settingBox(i); auto &c=cells[i];
        const int x=b.x*W/800, y=b.y*H/480, w=b.w*W/800, h=b.h*H/480;
        const uint16_t bg=c.on?wine:panelBlack;
        darkwatch::bevel(x,y,w,h,bg,c.on?gold:darkwatch::darkGold,c.on?red:darkwatch::outline,10);
        darkwatch::text(x+20,y+5,c.name,assets::data,c.on?gold:light,bg);
        darkwatch::text(x+20,y+61,c.value,assets::small,sand,bg);
    }
}
