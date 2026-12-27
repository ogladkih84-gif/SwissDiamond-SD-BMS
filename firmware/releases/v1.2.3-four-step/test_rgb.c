#include <stdio.h>
#include <assert.h>
#define BMS_HOST_TEST
#include "BMS_v123_RGB_HANDLE_4STEP_MONITOR_main.c"
static uint8_t sample_color(uint16_t pack)
{
    Indicator i={0}; Control c; Sample s={1023,pack,500,0,0,0,0,0,0};
    init(&c,0); Outputs o={0,0,0,0,1};
    c.state=IDLE;
    return indicator_step(&i,&s,&c,o);
}
int main(void)
{
    assert(sample_color(650)==RGB_RED);
    assert(sample_color(669)==RGB_ORANGE);
    assert(sample_color(730)==RGB_YELLOW);
    assert(sample_color(770)==RGB_GREEN);
    assert(sample_color(810)==RGB_CYAN);
    Indicator i={0}; Control c; Sample s={1023,820,500,0,0,0,0,0,0};
    init(&c,0); Outputs o={0,0,0,0,1};
    assert(indicator_step(&i,&s,&c,o)==RGB_OFF);
    c.state=IDLE; assert(indicator_step(&i,&s,&c,o)==RGB_CYAN);
    s.pack=807;
    for(unsigned n=0;n<2000;n++) assert(indicator_step(&i,&s,&c,o)==RGB_CYAN);
    s.pack=780;
    for(unsigned n=0;n<2000;n++) indicator_step(&i,&s,&c,o);
    assert(i.level==3);
    c.state=FAULT; i.phase=0; assert(indicator_step(&i,&s,&c,o)==RGB_MAGENTA);
    i.phase=25; assert(indicator_step(&i,&s,&c,o)==RGB_OFF);
    c.state=CHG_PAUSE; i.phase=0; assert(indicator_step(&i,&s,&c,o)==RGB_BLUE);
    c.state=CHG_DONE; c.reason=F_CHG_END; assert(indicator_step(&i,&s,&c,o)==RGB_CYAN);
    c.state=CHARGING; i.phase=0; assert(indicator_step(&i,&s,&c,o)==RGB_GREEN);
    i.phase=100; assert(indicator_step(&i,&s,&c,o)==RGB_OFF);
    c.state=OFF; o.latch=0; assert(indicator_step(&i,&s,&c,o)==RGB_OFF);
    puts("PASS: RGB voltage bands, hysteresis, boot/off, fault, charge, temperature pause.");
}
