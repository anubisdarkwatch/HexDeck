// Networks per channel. Counted here and drawn by Deck.h, one band to a page.
constexpr uint8_t channels5[]={36,40,44,48,52,56,60,64,100,104,108,112,116,120,124,128,132,136,140,144,149,153,157,161,165};
constexpr int slots5=sizeof(channels5);
int bins[14]{}, bins5[slots5]{}, heard5=0;
bool charted=false;
int slot5(int ch) {
    int best=0;
    for (int i=1;i<slots5;++i) if (abs(channels5[i]-ch)<abs(channels5[best]-ch)) best=i;
    return best;
}
void chart(bool success) {
    chartPending=false; charted=success; heard5=0;
    memset(bins,0,sizeof(bins)); memset(bins5,0,sizeof(bins5));
    page=Page::Chart;
    header("CHANNEL MAP");
    if (success) for (int i=0;i<count;++i) {
        int ch=aps[i].channel;
        if (ch>=1 && ch<=14) ++bins[ch-1];
        else if (ch>14) { ++bins5[slot5(ch)]; ++heard5; }
    }
    if (!success) label(18,140,"The survey failed. Tap Rescan to try again.");
    button(0,400,"Rescan"); button(400,400,"Back");
}
// One band over the whole page: the count above each bar and the channel below.
int quietest();
void drawBand(bool upper) {
    const int slots=upper?slots5:14, step=(W-8)/slots, left=(W-step*slots)/2, wide=step-(upper?3:4);
    const int *n=upper?bins5:bins;
    const int peak=std::max(1,*std::max_element(n,n+slots)), base=132;
    darkwatch::text(left,34,upper?"5 GHz":"2.4 GHz",assets::nav,light);
    char s[24]; if (upper) snprintf(s,sizeof(s),"%d networks",heard5); else snprintf(s,sizeof(s),"Quietest: channel %d",quietest());
    darkwatch::text(W-left-darkwatch::measure(assets::small,s),33,s,assets::small,sand);
    for (int i=0;i<slots;++i) {
        const int x=left+i*step, h=n[i]*48/peak;
        panel.fillRect(x,base-54,wide,55,panelBlack);
        panel.fillRect(x,base,wide,1,darkwatch::bronze);
        if (n[i]) {
            darkwatch::bar(x,base,wide,std::max(3,h),n[i]==peak);
            snprintf(s,sizeof(s),"%d",n[i]);
            darkwatch::over(x+(wide-darkwatch::measure(assets::nav,s))/2,base-std::max(3,h)-22,s,assets::nav,light);
        }
        if (upper?i%8==0:i%5==0 || i==13) {
            snprintf(s,sizeof(s),"%d",upper?channels5[i]:i+1);
            int w=darkwatch::measure(assets::nav,s);
            darkwatch::text(std::clamp(x+(wide-w)/2,1,W-w-2),base+5,s,assets::nav,gold);
        }
    }
}
// The channel among 1, 6 and 11 with the least around it.
int quietest() {
    int best=1,least=1<<30;
    for (int ch:{1,6,11}) {
        int load=0;
        for (int i=0;i<14;++i) { int d=abs(i+1-ch); if (d<5) load+=bins[i]*(5-d); }
        if (load<least) { least=load; best=ch; }
    }
    return best;
}
void startChart() { chartPending=true; bluetooth=false; scan(); }
void chartAction(int item) {
    if (item==0) startChart();
    else menu();
}
