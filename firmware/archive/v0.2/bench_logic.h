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
#define ACTIVE_TICKS 120u

typedef struct {
    uint16_t key, pack, ntc, chg, rs1, rs2;
    uint8_t co, do_level;
} Sample;

typedef struct {
    uint8_t phase, selected, ticks, released;
} Bench;

static uint8_t key_class(uint16_t k)
{
    if (k >= 970u) return KEY_RELEASE;
    if (k >= 660u && k <= 760u) return KEY_SPEED;
    if (k >= 490u && k <= 620u) return KEY_ON;
    return KEY_OTHER;
}

static uint8_t guard_ok(const Sample *s)
{
    return !s->co && !s->do_level &&
        s->pack >= 550u && s->pack <= 800u &&
        s->ntc >= 300u && s->ntc <= 750u &&
        s->chg <= 10u && s->rs1 <= 4u && s->rs2 <= 4u;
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
    uint8_t k=key_class(s->key), ok=guard_ok(s);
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
            uint8_t t=b->ticks;
            bench_lock(b);
            if (t>=SHORT_TICKS) {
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
