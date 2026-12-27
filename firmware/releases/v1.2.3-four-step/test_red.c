#include <assert.h>
#include <stdio.h>
#define BMS_HOST_TEST
#include "BMS_v123_RGB_HANDLE_4STEP_MONITOR_main.c"
int main(void) {
    Indicator i={0}; Control c; Sample s={1023,668,500,0,0,0,0,0,0};
    Outputs o={0,0,0,0,1}; init(&c,0); c.state=IDLE;
    indicator_step(&i,&s,&c,o); assert(i.level==0 && red_led_step(&i,&s,&c,o));
    c.state=ECO; assert(red_led_step(&i,&s,&c,o));
    c.state=TURBO; assert(red_led_step(&i,&s,&c,o));
    s.pack=670; for(unsigned n=0;n<2000;n++) indicator_step(&i,&s,&c,o);
    assert(i.level==0 && red_led_step(&i,&s,&c,o));
    s.pack=700; for(unsigned n=0;n<2000;n++) indicator_step(&i,&s,&c,o);
    assert(i.level==1 && !red_led_step(&i,&s,&c,o));
    c.state=FAULT; c.reason=F_PACK; s.pack=609; i.phase=0;
    assert(red_led_step(&i,&s,&c,o)); i.phase=100; assert(!red_led_step(&i,&s,&c,o));
    c.reason=F_NTC; i.phase=0; assert(!red_led_step(&i,&s,&c,o));
    c.reason=F_PACK; s.pack=851; i.level=0; assert(!red_led_step(&i,&s,&c,o));
    s.pack=620; s.chg=600; assert(!red_led_step(&i,&s,&c,o));
    s.chg=0; c.state=CHARGING; assert(!red_led_step(&i,&s,&c,o));
    c.state=OFF; assert(!red_led_step(&i,&s,&c,o)); c.state=BOOT_WAIT; assert(!red_led_step(&i,&s,&c,o));
    c.state=IDLE; o.latch=0; assert(!red_led_step(&i,&s,&c,o));
    puts("PASS: low battery red LED; hysteresis, low fault blink, no OV/other fault/charge/off/boot.");
    return 0;
}
