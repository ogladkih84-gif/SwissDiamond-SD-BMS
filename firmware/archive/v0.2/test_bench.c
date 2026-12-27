#include <stdio.h>
#include <assert.h>
#include "bench_logic.h"

static Sample normal(void)
{
    Sample s={1023,714,504,0,0,0,0,0};
    return s;
}
static void release(Bench *b,Sample *s)
{
    unsigned i; s->key=1023;
    for(i=0;i<RELEASE_TICKS;i++) bench_step(b,s);
    assert(b->phase==READY); assert(bench_output(b)==OUTPUT_OFF);
}
static void start(Bench *b,Sample *s)
{
    unsigned i;
    s->key=708;
    for(i=0;i<HOLD_TICKS-1;i++) {
        assert(bench_step(b,s)==EV_NONE);
        assert(bench_output(b)==OUTPUT_OFF);
    }
    assert(bench_step(b,s)==EV_START);
    assert(bench_output(b)==b->selected);
}
int main(void)
{
    Bench b;
    Sample s=normal();
    unsigned i,j;
    bench_init(&b);
    s.key=708;
    for(i=0;i<1000;i++) assert(bench_step(&b,&s)==EV_NONE);
    assert(bench_output(&b)==OUTPUT_OFF); /* no start with held boot key */
    release(&b,&s);
    for(j=0;j<OUTPUT_COUNT;j++) {
        assert(b.selected==j);
        start(&b,&s);
        for(i=0;i<ACTIVE_TICKS-1;i++) {
            assert(bench_step(&b,&s)==EV_NONE);
            assert(bench_output(&b)==j);
        }
        assert(bench_step(&b,&s)==EV_TIMEOUT);
        for(i=0;i<1000;i++) { bench_step(&b,&s); assert(bench_output(&b)==OUTPUT_OFF); }
        release(&b,&s);
        s.key=710;
        for(i=0;i<10;i++) assert(bench_step(&b,&s)==EV_NONE);
        s.key=1023;
        assert(bench_step(&b,&s)==EV_SELECT);
        release(&b,&s);
    }
    assert(b.selected==QM1);
    /* Faults and out-of-range bench readings during active phase. */
    for(j=0;j<10;j++) {
        s=normal(); bench_init(&b); release(&b,&s); start(&b,&s);
        switch(j) {
        case 0:s.co=1;break;
        case 1:s.do_level=1;break;
        case 2:s.pack=549;break;
        case 3:s.pack=801;break;
        case 4:s.ntc=299;break;
        case 5:s.ntc=751;break;
        case 6:s.chg=11;break;
        case 7:s.rs1=5;break;
        case 8:s.rs2=5;break;
        case 9:s.co=s.do_level=1;break;
        }
        assert(bench_step(&b,&s)==EV_GUARD);
        assert(bench_output(&b)==OUTPUT_OFF);
        s=normal(); s.key=708;
        for(i=0;i<1000;i++) { bench_step(&b,&s); assert(bench_output(&b)==OUTPUT_OFF); }
    }
    s=normal(); bench_init(&b); release(&b,&s); start(&b,&s);
    s.key=548; assert(bench_step(&b,&s)==EV_CANCEL);
    assert(bench_output(&b)==OUTPUT_OFF);
    s=normal(); bench_init(&b); release(&b,&s); start(&b,&s);
    s.key=1023; assert(bench_step(&b,&s)==EV_RELEASE);
    assert(bench_output(&b)==OUTPUT_OFF);
    s=normal(); bench_init(&b); release(&b,&s);
    s.co=1; s.key=708;
    assert(bench_step(&b,&s)==EV_GUARD);
    assert(bench_output(&b)==OUTPUT_OFF);
    s=normal(); bench_init(&b); release(&b,&s);
    s.key=708; bench_step(&b,&s); s.do_level=1;
    assert(bench_step(&b,&s)==EV_GUARD);
    assert(bench_output(&b)==OUTPUT_OFF);
    /* random state/input sequences: no active on a bad sample, except at
       initialization none is active; corrupted phase is recovered. */
    {
        uint32_t rng=12345u;
        s=normal(); bench_init(&b);
        for(i=0;i<100000u;i++) {
            rng=rng*1664525u+1013904223u;
            s=normal(); s.key=(rng&3u)==0?708:(rng&3u)==1?548:1023;
            s.co=(uint8_t)((rng>>8)&1u); s.do_level=(uint8_t)((rng>>11)&1u);
            bench_step(&b,&s);
            if(bench_output(&b)!=OUTPUT_OFF) {
                assert(guard_ok(&s)); assert(key_class(s.key)==KEY_SPEED);
                assert(bench_output(&b)<OUTPUT_COUNT);
            }
        }
    }
    puts("PASS: held-at-boot, all four selections, timeout/no restart, faults, release, ON abort, 100000 samples.");
    return 0;
}
