/*
 * Swiss Diamond Nano PIC Auto v2.1 — Nano ATmega328P, 5 V, 16 MHz.
 * PIC16F18346 only. ICSP primitives derived from a-p-prog
 * Copyright (c) 2015 Jaromir Sukuba, MIT; license below.
 * v2.1: optional passive logic monitor A0/A1/A2/A3; ICSP unchanged.
 * New host protocol uses original commands 01..09, and confirmed
 * completion commands 0A (verified flash) / 0B (read-only probe).
 */
#include <Arduino.h>
#include <SoftwareSerial.h>
#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/delay.h>
#include <stdio.h>

#define ISP_PORT  PORTC
#define ISP_DDR   DDRC
#define ISP_PIN   PINC
#define ISP_MCLR  3
#define ISP_DAT   1
#define ISP_CLK   0

#define  ISP_MCLR_1 ISP_PORT |= (1<<ISP_MCLR);
#define  ISP_MCLR_0 ISP_PORT &= ~(1<<ISP_MCLR);
#define  ISP_MCLR_D_I ISP_DDR &= ~(1<<ISP_MCLR);
#define  ISP_MCLR_D_0 ISP_DDR |= (1<<ISP_MCLR);

#define  ISP_DAT_1 ISP_PORT |= (1<<ISP_DAT);
#define  ISP_DAT_0 ISP_PORT &= ~(1<<ISP_DAT);
#define  ISP_DAT_V (ISP_PIN&(1<<ISP_DAT))
#define  ISP_DAT_D_I ISP_DDR &= ~(1<<ISP_DAT);
#define  ISP_DAT_D_0 ISP_DDR |= (1<<ISP_DAT);

#define  ISP_CLK_1 ISP_PORT |= (1<<ISP_CLK);
#define  ISP_CLK_0 ISP_PORT &= ~(1<<ISP_CLK);
#define  ISP_CLK_D_I ISP_DDR &= ~(1<<ISP_CLK);
#define  ISP_CLK_D_0 ISP_DDR |= (1<<ISP_CLK);

#define ISP_CLK_DELAY 1
#define ICSP_MASK (_BV(PC0) | _BV(PC1) | _BV(PC3))
#define WATCH_MASK (ICSP_MASK | _BV(PC2))
static void icsp_release(void);
static void icsp_begin(void);
void isp_read_pgm (unsigned int * data, unsigned char n);
void isp_write_pgm (unsigned int * data, unsigned char n, unsigned char slow);
void isp_send_config (unsigned int data);
void isp_mass_erase (void);
void isp_reset_pointer_16d (void);
void isp_inc_pointer (void);
unsigned int isp_read_16 (void);
unsigned int isp_read_14s (void);
void isp_send (unsigned int data, unsigned char n);
unsigned char enter_progmode (void);

static void icsp_release(void)
{
  DDRC &= (uint8_t)~WATCH_MASK;
  PORTC &= (uint8_t)~WATCH_MASK;
}

static void icsp_begin(void)
{
  // Pull MCLR low before driving PGC/PGD.
  PORTC &= (uint8_t)~_BV(PC3);
  DDRC |= _BV(PC3);
  _delay_us(30);
  PORTC &= (uint8_t)~(_BV(PC0) | _BV(PC1));
  DDRC |= _BV(PC0) | _BV(PC1);
}

void isp_read_pgm (unsigned int * data, unsigned char n)
{
unsigned char i;
//_delay_us(3*ISP_CLK_DELAY);
for (i=0;i<n;i++)  
  {
  isp_send(0x04,6);
  data[i] = isp_read_14s();
  isp_send(0x06,6);
  }
}

void isp_write_pgm (unsigned int * data, unsigned char n, unsigned char slow)
{
unsigned char i;
//_delay_us(3*ISP_CLK_DELAY);
for (i=0;i<n;i++)  
  {
  isp_send(0x02,6);
  isp_send(data[i]<<1,16);  
  if (i!=(n-1))
    isp_send(0x06,6);
  }
isp_send(0x08,6);
if (slow==1)
  _delay_ms(5);
else
  _delay_ms(3);
isp_send(0x06,6);
}

void isp_send_config (unsigned int data)
{
isp_send(0x00,6);
isp_send(data,16);
}

void isp_mass_erase (void)
{
//_delay_ms(10);
//_delay_us(3*ISP_CLK_DELAY);
//isp_send(0x11,6);
isp_send_config(0);
isp_send(0x09,6);
_delay_ms(10);
//isp_send(0x0B,6);
//_delay_ms(10);
}

void isp_reset_pointer_16d (void)
{
//_delay_us(3*ISP_CLK_DELAY);
isp_send(0x1D,6);
isp_send(0x0,8);
isp_send(0x0,8);
isp_send(0x0,8);
}

void isp_inc_pointer (void)
{
//_delay_us(3*ISP_CLK_DELAY);
isp_send(0x06,6);
}

unsigned int isp_read_16 (void)
{
unsigned char i;
unsigned int out;
out = 0;
ISP_DAT_D_I
//_delay_us(3*ISP_CLK_DELAY);
for (i=0;i<16;i++)
  {
  ISP_CLK_1
  _delay_us(ISP_CLK_DELAY);
  ISP_CLK_0
  _delay_us(ISP_CLK_DELAY);
  out = out >> 1;
  if (ISP_DAT_V)
    out = out | 0x8000;
  }
 return out;
}

unsigned int isp_read_14s (void)
{
unsigned int out;
out = isp_read_16();
out = out &0x7FFE;
out = out >> 1;
return out;
}

void isp_send (unsigned int data, unsigned char n)
{
unsigned char i;
ISP_DAT_D_0
//_delay_us(3*ISP_CLK_DELAY);
for (i=0;i<n;i++)
  {
  if (data&0x01)
    {
    ISP_DAT_1
    }
  else
    {
    ISP_DAT_0
    }
  _delay_us(ISP_CLK_DELAY);
  ISP_CLK_1
//  _delay_us(ISP_CLK_DELAY);
  data = data >> 1;
  ISP_CLK_0
  ISP_DAT_0
//  _delay_us(ISP_CLK_DELAY);
  }
}

unsigned char enter_progmode (void)
{
icsp_begin();
ISP_MCLR_0
_delay_us(300);
isp_send(0b01010000,8);
isp_send(0b01001000,8);
isp_send(0b01000011,8);
isp_send(0b01001101,8);

isp_send(0,1);
return 0;
}

// UART monitor and bounded protocol parser.
static SoftwareSerial pic(2, 3);  // D2 RX, D3 unused
static bool monitor = true, active = false, fault = false;
static uint8_t cmd = 0, length = 0, used = 0, phase = 0;
static uint8_t payload[66];
static unsigned int words[32];
static unsigned long lastRx = 0;

// Passive observation only. A2 is spare input, optionally wired to PIC pin 17.
// 250 ms observed window: 0/1 stable samples; ~ means both levels observed.
// This is NOT a frequency/duty meter; SoftwareSerial can mask short edges.
static bool watch = false, atLineBoundary = true;
static uint8_t seenHi = 0, seenLo = 0;
static unsigned long watchStart = 0, lastTarget = 0;

static void resetWatchWindow() {
  seenHi = 0; seenLo = 0; watchStart = millis();
}
static char watchLevel(uint8_t bit) {
  bool hi = (seenHi & bit) != 0, lo = (seenLo & bit) != 0;
  return hi && lo ? '~' : hi ? '1' : lo ? '0' : '?';
}
static void serviceWatch() {
  if (!watch || !monitor || active || fault) return;
  // Never report from PROG or from an unexpected output-mode pin.
  if ((DDRC & WATCH_MASK) || (PORTC & WATCH_MASK)) {
    watch = false; return;
  }
  uint8_t v = PINC & WATCH_MASK;
  seenHi |= v; seenLo |= (uint8_t)(~v) & WATCH_MASK;
  unsigned long now = millis();
  if (now-watchStart < 250UL) return;
  // Do not insert text in the middle of a PIC CSV record. If the PIC stopped
  // mid-line, terminate that partial line only after an idle timeout.
  if (!atLineBoundary && now-lastTarget < 100UL) return;
  char msg[40];
  int n = snprintf(msg,sizeof(msg),"%s#pins,A0=%c,A1=%c,A2=%c,A3=%c\r\n",
                   atLineBoundary ? "" : "\r\n", watchLevel(_BV(PC0)),
                   watchLevel(_BV(PC1)), watchLevel(_BV(PC2)), watchLevel(_BV(PC3)));
  if (n <= 0 || n >= (int)sizeof(msg) || Serial.availableForWrite() < n) return;
  Serial.write((const uint8_t*)msg,(size_t)n);
  atLineBoundary = true;
  resetWatchWindow();
}


static void quietMonitor() {
  watch = false;
  pic.end();
  pinMode(2, INPUT);
  digitalWrite(2, LOW);
  monitor = false;
  digitalWrite(LED_BUILTIN, HIGH);
}

static void startMonitor() {
  // Normal monitor: all four pins high impedance, no internal pull-ups.
  // On a programming failure preserve the original MCLR-low interlock.
  if (!fault && !active) icsp_release();
  else { DDRC &= (uint8_t)~(_BV(PC0)|_BV(PC1)|_BV(PC2));
         PORTC &= (uint8_t)~(_BV(PC0)|_BV(PC1)|_BV(PC2)); }
  watch = false; atLineBoundary = true; lastTarget = millis();
  pic.begin(9600);
  digitalWrite(2, LOW); // no pull-up, no backfeed
  monitor = true;
  digitalWrite(LED_BUILTIN, LOW);
}

static void holdReset() {
  // Leave the potentially incomplete PIC held in reset.
  PORTC &= (uint8_t)~_BV(PC3);
  DDRC |= _BV(PC3);
  DDRC &= (uint8_t)~(_BV(PC0) | _BV(PC1));
  PORTC &= (uint8_t)~(_BV(PC0) | _BV(PC1));
  active = false;
  fault = true;
  phase = 0;
}

static void failFrame() {
  if (active) holdReset();
  phase = 0;
  Serial.write((uint8_t)0xEE);
}

static void releaseTarget() {
  // Release clock/data while MCLR is still low, then release MCLR.
  DDRC &= (uint8_t)~(_BV(PC0) | _BV(PC1));
  PORTC &= (uint8_t)~(_BV(PC0) | _BV(PC1));
  _delay_us(50);
  icsp_release(); // external PIC-side 10k pull-up raises MCLR
  active = false;
  fault = false;
}

static bool validLength(uint8_t c, uint8_t n) {
  switch (c) {
    case 1: case 2: case 4: case 7: case 9:
    case 0x0A: case 0x0B: return n == 0;
    case 5: case 6: return n == 1;
    case 8: return n >= 4 && n <= 66 && (n & 1) == 0;
    default: return false;
  }
}

static void handleFrame() {
  uint8_t c = cmd;
  phase = 0;
  if (c == 1) {
    if (active) { failFrame(); return; }
    // A previous failed session may have held MCLR low. Re-arm entry.
    if (fault) { icsp_release(); delay(2); }
    noInterrupts();
    enter_progmode();
    interrupts();
    active = true;
    Serial.write((uint8_t)0x81);
    return;
  }
  if (c == 2) {
    // Abort: no automatic execution of potentially corrupt firmware.
    if (active) holdReset();
    Serial.write((uint8_t)0x82);
    return;
  }
  if (!active) { failFrame(); return; }
  if (c == 0x0A || c == 0x0B) {
    if (c == 0x0B && fault) { failFrame(); return; }
    // Host explicitly confirms success (0A) or completed read-only probe (0B).
    releaseTarget();
    Serial.write((uint8_t)(0x80 | c));
    Serial.flush(); // binary ACK must precede any text UART traffic
    startMonitor();
    return;
  }
  if ((c == 6 && (payload[0] < 1 || payload[0] > 32)) ||
      (c == 8 && (payload[0] != length-2 || payload[1] > 1))) {
    failFrame(); return;
  }
  noInterrupts();
  switch (c) {
    case 4: isp_send_config(0); break;
    case 5: for (uint8_t i=0; i<payload[0]; i++) isp_inc_pointer(); break;
    case 6: isp_read_pgm(words, payload[0]); break;
    case 7: fault = true; isp_mass_erase(); break;
    case 8:
      fault = true;
      for (uint8_t i=0; i<payload[0]/2; i++)
        words[i] = (unsigned int)payload[2+i*2] |
                   ((unsigned int)payload[3+i*2] << 8);
      isp_write_pgm(words, payload[0]/2, payload[1]); break;
    case 9: isp_reset_pointer_16d(); break;
  }
  interrupts();
  Serial.write((uint8_t)(0x80 | c));
  if (c == 6) {
    for (uint8_t i=0; i<payload[0]; i++) {
      Serial.write((uint8_t)words[i]);
      Serial.write((uint8_t)(words[i] >> 8));
    }
  }
  lastRx = millis();
}

static void manual(uint8_t b) {
  if (b == 'p' || b == 'P') {
    quietMonitor();
    phase = 0;
    Serial.println(F("\r\n[BMS] PROG READY"));
  } else if (b == 'm' || b == 'M') {
    if (!monitor) startMonitor();
    Serial.println(fault ? F("\r\n[BMS] MONITOR - PIC HELD RESET") :
                           F("\r\n[BMS] MONITOR"));
  } else if (b == 't' || b == 'T') {
    if (monitor && !active && !fault) { watch = true; resetWatchWindow(); }
  } else if (b == 'u' || b == 'U') {
    watch = false;
  } else if (b == '?') {
    Serial.println(monitor ? (fault ? F("\r\n[BMS] MONITOR - PIC HELD RESET") :
                                      F("\r\n[BMS] MONITOR")) :
                             (fault ? F("\r\n[BMS] PROG - PIC HELD RESET") :
                                      F("\r\n[BMS] PROG READY")));
  }
}

void setup() {
  icsp_release();
  pinMode(LED_BUILTIN, OUTPUT);
  Serial.begin(57600);
  startMonitor();
}

void loop() {
  if (active && millis()-lastRx > 15000UL) holdReset();
  if (phase && millis()-lastRx > 1000UL) {
    if (active) holdReset();
    phase = 0;
  }
  while (Serial.available()) {
    uint8_t b = (uint8_t)Serial.read();
    lastRx = millis();
    if (phase == 0) {
      if (!active && (b == 'p' || b == 'P' || b == 'm' || b == 'M' || b == '?' ||
          (monitor && (b == 't' || b == 'T' || b == 'u' || b == 'U')))) {
        manual(b);
      } else if (!monitor && ((!active && b == 1) || (active && b >= 1 && b <= 0x0B && b != 3))) {
        cmd = b; phase = 1;
      }
    } else if (phase == 1) {
      length = b; used = 0;
      if (!validLength(cmd, length)) failFrame();
      else if (!length) handleFrame();
      else phase = 2;
    } else {
      payload[used++] = b;
      if (used == length) handleFrame();
    }
  }
  // Forward only in monitor mode; never mix diagnostics with binary ACK/data.
  if (monitor && pic.available() && Serial.availableForWrite() > 0) {
    uint8_t b = (uint8_t)pic.read();
    Serial.write(b);
    atLineBoundary = (b == '\n');
    lastTarget = millis();
  }
  serviceWatch();
}

/*
The MIT License (MIT)

Copyright (c) 2015 Jaromir Sukuba

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/
