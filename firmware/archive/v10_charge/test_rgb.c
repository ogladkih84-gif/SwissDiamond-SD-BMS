#include <assert.h>
#include <stdio.h>
#define BMS_HOST_TEST
#include "BMS_v10_RGB_main.c"
static uint8_t sample_color(uint16_t pack) {
    Indicator i={0}; Control c; Sample s={1023,pack,500,0,0,0,0,0,0};
    init(&c,0); Outputs o=step(&c,&s);
    return indicator_step(&i,&s,&c,o);
}
int main(void)
{
    assert(NTC_MIN==300 && NTC_MAX==704 && NTC_CHG_MIN==320 &&
           NTC_CHG_MAX==704 && NTC_RESUME_MIN==405 && NTC_RESUME_MAX==653);
    assert(ntc_temperature(320)==45 && ntc_temperature(704)==5 &&
           ntc_temperature(653)==10 && ntc_temperature(405)==35);
    assert(sample_color(650)==RGB_RED);
    assert(sample_color(669)==RGB_ORANGE);
    assert(sample_color(730)==RGB_YELLOW);
    assert(sample_color(770)==RGB_GREEN);
    assert(sample_color(810)==RGB_CYAN);
    Indicator i={0}; Control c; Sample s={1023,820,500,0,0,0,0,0,0};
    init(&c,0); Outputs o=step(&c,&s);
    assert(indicator_step(&i,&s,&c,o)==RGB_CYAN);
    s.pack=807;
    for(unsigned n=0;n<2000;n++) assert(indicator_step(&i,&s,&c,o)==RGB_CYAN);
    s.pack=780;
    for(unsigned n=0;n<2000;n++) indicator_step(&i,&s,&c,o);
    assert(i.level==3);
    s.chg=657;
    for(unsigned n=0;n<CHG_QUALIFY-1;n++) {
        o=step(&c,&s);
        assert(!o.charge&&!o.qm1&&!o.qs1&&!o.duty);
    }
    o=step(&c,&s);
    assert(c.state==CHARGING && o.charge && !o.qm1 && !o.qs1 && !o.duty);
    i.phase=0;
    assert(indicator_step(&i,&s,&c,o)==RGB_GREEN);
    i.phase=100;
    assert(indicator_step(&i,&s,&c,o)==RGB_OFF);
    s.ntc=NTC_CHG_MIN-1;
    o=step(&c,&s);
    assert(c.state==CHG_PAUSE && !o.charge);
    i.phase=0;
    assert(indicator_step(&i,&s,&c,o)==RGB_BLUE);
    s.ntc=NTC_RESUME_MIN;
    for(unsigned n=0;n<CHG_TEMP_OK_TICKS-1;n++) {
        o=step(&c,&s); assert(!o.charge);
    }
    o=step(&c,&s);
    assert(o.charge && c.state==CHARGING);
    s.co=1;
    o=step(&c,&s);
    assert(!o.charge && c.state==CHG_DONE && c.reason==F_CO);
    i.phase=0;
    assert(indicator_step(&i,&s,&c,o)==RGB_MAGENTA);
    i.phase=25;
    assert(indicator_step(&i,&s,&c,o)==RGB_OFF);
    c.state=OFF; o.latch=0;
    assert(indicator_step(&i,&s,&c,o)==RGB_OFF);
    puts("PASS: user NTC settings, SOC bands, hysteresis, fault/off indication, charge enabled, thermal pause/resume, CO cutoff.");
    return 0;
}
