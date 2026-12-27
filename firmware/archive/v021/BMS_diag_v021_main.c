/*
 * Swiss Diamond SD-SVC 002 G, diagnostic v0.2.1.
 * PIC16F18346-I/SS, XC8, 32 MHz. BENCH ONLY.
 * No batteries/motor/real charger. Low-current test supply at CH+ only.
 * Q7-only CH+ allowance, other guards unchanged. No automatic charging.
 * Latch asserted; manual, exclusive, time-limited test of four outputs.
 * UART and ADC routines derived from hardware-tested diagnostic v0.1.
 */
#include <xc.h>
#include <stdint.h>

/* BEGIN embedded bench logic */
#ifndef BENCH_LOGIC_H
#define BENCH_LOGIC_H
#include <stdint.h>

/* Raw button ADC ranges established from v0.1 UART logs.
 * All other values are rejected. These are BENCH guards, not BMS limits.
 */
enum { KEY_OTHER=0, KEY_RELEASE=1, KEY_SPEED=2, KEY_ON=3 };
enum { WAIT_RELEASE=0, READY=1, HOLD=2, ACTIVE=3 };
enum { QM1=0, QS1=1, Q7=2, EN=3, OUTPUT_COUNT=4, OUTPUT_OFF=255 };
enum { EV_NONE=0, EV_SELECT=1, EV_START=2, EV_RELEASE=3,
       EV_TIMEOUT=4, EV_GUARD=5, EV_CANCEL=6 };
#define RELEASE_TICKS 8u
#define SHORT_TICKS 4u
#define HOLD_TICKS 140u
#define ACTIVE_TICKS 800u
#define CHG_OFF_MAX 10u
#define CHG_Q7_MAX 190u /* about 10.32 V at measured VDD 5.051 V, divider 11:1 */

typedef struct {
    uint16_t key, pack, ntc, chg, rs1, rs2;
    uint8_t co, do_level;
} Sample;

typedef struct {
    uint8_t phase, selected, released;
    uint16_t ticks;
} Bench;

static uint8_t key_class(uint16_t k)
{
    if (k >= 970u) return KEY_RELEASE;
    if (k >= 660u && k <= 850u) return KEY_SPEED;
    if (k >= 490u && k <= 620u) return KEY_ON;
    return KEY_OTHER;
}

static uint8_t guard_ok(const Sample *s, uint8_t selected)
{
    return selected < OUTPUT_COUNT && !s->co && !s->do_level &&
        s->pack >= 550u && s->pack <= 800u &&
        s->ntc >= 300u && s->ntc <= 750u &&
        s->chg <= (selected == Q7 ? CHG_Q7_MAX : CHG_OFF_MAX) &&
        s->rs1 <= 4u && s->rs2 <= 4u;
}

static void bench_init(Bench *b)
{
    b->phase=WAIT_RELEASE; b->selected=QM1; b->ticks=0; b->released=0;
}

static void bench_lock(Bench *b)
{
    b->phase=WAIT_RELEASE; b->ticks=0; b->released=0;
}

static uint8_t bench_output(const Bench *b)
{
    return b->phase==ACTIVE ? b->selected : OUTPUT_OFF;
}

static uint8_t bench_step(Bench *b, const Sample *s)
{
    uint8_t k=key_class(s->key), ok=guard_ok(s,b->selected);
    switch (b->phase) {
    case WAIT_RELEASE:
        if (k==KEY_RELEASE) {
            if (++b->released >= RELEASE_TICKS) {
                b->phase=READY; b->released=0;
            }
        } else b->released=0;
        break;
    case READY:
        if (k==KEY_SPEED) {
            if (!ok) { bench_lock(b); return EV_GUARD; }
            b->phase=HOLD; b->ticks=1;
        } else if (k!=KEY_RELEASE) { bench_lock(b); return EV_CANCEL; }
        break;
    case HOLD:
        if (!ok) { bench_lock(b); return EV_GUARD; }
        if (k==KEY_RELEASE) {
            uint16_t t=b->ticks;
            bench_lock(b);
            if (t>=SHORT_TICKS) {
                /* Do not leave Q7 selection until CH+ is removed. */
                if (s->chg > CHG_OFF_MAX) return EV_CANCEL;
                b->selected=(uint8_t)((b->selected+1u)%OUTPUT_COUNT);
                return EV_SELECT;
            }
        } else if (k==KEY_SPEED) {
            if (++b->ticks >= HOLD_TICKS) {
                b->phase=ACTIVE; b->ticks=0;
                return EV_START;
            }
        } else { bench_lock(b); return EV_CANCEL; }
        break;
    case ACTIVE:
        if (!ok) { bench_lock(b); return EV_GUARD; }
        if (k!=KEY_SPEED) {
            bench_lock(b);
            return k==KEY_RELEASE ? EV_RELEASE : EV_CANCEL;
        }
        if (++b->ticks >= ACTIVE_TICKS) {
            bench_lock(b); return EV_TIMEOUT;
        }
        break;
    default:
        bench_lock(b); return EV_CANCEL;
    }
    return EV_NONE;
}
#endif
/* END embedded bench logic */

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
#define BENCH_LATCH 1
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
#if BENCH_LATCH
    LATBbits.LATB5 = 1;
#endif
}

static void uart_init(void)
{
    /* PPS reset state is unlocked. Route EUSART1 TX to RB4 pin 13. */
    LATBbits.LATB4 = 1;
    RB4PPS = 0x14;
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

static void uart_putc(char c)
{
    while (!PIR1bits.TXIF) { /* watchdog resets if stuck */ }
    TX1REG = (uint8_t)c;
}

static void uart_text(const char *s)
{
    while (*s) uart_putc(*s++);
}

static void uart_u32(uint32_t n)
{
    char d[10];
    uint8_t count = 0;
    do {
        d[count++] = (char)('0' + n % 10UL);
        n /= 10UL;
    } while (n);
    while (count) uart_putc(d[--count]);
}

static void csv(uint32_t n)
{
    uart_putc(',');
    uart_u32(n);
}

static void adc_init(void)
{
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

static uint16_t adc_mean(uint8_t channel)
{
    uint16_t sum = 0;
    uint8_t i;
    ADCON0 = (uint8_t)((channel * 4u) + 1u);
    (void)adc_once(); /* discard first conversion after mux change */
    for (i = 0; i < 8; ++i) sum += adc_once();
    return (uint16_t)((sum + 4u) / 8u);
}

/* Approximate voltage in millivolts: ADC referenced to measured VDD. */
static uint32_t scaled_mv(uint16_t adc, uint8_t ratio)
{
    return ((uint32_t)adc * VDD_MV * ratio + 511UL) / 1023UL;
}


/* Hardware driver: all test lines LOW before selecting exactly one.
 * Pin 12 latch and heartbeat LED are not changed here.
 */
static void outputs_off(void)
{
    LATAbits.LATA0=0; /* physical 19: QM1 via R35 */
    LATAbits.LATA2=0; /* physical 17: QS1 via R37 */
    LATCbits.LATC7=0; /* physical 9: Q7 */
    LATAbits.LATA1=0; /* physical 18: EN */
}

static void output_on(uint8_t sel)
{
    outputs_off();
    switch (sel) {
    case QM1: LATAbits.LATA0=1; break;
    case QS1: LATAbits.LATA2=1; break;
    case Q7:  LATCbits.LATC7=1; break;
    case EN:  LATAbits.LATA1=1; break;
    default: break;
    }
}

/* Two conversions with 100 us acquisition each; discard the first.
 * No UART waits with a test line high.
 */
static uint16_t adc_fast(uint8_t channel)
{
    ADCON0 = (uint8_t)((channel * 4u) + 1u);
    (void)adc_once();
    return adc_once();
}

static void sample_read(Sample *s, uint8_t average)
{
    s->co=PORTAbits.RA5; s->do_level=PORTAbits.RA4;
    if (average) {
        s->key=adc_mean(ADC_BUTTON);
        s->pack=adc_mean(ADC_PACK);
        s->ntc=adc_mean(ADC_NTC);
        s->chg=adc_mean(ADC_CHARGER);
        s->rs1=adc_mean(ADC_RS1);
        s->rs2=adc_mean(ADC_RS2);
    } else {
        s->key=adc_fast(ADC_BUTTON);
        s->pack=adc_fast(ADC_PACK);
        s->ntc=adc_fast(ADC_NTC);
        s->chg=adc_fast(ADC_CHARGER);
        s->rs1=adc_fast(ADC_RS1);
        s->rs2=adc_fast(ADC_RS2);
    }
    /* Include faults observed at the end of the scan, too. */
    s->co |= PORTAbits.RA5; s->do_level |= PORTAbits.RA4;
}

static void event(uint8_t ev, uint8_t sel)
{
    uart_text("#event,"); uart_u32(ev); csv(sel); uart_text("\r\n");
}

static void report(uint32_t seq, const Sample *s, const Bench *b)
{
    uart_u32(seq); csv(s->co); csv(s->do_level);
    csv(s->key); csv(s->pack); csv(s->ntc); csv(s->chg);
    csv(s->rs1); csv(s->rs2);
    csv(scaled_mv(s->pack,8)); csv(scaled_mv(s->chg,11));
    csv(scaled_mv(s->ntc,1)); csv(scaled_mv(s->key,1));
    csv(scaled_mv(s->rs1,1)); csv(scaled_mv(s->rs2,1));
    csv(b->selected); csv(b->phase); csv(guard_ok(s,b->selected));
    csv(LATAbits.LATA0); csv(LATAbits.LATA2);
    csv(LATCbits.LATC7); csv(LATAbits.LATA1);
    uart_text("\r\n");
}

void main(void)
{
    Bench bench;
    Sample s;
    uint32_t seq=0;
    uint8_t ev, report_tick=0;
    gpio_init();
    outputs_off();
    bench_init(&bench);
    CLRWDT();
    uart_init();
    adc_init();
    uart_text("\r\nSD_BMS_DIAG,v0.2.1,9600_8N1,BENCH_ONLY\r\n");
    uart_text("latch=1,VDD_mV="); uart_u32(VDD_MV); uart_text("\r\n");
    uart_text("#sel:0=QM1/19,1=QS1/17,2=Q7/9,3=EN/18\r\n");
    uart_text("#chg_guard:Q7_max_adc=190,others_max_adc=10\r\n");
    uart_text("#event:1=SELECT,2=ARM,3=RELEASE,4=TIMEOUT,5=GUARD,6=CANCEL\r\n");
    uart_text("seq,p2_CO,p3_DO,p7_key,p10_pack,p11_ntc,p14_chg,p15_rs1,p16_rs2,pack_mV_est,chg_mV_est,ntc_pin_mV,key_pin_mV,rs1_pin_mV,rs2_pin_mV,sel,phase,allow,out19,out17,out9,out18\r\n");
    for (;;) {
        CLRWDT();
        sample_read(&s, 0);
        ev=bench_step(&bench,&s);
        if (ev==EV_START) {
            /* Announce ARM while all outputs are still LOW.
             * Serial transmission may block; repeat interlocks afterwards.
             */
            outputs_off();
            event(ev,bench.selected);
            CLRWDT();
            sample_read(&s,0);
            if (!guard_ok(&s,bench.selected) || PORTAbits.RA5 || PORTAbits.RA4) {
                bench_lock(&bench); ev=EV_GUARD;
            } else if (key_class(s.key)!=KEY_SPEED) {
                bench_lock(&bench); ev=EV_CANCEL;
            } else {
                output_on(bench_output(&bench)); ev=EV_NONE;
            }
        }
        if (bench_output(&bench)==OUTPUT_OFF) {
            outputs_off(); /* OFF before any blocking UART work */
            if (ev!=EV_NONE) event(ev,bench.selected);
            if (++report_tick>=20u) {
                report_tick=0;
                sample_read(&s,1);
                report(seq++,&s,&bench);
                LATCbits.LATC5 ^= 1;
            }
        }
        /* While ACTIVE only bounded ADC scans, GPIO and this delay execute.
         * No blocking printing; timeout is sample ticks, not wall-clock timer.
         */
        __delay_ms(10);
    }
}
