#include <assert.h>
#include <stdio.h>
#define BMS_HOST_TEST
#include "BMS_v123_RGB_HANDLE_4STEP_MONITOR_main.c"

static Control c; static Sample s; static Outputs o;
static void tick(unsigned n) {
    while(n--) {
        o=step(&c,&s);
        assert(!(o.charge&&(o.qm1||o.qs1||o.duty)));
        assert(!(s.co||s.do_level||s.ref_error)||(!o.qm1&&!o.qs1&&!o.charge&&!o.duty));
        assert(c.state!=BOOT_WAIT||(!o.qm1&&!o.qs1&&!o.charge&&!o.duty));
    }
}
static void reset(unsigned cold,uint16_t key) {
    init(&c,(uint8_t)cold); s=(Sample){key,833,499,0,1,1,0,0,0};
    o=(Outputs){0,0,0,0,1};
}
static void click(uint16_t k) {s.key=k;tick(8);s.key=1023;tick(8);}
static void assert_off(void){assert(!o.qm1&&!o.qs1&&!o.duty&&!o.charge);}
static void ready_start(void) {
    reset(0,1023);tick(BOOT_OK_TICKS+1);assert(c.state==IDLE);
    click(548);tick(START_TICKS+RAMP_STEP_TICKS*50+10);
    assert(c.state==ECO&&o.duty==40&&o.qm1);
}
static void start_wait(void) {
    reset(0,1023);tick(BOOT_OK_TICKS+1);assert(c.state==IDLE);
    s.key=548;tick(KEY_DEBOUNCE);
    assert(c.state==STARTING&&!o.qm1&&o.duty==START_PWM_PCT&&!o.qs1);
}
static void check_prestart_faults(void) {
    /* Faults on the last tick before QM1 would turn on. */
    for(unsigned j=0;j<9;j++) {
        start_wait();tick(START_TICKS-1);
        assert(c.state==STARTING&&!o.qm1&&o.duty==START_PWM_PCT);
        uint8_t expected=F_NONE;
        switch(j) {
        case 0:s.co=1;expected=F_CO;break;
        case 1:s.do_level=1;expected=F_DO;break;
        case 2:s.ref_error=1;expected=F_ADC_REF;break;
        case 3:s.pack=PACK_MIN-1;expected=F_PACK;break;
        case 4:s.pack=PACK_MAX+1;expected=F_PACK;break;
        case 5:s.ntc=NTC_MIN-1;expected=F_NTC;break;
        case 6:s.ntc=NTC_MAX+1;expected=F_NTC;break;
        case 7:s.ntc=NTC_SHORT_MAX;expected=F_NTC_SENSOR;break;
        case 8:s.rs1=MAIN_SHORT;expected=F_MAIN_OC;break;
        }
        tick(1);assert(c.state==FAULT&&c.reason==expected);assert_off();
        s=(Sample){1023,833,499,0,1,1,0,0,0};
        tick(START_TICKS+2);assert_off();
    }
    start_wait();s.rs1=MAIN_OC;tick(OC_TICKS-1);
    assert(c.state==STARTING&&!o.qm1&&o.duty==START_PWM_PCT);
    tick(1);assert(c.state==FAULT&&c.reason==F_MAIN_OC);assert_off();
    start_wait();s.pack=750;s.chg=657;tick(1);assert(c.state==CHG_WAIT);assert_off();
    start_wait();s.key=1023;tick(KEY_DEBOUNCE);s.key=548;tick(KEY_DEBOUNCE);
    assert(c.state==OFF&&c.reason==F_USER_STOP);assert_off();
    s.key=1023;tick(START_TICKS+2);assert_off();
}
int main(void) {
    check_prestart_faults();
    assert(NTC_MIN==300 && NTC_MAX==704 && NTC_CHG_MIN==320 &&
           NTC_CHG_MAX==704 && NTC_RESUME_MIN==405 && NTC_RESUME_MAX==653);
    assert(ntc_temperature(499)==25);
    /* Observed startup: both flags high, DO clears, CO clears later. */
    reset(1,548);s.co=s.do_level=1;tick(150);assert(c.state==BOOT_WAIT);assert_off();
    s.do_level=0;tick(100);assert(c.state==BOOT_WAIT);assert_off();
    s.co=0;tick(BOOT_OK_TICKS-1);assert(c.state==BOOT_WAIT);assert_off();
    tick(1);assert(c.state==IDLE);assert_off();
    s.key=1023;tick(KEY_DEBOUNCE);assert(c.state==STARTING&&!o.qm1&&o.duty==START_PWM_PCT&&!o.qs1);
    for(unsigned n=1;n<START_TICKS;n++) {
        tick(1);assert(c.state==STARTING&&!o.qm1&&o.duty==START_PWM_PCT&&!o.qs1);
    }
    tick(1);assert(c.state==ECO&&o.qm1&&o.duty==START_PWM_PCT&&!o.qs1);
    /* first step occurs after the fourth 5ms ramp tick */
    for(unsigned n=1;n<(40u-START_PWM_PCT)*RAMP_STEP_TICKS;n++) {
        uint8_t before=o.duty;tick(1);assert(o.duty>=before&&o.duty<=before+1u);
    }
    assert(o.duty==40&&o.qm1);
    /* Each single click moves one step; wrap 100 -> 40 smoothly. */
    const uint8_t goals[]={60,80,100,40,60,80,100,40};
    for(unsigned j=0;j<sizeof goals;j++) {
        uint8_t from=o.duty, to=goals[j];
        click(786);
        assert(power_target(&c)==from);
        for(unsigned n=0;n<DOUBLE_TICKS+60*RAMP_STEP_TICKS+10;n++) {
            uint8_t before=o.duty;tick(1);
            if(to>from) assert(o.duty>=before&&o.duty<=before+1u&&o.duty<=to);
            else assert(o.duty<=before&&before<=o.duty+1u&&o.duty>=to);
        }
        assert(power_target(&c)==to&&o.duty==to);
        assert(c.state==(to==100?TURBO:ECO));
    }
    /* Double click retains brush control, not a change of power. */
    click(786);click(786);tick(DOUBLE_TICKS+BRUSH_DELAY);assert(o.duty==40&&!o.qs1);
    click(786);click(786);tick(DOUBLE_TICKS+BRUSH_DELAY);assert(o.duty==40&&o.qs1);
    /* Held SPEED triggers only one step, not auto-repeat. */
    s.key=786;tick(DOUBLE_TICKS+500);assert(o.duty==60);
    s.key=1023;tick(KEY_DEBOUNCE);
    /* Fault interrupts ramp. */
    click(786);tick(DOUBLE_TICKS+20);assert(c.state==ECO&&power_target(&c)==80&&o.duty<80);
    s.co=1;tick(1);assert(c.state==FAULT&&c.reason==F_CO);assert_off();
    s.co=0;tick(200);assert(c.state==FAULT);assert_off();
    /* A short initial press is NOT stored for unexpected delayed start. */
    reset(1,548);s.co=s.do_level=1;tick(20);
    s.key=1023;tick(100);s.co=s.do_level=0;tick(BOOT_OK_TICKS+1);
    assert(c.state==IDLE);assert_off();tick(100);assert_off();
    click(548);tick(START_TICKS+RAMP_STEP_TICKS*50+10);
    assert(c.state==ECO&&o.duty==40);
    /* A flicker resets the continuous 200 ms counter. */
    reset(0,1023);tick(BOOT_OK_TICKS-1);s.co=1;tick(1);s.co=0;
    tick(BOOT_OK_TICKS-1);assert(c.state==BOOT_WAIT);tick(1);assert(c.state==IDLE);
    /* Persistent CO/DO, FVR or intermittent inputs time out without energizing. */
    reset(1,548);s.co=1;tick(BOOT_HOLD_MAX);assert(c.state==FAULT&&c.reason==F_CO);assert_off();
    reset(1,548);s.do_level=1;tick(BOOT_HOLD_MAX);assert(c.state==FAULT&&c.reason==F_DO);assert_off();
    reset(0,1023);s.ref_error=1;tick(BOOT_HOLD_MAX);assert(c.state==FAULT&&c.reason==F_ADC_REF);
    reset(0,1023);for(unsigned n=0;n<BOOT_HOLD_MAX;n++){s.co=(n%2)==0;tick(1);}
    assert(c.state==FAULT&&c.reason==F_BOOT_TIMEOUT);assert_off();
    /* Non-POR reset with held ON never restarts from that held key. */
    reset(0,548);tick(BOOT_OK_TICKS+10);s.key=1023;tick(10);assert(c.state==IDLE);assert_off();
    /* Startup charger wait, no power output until stable. */
    reset(1,548);s.co=s.do_level=1;s.chg=657;s.pack=750;
    tick(250);assert(c.state==BOOT_WAIT);assert_off();
    s.co=s.do_level=0;tick(BOOT_OK_TICKS);assert_off();
    tick(CHG_QUALIFY-1);assert(!o.charge);
    tick(1);assert(c.state==CHARGING&&o.charge);
    s.do_level=1;tick(1);assert(c.state==CHG_DONE&&c.reason==F_DO);assert_off();
    /* Charge insertion interrupts an in-progress ramp. */
    ready_start();click(786);tick(DOUBLE_TICKS+10);
    assert(o.qm1&&o.duty<100);s.chg=657;tick(1);assert(!o.qm1&&!o.qs1&&!o.duty);
    /* STOP is immediate rather than a ramp down. */
    ready_start();click(786);tick(DOUBLE_TICKS+10);
    assert(o.duty<100);s.key=548;tick(KEY_DEBOUNCE);assert(c.state==OFF);assert_off();
    puts("PASS: observed CO/DO settling, startup timeout, fresh key, cold and non-cold reset, PWM first 150ms, 1-40-60-80-100-40% ramp, charge interlock, immediate stop and fault.");
    return 0;
}
