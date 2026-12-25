// Included in main.cpp after the survey state and drawing helpers.
// Lite layout: five 25-pixel rows on the left, a framed inspector on the right.
void surveyRows() {
    using namespace darkwatch;
    text(10,46,bluetooth?"ADVERTISER":"NETWORK",assets::brand,sand);
    text(146,46,bluetooth?"TYPE":"CH",assets::brand,sand);
    text(192,46,"dBm",assets::brand,sand);
    for (int i=first;i<std::min(first+Rows,count);++i) {
        // Rows line up with the 55-unit logical hit rows in tap().
        int y=69+(i-first)*55/2;
        auto &d=ble::devices[bluetooth?i:0];
        auto &a=aps[i];
        int db=bluetooth?d.rssi:a.rssi;
        bool selected=i==focus;
        uint16_t bg=selected?wine:panelBlack;
        bevel(4,y,214,25,bg,selected?gold:darkGold,selected?red:outline);
        if (selected) panel.fillRect(5,y+6,2,13,red);
        fitted(10,y+5,bluetooth?d.name:a.name,assets::data,selected?gold:light,bg,132);
        char field[16];
        if (bluetooth) snprintf(field,sizeof(field),"%s",d.randomAddress?"Rand":"Pub");
        else snprintf(field,sizeof(field),"%d",a.channel);
        text(146,y+6,field,assets::small,selected?gold:light,bg);
        signalBars(168,y+19,db,bg);
        snprintf(field,sizeof(field),"%d",db);
        text(192,y+5,field,assets::data,selected?gold:sand,bg);
    }
    if (!count) return;
    constexpr int left=221,top=48,w=96,h=158;
    paint(left,top,w,h,[](int x,int y)->uint16_t {
        int dx=std::min(x,w-1-x),dy=std::min(y,h-1-y);
        uint16_t frame=framePixel(x,y,w,h);
        return frame==black && dx>2 && dy>2 && dx+dy>9 ? panelBlack : frame;
    });
    panel.fillRect(left+7,top+22,w-14,1,darkGold);
    if (bluetooth) {
        auto &d=ble::devices[focus];
        text(left+8,top+7,"ADVERT",assets::brand,gold,panelBlack);
        text(left+7,top+27,d.address,assets::tiny,light,panelBlack);
        text(left+7,top+42,d.connectable?"Connectable":"Not connectable",assets::small,gold,panelBlack);
        auto fields=adv::decode(d.payload,d.length);
        int y=top+60;
        for (auto &line:fields.lines) {
            if (y>top+120) break;
            fitted(left+7,y,line.c_str(),assets::tiny,light,panelBlack,w-14);
            y+=14;
        }
        text(left+7,top+138,"Tap for all",assets::small,sand,panelBlack);
    } else {
        text(left+8,top+7,"CHANNELS",assets::brand,gold,panelBlack);
        int bins[14]{};
        for (int i=0;i<count;++i)
            if (aps[i].channel>=1 && aps[i].channel<=14) ++bins[aps[i].channel-1];
        int peak=std::max(1,*std::max_element(bins,bins+14));
        for (int i=0;i<14;++i) {
            int x=left+7+i*6,h=bins[i]*48/peak;
            panel.fillRect(x,top+30,5,50,blend(panelBlack,black,8));
            bar(x,top+80,5,h,i+1==aps[focus].channel);
        }
        for (int ch:{1,6,11,14}) {
            char s[4]; snprintf(s,sizeof(s),"%d",ch);
            text(left+6+(ch-1)*6,top+82,s,assets::tiny,sand,panelBlack);
        }
        text(left+7,top+97,aps[focus].address,assets::tiny,light,panelBlack);
        if (auto by=maker(aps[focus].address)) fitted(left+7,top+110,by,assets::tiny,sand,panelBlack,w-14);
        fitted(left+7,top+123,security(aps[focus].security),assets::small,gold,panelBlack,w-14);
        text(left+7,top+138,"Tap for detail",assets::small,sand,panelBlack);
    }
}
