#include <stdio.h>
#include <assert.h>
#define BMS_HOST_TEST
#include "BMS_v13_MONITOR_main.c"
static Control c; static Sample s; static Outputs o;
static void tick(unsigned n) {
    while(n--) {
        o=step(&c,&s);
        assert(!(o.charge&&(o.qm1||o.qs1||o.duty||o.pre_counts)));
        assert(!o.qs1||o.qm1);
        assert(!o.duty||o.qm1);
        assert(!o.pre_counts||(c.state==STARTING&&!o.qm1&&!o.qs1&&!o.duty&&!o.charge));
        assert(!o.charge||(s.chg>=CHG_MIN&&s.chg<=CHG_MAX));
        assert(!o.charge||(s.ntc>=NTC_CHG_MIN&&s.ntc<=NTC_CHG_MAX&&s.pack<PACK_CHG_END));
        assert(!o.charge||(!s.ref_error&&s.rs1<=SHUNT_IDLE_MAX&&s.rs2<=SHUNT_IDLE_MAX));
        assert(c.state!=CHG_PAUSE||(!o.charge&&!o.qm1&&!o.qs1&&!o.duty&&!o.pre_counts));
        assert(s.chg<=CHG_ABSENT||(!o.qm1&&!o.qs1&&!o.duty&&!o.pre_counts));
        assert(!(s.co||s.do_level)||(!o.qm1&&!o.qs1&&!o.charge&&!o.duty));
        assert(!c.brush_fault||!o.qs1);
    }
}
static void key(uint16_t k,unsigned n){s.key=k;tick(n);}
static void click(uint16_t k){key(k,8);key(1023,8);}
static void dbl(void){click(786);click(786);}
static void reset(void){init(&c,0);s=(Sample){1023,714,504,0,0,0,0,0,0};tick(BOOT_OK_TICKS+10);}
static void start(void){reset();click(548);tick(START_TICKS+50*RAMP_STEP_TICKS+70);assert(c.state==ECO&&o.qm1&&o.qs1&&o.duty==50);}
int main(void){
    /* Все точки таблицы и диапазон вне калибровки. */
    for(unsigned i=0;i<13;i++) assert(ntc_temperature(ntc_adc_table[i])==(int16_t)(5*i));
    assert(ntc_temperature(0)==TEMP_INVALID);
    assert(ntc_temperature(1023)==TEMP_INVALID);
    assert(ntc_temperature(224)==TEMP_INVALID);
    assert(ntc_temperature(753)==TEMP_INVALID);
    for(unsigned a=226;a<=752;a++)
        assert(ntc_temperature(a)<=ntc_temperature(a-1));
    assert(ntc_temperature(504)==25);
    assert(ntc_temperature(300)==48);
    start();s.ntc=NTC_MAX+1;tick(1);assert(c.state==FAULT&&c.reason==F_NTC&&!o.qm1);
    start();s.ntc=NTC_OPEN_MIN;tick(1);assert(c.state==FAULT&&c.reason==F_NTC_SENSOR&&!o.qm1);
    start();s.ntc=NTC_SHORT_MAX;tick(1);assert(c.state==FAULT&&c.reason==F_NTC_SENSOR&&!o.qm1);

    init(&c,0);s=(Sample){548,714,504,0,0,0,0,0,0};tick(500);
    assert(c.state==IDLE&&!o.qm1);
    key(1023,10);click(548);tick(START_TICKS+50*RAMP_STEP_TICKS+70);assert(c.state==ECO&&o.qm1&&o.qs1);
    click(786);tick(DOUBLE_TICKS+50*RAMP_STEP_TICKS);assert(c.state==TURBO&&o.duty==100&&o.qs1);
    dbl();tick(DOUBLE_TICKS);assert(c.state==TURBO&&!o.qs1);
    dbl();tick(70);assert(c.state==TURBO&&o.qs1);
    s.rs2=BRUSH_SHORT;tick(1);assert(c.brush_fault&&!o.qs1&&o.qm1&&o.duty==100);
    dbl();assert(c.brush_fault&&!o.qs1);s.rs2=0;tick(BRUSH_CLEAR_TICKS+1);
    assert(!o.qs1);dbl();tick(70);assert(!c.brush_fault&&o.qs1&&o.qm1);
    s.rs2=BRUSH_OC;tick(OC_TICKS-1);assert(o.qs1);
    tick(1);assert(!o.qs1&&c.brush_fault&&o.qm1);
    s.rs1=MAIN_SHORT;tick(1);assert(c.state==FAULT&&!o.qm1);
    s.rs1=s.rs2=0;tick(200);assert(c.state==FAULT&&!o.qm1);click(548);
    assert(c.state==OFF&&!o.latch);key(548,20);assert(!o.latch);
    start();s.rs1=MAIN_OC;tick(OC_TICKS-1);assert(o.qm1);tick(1);assert(!o.qm1);
    for(unsigned j=0;j<5;j++){
        start();switch(j){case 0:s.co=1;break;case 1:s.do_level=1;break;case 2:s.ntc=299;break;case 3:s.pack=609;break;case 4:s.pack=PACK_MAX+1;break;}
        tick(1);assert(c.state==FAULT&&!o.qm1&&!o.qs1&&!o.duty&&!o.pre_counts);
    }
    start();s.chg=11;tick(1);assert(c.state==CHG_WAIT&&!o.qm1&&!o.charge);
    s.chg=657;tick(CHG_QUALIFY-1);assert(!o.charge);tick(1);assert(o.charge);
    s.co=1;tick(1);assert(c.state==CHG_DONE&&!o.charge);s.co=0;tick(500);assert(!o.charge);
    s.chg=0;tick(CHG_REMOVE_TICKS+1);assert(c.state==IDLE&&!o.qm1);s.chg=CHG_MAX-1;tick(CHG_QUALIFY);assert(o.charge);
    s.chg=CHG_MAX+1;tick(1);assert(c.state==CHG_DONE&&!o.charge);
    reset();s.chg=CHG_MAX+1;tick(500);assert(c.state==CHG_DONE&&!o.charge);
    reset();s.chg=657;tick(CHG_QUALIFY);assert(o.charge);s.pack=PACK_CHG_END;tick(1);assert(!o.charge&&c.reason==F_CHG_END);
    reset();s.chg=657;tick(CHG_QUALIFY+CHG_MAX_TICKS);assert(!o.charge&&c.reason==F_CHG_TIME);
    start();tick(24000);assert(o.qm1&&c.state==ECO);
    start();s.chg=657;tick(CHG_QUALIFY);assert(o.charge);s.chg=0;tick(CHG_REMOVE_TICKS+1);assert(!o.qm1&&!o.charge&&c.state==IDLE);
    start();key(548,8);assert(!o.qm1&&!o.qs1);key(1023,8);assert(!o.latch);
    reset();s.rs1=SHUNT_IDLE_MAX+1;click(548);assert(c.state==FAULT&&!o.qm1);
    init(&c,1);s=(Sample){548,714,504,0,0,0,0,0,0};
    tick(BOOT_OK_TICKS+20);assert(!o.qm1);key(1023,10);tick(START_TICKS+50*RAMP_STEP_TICKS+70);assert(o.qm1&&o.qs1&&c.state==ECO);
    init(&c,1);s=(Sample){548,714,504,0,0,0,0,0,0};
    tick(BOOT_HOLD_MAX+1);key(1023,10);assert(!o.qm1&&c.state==IDLE);
    init(&c,1);s=(Sample){548,714,504,0,0,0,1,0,0};
    tick(20);s.co=0;key(1023,BOOT_OK_TICKS+10);assert(!o.qm1&&c.state==IDLE);
    reset();s.chg=657;tick(CHG_QUALIFY);assert(o.charge);
    s.pack=PACK_CHG_END;tick(1);assert(!o.charge&&c.reason==F_CHG_END);
    s.pack=PACK_CHG_END-1;tick(100);assert(!o.charge);
    s.chg=0;tick(CHG_REMOVE_TICKS-1);s.chg=657;tick(100);assert(!o.charge);
    s.chg=0;tick(CHG_REMOVE_TICKS);s.chg=657;tick(CHG_QUALIFY);assert(o.charge);
    s.ntc=NTC_CHG_MIN-1;tick(1);assert(!o.charge&&c.reason==F_NTC);
    reset();s.chg=657;tick(CHG_QUALIFY);assert(o.charge);
    s.ref_error=1;tick(1);assert(!o.charge&&c.reason==F_ADC_REF);
    start();s.ref_error=1;tick(1);assert(!o.qm1&&c.reason==F_ADC_REF);
    /* Temperature hysteresis, keys and continued session timer. */
    reset();s.chg=657;tick(CHG_QUALIFY);assert(o.charge);
    click(548);dbl();assert(o.charge&&c.state==CHARGING&&!o.qm1);
    s.ntc=NTC_CHG_MIN-1;tick(1);assert(c.state==CHG_PAUSE&&c.reason==F_NTC&&!o.charge);
    uint32_t before=c.charge_ticks;
    s.ntc=NTC_RESUME_MIN-1;tick(200);assert(c.temp_ok_ticks==0&&!o.charge);
    s.ntc=NTC_RESUME_MIN;tick(500);assert(c.temp_ok_ticks==500&&!o.charge);
    s.ntc=NTC_RESUME_MIN-1;tick(1);assert(c.temp_ok_ticks==0);
    s.ntc=500;tick(CHG_TEMP_OK_TICKS-1);assert(!o.charge);
    tick(1);assert(o.charge&&c.state==CHARGING&&c.reason==F_NONE);
    assert(c.charge_ticks>before+CHG_TEMP_OK_TICKS);
    s.ntc=NTC_CHG_MAX+1;tick(1);assert(c.state==CHG_PAUSE&&!o.charge);
    s.ntc=NTC_RESUME_MAX+1;tick(100);assert(c.temp_ok_ticks==0);
    s.ntc=NTC_RESUME_MAX;tick(CHG_TEMP_OK_TICKS);assert(o.charge);
    /* CO, DO, pack, NTC sensor, low CH+ and reference faults latch during pause. */
    for(unsigned j=0;j<7;j++){
        reset();s.chg=657;tick(CHG_QUALIFY);s.ntc=NTC_CHG_MIN-1;tick(1);
        assert(c.state==CHG_PAUSE);
        uint8_t expected=0;
        switch(j){
        case 0:s.co=1;expected=F_CO;break;
        case 1:s.do_level=1;expected=F_DO;break;
        case 2:s.pack=PACK_CHG_END;expected=F_CHG_END;break;
        case 3:s.ntc=NTC_OPEN_MIN;expected=F_NTC_SENSOR;break;
        case 4:s.ntc=NTC_SHORT_MAX;expected=F_NTC_SENSOR;break;
        case 5:s.chg=CHG_MIN-1;expected=F_CHG_LOST;break;
        case 6:s.ref_error=1;expected=F_ADC_REF;break;
        }
        tick(1);assert(c.state==CHG_DONE&&!o.charge&&c.reason==expected);
        s=(Sample){1023,714,504,657,0,0,0,0,0};
        tick(CHG_TEMP_OK_TICKS+1);assert(!o.charge&&c.state==CHG_DONE&&c.reason==expected);
    }
    reset();s.chg=657;tick(CHG_QUALIFY);s.ntc=NTC_CHG_MIN-1;tick(1);
    tick(CHG_MAX_TICKS);assert(c.state==CHG_DONE&&c.reason==F_CHG_TIME&&!o.charge);
    s.ntc=504;tick(CHG_TEMP_OK_TICKS);assert(!o.charge);
    reset();s.chg=CHG_MIN;tick(CHG_QUALIFY);assert(o.charge);
    s.chg=CHG_MIN-1;tick(1);assert(c.state==CHG_DONE&&c.reason==F_CHG_LOST);
    reset();s.chg=657;tick(CHG_QUALIFY);s.ntc=NTC_CHG_MIN-1;tick(1);
    s.chg=0;tick(CHG_REMOVE_TICKS+1);assert(c.state==IDLE&&!o.charge&&!o.qm1&&c.charge_ticks==0);
    s.ntc=504;s.chg=657;tick(CHG_QUALIFY);assert(o.charge);
    start();click(548);assert(c.state==OFF);
    s.chg=657;tick(CHG_QUALIFY);assert(c.state==CHARGING&&o.charge);
    /* 200k randomized transitions and invariants, no real hardware. */
    uint32_t rng=42;reset();
    for(unsigned i=0;i<200000;i++){
        rng=rng*1664525u+1013904223u;
        if((rng&15)==0){s.key=(rng&256)?786:548;} else if((rng&15)<3)s.key=1023;
        if((rng&255)==0){s.co=(rng>>12)&1;s.do_level=(rng>>13)&1;}
        if((rng&1023)==0) s.chg=(rng&2048)?657:0;
        if((rng&127)==0) s.ntc=(uint16_t)((rng>>16)&1023);
        if((rng&511)==0) s.pack=(uint16_t)(600+((rng>>20)&255));
        if((rng&4095)==0)reset();
        tick(1);
    }
    puts("PASS: monotone NTC table and interpolation, inherited motor tests; charger windows, buttons, thermal hysteresis, 60s recovery, session timer, sensor faults, CO/DO and voltage lockout while paused, disconnect and 200000 randomized ticks.");
}
