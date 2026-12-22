// 5 GHz primary channels shown on the chart; other channels count toward the nearest.
constexpr uint8_t channels5[]={36,40,44,48,52,56,60,64,100,104,108,112,116,120,124,128,132,136,140,144,149,153,157,161,165};
constexpr int slots5=sizeof(channels5);
int slot5(int ch) {
    int best=0;
    for (int i=1;i<slots5;++i) if (abs(channels5[i]-ch)<abs(channels5[best]-ch)) best=i;
    return best;
}
// One row of channel bars: bevel per slot, count above the bar, channel below it.
// Narrow 5 GHz slots name every fourth channel only.
void bandRow(const int *bins,const uint8_t *names,int slots,int left,int step,int width,
             int top,int height,const assets::Face &countFace,const assets::Face &nameFace) {
    int peak=std::max(1,*std::max_element(bins,bins+slots));
    int tall=height-countFace.height-nameFace.height-4, base=top+height-nameFace.height-2;
    for (int i=0;i<slots;++i) {
        int x=left+i*step, h=bins[i]*tall/peak;
        darkwatch::bevel(x,top,width,height-nameFace.height,panelBlack,darkwatch::darkGold,darkwatch::outline,3);
        darkwatch::bar(x+width/5,base-2,width-2*(width/5),h,false);
        char val[8];
        snprintf(val,sizeof(val),"%d",bins[i]);
        darkwatch::center(x,base-h-countFace.height-2,width,countFace.height,val,countFace,light,panelBlack);
        snprintf(val,sizeof(val),"%d",names[i]);
        if (width>=16 || i%4==0)
            darkwatch::center(x-4,base,width+8,nameFace.height,val,nameFace,gold);
    }
}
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
            label(18,66,"2.4 GHz   /   APs by primary channel",1);
            bandRow(bins+1,names,14,6,22,20,46,70,assets::tiny,assets::tiny);
            label(18,236,"5 GHz   /   APs by primary channel",1);
            bandRow(bins5,channels5,slots5,9,12,11,128,70,assets::tiny,assets::tiny);
        } else {
            label(18,70,"2.4 GHz   /   APs by primary channel");
            bandRow(bins+1,names,14,6,22,20,60,146,assets::small,assets::data);
        }
    } else label(18,140,"Survey failed. Tap Rescan to retry.");
    button(0,400,"Rescan"); button(400,400,"Back");
}
void startChart() { chartPending=true; bluetooth=false; scan(); }
void chartAction(int item) {
    if (item==0) startChart();
    else menu();
}
