/* Fixed-color WS2812-style GRB frames, 32 MHz PIC16F18346.
 * asm() is used only in XC8 target build. Each instruction is explicit.
 * BANKMASK selects the bank-local SFR operand after BANKSEL. */
#ifndef RGB_WAVE_H
#define RGB_WAVE_H
#define RGB_NOP() asm("nop")
#define RGB_HIGH() asm("bsf " ___mkstr(BANKMASK(LATB)) ",4")
#define RGB_LOW() asm("bcf " ___mkstr(BANKMASK(LATB)) ",4")
#define RGB_BIT0() do { RGB_HIGH(); RGB_NOP(); RGB_NOP(); RGB_LOW(); RGB_NOP(); RGB_NOP(); RGB_NOP(); RGB_NOP(); RGB_NOP(); RGB_NOP(); } while(0)
#define RGB_BIT1() do { RGB_HIGH(); RGB_NOP(); RGB_NOP(); RGB_NOP(); RGB_NOP(); RGB_NOP(); RGB_LOW(); RGB_NOP(); RGB_NOP(); RGB_NOP(); RGB_NOP(); } while(0)
static void rgb_frame_0(void)
{
    asm("BANKSEL (LATB)");
    RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0();
    RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0();
    RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0();
}
static void rgb_frame_1(void)
{
    asm("BANKSEL (LATB)");
    RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0();
    RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT1(); RGB_BIT0(); RGB_BIT1(); RGB_BIT0(); RGB_BIT0();
    RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0();
}
static void rgb_frame_2(void)
{
    asm("BANKSEL (LATB)");
    RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT1(); RGB_BIT1(); RGB_BIT0();
    RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT1(); RGB_BIT0(); RGB_BIT1(); RGB_BIT0(); RGB_BIT0();
    RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0();
}
static void rgb_frame_3(void)
{
    asm("BANKSEL (LATB)");
    RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT1(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0();
    RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT1(); RGB_BIT0(); RGB_BIT1(); RGB_BIT0(); RGB_BIT0();
    RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0();
}
static void rgb_frame_4(void)
{
    asm("BANKSEL (LATB)");
    RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT1(); RGB_BIT0(); RGB_BIT1(); RGB_BIT0(); RGB_BIT0();
    RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0();
    RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0();
}
static void rgb_frame_5(void)
{
    asm("BANKSEL (LATB)");
    RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT1(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0();
    RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0();
    RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT1(); RGB_BIT0(); RGB_BIT1(); RGB_BIT0(); RGB_BIT0();
}
static void rgb_frame_6(void)
{
    asm("BANKSEL (LATB)");
    RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0();
    RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT1(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0();
    RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT1(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0();
}
static void rgb_frame_7(void)
{
    asm("BANKSEL (LATB)");
    RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0();
    RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0();
    RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT1(); RGB_BIT0(); RGB_BIT1(); RGB_BIT0(); RGB_BIT0();
}
static void rgb_send(uint8_t color)
{
    switch(color) {
    case 1: rgb_frame_1(); break;
    case 2: rgb_frame_2(); break;
    case 3: rgb_frame_3(); break;
    case 4: rgb_frame_4(); break;
    case 5: rgb_frame_5(); break;
    case 6: rgb_frame_6(); break;
    case 7: rgb_frame_7(); break;
    default: rgb_frame_0(); break;
    }
}
#endif
