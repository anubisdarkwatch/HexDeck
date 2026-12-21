// Host test for DualBand.h: parses a C5 scanner's line protocol.
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
static uint32_t now=1000;
uint32_t millis(){return now;}
#include "../firmware/HexDeck/DualBand.h"
using namespace dualband;
static void say(const char *text,bool usb=false){ for(const char *p=text;*p;++p) feed(usb?usbLine:uartLine,*p,usb); }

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
    puts("Dual-band link parser tests passed.");
}
