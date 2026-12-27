#include <assert.h>
#include <stdio.h>
#define BMS_HOST_TEST
#include "BMS_v13_MONITOR_main.c"
static Control c; static Sample s; static Outputs o;
static void tick(unsigned n) {
    while(n--) {
        o=step(&c,&s);
        assert(!o.pre_counts || (c.state==STARTING && !o.qm1 && !o.qs1 && !o.duty && !o.charge));
        assert(!(o.charge&&(o.qm1||o.qs1||o.duty||o.pre_counts)));
        assert(!(s.co||s.do_level||s.ref_error||s.hw_fault)||(!o.qm1&&!o.qs1&&!o.charge&&!o.duty&&!o.pre_counts));
    }
}
static void off(void){assert(!o.qm1&&!o.qs1&&!o.duty&&!o.charge&&!o.pre_counts);}
static void start(void){
    init(&c,0);s=(Sample){1023,833,499,0,1,1,0,0,0,0,0,0};
    tick(BOOT_OK_TICKS+1);assert(c.state==IDLE);
    s.key=548;tick(KEY_DEBOUNCE);
    assert(c.state==STARTING && o.pre_counts==4 && c.pre_elapsed==1);
}
static void click(uint16_t k){s.key=k;tick(8);s.key=1023;tick(8);}
int main(void){
    start();
    for(unsigned j=0;j<PRE_STAGES;j++){
        assert(c.pre_stage==j&&o.pre_counts==pre_duty[j]);
        tick(PRE_STAGE_TICKS-1);assert(c.pre_stage==j);
        tick(1);
    }
    assert(c.pre_stage==PRE_STAGES&&o.pre_counts==PRE_FULL);
    tick(PRE_PROOF_TICKS-1);assert(c.state==STARTING);
    tick(1);assert(c.state==ECO&&o.qm1&&!o.pre_counts&&!o.duty&&!o.qs1);
    s.key=1023;
    for(unsigned j=0;j<50*RAMP_STEP_TICKS;j++){
        uint8_t before=o.duty;tick(1);assert(o.duty>=before&&o.duty<=before+1);
    }
    assert(o.duty==50);
    click(786);tick(DOUBLE_TICKS+50*RAMP_STEP_TICKS);assert(o.duty==100&&c.state==TURBO);
    click(786);tick(DOUBLE_TICKS+50*RAMP_STEP_TICKS);assert(o.duty==50&&c.state==ECO);
    start();tick(PRE_STAGE_TICKS-1);s.pre_trip=1;tick(1);
    assert(c.pre_stage==0 && c.pre_hits==1 && c.pre_quiet==0);
    s.pre_trip=0;tick(PRE_STAGE_TICKS-1);assert(c.pre_stage==0);
    tick(1);assert(c.pre_stage==1);
    start();s.pre_trip=1;tick(PRE_MAX_TICKS);assert(c.state==FAULT&&c.reason==F_PRE_TIMEOUT);off();
    s.pre_trip=0;tick(1000);off();
    start();s.pre_busy=1;tick(PRE_MAX_TICKS);assert(c.state==FAULT&&c.reason==F_PRE_TIMEOUT);off();
    start();tick(PRE_STAGE_TICKS*PRE_STAGES);assert(o.pre_counts==PRE_FULL);
    s.pre_trip=1;tick(1);assert(c.state==FAULT&&c.reason==F_PRE_PROOF);off();
    start();tick(PRE_STAGE_TICKS*PRE_STAGES);s.pre_busy=1;tick(1);
    assert(c.state==FAULT&&c.reason==F_PRE_PROOF);off();
    for(unsigned stage=0;stage<=PRE_STAGES;stage++) for(unsigned j=0;j<10;j++){
        start();tick(stage*PRE_STAGE_TICKS);
        uint8_t expected=F_NONE;
        switch(j){
        case 0:s.co=1;expected=F_CO;break;
        case 1:s.do_level=1;expected=F_DO;break;
        case 2:s.ref_error=1;expected=F_ADC_REF;break;
        case 3:s.pack=PACK_MIN-1;expected=F_PACK;break;
        case 4:s.pack=PACK_MAX+1;expected=F_PACK;break;
        case 5:s.ntc=NTC_MIN-1;expected=F_NTC;break;
        case 6:s.ntc=NTC_MAX+1;expected=F_NTC;break;
        case 7:s.ntc=NTC_OPEN_MIN;expected=F_NTC_SENSOR;break;
        case 8:s.rs1=MAIN_SHORT;expected=F_MAIN_OC;break;
        case 9:s.hw_fault=1;expected=F_PRE_HW;break;
        }
        tick(1);assert(c.state==FAULT&&c.reason==expected);off();
        s=(Sample){1023,833,499,0,1,1,0,0,0,0,0,0};tick(1000);off();
    }
    start();s.rs1=MAIN_OC;tick(OC_TICKS-1);assert(c.state==STARTING);
    tick(1);assert(c.state==FAULT&&c.reason==F_MAIN_OC);off();
    start();s.key=1023;tick(KEY_DEBOUNCE);s.key=548;tick(KEY_DEBOUNCE);
    assert(c.state==OFF);off();
    start();s.pack=750;s.chg=657;tick(1);assert(c.state==CHG_WAIT);off();
    tick(CHG_QUALIFY-1);assert(c.state==CHARGING&&o.charge);
    assert(ntc_temperature(499)==25);
    puts("PASS: stages, quiet intervals, proof, timeout, trip hold, all stage faults, motor ramp, mode switching, STOP, charger interlock.");
}
