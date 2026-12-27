#include <stdio.h>
#include <assert.h>
#define BMS_HOST_TEST
#include "BMS_v123_RGB_HANDLE_4STEP_MONITOR_main.c"
static Control c; static Sample s; static Outputs o; static Indicator i;
static void tick(unsigned n) {
    while(n--) {
        o=step(&c,&s);
        assert(!(o.charge && (o.qm1||o.qs1||o.duty)));
        assert(o.latch || (!o.charge&&!o.qm1&&!o.qs1&&!o.duty));
    }
}
static void safe(void) {assert(!o.qm1&&!o.qs1&&!o.duty&&!o.charge);}
static void reset(void) {
    init(&c,0); s=(Sample){1023,766,499,0,1,1,0,0,0};
    i=(Indicator){0}; tick(BOOT_OK_TICKS+1);
}
static void charging(void) {
    reset(); s.chg=573; tick(CHG_QUALIFY);
    assert(c.state==CHARGING && o.charge);
}
static void confirm_off(uint8_t why) {
    s.chg=0; tick(1); safe(); assert(c.state==CHG_DONE&&o.latch);
    tick(CHG_REMOVE_TICKS-2); safe();assert(c.state==CHG_DONE&&o.latch);
    tick(1); safe();assert(c.state==OFF&&o.latch&&c.reason==why);
    assert(indicator_step(&i,&s,&c,o)==RGB_OFF);
    tick(1); safe();assert(c.state==OFF&&!o.latch);
    /* If externally powered, pressing/releasing key must not start motor. */
    s.key=548;tick(20);safe();assert(!o.latch);
    s.key=1023;tick(20);safe();assert(!o.latch);
    /* Reconnecting charger starts a new qualified session, never motor. */
    s.ntc=499;s.pack=766;s.co=s.do_level=s.ref_error=0;
    s.chg=573;tick(CHG_QUALIFY);assert(o.charge&&c.state==CHARGING);
}
int main(void) {
    charging();confirm_off(F_CHG_LOST);
    reset();s.chg=11;tick(1);assert(c.state==CHG_WAIT);confirm_off(F_CHG_LOST);
    charging();s.ntc=NTC_CHG_MIN-1;tick(1);assert(c.state==CHG_PAUSE);confirm_off(F_CHG_LOST);
    charging();s.pack=PACK_CHG_END;tick(1);assert(c.state==CHG_DONE);confirm_off(F_CHG_END);
    charging();s.co=1;tick(1);assert(c.state==CHG_DONE);confirm_off(F_CO);
    charging();s.chg=0;tick(CHG_REMOVE_TICKS-1);safe();
    s.chg=573;tick(50);assert(c.state==CHG_DONE&&!o.charge&&o.latch);
    confirm_off(F_CHG_LOST);
    charging();s.key=548;tick(KEY_DEBOUNCE);s.chg=0;
    tick(CHG_REMOVE_TICKS+20);safe();assert(c.state==OFF&&o.latch);
    s.key=1023;tick(KEY_DEBOUNCE);safe();assert(!o.latch);
    /* Cold boot after actual removal: normal press/hold/release. */
    init(&c,1);s=(Sample){548,766,499,0,1,1,0,0,0};
    tick(BOOT_OK_TICKS+20);safe();
    s.key=1023;tick(KEY_DEBOUNCE);assert(c.state==STARTING&&o.duty==1&&!o.qm1);
    puts("PASS: charge removal from wait/charge/pause/done/fault, 500 ms debounce, RGB off before latch release, held key, no restart with external supply, new charge and cold boot.");
}
