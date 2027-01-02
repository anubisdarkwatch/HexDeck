// Host test for DualBand.h: parses a C5 scanner's line protocol.
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
static uint32_t now=1000;
uint32_t millis(){return now;}
#include "../firmware/HexDeck/DualBand.h"
using namespace dualband;
static void say(const char *text,bool usb=false){ for(const char *p=text;*p;++p) feed(usb?usbLine:uartLine,*p,usb?Port::Usb:Port::Uart); }

int main(){
    assert(!present() && !start("Test"));
    say("noise\r\nHXS1 HELLO T-Dongle-C5 1.0.0 2.4+5\r\n");
    assert(present() && !strcmp(scanner,"T-Dongle-C5"));
    assert(start("CYD 2.8") && seq==1 && poll()==-1);
    // A reply to an older request is ignored.
    say("HXS1 BEGIN 0\nHXS1 AP 00:11:22:33:44:55 6 -40 3 41\nHXS1 END 0 1\n");
    assert(poll()==-1);
    say("HXS1 BEGIN 1\n");
    say("HXS1 AP a4:2b:b0:11:22:33 36 -47 3 486f6d654e6574\n");
    say("HXS1 AP de:ad:be:ef:00:01 6 -80 0 -\n");
    say("HXS1 AP 02:11:22:33:44:55 149 -62 4 4c61622d4158\n");
    say("HXS1 AP bad line\n");
    say("HXS1 AP 12:34:56:78:9a:bc 0 -62 4 -\n");            // channel 0: dropped
    // A line from the other transport does not mix into this scan.
    say("HXS1 AP 66:66:66:66:66:66 11 -30 3 -\n",true);
    say("HXS1 END 1 3\n");
    assert(poll()==3 && resultCount==3);
    assert(!strcmp(results[0].name,"HomeNet") && !strcmp(results[0].address,"A4:2B:B0:11:22:33"));
    assert(results[0].channel==36 && results[0].rssi==-47 && results[0].auth==3);
    assert(results[1].name[0]==0 && results[1].channel==6);
    assert(!strcmp(results[2].name,"Lab-AX") && results[2].channel==149);
    release();
    assert(!active());
    // FAIL and timeout both end a scan as WIFI_SCAN_FAILED.
    assert(start("CYD 2.8") && seq==2);
    say("HXS1 FAIL 2\n");
    assert(poll()==-2); release();
    assert(start("CYD 2.8"));
    now+=21000;
    assert(!present() && poll()==-2); release();
    // Long or broken lines never overflow.
    for(int i=0;i<500;++i) say("x");
    say("\nHXS1 HELLO XIAO-ESP32C5 1.0.0 2.4+5\n");
    assert(present() && !strcmp(scanner,"XIAO-ESP32C5"));
    // A full scan of 128 networks fits; more are dropped.
    assert(start("Tab5"));
    char line[96];
    snprintf(line,sizeof(line),"HXS1 BEGIN %u\n",(unsigned)seq); say(line);
    for(int i=0;i<140;++i){ snprintf(line,sizeof(line),"HXS1 AP 00:00:00:00:00:%02x %d -%d 3 41\n",i&255,1+i%13,30+i%60); say(line); }
    snprintf(line,sizeof(line),"HXS1 END %u 140\n",(unsigned)seq); say(line);
    assert(poll()==Max);
    release();
    // Listening modes and GPS lines from a 2.0 scanner.
    assert(!modes);
    say("HXS1 HELLO XIAO-ESP32C5 2.0.0 2.4+5 modes\n");
    assert(canListen());
    setMode("SNIFF"); assert(!strcmp(mode,"SNIFF"));
    say("HXS1 STAT 36 120 3\n");
    assert(live::channel==36 && live::frames==120 && live::kicks==3);
    say("HXS1 DEAUTH 36 -51 D aa:bb:cc:00:11:22 aa:bb:cc:00:11:22 ff:ff:ff:ff:ff:ff 7\n");
    live::Blow b; assert(live::blows.take(b) && b.channel==36 && b.kick.reason==7 && b.kick.to[5]==0xFF && b.kick.from[5]==0x22 && !b.kick.disassoc);
    say("HXS1 TRICK 2 36 -51 aa:bb:cc:00:11:22 149\n");
    live::Ruse u; assert(live::ruses.take(u) && u.trick.ploy==arsenal::Ploy::FakeMove && u.channel==36 && u.rssi==-51 && u.trick.ap[5]==0x22 && u.trick.value==149);
    say("HXS1 TRICK 9 36 -51 aa:bb:cc:00:11:22 149\n"); say("HXS1 TRICK 1 36 -51 aa:bb\n"); assert(!live::ruses.take(u));
    say("HXS1 DEAUTH 36 -51 D zz bad\n"); assert(!live::blows.take(b));
    say("HXS1 RID 02:11:22:33:44:55 -60 0212313538314634544553543030303030303030303100000000\n");
    live::Rid r; assert(!live::rids.take(r));       // 26 bytes: rejected
    say("HXS1 RID 02:11:22:33:44:55 -60 02123135383146345445535430303030303030303031000000\n");
    assert(live::rids.take(r) && r.message[0]==2 && r.message[2]=='1' && r.rssi==-60);
    assert(r.link==live::Wifi);
    say("HXS1 RID 02:11:22:33:44:55 -60 02123135383146345445535430303030303030303031000000 L\n");
    assert(live::rids.take(r) && r.link==live::LongRange);
    say("HXS1 THING 1 6 -58 ec:71:db:0a:7c:13\nHXS1 THING 99 6 -58 ec:71:db:0a:7c:13\nHXS1 THING 0 6 -58 ec:71:db:0a:7c:13\nHXS1 THING 1 6 -58\nHXS1 THING 1 0 -58 ec:71:db:0a:7c:13\n");
    { live::Found t; assert(live::finds.take(t) && t.thing==arsenal::Thing::Camera && t.channel==6 && t.rssi==-58 && t.mac[5]==0x13 && !live::finds.take(t)); }
    say("HXS1 CAM 1 6 -58 b4:1e:52:0a:7c:13\nHXS1 CAM 99 6 -58 b4:1e:52:0a:7c:13\nHXS1 CAM 0 6 -58 b4:1e:52:0a:7c:13\nHXS1 CAM 1 6 -58\n");
    live::Spotted eye; assert(live::spots.take(eye) && eye.sign==arsenal::Sign::Maker && eye.channel==6 && eye.rssi==-58 && eye.mac[5]==0x13 && !live::spots.take(eye));
    assert(!canSpot()); say("HXS1 HELLO XIAO-ESP32C5 2.3.0 2.4+5 modes names cams\n"); assert(canSpot());
    say("HXS1 HELLO XIAO-ESP32C5 2.0.0 2.4+5 modes\n"); assert(!canSpot());
    say("HXS1 ZB 15 42 -61\nHXS1 ZB 9 1 -1\nHXS1 ZN 1a62 15 0f3c -70 Z\n");
    Zigbee z; assert(energy[4].frames==42 && energy[4].dbm==-61 && meshes.take(z) && z.pan==0x1a62 && z.source==0x0f3c && !z.thread);
    say("HXS1 NAME 6 -47 02:C0:CA:7E:66:6D 436166c3\nHXS1 NAME 6 -47 02:C0:CA:7E:66:6D -\nHXS1 NAME 6 -47 02:C0:CA:7E:66 41\n");
    live::Called c; assert(live::calls.take(c) && c.channel==6 && c.rssi==-47 && c.mac[5]==0x6D && !strcmp(c.name,"Caf\xc3") && !live::calls.take(c));
    {   // A spectrum sweep, and what is no sweep.
        char s[128]="HXS1 WV 5 40 "; int n=strlen(s); for (int i=0;i<100;++i) s[n+i]=char('0'+i%64); strcpy(s+n+100,"\n"); say(s);
        Sweep w; assert(sweeps.take(w) && w.five && w.level[0]==0 && w.level[63]==63 && w.level[99]==35);
        say("HXS1 WV 2 40 abc\nHXS1 WV 2\n"); assert(!sweeps.take(w));
        s[8]='V'; say(s); assert(sweeps.take(w) && w.video && !w.five);
        say("HXS1 FPV 5806 34 2 525\nHXS1 FPV 5665 14 1 0\nHXS1 FPV 5806 34 2\nHXS1 FPV 900 34 2 525\n");
        Video v; assert(videos.take(v) && v.mhz==5806 && v.db==34 && v.sure && v.lines==525 && videos.take(v) && !v.sure && !videos.take(v));
        assert(!canFpv()); say("HXS1 HELLO XIAO-ESP32C5 2.8.0 2.4+5 modes names cams wave fpv\n"); assert(canFpv() && canWave() && !canCheck());
        say("HXS1 HELLO XIAO-ESP32C5 2.12.0 2.4+5 modes names cams wave fpv share room\n"); assert(canCheck());
        say("HXS1 HELLO XIAO-ESP32C5 2.0.0 2.4+5 modes\n"); assert(!canFpv());
        say("HXS1 WVERR 3\n"); assert(waveFault==3); say("HXS1 WVERR\n"); assert(!waveFault && !canWave());
        say("HXS1 HELLO XIAO-ESP32C5 2.8.0 2.4+5 modes names cams wave\n"); assert(canWave());
        say("HXS1 HELLO XIAO-ESP32C5 2.0.0 2.4+5 modes\n"); assert(!canWave());
    }
    pretend=true; say("HXS1 TRK -99\n"); assert(trackRssi!=-99 && canName()); pretend=false; assert(!canName());
    say("HXS1 TRK -44\n"); assert(trackRssi==-44 && trackAt==now);
    say("HXS1 GPS $GNGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,*59\n");
    say("$GNRMC,,V,,,,,,,,,,N*4D\n");
    assert(live::gps.used==8 && live::gps.heardAt==now && uartHeardAt==now);
    assert(start("Tab5") && !mode[0]);              // a scan ends the mode
    snprintf(line,sizeof(line),"HXS1 BEGIN %u\n",(unsigned)seq); say(line);
    say("HXS1 AP a4:2b:b0:11:22:33 36 -47 3 41 w\nHXS1 AP a4:2b:b0:11:22:34 36 -47 3 42\n");
    assert(resultCount==2 && results[0].wps && !results[1].wps);
    // A radio module next to the scanner: its own port, its own mode, never a scan.
    auto slot=[](const char *p){ for(;*p;++p) feed(slotLine,*p,Port::Slot); };
    assert(!helping() && !canMesh()==!canListen());
    say("HXS1 HELLO XIAO-ESP32C5 2.3.0 2.4+5 modes names cams\n");
    slot("HXS1 RADIO ESP32-H2 2.4.0 zigbee far\n");
    assert(helping() && helpMesh() && helpFar() && helperPort==Port::Slot && !strcmp(helper,"ESP32-H2"));
    assert(scannerPort==Port::Uart && !strcmp(scanner,"XIAO-ESP32C5") && canSpot());
    setAssist("ZIGBEE"); assert(!strcmp(assist,"ZIGBEE") && !mode[0]);
    slot("HXS1 ZB 20 7 -50\nHXS1 HELLO Fake 9 modes\nHXS1 RID 02:11:22:33:44:55 -60 02123135383146345445535430303030303030303031000000 L\n");
    assert(energy[9].frames==7 && !strcmp(scanner,"XIAO-ESP32C5") && live::rids.take(r) && r.link==live::LongRange);
    setAssist(""); assert(!assist[0]);
    now+=5000; assert(!helping() && !canMesh() && !present());
    slot("HXS1 RADIO Other 1.0\n"); assert(helping() && !helpMesh() && !helpFar());
    // Bluetooth: a wired scanner goes first, and lines may come late.
    static Line airLine; auto air=[](const char *p){ for(;*p;++p) feed(airLine,*p,Port::Air); };
    release(); now+=60000; assert(!present());
    air("HXS1 HELLO T-Dongle-C5 2.7.0 2.4+5 modes names cams\n");
    assert(present() && scannerPort==Port::Air && canSpot() && !canFar());
    now+=9000; assert(present()); now+=4000; assert(!present());
    say("HXS1 HELLO XIAO-ESP32C5 2.7.0 2.4+5 modes names cams\n"); air("HXS1 HELLO T-Dongle-C5 2.7.0 2.4+5 modes names cams\n");
    assert(scannerPort==Port::Uart && !strcmp(scanner,"XIAO-ESP32C5") && canFar());
    lost(Port::Air); assert(present());
    now+=5000; air("HXS1 HELLO T-Dongle-C5 2.7.0 2.4+5 modes names cams\n"); assert(scannerPort==Port::Air);
    assert(start("x")); now+=25000; assert(poll()==-1); now+=6000; assert(poll()==-2); release();
    air("HXS1 HELLO T-Dongle-C5 2.7.0 2.4+5 modes names cams\n"); assert(start("x")); lost(Port::Air); assert(poll()==-2 && !present() && strstr(trouble,"broke")); release();
    // Any news keeps a slow survey going; silence after it ends it, and what came in is still there.
    air("HXS1 HELLO T-Dongle-C5 2.7.0 2.4+5 modes names cams\n"); assert(start("x"));
    now+=25000; air("HXS1 STEP 15 38\n"); assert(channelNow==15 && channelsAll==38);
    now+=25000; { char l[80]; snprintf(l,sizeof(l),"HXS1 BEGIN %u\nHXS1 AP 00:00:00:00:00:01 36 -40 3 41\n",(unsigned)seq); air(l); }
    now+=25000; assert(poll()==-1); now+=6000; assert(poll()==-2 && resultCount==1 && strstr(trouble,"No answer")); release();
    puts("Dual-band link parser tests passed.");
}
