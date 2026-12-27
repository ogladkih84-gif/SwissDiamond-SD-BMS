/*
 * Swiss Diamond SD-SVC 002 G, diagnostic firmware v0.1.
 * PIC16F18346-I/SS, XC8. BENCH ONLY, no cells, charger or motor.
 * All power-control outputs inactive, except optional pin 12 latch.
 * No PWM, no charge/discharge logic, no UART commands.
 */
#include <xc.h>
#include <stdint.h>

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
#ifndef BENCH_LATCH
#define BENCH_LATCH 0
#endif
#ifndef VDD_MV
#define VDD_MV 5000UL /* replace with actual measured VDD */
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

void main(void)
{
    uint32_t seq = 0;
    uint16_t key, pack, ntc, charger, rs1, rs2;
    uint8_t co, do_level;
    gpio_init();
    CLRWDT();
    uart_init();
    adc_init();

    uart_text("\r\nSD_BMS_DIAG,v0.1,9600_8N1,BENCH_ONLY\r\n");
    uart_text("latch=");
    uart_u32(BENCH_LATCH);
    uart_text(",VDD_mV=");
    uart_u32(VDD_MV);
    uart_text("\r\n");
    uart_text("seq,p2_CO,p3_DO,p7_key,p10_pack,p11_ntc,p14_chg,p15_rs1,p16_rs2,pack_mV_est,chg_mV_est,ntc_pin_mV,key_pin_mV,rs1_pin_mV,rs2_pin_mV\r\n");

    for (;;) {
        CLRWDT();
        /* Report raw voltage levels, not interpreted protection states. */
        co = PORTAbits.RA5;
        do_level = PORTAbits.RA4;
        key = adc_mean(ADC_BUTTON);
        pack = adc_mean(ADC_PACK);
        ntc = adc_mean(ADC_NTC);
        charger = adc_mean(ADC_CHARGER);
        rs1 = adc_mean(ADC_RS1);
        rs2 = adc_mean(ADC_RS2);

        uart_u32(seq++);
        csv(co); csv(do_level);
        csv(key); csv(pack); csv(ntc); csv(charger); csv(rs1); csv(rs2);
        csv(scaled_mv(pack, 8));     /* 140k + 20k */
        csv(scaled_mv(charger, 11)); /* 100k + 10k */
        csv(scaled_mv(ntc, 1));
        csv(scaled_mv(key, 1));
        csv(scaled_mv(rs1, 1));
        csv(scaled_mv(rs2, 1));
        uart_text("\r\n");

        LATCbits.LATC5 ^= 1; /* green LED communication heartbeat */
        __delay_ms(250);    /* actual interval = delay + ADC + TX */
    }
}
