#pragma once
// Raw samples from the C5's own receiver.
//
// The chip has a test block that copies what the receiver's converters deliver
// into a fixed piece of memory. Espressif's radio test library uses it and does
// not document it. The ESP-SDR project (github.com/ESPARGOS/esp-sdr) found and
// described it; the code here is written for this scanner from the hardware facts.
//
// While the block writes, the processor cannot use the 128 KB of memory around
// that piece, and this program keeps variables there. So a snapshot is short:
// with interrupts off, the 4 KB it overwrites are set aside, the samples are
// taken and copied out, and the 4 KB are put back. It is done on a task whose
// stack lies elsewhere, by code in another bank. That takes about 0.1 ms.
#ifndef ARDUINO
namespace capture { struct Fence { Fence() {} }; }       // for the tests on a PC
#else
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <esp_cpu.h>
#include <riscv/rv_utils.h>
#include <esp_private/esp_modem_clock.h>
#include "Waves.h"

namespace capture {
constexpr uint32_t Bank=0x40820000, BankEnd=0x40840000, Target=0x40830000;
constexpr int Words=waves::Samples, Spare=8, Marks=32;
constexpr uint32_t Mark=0xA5A0055A;
enum Fault { Fine, NoMemory, BadPlace, NoSamples, NoSignal };

inline bool inBank(const void *p,size_t n) { return uint32_t(p)<BankEnd && uint32_t(p)+n>Bank; }

// Keeps the heap's part of that bank occupied while Wi-Fi and Bluetooth start,
// so that the memory their hardware writes to by itself lies outside.
struct Fence {
    void *held[24]; int count=0;
    Fence() {
        for (size_t size=16384;size>=512;size/=2) while (count<24) {
            void *p=heap_caps_malloc(size,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
            if (!p) break;
            if (!inBank(p,size)) { heap_caps_free(p); break; }
            held[count++]=p;
        }
    }
    ~Fence() { while (count) heap_caps_free(held[--count]); }
};

inline uint32_t *samples=nullptr, *aside=nullptr;
inline StackType_t *stack=nullptr;
inline StaticTask_t control;
inline TaskHandle_t worker=nullptr;
inline volatile int result=Fine;
inline volatile uint32_t wait=0, limit=0;     // processor cycles
inline bool clocked=false;

inline volatile uint32_t &reg(uint32_t a) { return *reinterpret_cast<volatile uint32_t*>(a); }
constexpr uint32_t Owner=0x60095004, Control=0x600a9004, Source=0x600a9008, Writer=0x600a900c, Clock=0x600a9c04,
    Lanes=0x600a9018, Enable=0x600a0800, Gate=0x600a20b4, Gain=0x600a702c;

void IRAM_ATTR __attribute__((noinline,optimize("O2"))) snap() {
    volatile uint32_t *const target=reinterpret_cast<volatile uint32_t*>(Target);
    uint32_t *const out=samples, *const keep=aside;
    const uint32_t least=wait, most=limit;
    const uint32_t control=reg(Control), source=reg(Source), writer=reg(Writer), clock=reg(Clock),
        lanes=reg(Lanes), enable=reg(Enable), gate=reg(Gate);
    // Everything but the start itself is set up beforehand.
    reg(Control)=0; reg(Writer)=0;
    reg(Clock)=0xFFFFFFFF; reg(Enable)=enable|4;
    reg(Source)=(source&~0x00FE0000u)|(15u<<17)|(1u<<21);          // the receiver, at 40 MS/s
    reg(Lanes)=(lanes&~0x01FFFFFFu)|24u|(25u<<6)|(26u<<12)|(27u<<18)|(1u<<24);
    reg(Gate)=gate&~1u;
    constexpr uint32_t On=1u<<31, Done=1u<<18, Start=1u<<19;

    const uint32_t interrupts=RV_CLEAR_CSR(mstatus,MSTATUS_MIE);
    for (int i=0;i<Words+Spare;++i) keep[i]=target[i];
    for (int i=0;i<Words;i+=Words/Marks) target[i]=Mark;
    target[Words-1]=Mark;
    uint32_t settled;                  // reading the register back waits until it holds
    const uint32_t owner=reg(Owner);
    reg(Control)=Words|Done; reg(Control)=Words;
    // From here to the matching line nothing may touch the bank.
    reg(Owner)=(owner&~0x00010F00u)|0x00010200u;
    asm volatile("fence rw,rw":::"memory");
    settled=reg(Owner);
    reg(Control)=Words|On;
    reg(Control)=Words|On|Start;
    reg(Control)=Words|On;
    const uint32_t began=esp_cpu_get_cycle_count();
    for (;;) {
        const uint32_t past=esp_cpu_get_cycle_count()-began;
        if (past>most || (past>least && (reg(Control)&Done))) break;
    }
    reg(Control)=0;
    reg(Owner)=owner;
    asm volatile("fence rw,rw":::"memory");
    settled=reg(Owner);
    (void)settled;
    // The bank is the processor's again.
    for (int i=0;i<Words;++i) out[i]=target[i];
    for (int i=0;i<Words+Spare;++i) target[i]=keep[i];
    RV_SET_CSR(mstatus,interrupts&MSTATUS_MIE);

    reg(Gate)=gate; reg(Lanes)=lanes; reg(Source)=source; reg(Enable)=enable;
    reg(Clock)=clock; reg(Writer)=writer; reg(Control)=control;
}
inline void work(void*) {
    for (;;) { ulTaskNotifyTake(pdTRUE,portMAX_DELAY); snap(); }
}
// Memory outside the bank.
inline void *outside(size_t n) {
    void *held[48]; int count=0; void *p;
    while ((p=heap_caps_malloc(n,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)) && inBank(p,n) && count<48) held[count++]=p;
    if (p && inBank(p,n)) { heap_caps_free(p); p=nullptr; }
    while (count) heap_caps_free(held[--count]);
    return p;
}
inline uint32_t *buffer(int words) {
    const size_t n=words*4;
    void *p=heap_caps_malloc(n,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    if (p && uint32_t(p)<Target+(Words+Spare)*4 && uint32_t(p)+n>Target) { heap_caps_free(p); p=outside(n); }
    return static_cast<uint32_t*>(p);
}
inline void end() {
    if (worker) vTaskDelete(worker);
    worker=nullptr;
    heap_caps_free(stack); heap_caps_free(samples); heap_caps_free(aside);
    stack=nullptr; samples=aside=nullptr;
    if (clocked) modem_clock_module_disable(PERIPH_BT_MODULE);
    clocked=false;
}
inline int begin() {
    if (worker) return Fine;
    constexpr size_t StackSize=3072;
    if (uint32_t(&snap)+4096>Bank) return BadPlace;
    // The copies may lie in the bank, but never where the samples arrive.
    stack=static_cast<StackType_t*>(outside(StackSize));
    samples=buffer(Words); aside=buffer(Words+Spare);
    if (!stack || !samples || !aside) { end(); return NoMemory; }
    modem_clock_module_enable(PERIPH_BT_MODULE);       // one register sits in the Bluetooth block
    clocked=true;
    const uint32_t mhz=getCpuFrequencyMhz();
    wait=mhz*(Words/40+1); limit=mhz*80;
    worker=xTaskCreateStatic(work,"waves",StackSize,nullptr,10,stack,&control);     // above loop(): it runs at once
    if (!worker) { end(); return NoMemory; }
    return Fine;
}
inline int mostGain() { const int n=reg(Gain)>>8&127; return n && n<90?n:60; }
// Ways to set the gain. Automatic leaves it to the receiver, whose own control
// (Agc, bit 29 switches it off) may otherwise change it back at any time.
enum Way { Automatic, Forced, AgcOff, AgcOffSlow, Ways };
constexpr uint32_t Agc=0x600a7030;
// One snapshot at this gain into samples.
inline int take(int gain,int way) {
    if (!worker) return NoMemory;
    const uint32_t before=reg(Gain), agc=reg(Agc), on=1u<<23;
    if (way!=Automatic) {
        if (way!=Forced) { reg(Agc)=agc|1u<<29; delayMicroseconds(3); }
        // The receiver takes the gain over in its own time. Written twice in a row it
        // may keep the old one, although the register shows the new one. So the switch
        // is left off for a while, and then the gain is changed once more while it is on.
        const uint32_t rest=before&0x007FFFFFu;
        reg(Gain)=rest|uint32_t(gain)<<24;                      delayMicroseconds(3);
        reg(Gain)=rest|uint32_t(gain?gain-1:1)<<24|on;          delayMicroseconds(3);
        reg(Gain)=rest|uint32_t(gain)<<24|on;                   delayMicroseconds(way==AgcOffSlow?300:20);
    }
    xTaskNotifyGive(worker);
    if (way!=Automatic) {
        reg(Agc)=agc;
        reg(Gain)=before|on; reg(Gain)=before;          // the control starts afresh
    }
    int left=samples[Words-1]==Mark, alike=0;
    for (int i=0;i<Words;i+=Words/Marks) left+=samples[i]==Mark;
    if (left) return NoSamples;
    for (int i=1;i<Words;++i) alike+=(samples[i]&0xFFFFF)==(samples[0]&0xFFFFF);
    return alike>Words*9/10?NoSignal:Fine;
}
}
#endif
