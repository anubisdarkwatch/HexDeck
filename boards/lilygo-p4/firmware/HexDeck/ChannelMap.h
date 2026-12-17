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
        label(18,90,"2.4 GHz   /   APs by primary channel");
        int peak=std::max(1,*std::max_element(bins+1,bins+15));
        for (int ch=1;ch<=14;++ch) {
            int x=30+(ch-1)*88;
            int height=bins[ch]*270/peak;
            panel.fillRect(x,190,68,320,panelBlack);
            if (height) {
                panel.fillRect(x,510-height,68,height,red);
                panel.fillRect(x,510-height,68,4,gold);
            }
            char val[8];
            snprintf(val,sizeof(val),"%d",bins[ch]);
            darkwatch::center(x,466-height,68,42,val,assets::data,light,panelBlack);
            snprintf(val,sizeof(val),"%d",ch);
            darkwatch::center(x,521,68,45,val,assets::data,gold);
        }
    } else label(18,140,"Survey failed. Tap Rescan to retry.");
    button(0,400,"Rescan"); button(400,400,"Back");
}
void startChart() { chartPending=true; bluetooth=false; scan(); }
void chartAction(int item) {
    if (item==0) startChart();
    else menu();
}
