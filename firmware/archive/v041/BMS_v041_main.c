/* Swiss Diamond SD-SVC 002 G - v0.4.1 BENCH FUNCTIONAL PROTOTYPE.
 * Resistor simulator and current-limited bench loads ONLY.
 * No Li-ion cells. The actual 35 V adapter may be used ONLY with D5
 * disconnected from B+ (optional isolated resistor load from D5 cathode
 * to B-). Do not connect its power path to the resistor simulator/LBP.
 * Thresholds are uncalibrated BENCH stimulus parameters, not cell ratings.
 * Temperature recovery is allowed only for a valid sensor and a fault-free
 * session. The firmware does NOT implement a CC/CV battery charger.
 * Session lockout is in RAM; power loss/reset clears it.
 */
#include <stdint.h>

enum { IDLE, STARTING, ECO, TURBO, CHG_WAIT, CHARGING, CHG_DONE, FAULT, OFF, CHG_PAUSE };
enum { KEY_BAD, KEY_UP, KEY_SPEED, KEY_ON };
enum { F_NONE, F_CO, F_DO, F_PACK, F_NTC, F_MAIN_OC, F_CHG_HIGH,
       F_SHUNT_IDLE, F_RUN_TIME, F_BRUSH_OC, F_CHG_END, F_CHG_TIME,
       F_USER_STOP, F_CHG_LOST, F_ADC_REF, F_NTC_SENSOR };
#define TICK_MS 5u
#define KEY_DEBOUNCE 6u
#define DOUBLE_TICKS 80u             /* 400 ms */
#define START_TICKS 10u              /* 50 ms QM1 before EN */
#define BRUSH_DELAY 50u              /* 250 ms after EN */
#define BRUSH_CLEAR_TICKS 100u       /* 500 ms low sense before manual retry */
#define OC_TICKS 20u                 /* 100 ms simulated sustained overload */
#define BOOT_HOLD_MAX 600u          /* 3 s maximum boot gesture */
#define CHG_REMOVE_TICKS 100u       /* 500 ms continuously absent */
#define CHG_MAX_TICKS 60000u         /* 300 s BENCH session, incl. pause */
#define CHG_TEMP_OK_TICKS 12000u     /* 60 s continuous in recovery window */
#define CHG_QUALIFY 20u              /* 100 ms */
#define PACK_START_MIN 635u          /* about 25.1 V */
#define PACK_MIN 610u                /* about 24.1 V */
#define PACK_MAX 850u                /* about 33.57 V, discharge test maximum */
#define PACK_CHG_END 830u            /* about 32.79 V, early BENCH cutoff */
#define CHG_ABSENT 10u
#define CHG_MIN 420u                 /* about 22.8 V, BENCH */
#define CHG_MAX 700u                 /* about 38.0 V, BENCH */
#define NTC_MIN 300u
#define NTC_MAX 750u
#define NTC_CHG_MIN 430u             /* preliminary bench ADC windows */
#define NTC_CHG_MAX 650u             /* temperature calibration required */
#define NTC_RESUME_MIN 460u          /* 30 counts hysteresis */
#define NTC_RESUME_MAX 620u
#define NTC_SHORT_MAX 20u            /* near GND: hard sensor fault */
#define NTC_OPEN_MIN 1000u           /* near VDD: hard sensor fault */
/* Current channels use 2.048 V FVR; preserve approximate v0.3 voltage thresholds. */
#define SHUNT_IDLE_MAX 10u
#define MAIN_OC 44u                  /* approx 88 mV / 5 mOhm */
#define MAIN_SHORT 62u
#define BRUSH_OC 49u                 /* approx 98 mV / 50 mOhm */
#define BRUSH_SHORT 99u

typedef struct {
    uint16_t key, pack, ntc, chg, rs1, rs2;
    uint8_t co, do_level, ref_error;
} Sample;
typedef struct {
    uint8_t state, reason, brush, brush_fault, key_stable, key_candidate,
            key_count, key_armed, click, main_oc, brush_oc, brush_clear;
    uint8_t boot_pending, boot_held;
    uint16_t elapsed, brush_delay, charge_qualify, charge_absent, boot_ticks;
    uint16_t charge_ticks, temp_ok_ticks;
} Control;
typedef struct { uint8_t qm1, qs1, charge, duty, latch; } Outputs;

static uint8_t is_running(uint8_t st)
{ return st==STARTING || st==ECO || st==TURBO; }

static uint8_t key_class(uint16_t a)
{
    if(a>=970u) return KEY_UP;
    if(a>=660u && a<=850u) return KEY_SPEED;
    if(a>=490u && a<=620u) return KEY_ON;
    return KEY_BAD;
}

/* Return only new, debounced press edges. A released key is mandatory
 * at initialization and after invalid combinations. */
static uint8_t key_update(Control *c, uint16_t a)
{
    uint8_t v=key_class(a);
    if(v!=c->key_candidate) { c->key_candidate=v; c->key_count=1; }
    else if(c->key_count<KEY_DEBOUNCE) ++c->key_count;
    if(c->key_count<KEY_DEBOUNCE || v==c->key_stable) return KEY_BAD;
    c->key_stable=v;
    if(v==KEY_UP) { c->key_armed=1; return KEY_BAD; }
    if(v==KEY_BAD) { c->key_armed=0; c->click=0; return KEY_BAD; }
    if(c->key_armed) { c->key_armed=0; return v; }
    return KEY_BAD;
}

static void init(Control *c, uint8_t cold_boot)
{
    *c=(Control){0};
    c->state=IDLE;
    c->key_stable=KEY_BAD;
    c->key_candidate=KEY_BAD;
    c->boot_pending=cold_boot;
}
static void enter(Control *c,uint8_t st,uint8_t reason)
{
    c->state=st; c->reason=reason; c->elapsed=0; c->click=0;
    c->charge_qualify=0; c->charge_absent=0; c->temp_ok_ticks=0;
    if(!is_running(st)) {
        c->brush=0; c->brush_fault=0; c->main_oc=0; c->brush_oc=0;
        c->brush_clear=0; c->brush_delay=0;
    }
}

static uint8_t base_fault(const Sample *s)
{
    if(s->ref_error) return F_ADC_REF;
    if(s->co) return F_CO;
    if(s->do_level) return F_DO;
    if(s->ntc<NTC_MIN || s->ntc>NTC_MAX) return F_NTC;
    if(s->pack<PACK_MIN || s->pack>PACK_MAX) return F_PACK;
    return F_NONE;
}
static uint8_t start_fault(const Sample *s)
{
    uint8_t f=base_fault(s);
    if(f) return f;
    if(s->pack<PACK_START_MIN) return F_PACK;
    if(s->rs1>SHUNT_IDLE_MAX || s->rs2>SHUNT_IDLE_MAX) return F_SHUNT_IDLE;
    return F_NONE;
}
static void brush_retry_or_toggle(Control *c)
{
    if(c->brush_fault) {
        if(c->brush_clear>=BRUSH_CLEAR_TICKS) {
            c->brush_fault=0; c->brush=1; c->brush_oc=0;
            c->brush_delay=0; c->reason=F_NONE;
        }
    } else {
        c->brush^=1u; c->brush_oc=0;
        if(c->brush) c->brush_delay=0;
    }
}

/* Pure deterministic state machine; exactly one nominal 5 ms sample/tick. */
static Outputs step(Control *c,const Sample *s)
{
    uint8_t press=key_update(c,s->key), f=base_fault(s);
    Outputs o={0,0,0,0,1};

    /* Accept a single deliberate cold-start press only if ON was held
       from power-up, then released. No held-key start after WDT/MCLR/BOR.
       A fault or charger at any time cancels the gesture. */
    if(c->boot_pending) {
        if(++c->boot_ticks>=BOOT_HOLD_MAX || f ||
           s->chg>CHG_ABSENT || c->state!=IDLE) c->boot_pending=0;
        else if(c->boot_ticks<=KEY_DEBOUNCE && key_class(s->key)!=KEY_ON)
            c->boot_pending=0;
        else if(c->key_stable==KEY_ON) c->boot_held=1;
        else if(c->boot_held && c->key_stable==KEY_UP) {
            c->boot_pending=0; press=KEY_ON;
        } else if(c->boot_ticks>KEY_DEBOUNCE && c->key_stable!=KEY_BAD)
            c->boot_pending=0;
        if(c->boot_pending && c->boot_held &&
           key_class(s->key)!=KEY_ON && key_class(s->key)!=KEY_UP)
            c->boot_pending=0;
    }
    
    /* OFF keeps all power outputs off even if the bench supply keeps MCU alive.
       Latch drops only after release so the start button cannot cause restart. */
    if(c->state==OFF && s->chg<=CHG_ABSENT) {
        if(c->key_stable==KEY_UP) c->elapsed=1;
        o.latch=(uint8_t)(c->elapsed==0);
        return o;
    }
    /* CH+ always excludes the motors, including while paused. All
       non-temperature faults latch CHG_DONE until charger removal.
       Keys are ignored for the entire charger session. */
    if(s->chg>CHG_ABSENT) {
        if(c->state!=CHG_WAIT && c->state!=CHARGING &&
           c->state!=CHG_PAUSE && c->state!=CHG_DONE) {
            uint8_t old=c->state, why=c->reason;
            c->charge_ticks=0;
            enter(c,old==FAULT?CHG_DONE:CHG_WAIT,old==FAULT?why:F_NONE);
        }
        c->charge_absent=0;
        if(c->state==CHG_DONE) return o;
        if(s->chg>CHG_MAX) { enter(c,CHG_DONE,F_CHG_HIGH); return o; }
        /* Always evaluate these checks, even during temperature pause. */
        if(s->ref_error) { enter(c,CHG_DONE,F_ADC_REF); return o; }
        if(s->co) { enter(c,CHG_DONE,F_CO); return o; }
        if(s->do_level) { enter(c,CHG_DONE,F_DO); return o; }
        if(s->ntc<=NTC_SHORT_MAX || s->ntc>=NTC_OPEN_MIN) {
            enter(c,CHG_DONE,F_NTC_SENSOR); return o;
        }
        if(s->pack<PACK_MIN || s->pack>PACK_MAX) {
            enter(c,CHG_DONE,F_PACK); return o;
        }
        if(s->pack>=PACK_CHG_END) { enter(c,CHG_DONE,F_CHG_END); return o; }
        if(s->rs1>SHUNT_IDLE_MAX || s->rs2>SHUNT_IDLE_MAX) {
            enter(c,CHG_DONE,F_SHUNT_IDLE); return o;
        }
        /* Wall-clock session budget includes waiting and cooling.
           Never reset charge_ticks on temperature transitions. */
        if(++c->charge_ticks>=CHG_MAX_TICKS) {
            enter(c,CHG_DONE,F_CHG_TIME); return o;
        }
        if(s->chg<CHG_MIN) {
            if(c->state==CHARGING || c->state==CHG_PAUSE)
                enter(c,CHG_DONE,F_CHG_LOST);
            else c->charge_qualify=0;
            return o;
        }
        if(s->ntc<NTC_CHG_MIN || s->ntc>NTC_CHG_MAX) {
            if(c->state!=CHG_PAUSE) enter(c,CHG_PAUSE,F_NTC);
            c->temp_ok_ticks=0;
            return o;
        }
        if(c->state==CHG_PAUSE) {
            /* Any sample outside the narrower window restarts the
               60-second qualification, not the overall session timer. */
            if(s->ntc<NTC_RESUME_MIN || s->ntc>NTC_RESUME_MAX) {
                c->temp_ok_ticks=0; return o;
            }
            if(++c->temp_ok_ticks<CHG_TEMP_OK_TICKS) return o;
            enter(c,CHARGING,F_NONE);
        } else if(c->state==CHG_WAIT) {
            if(++c->charge_qualify<CHG_QUALIFY) return o;
            enter(c,CHARGING,F_NONE);
        }
        o.charge=1; return o;
    }
    /* On removal of charger never restore a motor command; a fresh key
       press AFTER release is mandatory. */
    if(c->state==CHG_WAIT || c->state==CHARGING ||
       c->state==CHG_PAUSE || c->state==CHG_DONE) {
        if(c->state!=CHG_DONE) enter(c,CHG_DONE,F_CHG_LOST);
        if(++c->charge_absent<CHG_REMOVE_TICKS) return o;
        enter(c,IDLE,F_NONE); c->charge_ticks=0; c->key_armed=0;
        if(c->key_stable==KEY_UP && key_class(s->key)==KEY_UP) c->key_armed=1;
        return o;
    }

    if(c->state==FAULT) {
        if(press==KEY_ON) enter(c,OFF,F_USER_STOP);
        return o;
    }
    if(c->state==IDLE) {
        if(press==KEY_ON) {
            f=start_fault(s);
            if(f) { enter(c,FAULT,f); return o; }
            enter(c,STARTING,F_NONE); c->brush=1; press=KEY_BAD;
            c->brush_fault=0;
        } else return o;
    }

    if(!is_running(c->state)) { enter(c,FAULT,F_SHUNT_IDLE); return o; }
    if(f) { enter(c,FAULT,f); return o; }
    if(press==KEY_ON) { enter(c,OFF,F_USER_STOP); return o; }
    if(s->rs1>=MAIN_SHORT) { enter(c,FAULT,F_MAIN_OC); return o; }
    if(s->rs1>=MAIN_OC) {
        if(++c->main_oc>=OC_TICKS) { enter(c,FAULT,F_MAIN_OC); return o; }
    } else c->main_oc=0;

    o.qm1=1;
    if(c->state==STARTING) {
        if(++c->elapsed<START_TICKS) return o;
        enter(c,ECO,F_NONE);
        c->brush_delay=0;
    }
    /* Double click takes precedence. A single click changes speed after
       the wait window. No extra toggle on release or prolonged hold. */
    if(press==KEY_SPEED) {
        if(c->click) { c->click=0; brush_retry_or_toggle(c); }
        else c->click=DOUBLE_TICKS;
    } else if(c->click && --c->click==0) {
        c->state=(uint8_t)(c->state==ECO?TURBO:ECO);
    }

    if(c->brush_fault) {
        if(s->rs2<=SHUNT_IDLE_MAX) {
            if(c->brush_clear<BRUSH_CLEAR_TICKS) ++c->brush_clear;
        } else c->brush_clear=0;
    }
    /* Sense must be quiet even just before the brush is enabled. */
    if(c->brush && !c->brush_fault) {
        if(c->brush_delay<BRUSH_DELAY) {
            if(s->rs2>SHUNT_IDLE_MAX) {
                c->brush=0; c->brush_fault=1; c->brush_clear=0;
                c->reason=F_BRUSH_OC;
            } else ++c->brush_delay;
        } else {
            if(s->rs2<BRUSH_OC) c->brush_oc=0;
            else if(c->brush_oc<OC_TICKS) ++c->brush_oc;
            if(s->rs2>=BRUSH_SHORT || c->brush_oc>=OC_TICKS) {
                c->brush=0; c->brush_fault=1; c->brush_clear=0;
                c->reason=F_BRUSH_OC;
            } else o.qs1=1;
        }
    }
    o.duty=(uint8_t)(c->state==ECO?50:100);
    return o;
}

#ifndef BMS_HOST_TEST
#include <xc.h>
#pragma config FEXTOSC = OFF
#pragma config RSTOSC = HFINT32
#pragma config CLKOUTEN = OFF
#pragma config CSWEN = OFF
#pragma config FCMEN = OFF
#pragma config MCLRE = ON
#pragma config PWRTE = ON
#pragma config WDTE = ON
#pragma config LPBOREN = OFF
#pragma config BOREN = ON
#pragma config BORV = HIGH
#pragma config PPS1WAY = ON
#pragma config STVREN = ON
#pragma config DEBUG = OFF
#pragma config LVP = ON
#pragma config WRT = OFF
#pragma config CP = OFF
#pragma config CPD = OFF

#define _XTAL_FREQ 32000000UL
#ifndef VDD_MV
#define VDD_MV 5051UL /* last measured VDD; recalibrate later */
#endif

/* Physical pin -> ADC channel select (ADCON0.CHS). */
#define ADC_BUTTON  0x13u /* 7 / RC3 */
#define ADC_PACK    0x0Fu /* 10 / RB7; switched pack sense */
#define ADC_NTC     0x0Eu /* 11 / RB6 */
#define ADC_CHARGER 0x12u /* 14 / RC2 */
#define ADC_RS1     0x11u /* 15 / RC1 */
#define ADC_RS2     0x10u /* 16 / RC0 */

/* All outputs low before changing direction. No internal pull-ups:
 * CO/DO and buttons use the board's own external resistors.
 */
static void gpio_init(void)
{
    INTCON = 0;
    LATA = 0;
    LATB = 0;
    LATC = 0;
    ANSELA = 0;
    ANSELB = 0xC0; /* RB6, RB7 */
    ANSELC = 0x0F; /* RC0, RC1, RC2, RC3 */
    WPUA = 0;
    WPUB = 0;
    WPUC = 0;

    /* RA5/RA4: CO/DO input; RA3: MCLR.
       RA2/RA1/RA0: QS1, EN, QM1 = 0. */
    TRISA = 0x38;
    /* RB7/RB6: ADC. RB5: latch. RB4: TX (initially input). */
    TRISB = 0xD0;
    /* RC7: Q7=0; RC6/5/4: LEDs initially off.
       RC3..0: ADC. */
    TRISC = 0x0F;
    LATBbits.LATB5 = 1; /* latch for bench */
}

static void uart_init(void)
{
    /* PPS reset state is unlocked. Route EUSART1 TX to RB4 pin 13. */
    LATBbits.LATB4 = 1;
    RB4PPS = 0x14;
    RA1PPS = 0x02; /* PWM5; datasheet reg. 13-2 */
    PPSLOCK = 0x55;
    PPSLOCK = 0xAA;
    PPSLOCKbits.PPSLOCKED = 1;
    /* 32 MHz / (4 * (832 + 1)) = 9603.84 baud, +0.04 %. */
    TX1STA = 0x04;        /* BRGH=1, asynchronous, TX off */
    BAUD1CON = 0x08;      /* BRG16=1 */
    SP1BRGH = 0x03;
    SP1BRGL = 0x40;      /* 832 */
    RC1STA = 0x80;       /* SPEN=1, receiver disabled */
    TX1STAbits.TXEN = 1;
    TRISBbits.TRISB4 = 0;
}

static void adc_init(void)
{
    FVRCON = 0x82; /* FVREN, ADC reference 2.048 V */
    ADCON0 = 0;
    ADCON1 = 0xE0; /* right justified, Fosc/64 (2 us), VDD/VSS */
    ADACT = 0;    /* software trigger only */
    ADCON0 = 1;
}

static uint16_t adc_once(void)
{
    __delay_us(100);
    ADCON0 |= 0x02;
    while (ADCON0 & 0x02) { /* watchdog resets if stuck */ }
    return ((uint16_t)ADRESH << 8) | ADRESL;
}

static uint16_t adc_fast(uint8_t channel)
{
    ADCON0 = (uint8_t)((channel * 4u) + 1u);
    (void)adc_once();
    return adc_once();
}


static void sample_read(Sample *s)
{
    s->co=PORTAbits.RA5; s->do_level=PORTAbits.RA4;
    s->ref_error=(uint8_t)((FVRCON & 0x40u)==0);
    ADCON1=0xE3; /* FVR positive reference, ground negative */
    s->rs1=adc_fast(ADC_RS1); s->rs2=adc_fast(ADC_RS2);
    ADCON1=0xE0; /* other channels retain the calibrated VDD reference */
    s->chg=adc_fast(ADC_CHARGER); s->pack=adc_fast(ADC_PACK);
    s->ntc=adc_fast(ADC_NTC); s->key=adc_fast(ADC_BUTTON);
    s->co|=PORTAbits.RA5; s->do_level|=PORTAbits.RA4;
}

/* Timer2: Fosc/4=8 MHz, prescaler 64, PR2=124 -> 1 kHz.
 * PWM5 uses TMR2, 500 duty counts per period.
 * Keep PWM module enabled with zero duty for inactive EN. Up to 1 period
 * of duty update latency; QM1 and QS1 are switched off immediately.
 */
static void pwm_init(void)
{
    T2CON=0;
    PR2=124;
    TMR2=0;
    PWMTMRS=0x05;
    PWM5DCH=0; PWM5DCL=0;
    PWM5CON=0x80;
    T2CON=0x07;
}
static void pwm_set(uint8_t pct)
{
    static uint8_t last=255u;
    uint16_t d;
    if(pct==last) return;
    last=pct; d=(uint16_t)pct*5u;
    PWM5DCH=(uint8_t)(d>>2);
    PWM5DCL=(uint8_t)((d&3u)<<6);
}
/* Timer4: prescale 16, PR4=249, postscale 10 -> 5 ms scan period. */
static void tick_init(void)
{
    T4CON=0; PR4=249; TMR4=0;
    PIR2bits.TMR4IF=0; T4CON=0x4E;
}
static void apply(Outputs o)
{
    /* Hardware break-before-make. Charge and discharge never coexist. */
    if(o.charge) {
        LATAbits.LATA0=0; LATAbits.LATA2=0; pwm_set(0);
        LATCbits.LATC7=1;
    } else {
        LATCbits.LATC7=0;
        if(!o.qm1) {
            LATAbits.LATA0=0; LATAbits.LATA2=0; pwm_set(0);
        } else {
            LATAbits.LATA0=1;
            pwm_set(o.duty);
            LATAbits.LATA2=o.qs1;
        }
    }
    LATBbits.LATB5=o.latch;
}

/* Nonblocking telemetry. No waiting on TX while outputs are active.
 * At most one string per 250 ms; older frames are dropped if necessary.
 */
static char txbuf[192];
static uint8_t txlen,txpos;
static void put(char ch) { if(txlen<sizeof(txbuf)) txbuf[txlen++]=ch; }
static void str(const char *s) { while(*s) put(*s++); }
static void dec(uint32_t n)
{
    char d[10]; uint8_t i=0;
    do { d[i++]=(char)('0'+n%10UL); n/=10UL; } while(n);
    while(i) put(d[--i]);
}
static void csv(uint32_t n) { put(','); dec(n); }
static uint32_t mv(uint16_t a,uint8_t ratio)
{ return ((uint32_t)a*VDD_MV*ratio+511UL)/1023UL; }
static void tx_service(void)
{
    if(txpos<txlen && PIR1bits.TXIF) TX1REG=(uint8_t)txbuf[txpos++];
}
static void report(uint32_t n,const Sample *s,const Control *c,Outputs o)
{
    if(txpos<txlen) return;
    txlen=0; txpos=0;
    dec(n); csv(s->co); csv(s->do_level); csv(s->key);
    csv(s->pack); csv(s->ntc); csv(s->chg); csv(s->rs1); csv(s->rs2);
    csv(mv(s->pack,8)); csv(mv(s->chg,11)); csv(c->state);
    csv(c->reason); csv(o.qm1); csv(o.qs1); csv(o.duty); csv(o.charge);
    csv(c->brush_fault); csv(o.latch);
    csv(c->charge_ticks/200u); csv(c->temp_ok_ticks/200u);
    put('\r'); put('\n');
}
void main(void)
{
    Control c; Sample s; Outputs o={0,0,0,0,1};
    uint8_t div=0; uint32_t seq=0;
    /* PCON0: only POR flag low; other reset flags inactive.
       BOR may be low on real POR, so ignore bit 0 here. */
    uint8_t cold=(uint8_t)((PCON0 & 0xDEu)==0x1Cu);
    PCON0=0x1F;
    gpio_init(); pwm_init(); uart_init(); adc_init(); init(&c,cold);
    apply(o); CLRWDT();
    str("SD_BMS,v0.4.1,BENCH_ONLY,FVR2048_RS\r\n");
    str("seq,CO,DO,key,pack,ntc,chg,rs1,rs2,pack_mV,chg_mV,state,reason,QM1,QS1,PWM_pct,Q7,brush_fault,latch,chg_elapsed_s,temp_ok_s\r\n");
    tick_init();
    for(;;) {
        tx_service();
        if(PIR2bits.TMR4IF) {
            PIR2bits.TMR4IF=0;
            CLRWDT();
            sample_read(&s);
            o=step(&c,&s);
            /* Recheck cell alarms just before applying physical outputs. */
            if((o.qm1 || o.charge) && (PORTAbits.RA5 || PORTAbits.RA4)) {
                enter(&c,o.charge?CHG_DONE:FAULT,PORTAbits.RA5?F_CO:F_DO);
                o=(Outputs){0,0,0,0,1};
            }
            apply(o);
            if(++div>=50u) {
                div=0;
                LATCbits.LATC5^=1;
                report(seq++,&s,&c,o);
            }
        }
        /* WDT is cleared only in scan path; stopped timer -> reset. */
    }
}
#endif /* BMS_HOST_TEST */
