// Included in Tools.h, inside namespace tools, in place of its column of cards.
// A tool has several pages here: the instrument with a short status beside it,
// then its list, two cards at a time, or its explanation, then its actions.
// The tools fill in all of it; only the open page is drawn.
const Face &Huge=assets::huge;
int leaf=0;                    // open page: 0 the instrument, 1 the list or help, 2 the actions
int entries=0;                 // things in the list
bool helping=false;            // there is an explanation instead of a list
Card kept[Cards]; bool filled[Cards];
char help[240];
uint16_t statusInk=sand;
bool statusNew=true, listNew=true;
void say(const char *s,uint16_t ink=sand) {
    if (!strcmp(s,status) && ink==statusInk) return;
    snprintf(status,sizeof(status),"%s",s); statusInk=ink; statusNew=true;
}
void card(int slot,const Card *c) {
    if (helping) { helping=false; listNew=true; }
    char key[112]="";
    if (c) snprintf(key,sizeof(key),"%s|%s|%s|%d",c->title,c->note,c->badge,c->hot);
    if (!strcmp(key,shown[slot]) && filled[slot]==(c!=nullptr)) return;
    strcpy(shown[slot],key);
    filled[slot]=c; if (c) kept[slot]=*c;
    listNew=true;
}
void empty(const char *s) {
    entries=0;
    if (helping && !strcmp(s,help)) return;
    snprintf(help,sizeof(help),"%s",s); helping=true; listNew=true;
}
// One entry of a list, half a page high.
void plate(int slot,const Card &c,int bars=0) {
    const int x=4,w=W-8,y=CardY+slot*CardStep;
    const uint16_t bg=c.hot?wine:panelBlack;
    darkwatch::bevel(x,y,w,CardH,bg,c.hot?gold:darkwatch::darkGold,c.hot?red:darkwatch::outline,6);
    const int badge=darkwatch::measure(Title,c.badge), right=x+w-10, room=w-22-(badge?badge+10:0);
    const Face &face=darkwatch::measure(Body,c.title)<=room?Body:Fine;
    darkwatch::text(x+10,y+5+(Body.height-face.height)/2,darkwatch::cut(c.title,face,room).c_str(),face,c.hot?gold:light,bg);
    if (badge) darkwatch::text(right-badge,y+2,c.badge,Title,c.hot?light:gold,bg);
    darkwatch::text(x+10,y+36,darkwatch::cut(c.note,Fine,w-20-(bars?46:0)).c_str(),Fine,sand,bg);
    if (bars) darkwatch::signalBars(right-33,y+57,bars,bg);
}
// Text over the whole page, in the largest face that fits.
void passage(const char *s,uint16_t ink=light,int top=CardY) {
    const Face &face=wrap(8,top,W-16,s,Body,ink,false)<=Floor?Body:Fine;
    wrap(8,top,W-16,s,face,ink);
}
int listPages() { return helping?1:(entries+Cards-1)/Cards; }
// The status beside the instrument: a leading number is shown very large.
void column() {
    panel.fillRect(ColX,(darkwatch::HeaderH+2),W-ColX,H-(darkwatch::HeaderH+2),black);
    if (status[0]<' ') return;
    const char *s=status;
    int y=BoxY+8, digits=0;
    while (s[digits]>='0' && s[digits]<='9') ++digits;
    if (digits && digits<4 && s[digits]==' ') {
        char n[4]; memcpy(n,s,digits); n[digits]=0;
        darkwatch::text(ColX+4,BoxY-1,n,Huge,statusInk==red?red:gold);
        s+=digits+1; y=BoxY+65;
    }
    char t[80]; snprintf(t,sizeof(t),"%s",s);
    if (s!=status && t[0]>='a' && t[0]<='z') t[0]-=32;
    const Face &face=wrap(ColX+4,y,ColW-6,t,Body,statusInk,false)<=Floor?Body:Fine;
    wrap(ColX+4,y,ColW-6,t,face,statusInk);
}
void (*repaint)()=nullptr;     // the deck draws the title row, or the actions
void settle() { panel.veil=false; if (repaint) repaint(); }
void compose() {
    panel.veil=false;
    if (fresh) statusNew=listNew=true;
    const bool own=page==Page::Deauth || (page==Page::Finder && !helping);   // no status column
    if (!leaf && statusNew && !own) { column(); statusNew=false; }
    if (leaf==1 && listNew) {
        listNew=false;
        panel.fillRect(0,(darkwatch::HeaderH+2),W,H-(darkwatch::HeaderH+2),black);
        if (helping) passage(help);
        else for (int i=0;i<Cards;++i) if (filled[i]) plate(i,kept[i]);
    }
}
