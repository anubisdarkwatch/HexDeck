// Included in main.cpp after the survey state and drawing helpers.
void surveyRows() {
    printAt(26,157,bluetooth?"ADVERTISER":"NETWORK",2,sand);
    printAt(520,157,bluetooth?"TYPE":"CH",2,sand);
    printAt(775,157,"dBm",2,sand);
    for (int i=first;i<std::min(first+Rows,count);++i) {
        int y=207+(i-first)*82;
        auto &d=ble::devices[bluetooth?i:0];
        auto &a=aps[i];
        int db=bluetooth?d.rssi:a.rssi;
        bool selected=i==focus;
        uint16_t bg=selected?wine:panelBlack;
        panel.fillRect(14,y,855,75,bg);
        if (selected) panel.fillRect(14,y,5,75,red);
        const char *name=bluetooth?d.name:a.name;
        printAt(26,y+24,name,strlen(name)>26?2:3,selected?gold:light,bg);
        char field[16];
        if (bluetooth) snprintf(field,sizeof(field),"%s",d.randomAddress?"Random":"Public");
        else snprintf(field,sizeof(field),"%d",a.channel);
        printAt(520,y+26,field,bluetooth?2:3,selected?gold:light,bg);
        int bars=std::clamp((db+100)/6,0,10);
        for (int k=0;k<10;++k) {
            int h=8+3*k;
            uint16_t color=k<bars?(k<3?red:gold):darkwatch::outline;
            panel.fillRect(635+k*12,y+54-h,8,h,color);
        }
        snprintf(field,sizeof(field),"%d",db);
        printAt(775,y+24,field,3,selected?gold:sand,bg);
    }
    if (!count) return;
    panel.fillRect(890,151,371,465,panelBlack);
    panel.drawRect(890,151,371,465,darkwatch::bronze);
    panel.fillRect(890,151,68,3,red);
    panel.fillRect(1193,151,68,3,red);
    if (bluetooth) {
        auto &d=ble::devices[focus];
        printAt(910,180,"ADVERTISEMENT",3,gold,panelBlack);
        printAt(910,242,d.address,3,light,panelBlack);
        printAt(910,301,d.connectable?"Connectable":"Non-connectable",3,gold,panelBlack);
        auto fields=adv::decode(d.payload,d.length);
        int y=366;
        for (auto &line:fields.lines) {
            if (y>501) break;
            printAt(910,y,line.substr(0,27).c_str(),2,light,panelBlack);
            y+=41;
        }
        printAt(910,563,"Tap a row for all fields",2,sand,panelBlack);
    } else {
        printAt(910,179,"CHANNELS",3,gold,panelBlack);
        int bins[14]{};
        for (int i=0;i<count;++i)
            if (aps[i].channel>=1 && aps[i].channel<=14) ++bins[aps[i].channel-1];
        int peak=std::max(1,*std::max_element(bins,bins+14));
        for (int i=0;i<14;++i) {
            int x=911+i*24,h=bins[i]*176/peak;
            panel.fillRect(x,235,16,180,black);
            if (h) panel.fillRect(x,415-h,16,h,i+1==aps[focus].channel?gold:red);
            if (i==0 || i==5 || i==10 || i==13) {
                char ch[4]; snprintf(ch,sizeof(ch),"%d",i+1);
                printAt(x,432,ch,2,sand,panelBlack);
            }
        }
        printAt(910,490,aps[focus].address,3,light,panelBlack);
        printAt(910,551,security(aps[focus].security),3,gold,panelBlack);
    }
}
