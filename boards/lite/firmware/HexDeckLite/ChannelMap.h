void chart(bool success) {
    chartPending=false;
    page=Page::Chart;
    header("CHANNEL MAP");
    if (success) {
        int bins[15]{};
        for (int i=0;i<count;++i) {
            int ch=aps[i].channel;
            if (ch>=1 && ch<=14) ++bins[ch];
        }
        label(18,70,"2.4 GHz   /   APs by primary channel");
        int peak=std::max(1,*std::max_element(bins+1,bins+15));
        for (int ch=1;ch<=14;++ch) {
            int x=6+(ch-1)*22;
            int height=bins[ch]*96/peak;
            darkwatch::bevel(x,60,20,128,panelBlack,darkwatch::darkGold,darkwatch::outline,3);
            darkwatch::bar(x+4,184,12,height,false);
            char val[8];
            snprintf(val,sizeof(val),"%d",bins[ch]);
            darkwatch::center(x,170-height,20,14,val,assets::small,light,panelBlack);
            snprintf(val,sizeof(val),"%d",ch);
            darkwatch::center(x,190,20,16,val,assets::data,gold);
        }
    } else label(18,140,"Survey failed. Tap Rescan to retry.");
    button(0,400,"Rescan"); button(400,400,"Back");
}
void startChart() { chartPending=true; bluetooth=false; scan(); }
void chartAction(int item) {
    if (item==0) startChart();
    else menu();
}
