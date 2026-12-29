// 5 GHz primary channels shown on the chart; other channels count toward the nearest.
constexpr auto &channels5=dualband::Channels5;
constexpr int slots5=sizeof(channels5);
int slot5(int ch) {
    int best=0;
    for (int i=1;i<slots5;++i) if (abs(channels5[i]-ch)<abs(channels5[best]-ch)) best=i;
    return best;
}
// One row of channel bars: bevel per slot, count above the bar, channel below it.
void bandRow(const int *bins,const uint8_t *names,int slots,int left,int step,int width,
             int top,int height,const assets::Face &countFace,const assets::Face &nameFace) {
    int peak=std::max(1,*std::max_element(bins,bins+slots));
    int tall=height-countFace.height-nameFace.height-18, base=top+height-nameFace.height-10;
    for (int i=0;i<slots;++i) {
        int x=left+i*step, h=bins[i]*tall/peak;
        darkwatch::bevel(x,top,width,height,panelBlack,darkwatch::darkGold,darkwatch::outline,width>40?8:4);
        darkwatch::bar(x+width/6,base,width-2*(width/6),h,false);
        char val[8];
        snprintf(val,sizeof(val),"%d",bins[i]);
        darkwatch::center(x,base-h-countFace.height-2,width,countFace.height,val,countFace,light,panelBlack);
        snprintf(val,sizeof(val),"%d",names[i]);
        darkwatch::center(x,base+4,width,nameFace.height,val,nameFace,gold,panelBlack);
    }
}
int chartKeys=2;                    // controls below the chart
void spectrum();
void chart(bool success) {
    chartPending=false;
    page=Page::Chart;
    header("CHANNEL MAP");
    if (success) {
        int bins[15]{}, bins5[slots5]{}, heard5=0;
        for (int i=0;i<count;++i) {
            int ch=aps[i].channel;
            if (ch>=1 && ch<=14) ++bins[ch];
            else if (ch>14) { ++bins5[slot5(ch)]; ++heard5; }
        }
        uint8_t names[14];
        for (int i=0;i<14;++i) names[i]=i+1;
        if (heard5) {
            // Dual-band survey from a C5 scanner: 2.4 GHz above, 5 GHz below.
            label(18,62,"2.4 GHz   /   APs by primary channel");
            bandRow(bins+1,names,14,30,88,76,132,180,assets::small,assets::small);
            label(18,210,"5 GHz   /   APs by primary channel");
            bandRow(bins5,channels5,slots5,20,49,45,356,204,assets::small,assets::small);
        } else {
            label(18,90,"2.4 GHz   /   APs by primary channel");
            bandRow(bins+1,names,14,30,88,76,186,380,assets::data,assets::data);
        }
    } else label(18,140,"Survey failed. Tap Rescan to retry.");
    if (dualband::canWave()) { chartKeys=3; button(0,267,"Rescan"); button(267,266,"Spectrum"); button(533,267,"Back"); }
    else { chartKeys=2; button(0,400,"Rescan"); button(400,400,"Back"); }
}
void startChart() { chartPending=true; bluetooth=false; scan(); }
void chartAction(int item) {
    if (item==0) startChart();
    else if (item==1 && chartKeys==3) spectrum();
    else menu();
}
