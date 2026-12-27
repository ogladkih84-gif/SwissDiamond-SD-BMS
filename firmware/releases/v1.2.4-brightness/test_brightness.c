#include <assert.h>
#include <stdio.h>
#define BMS_HOST_TEST
#include "BMS_v124_RGB_BRIGHTNESS_MONITOR_main.c"
static Control c; static Sample s; static Outputs o;
static Indicator i;
static void tick(unsigned n) {
    while(n--) {
        o=step(&c,&s);
        if(c.state==RGB_SETUP) assert(!o.qm1&&!o.qs1&&!o.charge&&!o.duty&&o.latch);
    }
}
static void reset(uint8_t cold,uint16_t key,uint8_t level) {
    init(&c,cold); c.rgb_brightness=level;
    s=(Sample){key,780,499,0,1,1,0,0,0}; i=(Indicator){0};
}
static void begin(uint16_t key,uint8_t level) {
    reset(1,key,level); tick(RGB_HOLD_TICKS-1);
    assert(c.state==IDLE&&!o.qm1&&!o.duty&&!o.qs1&&!o.charge);
    assert(c.rgb_brightness==level&&!c.rgb_save);
    tick(1); assert(c.state==RGB_SETUP);
    assert(indicator_step(&i,&s,&c,o)==RGB_GREEN);
}
static void done(uint8_t changed) {
    s.key=1023;tick(KEY_DEBOUNCE);
    assert(c.state==RGB_SETUP&&c.rgb_save==changed&&!o.qm1&&!o.duty);
    c.rgb_save=0; /* emulate asynchronous write request consumption */
    tick(RGB_PREVIEW_TICKS-1);assert(c.state==RGB_SETUP&&o.latch&&!c.rgb_save);
    tick(1);assert(c.state==OFF&&o.latch&&indicator_step(&i,&s,&c,o)==RGB_OFF);
    tick(1);assert(!o.latch);
    s.key=548;tick(100);assert(c.state==OFF&&!o.qm1&&!o.duty&&!o.latch);
}
int main(void) {
    for(unsigned n=0;n<256;n++) assert(brightness_decode(n)==((n>=0xA0&&n<=0xA3)?n-0xA0:RGB_BRIGHT_DEFAULT));
    begin(548,1);assert(c.rgb_brightness==2);tick(RGB_REPEAT_TICKS-1);assert(c.rgb_brightness==2);
    tick(1);assert(c.rgb_brightness==3);tick(3*RGB_REPEAT_TICKS);assert(c.rgb_brightness==3&&!c.rgb_save);done(1);
    begin(786,3);assert(c.rgb_brightness==2);tick(2*RGB_REPEAT_TICKS);assert(c.rgb_brightness==0);done(1);
    begin(548,3);assert(c.rgb_brightness==3);done(0);
    begin(786,0);assert(c.rgb_brightness==0);done(0);
    reset(1,548,1);tick(BOOT_OK_TICKS+20);s.key=1023;tick(KEY_DEBOUNCE);assert(c.state==STARTING&&o.duty==1);
    reset(1,548,1);tick(BOOT_HOLD_MAX+20);s.key=1023;tick(KEY_DEBOUNCE);assert(c.state==IDLE&&!o.qm1&&!o.duty);
    reset(1,786,1);tick(BOOT_OK_TICKS+20);s.key=1023;tick(KEY_DEBOUNCE+1);assert(c.state==OFF&&!o.latch);
    reset(0,548,1);tick(RGB_HOLD_TICKS+100);assert(c.state==IDLE&&!o.qm1&&!o.duty);s.key=1023;tick(KEY_DEBOUNCE);assert(c.state==IDLE);
    reset(1,548,1);tick(RGB_HOLD_TICKS-10);s.key=1023;tick(1);s.key=548;tick(20);assert(c.state==IDLE&&!o.qm1&&!o.duty&&c.rgb_brightness==1);
    for(unsigned n=0;n<6;n++) {
        begin(548,1);
        switch(n) {
            case 0:s.co=1;break;
            case 1:s.do_level=1;break;
            case 2:s.ntc=NTC_MIN-1;break;
            case 3:s.pack=PACK_MIN-1;break;
            case 4:s.ref_error=1;break;
            case 5:s.chg=657;break;
        }
        tick(1);assert(c.state!=RGB_SETUP&&!o.qm1&&!o.duty&&!o.qs1&&!o.charge&&!c.rgb_save&&c.rgb_brightness==1);
    }
    reset(1,548,1);s.co=1;tick(BOOT_HOLD_MAX);assert(c.state==FAULT&&!o.qm1&&!o.duty);
    puts("PASS: cold only, 4s, +/- repeat, min/max, release/save once, off/latch, short ON preserved, no auto-start, protections/charger preempt setup.");
    return 0;
}
