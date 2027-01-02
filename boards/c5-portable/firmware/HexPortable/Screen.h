#pragma once
// T-Dongle-C5 screen: ST7735 80 x 160 panel used in landscape (160 x 80).
// Everything is drawn into a frame buffer, then pushed in one SPI burst.
//
// Boot: glyph rain, the HEXDECK wordmark wipes in and a gold shimmer runs
// across it. Live view: per-channel bars for 2.4 and 5 GHz with a sweep line
// that follows the radio across the band, AP totals and a ticker of the
// strongest networks. When a HEXDECK asks for a listening mode the screen shows
// that mode instead. BOOT button: switch to the strongest-networks list;
// hold it to replay the intro.
//
// A T-Dongle can hold two firmwares, the scanner and the portable C5, each in a
// slot of its own (c5-portable/dongle_both.py). Then the intro stays longer, and
// BOOT, pressed during it, starts the other one.
#include <SPI.h>
#include <driver/gpio.h>
#include <esp_ota_ops.h>
#include <algorithm>
#include <cmath>
#include "Board.h"
#include "Scan.h"
#include "C5Assets.h"

namespace screen {
constexpr int W=160, H=80;
#ifdef HEXSCREEN_HEAP
uint16_t *fb=nullptr;              // begin() takes it from the PSRAM
#else
uint16_t fb[W*H];
#endif

constexpr uint16_t rgb(int r,int g,int b) { return ((r&0xF8)<<8)|((g&0xFC)<<3)|(b>>3); }
constexpr uint16_t Black=0, Gold=rgb(224,176,72), Red=rgb(255,40,32), Light=rgb(236,226,200),
    DarkGold=rgb(90,66,18), Dim=rgb(120,110,96), DeepRed=rgb(70,8,6);

// ---- panel ----
void command(uint8_t c,std::initializer_list<uint8_t> data={}) {
    digitalWrite(lcd::Dc,LOW); digitalWrite(lcd::Cs,LOW);
    SPI.transfer(c);
    digitalWrite(lcd::Dc,HIGH);
    for (uint8_t d:data) SPI.transfer(d);
    digitalWrite(lcd::Cs,HIGH);
}

// The LED is not used: it gets "off" after every picture. On a real dongle it still
// flashes in random colours. Its two lines run beside the panel's 20 MHz clock.
void ledOff() {
    for (uint8_t v:{0,0,0,0, 0xE0,0,0,0, 0,0,0,0}) for (int i=7;i>=0;--i) {
        digitalWrite(LedData,(v>>i)&1); delayMicroseconds(1);
        digitalWrite(LedClock,HIGH); delayMicroseconds(1);
        digitalWrite(LedClock,LOW);
    }
}

void panelInit() {
    for (int pin:{LedClock,LedData}) {
        pinMode(pin,OUTPUT); digitalWrite(pin,LOW);
        gpio_set_drive_capability(gpio_num_t(pin),GPIO_DRIVE_CAP_3);
    }
    ledOff();
    pinMode(lcd::Cs,OUTPUT); pinMode(lcd::Dc,OUTPUT); pinMode(lcd::Rst,OUTPUT);
    pinMode(lcd::Backlight,OUTPUT); digitalWrite(lcd::Backlight,HIGH);   // off while starting
    digitalWrite(lcd::Cs,HIGH);
    SPI.begin(lcd::Sck,lcd::Miso,lcd::Mosi,-1);
    SPI.beginTransaction(SPISettings(20000000,MSBFIRST,SPI_MODE0));
    digitalWrite(lcd::Rst,HIGH); delay(5);
    digitalWrite(lcd::Rst,LOW); delay(20);
    digitalWrite(lcd::Rst,HIGH); delay(120);
    command(0x01); delay(150);                         // SWRESET
    command(0x11); delay(255);                         // SLPOUT
    command(0xB1,{0x01,0x2C,0x2D});                    // FRMCTR1..3
    command(0xB2,{0x01,0x2C,0x2D});
    command(0xB3,{0x01,0x2C,0x2D,0x01,0x2C,0x2D});
    command(0xB4,{0x07});                              // INVCTR
    command(0xC0,{0xA2,0x02,0x84});                    // PWCTR1..5
    command(0xC1,{0xC5});
    command(0xC2,{0x0A,0x00});
    command(0xC3,{0x8A,0x2A});
    command(0xC4,{0x8A,0xEE});
    command(0xC5,{0x0E});                              // VMCTR1
    command(0x21);                                     // INVON
    command(0x3A,{0x05});                              // 16-bit colour
    command(0x36,{0xA8});                              // landscape, BGR
    command(0xE0,{0x02,0x1c,0x07,0x12,0x37,0x32,0x29,0x2d,0x29,0x25,0x2B,0x39,0x00,0x01,0x03,0x10});
    command(0xE1,{0x03,0x1d,0x07,0x06,0x2E,0x2C,0x29,0x2D,0x2E,0x2E,0x37,0x3F,0x00,0x00,0x02,0x10});
    command(0x13); delay(10);                          // NORON
    command(0x29); delay(20);                          // DISPON
}

void push() {
    // Landscape window: columns start 1 in, rows 26 in.
    command(0x2A,{0,1,0,(uint8_t)(W)});
    command(0x2B,{0,26,0,(uint8_t)(26+H-1)});
    digitalWrite(lcd::Dc,LOW); digitalWrite(lcd::Cs,LOW);
    SPI.transfer(0x2C);
    digitalWrite(lcd::Dc,HIGH);
    SPI.writePixels(fb,W*H*2);
    digitalWrite(lcd::Cs,HIGH);
    ledOff();
}

// ---- drawing ----
inline uint16_t mix(uint16_t a,uint16_t b,int k) {     // k 0..255: 0 = a, 255 = b
    int r=((a>>11)*(255-k)+(b>>11)*k)/255, g=(((a>>5)&63)*(255-k)+((b>>5)&63)*k)/255,
        bl=((a&31)*(255-k)+(b&31)*k)/255;
    return (r<<11)|(g<<5)|bl;
}
inline uint16_t lighter(uint16_t a,uint16_t b) {
    return std::max(a&0xF800,b&0xF800)|std::max(a&0x07E0,b&0x07E0)|std::max(a&0x001F,b&0x001F);
}
inline void plot(int x,int y,uint16_t c,int k=255) {
    if (x<0||y<0||x>=W||y>=H) return;
    uint16_t &p=fb[y*W+x];
    p=k>=255 ? c : mix(p,c,k);
}
void fill(int x,int y,int w,int h,uint16_t c,int k=255) {
    for (int j=std::max(0,y);j<std::min(H,y+h);++j)
        for (int i=std::max(0,x);i<std::min(W,x+w);++i) plot(i,j,c,k);
}

int clipLeft=0, clipRight=W;
int width(const assets::Face &f,const char *s) {
    int w=0;
    for (;*s;++s) if (*s>=32&&*s<127) w+=f.advance[*s-32];
    return w;
}
int text(int x,int y,const char *s,const assets::Face &f,uint16_t ink,int k=255) {
    for (;*s;++s) {
        int c=(*s>=32&&*s<127) ? *s-32 : 0;
        if (x<clipRight && x+f.cell>clipLeft) {
            int base=c*f.height*f.cell;
            for (int j=0;j<f.height;++j) for (int i=0;i<f.cell;++i) {
                int p=base+j*f.cell+i, v=(f.bits[p>>1]>>((p&1)?0:4))&15;
                int px=x+i;
                if (v && px>=clipLeft && px<clipRight) plot(px,y+j,ink,v*17*k/255);
            }
        }
        x+=f.advance[c];
    }
    return x;
}
void glyph(int x,int y,int k,uint16_t ink,int strength) {
    int base=(k%assets::glyphCount)*assets::glyphSize*assets::glyphSize;
    for (int j=0;j<assets::glyphSize;++j) for (int i=0;i<assets::glyphSize;++i) {
        int p=base+j*assets::glyphSize+i, v=(assets::glyphBits[p>>1]>>((p&1)?0:4))&15;
        if (v) plot(x+i,y+j,ink,v*strength/15);
    }
}

// ---- glyph rain ----
constexpr int Cols=W/assets::glyphSize, Rows=H/assets::glyphSize;
struct Drop { int16_t head; uint8_t length, every, wait; uint8_t seed; };
Drop drops[Cols];
uint32_t rnd() { static uint32_t s=0x9E3779B9; s^=s<<13; s^=s>>17; s^=s<<5; return s; }
void newDrop(Drop &d,bool anywhere) {
    d.length=3+rnd()%5;
    d.every=2+rnd()%4;
    d.wait=0;
    d.seed=rnd();
    d.head=anywhere ? (int)(rnd()%(Rows+d.length))-d.length : -(int)(rnd()%8);
}
void rain(int strength,uint32_t frame) {
    for (int c=0;c<Cols;++c) {
        Drop &d=drops[c];
        if (++d.wait>=d.every) { d.wait=0; if (++d.head-d.length>Rows) newDrop(d,false); }
        for (int r=std::max(0,d.head-d.length);r<=d.head && r<Rows;++r) {
            int age=d.head-r;
            int k=(d.seed+r*7+(age==0 ? frame/3 : 0))%assets::glyphCount;
            uint16_t ink=age==0 ? Gold : Red;
            int s=strength*(d.length-age)/d.length;
            glyph(c*assets::glyphSize,r*assets::glyphSize,k,ink,s);
        }
    }
}

// ---- the other firmware ----
const char *twinLine="BOOT: change to PORTABLE";
const esp_partition_t *twin=nullptr;
void findTwin() {
    const esp_partition_t *p=esp_ota_get_next_update_partition(nullptr);
    esp_app_desc_t about;
    twin=p && p!=esp_ota_get_running_partition() && esp_ota_get_partition_description(p,&about)==ESP_OK?p:nullptr;
}
uint32_t introStart=0;
uint32_t introLength() { return twin?6000:3200; }
// True if the press was meant for this.
bool changeFirmware(uint32_t now) {
    if (!twin || now-introStart>=introLength()) return false;
    std::fill(fb,fb+W*H,Black);
    text(8,34,"Changing...",assets::small,Gold); push();
    if (esp_ota_set_boot_partition(twin)==ESP_OK) esp_restart();       // it checks the other one first
    else { twin=nullptr; introStart=now-3200; }
    return true;
}

// ---- intro ----
const char *introLine="DUAL-BAND SCANNER";
void intro(uint32_t t,uint32_t frame) {
    // t: ms since the intro began, 0..introLength()
    if (twin && t>2600) t=t<5400?2600:t-2800;
    int rainStrength=t<2600 ? 200 : 200*(3200-(int)t)/600;
    rain(std::max(0,rainStrength),frame);
    const auto &m=assets::wordmark;
    int x0=(W-m.w)/2, y0=12;
    // Black plate behind the wordmark so the rain does not show through the letters.
    int plate=t<300 ? 0 : std::min(200,(int)(t-300)/2);
    fill(x0-4,y0-3,m.w+8,m.h+6,Black,plate);
    int wipe=t<400 ? -1 : std::min(m.w,(int)(t-400)*m.w/700);
    int shimmer=t<1300 ? -100 : (int)(t-1300)*(m.w+60)/800-30;
    for (int j=0;j<m.h;++j) for (int i=0;i<=wipe && i<m.w;++i) {
        uint16_t p=m.pixels[j*m.w+i];
        if (!p) continue;
        int d=abs(i-j/2-shimmer);
        if (d<14) p=mix(p,rgb(255,250,220),(14-d)*14);
        uint16_t &q=fb[(y0+j)*W+x0+i];
        q=lighter(q,p);
    }
    // Leading edge spark while the wordmark wipes in.
    if (wipe>=0 && wipe<m.w) fill(x0+wipe,y0-2,1,m.h+4,Gold,180);
    if (t>1500) {
        const char *sub=introLine;
        int n=std::min((int)strlen(sub),(int)(t-1500)/45);
        char buf[24]; memcpy(buf,sub,n); buf[n]=0;
        fill(0,y0+m.h+5,W,13,Black,210);
        text((W-width(assets::small,sub))/2,y0+m.h+6,buf,assets::small,Gold);
    }
    if (t>2200) {
        const char *band=twin?twinLine:"ESP32-C5  /  2.4 + 5 GHz";
        int k=std::min(255,(int)(t-2200)/(twin?1:3));
        fill(0,H-12,W,12,Black,220);
        text((W-width(assets::tiny,band))/2,H-12,band,assets::tiny,Red,k);
    }
}

// ---- live view ----
constexpr uint8_t ch5[]={36,40,44,48,52,56,60,64,100,104,108,112,116,120,124,128,132,136,140,144,149,153,157,161,165};
constexpr int Slots24=13, Slots5=sizeof(ch5), Slots=Slots24+Slots5;
float shown[Slots];
int slotOf(int ch) {
    if (ch>=1 && ch<=13) return ch-1;
    if (ch==14) return 12;
    int best=0;
    for (int i=0;i<Slots5;++i) if (abs(ch5[i]-ch)<abs(ch5[best]-ch)) best=i;
    return Slots24+best;
}
int slotX(int s) { return s<Slots24 ? 3+s*4 : 59+(s-Slots24)*4; }

void header(uint32_t now) {
    int x=text(2,0,"HEXDECK",assets::tiny,Gold);
    text(x+3,0,"C5",assets::tiny,Red);
    char buf[32];
    if (linked(now)) {
        snprintf(buf,sizeof(buf),"LINK %s",state.host);
        int w=std::min(width(assets::tiny,buf)+6,96);
        int pulse=160+(int)(95*sinf(now/180.0f));
        fill(W-w-1,1,w,10,Black);
        fill(W-w-1,1,w,10,Red,pulse);
        clipLeft=W-w+2; clipRight=W-4;
        text(W-w+2,0,buf,assets::tiny,Black);
        clipLeft=0; clipRight=W;
    } else {
        snprintf(buf,sizeof(buf),"CH %d",state.channel);
        text(W-44,0,state.air==2 ? "JOIN..." : state.air==1 ? "OPEN" : state.air==4 ? "NO BT" : state.scanning ? buf : "READY",assets::tiny,Dim);
    }
}

void bars(uint32_t now) {
    constexpr int Top=24, Base=52, Tall=Base-Top;
    int bins[Slots]{};
    for (int i=0;i<state.count;++i) ++bins[slotOf(state.nets[i].channel)];
    int peak=4;
    for (int b:bins) peak=std::max(peak,b);
    // Panels.
    fill(1,Base+1,55,1,DarkGold);
    fill(57,Base+1,102,1,DarkGold);
    text(3,Top-12,"2.4 GHz",assets::tiny,Dim);
    text(W-2-width(assets::tiny,"5 GHz"),Top-12,"5 GHz",assets::tiny,Dim);
    for (int s=0;s<Slots;++s) {
        float target=bins[s]*(float)Tall/peak;
        shown[s]+=(target-shown[s])*0.12f;
        int h=(int)(shown[s]+0.5f), x=slotX(s);
        for (int j=0;j<h;++j) plot(x,Base-j,mix(Red,Gold,j*255/Tall)), plot(x+1,Base-j,mix(Red,Gold,j*255/Tall)),
                               plot(x+2,Base-j,mix(DeepRed,Red,j*255/Tall));
        if (bins[s]) fill(x,Base-h-1,3,1,Light);
        else fill(x,Base,3,1,DeepRed);
    }
    // Sweep line: where the radio is now, 2.4 GHz first, then 5 GHz.
    if (state.scanning) {
        static float at=0;
        const float to=slotX(slotOf(state.channel))+2;
        at=to<at ? to : at+(to-at)*0.2f;
        int s=slotOf(state.channel), x=(int)at;
        for (int k=0;k<10;++k) fill(x-k,Top,1,Tall+1,Gold,(10-k)*(k ? 14 : 25));
        fill(slotX(s),Base+2,3,1,Gold);
    }
}

void totals(uint32_t now) {
    char buf[40];
    snprintf(buf,sizeof(buf),"%d",state.count);
    int x=text(2,53,buf,assets::bold,Gold);
    x=text(x+2,55,state.count==1 ? "AP" : "APs",assets::tiny,Light);
    snprintf(buf,sizeof(buf),"2.4: %d   5: %d",state.band24,state.band5);
    text(W-2-width(assets::tiny,buf),55,buf,assets::tiny,Light);
}

void ticker(uint32_t now) {
    static char line[400]="";
    static uint32_t built=~0u;
    static int lineWidth=1;
    const uint32_t news=state.seq;
    if (built!=news) {
        built=news;
        int len=0;
        line[0]=0;
        if (!state.count) snprintf(line,sizeof(line),"Sweeping 2.4 and 5 GHz...   ");
        for (int i=0;i<std::min(state.count,8);++i) {
            const Net &n=state.nets[i];
            len+=snprintf(line+len,sizeof(line)-len,"%s %s %d   ",n.ssid[0] ? n.ssid : "<hidden>",
                          n.channel>14 ? "5G" : "2.4",n.rssi);
            if (len>=(int)sizeof(line)-1) break;
        }
        lineWidth=std::max(1,width(assets::tiny,line));
    }
    fill(0,68,W,12,Black,140);
    int off=(now/28)%lineWidth;
    text(2-off,68,line,assets::tiny,Gold);
    text(2-off+lineWidth,68,line,assets::tiny,Gold);
}

void live(uint32_t now,uint32_t frame) {
    rain(55,frame);
    header(now);
    bars(now);
    totals(now);
    ticker(now);
}

// ---- strongest list ----
void strongest(uint32_t now,uint32_t frame,const char *title="STRONGEST",const char *unit="APs") {
    rain(40,frame);
    text(2,0,title,assets::tiny,Gold);
    char buf[16];
    snprintf(buf,sizeof(buf),"%d %s",state.count,unit);
    text(W-2-width(assets::tiny,buf),0,buf,assets::tiny,Dim);
    fill(0,11,W,1,DarkGold);
    for (int i=0;i<std::min(state.count,5);++i) {
        const Net &n=state.nets[i];
        int y=13+i*13;
        bool five=n.channel>14, bt=!n.channel;      // channel 0: Bluetooth
        fill(2,y+1,15,10,five ? Red : Gold);
        text(five ? 6 : bt ? 5 : 3,y,five ? "5" : bt ? "BT" : "2.4",assets::tiny,Black);
        clipRight=112;
        text(21,y,n.ssid[0] ? n.ssid : "<hidden>",assets::tiny,Light);
        clipRight=W;
        int strength=std::max(0,std::min(22,(n.rssi+95)*22/60));
        fill(116,y+3,22,6,DeepRed);
        fill(116,y+3,strength,6,mix(Red,Gold,strength*11));
        snprintf(buf,sizeof(buf),"%d",n.rssi);
        text(W-2-width(assets::tiny,buf),y,buf,assets::tiny,Light);
    }
    if (!state.count) text(20,34,"First sweep running...",assets::tiny,Dim);
}

// ---- listening modes ----
void ring(int cx,int cy,float r,float thick,uint16_t c,int k) {
    int e=int(r+thick)+1;
    for (int y=-e;y<=e;++y) for (int x=-e;x<=e;++x) {
        float d=fabsf(sqrtf(float(x*x+y*y))-r);
        if (d<thick) plot(cx+x,cy+y,c,int(k*(1-d/thick)));
    }
}
// Radar for the sniffing modes: a sweep, and a red pulse for each hit.
void radar(uint32_t now) {
    constexpr int cx=36, cy=46, R=31;
    float sweep=now*.0030f;
    bool alert=state.alertAt && now-state.alertAt<1600;
    for (int y=-R;y<=R;++y) for (int x=-R;x<=R;++x) {
        int d2=x*x+y*y;
        if (d2>R*R) continue;
        float behind=fmodf(sweep-atan2f(y,x)+12.566371f,6.2831853f);
        uint16_t c=mix(Black,DeepRed,90+d2*165/(R*R));
        if (behind<1.4f) c=mix(c,behind<.06f?Gold:Red,int((1.4f-behind)*(behind<.06f?170:110)));
        plot(cx+x,cy+y,c);
    }
    ring(cx,cy,R*.33f,.8f,DarkGold,200); ring(cx,cy,R*.66f,.8f,DarkGold,200); ring(cx,cy,R,1.3f,Gold,255);
    if (alert) {
        float t=(now-state.alertAt)/1600.f;
        ring(cx,cy,4+t*(R-6),2.2f,Red,int(255*(1-t)));
        ring(cx,cy,0,3.5f,Light,int(255*(1-t)));
    }
}
// The spectrum above, and the sweeps before it running down below.
void waterfall() {
    constexpr int Rows=36, Left=5, Base=40, Tall=27;
    static uint8_t past[Rows][100];
    static uint32_t seen=0;
    static Mode shown=Mode::Scan;
    if (shown!=state.mode) { shown=state.mode; memset(past,0,sizeof(past)); seen=state.waves; }
    if (seen!=state.waves) { seen=state.waves; memmove(past[1],past[0],sizeof(past)-100); memcpy(past[0],state.wave,100); }
    // Noise reaches 14 or so and stays black, so that only signals have a colour.
    auto heat=[](int v) { return v<14 ? Black : v<24 ? mix(Black,DeepRed,(v-13)*25) : v<34 ? mix(DeepRed,Red,(v-24)*25) : v<48 ? mix(Red,Gold,(v-34)*18) : mix(Gold,Light,std::min(255,(v-48)*17)); };
    for (int x=0;x<150;++x) {
        const int c=x*2/3, h=past[0][c]*Tall/63;
        for (int j=0;j<h;++j) plot(Left+x,Base-j,heat(j*63/Tall));
        for (int r=0;r<Rows;++r) plot(Left+x,Base+3+r,heat(past[r][c]));
    }
}
// Analog video: an obelisk for every stop, as tall as the signal there. Where video
// was found it burns red to gold, and picture lines run over it.
void obelisks(uint32_t now) {
    constexpr int Stops=20, Base=63, Tall=34;
    static float tall[Stops];
    const bool sure=state.videoSure==2;
    char buf[32];
    if (state.videoMhz) {
        snprintf(buf,sizeof(buf),"%u",state.videoMhz);
        const int x=text(4,14,buf,assets::big,sure?Gold:Light);
        text(x+3,14,"MHz",assets::tiny,Dim);
        snprintf(buf,sizeof(buf),"+%u dB",state.videoDb);
        text(x+3,25,buf,assets::tiny,Light);
    } else text(4,18,state.waves?"No video heard":"First sweep...",assets::tiny,Light);
    for (int i=0;i<Stops;++i) {
        const int mhz=i<12?5500+20*i:5745+20*(i-12);
        const uint8_t *v=state.wave+4*i;
        const int most=std::max(std::max(v[0],v[1]),std::max(v[2],v[3]));
        const bool here=state.videoMhz && abs(mhz-int(state.videoMhz))<=10;
        tall[i]+=(std::clamp((most-6)*Tall/40,2,Tall)-tall[i])*.2f;
        const int h=int(tall[i]), x=1+i*8;
        for (int j=0;j<h;++j) {
            const int half=j>h-3?h-1-j:3-(j*2)/std::max(h,1)/2, y=Base-j;      // a slim shaft with a point
            for (int d=-half;d<=half;++d) {
                uint16_t c=here?mix(Red,Gold,std::min(255,j*300/std::max(h,1))):mix(DeepRed,DarkGold,j*200/Tall);
                if (here && sure && (y+int(now/60))%4==0) c=mix(c,Black,150);
                if (d==-half) c=mix(c,Light,here?110:50);
                plot(x+3+d,y,c);
            }
        }
    }
    fill(0,Base+1,W,1,DarkGold);
    if (state.videoMhz) text(2,68,sure?(state.videoLines==52?"ANALOG VIDEO, NTSC":"ANALOG VIDEO, PAL"):"Steady wide signal",assets::tiny,sure?Red:Dim);
    else { text(2,68,"5500",assets::tiny,Dim); text(W-2-width(assets::tiny,"5885 MHz"),68,"5885 MHz",assets::tiny,Dim); }
}
// Energy on the 16 Zigbee channels.
void honeycomb() {
    char buf[32];
    constexpr int Base=64, Tall=46;
    static float shown154[16];
    for (int i=0;i<16;++i) {
        float target=std::max(0,std::min(Tall,(state.level[i]+100)*Tall/60));
        shown154[i]+=(target-shown154[i])*.15f;
        int x=5+i*9.5f, h=int(shown154[i]);
        bool here=state.channel==11+i;
        for (int j=0;j<Tall;j+=3) fill(x,Base-j-1,7,2,j<h?mix(Red,Gold,j*255/Tall):DeepRed,j<h?255:here?200:80);
    }
    snprintf(buf,sizeof(buf),"%d network%s",state.meshCount,state.meshCount==1?"":"s");
    text(2,67,buf,assets::tiny,Light);
    snprintf(buf,sizeof(buf),"%lu frames",(unsigned long)state.heard);
    text(W-2-width(assets::tiny,buf),67,buf,assets::tiny,Dim);
}
// The strength of the one radio that is being followed.
void needle() {
    char buf[32];
    int rssi=state.trackRssi;
    static float at=0;
    float target=rssi<=-128 ? 0 : std::max(0.f,std::min(1.f,(rssi+95)/60.f));
    at+=(target-at)*.12f;
    for (int i=0;i<30;++i) {
        float p=i/29.f;
        int h=5+int(p*p*22);
        fill(5+i*5,72-h,3,h,p<=at?mix(Red,Gold,int(p*255)):DeepRed,p<=at?255:120);
    }
    if (rssi<=-128) strcpy(buf,"--"); else snprintf(buf,sizeof(buf),"%d",rssi);
    int x=text(6,16,buf,assets::big,Light);
    text(x+4,27,"dBm",assets::tiny,Dim);
}
void listening(uint32_t now,uint32_t frame) {
    rain(40,frame);
    static const char *names[]={"","DEAUTH WATCH","DEAUTH WATCH","DRONE ID","ZIGBEE SCAN","SIGNAL FINDER","FAKE AP WATCH","FAKE AP WATCH",
                                "DRONE ID","CAMERA FINDER","SPECTRUM 2.4","SPECTRUM 5","FPV VIDEO"};
    char buf[32];
    text(2,0,names[int(state.mode)],assets::tiny,Gold);
    snprintf(buf,sizeof(buf),"CH %u",state.channel);
    text(W-2-width(assets::tiny,buf),0,buf,assets::tiny,Red);
    fill(0,11,W,1,DarkGold);
    if (state.mode==Mode::Zigbee) { honeycomb(); return; }
    if (state.mode==Mode::Waves || state.mode==Mode::Waves5) { waterfall(); return; }
    if (state.mode==Mode::Video) { obelisks(now); return; }
    if (state.mode==Mode::Track) { needle(); return; }
    radar(now);
    if (state.mode==Mode::Names || state.mode==Mode::Names5) {
        text(76,16,"LISTENING",assets::tiny,Light);
        snprintf(buf,sizeof(buf),"%lu",(unsigned long)state.heard);
        text(76,27,buf,assets::big,Gold);
        text(76,53,"frames read",assets::tiny,Light);
        return;
    }
    bool rid=state.mode==Mode::Drones || state.mode==Mode::DronesFar, cam=state.mode==Mode::Cameras, room=state.mode==Mode::Room, alert=state.alertAt && now-state.alertAt<5000;
    text(76,16,alert ? (cam ? "CAMERA LIKELY" : room ? "DEVICE HEARD" : rid ? "DRONE HEARD" : "DEAUTH HEARD") : "LISTENING",assets::tiny,alert ? Red : Light);
    snprintf(buf,sizeof(buf),"%lu",(unsigned long)state.alerts);
    text(76,27,buf,assets::big,alert ? Red : Gold);
    text(76,53,cam ? "camera signs" : room ? "device signs" : rid ? "ID messages" : "deauths",assets::tiny,Light);
    snprintf(buf,sizeof(buf),"%lu frames",(unsigned long)state.heard);
    text(76,66,buf,assets::tiny,Dim);
}

// ---- main ----
int view=0;   // 0 live, 1 strongest

void begin() {
#ifdef HEXSCREEN_HEAP
    fb=static_cast<uint16_t*>(malloc(W*H*2));      // blocks of this size land there
#endif
    panelInit(); findTwin();
    for (auto &d:drops) newDrop(d,true);
    std::fill(fb,fb+W*H,Black);
    push();
    digitalWrite(lcd::Backlight,LOW);   // backlight on
    introStart=millis();
}

void button(uint32_t now) {
    static bool down=false, held=false;
    static uint32_t since=0;
    bool pressed=digitalRead(ButtonPin)==LOW;
    if (pressed && !down) { down=true; held=false; since=now; }
    else if (pressed && down && !held && now-since>900) { held=true; introStart=now; view=0; }
    else if (!pressed && down) {
        down=false;
        if (!held && now-since>30 && !changeFirmware(now)) view^=1;
    }
}

void tick(uint32_t now) {
    static uint32_t last=0, frame=0;
    button(now);
    if (now-last<33) return;
    last=now;
    ++frame;
    std::fill(fb,fb+W*H,Black);
    uint32_t t=now-introStart;
    const uint32_t ends=introLength();
    if (t<ends) intro(t,frame);
    else if (state.mode!=Mode::Scan) listening(now,frame);
    else if (view==0) live(now,frame);
    else strongest(now,frame);
    // Cross-fade the first frames of the live view in from black.
    if (t>=ends && t<ends+400) fill(0,0,W,H,Black,255-(int)(t-ends)*255/400);
    push();
}
}
