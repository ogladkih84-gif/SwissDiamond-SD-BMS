/* Swiss Diamond SD-SVC 002 G — v1.3 MONITOR, стендовый профиль PRECHARGE_CWG.
 * PIC16F18346, Fosc=32 MHz. Основа v0.4.2.
 * Зарядка разрешена, штатные защиты сохранены. Аппаратная проверка обязательна.
 * Требуется внешний источник с корректным CC/CV для данной сборки.
 * BMS_BENCH_CHARGE=1 выбирает короткий испытательный таймер 300 с.
 */
#include <stdint.h>

enum { IDLE, STARTING, ECO, TURBO, CHG_WAIT, CHARGING, CHG_DONE, FAULT, OFF, CHG_PAUSE, BOOT_WAIT };
enum { KEY_BAD, KEY_UP, KEY_SPEED, KEY_ON };
enum { F_NONE, F_CO, F_DO, F_PACK, F_NTC, F_MAIN_OC, F_CHG_HIGH,
       F_SHUNT_IDLE, F_RUN_TIME, F_BRUSH_OC, F_CHG_END, F_CHG_TIME,
       F_USER_STOP, F_CHG_LOST, F_ADC_REF, F_NTC_SENSOR, F_BOOT_TIMEOUT,
       F_PRE_TIMEOUT, F_PRE_PROOF, F_PRE_HW };
#ifndef BMS_BENCH_CHARGE
#define BMS_BENCH_CHARGE 0
#endif
#define TICK_MS 5u
#define KEY_DEBOUNCE 6u
#define DOUBLE_TICKS 80u             /* 400 мс */
#define BOOT_OK_TICKS 40u            /* 200 мс стабильных CO=DO=0 и FVR готов */
#define RAMP_STEP_TICKS 4u           /* +/−1 процентный пункт каждые 20 мс */
/* QM1: PWM6 10 кГц, 0,125 мкс на отсчёт. C1 ограничивает импульсы
 * предзаряда; переход к работе только после непрерывной проверки.
 * Расчётная ёмкость нагрузки 700 мкФ; напряжение на ней не измеряется. */
#define PRE_STAGES 8u
#define PRE_STAGE_TICKS 20u          /* 100 мс без срабатываний на ступень */
#define PRE_PROOF_TICKS 10u          /* 50 мс непрерывного открытия под C1 */
#define PRE_MAX_TICKS 600u           /* абсолютный тайм-аут 3 с */
#define PRE_FULL 800u
#define START_TICKS (PRE_STAGES*PRE_STAGE_TICKS+PRE_PROOF_TICKS)
static const uint16_t pre_duty[PRE_STAGES+1u]={4,8,16,32,64,128,256,512,PRE_FULL};
#define BRUSH_DELAY 50u              /* 250 мс после открытия QM1 */
#define BRUSH_CLEAR_TICKS 100u       /* 500 мс нормального тока до ручного повторного запуска */
#define OC_TICKS 20u                 /* 100 мс длительной перегрузки (стенд) */
#define BOOT_HOLD_MAX 600u          /* 3 с: максимум удержания кнопки при включении */
#define CHG_REMOVE_TICKS 100u       /* 500 мс непрерывного отсутствия зарядки */
#if BMS_BENCH_CHARGE
#define CHG_MAX_TICKS 60000UL        /* 300 с: стендовый цикл */
#else
#define CHG_MAX_TICKS 2880000UL      /* 4 ч: общий защитный таймер, включая паузы */
#endif
#define CHG_TEMP_OK_TICKS 12000u     /* 60 с непрерывно в диапазоне возобновления */
#define CHG_QUALIFY 20u              /* 100 мс */
#define PACK_START_MIN 635u          /* около 25,1 В */
#define PACK_MIN 610u                /* около 24,1 В */
#define PACK_MAX 850u                /* около 33,57 В: верхняя граница разряда на стенде */
#define PACK_CHG_END 830u            /* около 32,79 В: прежняя отсечка, не CC/CV */
#define CHG_ABSENT 10u
#define CHG_MIN 420u                 /* около 22,8 В, стенд */
#define CHG_MAX 700u                 /* около 38,0 В, стенд */
#define NTC_MIN 300u                 /* около +48 °С: отключение разряда */
#define NTC_MAX 704u                 /* около +5 °С: нижняя граница разряда */
#define NTC_CHG_MIN 320u             /* около +45,3 °С: верхний предел зарядки */
#define NTC_CHG_MAX 704u             /* около +5 °С: нижний предел зарядки */
#define NTC_RESUME_MIN 405u          /* около +35 °С: возобновление после нагрева */
#define NTC_RESUME_MAX 653u          /* около +10 °С: возобновление после холода */
#define NTC_SHORT_MAX 20u            /* почти 0 В: короткое замыкание датчика */
#define NTC_OPEN_MIN 1000u           /* почти VDD: обрыв датчика */
/* Каналы тока используют опору FVR 2,048 В; пороги по напряжению сохранены. */
#define SHUNT_IDLE_MAX 10u
#define MAIN_OC 44u                  /* около 88 мВ на шунте 5 мОм */
#define MAIN_SHORT 62u
#define BRUSH_OC 49u                 /* около 98 мВ на шунте 50 мОм */
#define BRUSH_SHORT 99u

/* Таблица рассчитана по пяти измеренным точкам: B = 3468 К,
 * R при 25 °С около 9,55 кОм при R18 = 10 кОм.
 * Шаг таблицы 5 °С; выше 52 °С — экстраполяция.
 * За диапазоном 0…60 °С выводим NA, а не недостоверную температуру.
 * Аппаратные защиты используют исходные отсчёты АЦП, не округлённые градусы.
 */
#define TEMP_INVALID (-32767)
static const uint16_t ntc_adc_table[] = {
    752,704,653,602,550,500,451,405,362,322,286,254,225
};

static int16_t ntc_temperature(uint16_t adc)
{
    uint8_t i;
    if(adc>ntc_adc_table[0] || adc<ntc_adc_table[12])
        return TEMP_INVALID;
    for(i=0; i<12u; ++i) {
        uint16_t hi=ntc_adc_table[i], lo=ntc_adc_table[i+1u];
        if(adc<=hi && adc>=lo) {
            uint16_t span=hi-lo;
            return (int16_t)(5u*i + (5u*(hi-adc)+span/2u)/span);
        }
    }
    return TEMP_INVALID;
}

typedef struct {
    uint16_t key, pack, ntc, chg, rs1, rs2;
    uint8_t co, do_level, ref_error, pre_trip, pre_busy, hw_fault;
} Sample;
typedef struct {
    uint8_t state, reason, brush, brush_fault, key_stable, key_candidate,
            key_count, key_armed, click, main_oc, brush_oc, brush_clear;
    uint8_t boot_pending, boot_held, boot_ok, pwm_now, ramp_ticks;
    uint16_t elapsed, brush_delay, charge_qualify, charge_absent, boot_ticks;
    uint32_t charge_ticks;
    uint16_t temp_ok_ticks;
    uint16_t pre_elapsed, pre_hits;
    uint8_t pre_stage, pre_quiet;
} Control;
typedef struct { uint8_t qm1, qs1, charge, duty, latch; uint16_t pre_counts; } Outputs;

static uint8_t is_running(uint8_t st)
{ return st==STARTING || st==ECO || st==TURBO; }

static uint8_t key_class(uint16_t a)
{
    if(a>=970u) return KEY_UP;
    if(a>=660u && a<=850u) return KEY_SPEED;
    if(a>=490u && a<=620u) return KEY_ON;
    return KEY_BAD;
}

/* Только новые нажатия после подавления дребезга. При запуске и после
 * некорректной комбинации обязательно дождаться отпускания кнопки. */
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
    c->state=BOOT_WAIT;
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
        c->pwm_now=0; c->ramp_ticks=0;
    }
}

static uint8_t base_fault(const Sample *s)
{
    if(s->ref_error) return F_ADC_REF;
    if(s->co) return F_CO;
    if(s->do_level) return F_DO;
    if(s->hw_fault) return F_PRE_HW;
    if(s->ntc<=NTC_SHORT_MAX || s->ntc>=NTC_OPEN_MIN) return F_NTC_SENSOR;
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

/* Конечный автомат: один шаг на каждые номинальные 5 мс. */
static Outputs step(Control *c,const Sample *s)
{
    uint8_t press=key_update(c,s->key), f=base_fault(s);
    Outputs o={0,0,0,0,1,0};

    /* При включении CO/DO могут быть высокими до установления питания.
       Выходы строго выключены. Требуется 200 мс подряд нормальных входов.
       Кнопка, отпущенная до готовности, не запоминается как команда пуска.
       На холодном POR допускается удержание ON до готовности, затем
       отпускание в пределах общего окна 3 с. После иных reset — новый клик. */
    if(c->state==BOOT_WAIT) {
        ++c->boot_ticks;
        if(s->chg>CHG_ABSENT || key_class(s->key)!=KEY_ON)
            c->boot_pending=0;
        if(c->boot_pending && c->key_stable==KEY_ON) c->boot_held=1;
        if(s->co || s->do_level || s->ref_error) c->boot_ok=0;
        else if(c->boot_ok<BOOT_OK_TICKS) ++c->boot_ok;
        if(c->boot_ok>=BOOT_OK_TICKS) {
            enter(c,IDLE,F_NONE);
            return o; /* Никаких силовых выходов в этом же шаге. */
        }
        if(c->boot_ticks>=BOOT_HOLD_MAX) {
            c->boot_pending=0;
            uint8_t why=s->ref_error?F_ADC_REF:(s->co?F_CO:(s->do_level?F_DO:F_BOOT_TIMEOUT));
            enter(c,s->chg>CHG_ABSENT?CHG_DONE:FAULT,why);
        }
        return o;
    }

    /* Одно нажатие при холодном включении: кнопка удерживалась с подачи
       питания, затем отпущена. После WDT/MCLR/BOR удержание не запускает
       мотор. Авария или зарядка отменяют запуск. */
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
    
    /* В состоянии OFF силовые выходы выключены, даже если питание МК
       сохраняется. Самоподхват снимается после отпускания кнопки. */
    if(c->state==OFF && s->chg<=CHG_ABSENT) {
        if(c->key_stable==KEY_UP) c->elapsed=1;
        o.latch=(uint8_t)(c->elapsed==0);
        return o;
    }
    /* Наличие CH+ блокирует моторы, включая температурную паузу.
       Остальные аварии фиксируют CHG_DONE до отключения зарядки.
       Кнопки в течение зарядного цикла игнорируются. */
    if(is_running(c->state) && (s->co || s->do_level || s->hw_fault)) {
        enter(c,FAULT,f); return o;
    }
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
        /* Эти проверки выполняются даже во время температурной паузы. */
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
        /* Общий таймер включает ожидание и охлаждение.
           При температурных переходах charge_ticks не обнуляется. */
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
            /* Выход из узкого диапазона обнуляет отсчёт 60 секунд,
               но не общий таймер зарядки. */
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
    /* После снятия зарядки команда мотора не восстанавливается.
       Необходимо новое нажатие после отпускания кнопки. */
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
            enter(c,STARTING,F_NONE); c->pwm_now=0; c->ramp_ticks=0;
            c->pre_elapsed=0; c->pre_hits=0; c->pre_stage=0; c->pre_quiet=0;
            c->brush=1; press=KEY_BAD;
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

    if(c->state==STARTING) {
        if(++c->pre_elapsed>=PRE_MAX_TICKS) {
            enter(c,FAULT,F_PRE_TIMEOUT); return o;
        }
        if(s->pre_trip || s->pre_busy) {
            ++c->pre_hits;
            c->pre_quiet=0;
            if(c->pre_stage==PRE_STAGES) {
                enter(c,FAULT,F_PRE_PROOF); return o;
            }
        } else if(c->pre_elapsed>1u && ++c->pre_quiet>=
                  (c->pre_stage==PRE_STAGES?PRE_PROOF_TICKS:PRE_STAGE_TICKS)) {
            c->pre_quiet=0;
            if(c->pre_stage==PRE_STAGES) {
                enter(c,ECO,F_NONE);
                c->brush_delay=0;
            } else ++c->pre_stage;
        }
        if(c->state==STARTING) {
            o.pre_counts=pre_duty[c->pre_stage];
            return o;
        }
    }
    o.qm1=1;
    /* Двойное нажатие имеет приоритет. Одиночное меняет мощность после
       окна ожидания. Отпускание и удержание не повторяют команду. */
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
    /* Перед включением щётки датчик тока должен показывать норму. */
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
    /* Мягкая рампа заполнения PWM5, частота остаётся 1 кГц.
       При смене цели продолжаем с текущего значения без скачка.
       Все аварии/STOP вернули нулевые выходы до входа сюда. */
    {
        uint8_t target=(uint8_t)(c->state==ECO?50u:100u);
        if(c->pwm_now==target) c->ramp_ticks=0;
        else if(++c->ramp_ticks>=RAMP_STEP_TICKS) {
            c->ramp_ticks=0;
            if(c->pwm_now<target) ++c->pwm_now;
            else --c->pwm_now;
        }
        o.duty=c->pwm_now;
    }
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
#define VDD_MV 5051UL /* последнее измерение VDD для расчёта напряжений */
#endif

/* Соответствие физических выводов каналам АЦП (ADCON0.CHS). */
#define ADC_BUTTON  0x13u /* 7 / RC3 */
#define ADC_PACK    0x0Fu /* 10 / RB7; контроль напряжения сборки через цепь питания */
#define ADC_NTC     0x0Eu /* 11 / RB6 */
#define ADC_CHARGER 0x12u /* 14 / RC2 */
#define ADC_RS1     0x11u /* 15 / RC1 */
#define ADC_RS2     0x10u /* 16 / RC0 */

/* До настройки выходов устанавливаем нули. Внутренние подтяжки отключены:
 * CO/DO и кнопки используют внешние резисторы платы. */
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

    /* RA5/RA4: входы CO/DO; RA3: MCLR.
       RA2/RA1/RA0: выходы QS1, ШИМ, QM1 = 0. */
    TRISA = 0x39; /* QM1 пока вход; внешний R36 удерживает затвор в нуле. */
    IOCAP=0; IOCAN=0; IOCAF=0;
    /* RB7/RB6: АЦП; RB5: самоподхват; RB4: TX (сначала вход). */
    TRISB = 0xD0;
    /* RC7: Q7=0; RC6/5/4: светодиоды изначально выключены.
       RC3..0: АЦП. */
    TRISC = 0x0F;
    LATBbits.LATB5 = 1; /* самоподхват питания для стенда */
}

static void uart_init(void)
{
    /* После сброса PPS разблокирован. Направляем EUSART1 TX на RB4, вывод 13. */
    LATBbits.LATB4 = 1;
    RB4PPS = 0x14;
    RA0PPS = 0x08; /* CWG1A, аппаратное выключение QM1 */
    CLCIN0PPS = 0x05; /* RA5 CO */
    CLCIN1PPS = 0x04; /* RA4 DO */
    RA1PPS = 0x02; /* модуль ШИМ PWM5; регистр 13-2 даташита */
    PPSLOCK = 0x55;
    PPSLOCK = 0xAA;
    PPSLOCKbits.PPSLOCKED = 1;
    /* 32 МГц / (4 * (832 + 1)) = 9603,84 бод, погрешность +0,04 %. */
    TX1STA = 0x04;        /* BRGH=1, асинхронно, передатчик отключён */
    BAUD1CON = 0x08;      /* BRG16=1 */
    SP1BRGH = 0x03;
    SP1BRGL = 0x40;      /* 832 */
    RC1STA = 0x80;       /* SPEN=1, приёмник отключён */
    TX1STAbits.TXEN = 1;
    TRISBbits.TRISB4 = 0;
}

static void adc_init(void)
{
    FVRCON = 0x86; /* также буфер DAC/компаратора 1,024 В */ /* FVREN, опорное напряжение АЦП 2,048 В */
    ADCON0 = 0;
    ADCON1 = 0xE0; /* выравнивание вправо, Fosc/64 (2 мкс), VDD/VSS */
    ADACT = 0;    /* запуск преобразования программно */
    ADCON0 = 1;
}

static uint16_t adc_once(void)
{
    __delay_us(100);
    ADCON0 |= 0x02;
    while (ADCON0 & 0x02) { /* сторожевой таймер сбрасывает МК при зависании */ }
    return ((uint16_t)ADRESH << 8) | ADRESL;
}

static uint16_t adc_fast(uint8_t channel)
{
    ADCON0 = (uint8_t)((channel * 4u) + 1u);
    (void)adc_once();
    return adc_once();
}


static uint8_t gate_mode; /* 0 = выключено, 1 = предзаряд, 2 = работа */
static uint16_t gate_counts;
static uint8_t gate_hw_reason(void)
{
    if(PORTAbits.RA5 || (IOCAF&0x20u)) return F_CO;
    if(PORTAbits.RA4 || (IOCAF&0x10u)) return F_DO;
    if(PIR3bits.CLC2IF) return F_PRE_HW;
    return F_NONE;
}
static void sample_read(Sample *s)
{
    if(!gate_mode) { IOCAF=0; PIR3bits.CLC2IF=0; }
    s->pre_trip=0; s->pre_busy=0; s->hw_fault=0;
    s->co=PORTAbits.RA5; s->do_level=PORTAbits.RA4;
    s->ref_error=(uint8_t)((FVRCON & 0x40u)==0);
    ADCON1=0xE3; /* положительная опора FVR, отрицательная — VSS */
    s->rs1=adc_fast(ADC_RS1); s->rs2=adc_fast(ADC_RS2);
    ADCON1=0xE0; /* остальные каналы используют опору VDD */
    s->chg=adc_fast(ADC_CHARGER); s->pack=adc_fast(ADC_PACK);
    s->ntc=adc_fast(ADC_NTC); s->key=adc_fast(ADC_BUTTON);
    s->co|=PORTAbits.RA5; s->do_level|=PORTAbits.RA4;
    if(gate_mode) {
        s->co|=(uint8_t)((IOCAF&0x20u)!=0);
        s->do_level|=(uint8_t)((IOCAF&0x10u)!=0);
        s->hw_fault=(uint8_t)(PIR3bits.CLC2IF ||
                          (gate_mode==2u && (CWG1AS0&0x80u)));
        if(gate_mode==1u) {
            s->pre_trip=(uint8_t)((CWG1AS0&0x80u)!=0);
            s->pre_busy=(uint8_t)((CMOUT&1u)!=0 || s->rs1>SHUNT_IDLE_MAX);
        }
    }
}

/* Timer2: Fosc/4 = 8 МГц, предделитель 64, PR2=124 -> 1 кГц.
 * PWM5 использует TMR2, 500 отсчётов заполнения за период.
 * При останове ШИМ остаётся включён с нулевым заполнением.
 * Задержка обновления до одного периода; QM1 и QS1 выключаются сразу. */
static void pwm_init(void)
{
    T2CON=0;
    PR2=124;
    TMR2=0;
    PWMTMRS=0x0D; /* PWM5 -> TMR2, PWM6 -> TMR6 */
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
/* Timer4: предделитель 16, PR4=249, постделитель 10 — период опроса 5 мс. */
static void tick_init(void)
{
    T4CON=0; PR4=249; TMR4=0;
    PIR2bits.TMR4IF=0; T4CON=0x4E;
}
/* Аппаратный тракт QM1: PWM6 -> CWG1A; защёлка CWG отключает
 * выход при C1 (предзаряд) или CLC2 (CO/DO на всех этапах).
 * Автоматический перезапуск CWG запрещён (REN=0).
 */
static void gate_set(uint16_t counts)
{
    if(counts==gate_counts) return;
    PWM6DCH=(uint8_t)(counts>>2);
    PWM6DCL=(uint8_t)((counts&3u)<<6);
    gate_counts=counts;
}
static void pre_hw_init(void)
{
    T6CON=0; PR6=199; TMR6=0;
    PWM6DCH=0; PWM6DCL=0; PWM6CON=0x80;
    T6CON=0x05; /* Fosc/4, prescale 4, 10 кГц */
    DACCON0=0x88; DACCON1=2; /* 1,024 * 2/32 = 64 мВ, около 12,8 А */
    CM1CON1=0x29; /* C1+ DAC, C1- RC1 (RS1) */
    CM1CON0=0x94; /* инверсия, быстрый асинхронный компаратор */
    CLC2CON=0;
    CLC2SEL0=0; CLC2SEL1=1; CLC2SEL2=0; CLC2SEL3=0;
    CLC2GLS0=0x0A; CLC2GLS1=0; CLC2GLS2=0; CLC2GLS3=0;
    CLC2POL=0x0E; CLC2CON=0x92; /* OR: CO || DO, latch rising flag */
    IOCAP=0x30; IOCAN=0; IOCAF=0; PIR3bits.CLC2IF=0;
    CWG1CON0=0; CWG1CON1=0;
    CWG1CLKCON=0; CWG1DAT=8; /* PWM6 */
    CWG1DBR=0; CWG1DBF=0; CWG1STR=1; /* A follows input */
    CWG1AS0=0xA8; CWG1AS1=0x0A; /* forced low, shutdown, C1 + CLC2 */
    CWG1CON0=0x80; /* asynchronous steering */
    CWG1AS0=0xA8;
    TRISAbits.TRISA0=0; /* CWG уже удерживает выход низким */
}
static void gate_off(void)
{
    CWG1AS0=0xA8; gate_set(0);
    gate_mode=0;
}
/* Проверка компаратора и маршрута отключения при PWM6=0.
 * Не подтверждает полосу RC-фильтра RS1 или быстродействие силовой части. */
static uint8_t gate_selftest(void)
{
    uint8_t ok;
    CWG1AS1=0x0A;
    if(!(FVRCON&0x40u) || (CMOUT&1u) || gate_hw_reason()) return 0;
    CWG1AS0=0x28;
    if(CWG1AS0&0x80u) return 0;
    CM1CON0=0x84;
    __delay_us(10);
    ok=(uint8_t)((CMOUT&1u) && (CWG1AS0&0x80u));
    CM1CON0=0x94;
    __delay_us(10);
    if(!ok || (CMOUT&1u) || gate_hw_reason()) {
        CWG1AS0=0xA8; return 0;
    }
    /* Проверяем и второй маршрут: инвертированный CLC2 выдаёт единицу
     * при нормальных CO/DO. PWM6 всё ещё имеет заполнение 0. */
    CWG1AS0=0x28;
    if(CWG1AS0&0x80u) return 0;
    CLC2POL=0x8E;
    __delay_us(10);
    ok=(uint8_t)((CWG1AS0&0x80u) && PIR3bits.CLC2IF);
    CLC2POL=0x0E;
    __delay_us(10);
    CWG1AS0=0xA8;
    PIR3bits.CLC2IF=0; /* только искусственный фронт; IOCAF не сбрасываем */
    return (uint8_t)(ok && !(CMOUT&1u) && !gate_hw_reason());
}
static uint8_t apply(Outputs o,const Sample *s)
{
    uint8_t why;
    LATBbits.LATB5=o.latch;
    if(!o.pre_counts && !o.qm1) {
        gate_off(); LATAbits.LATA2=0; pwm_set(0);
        LATCbits.LATC7=o.charge;
        return F_NONE;
    }
    LATCbits.LATC7=0;
    why=gate_hw_reason();
    if(why) return why;
    if(o.pre_counts) {
        pwm_set(0); LATAbits.LATA2=0;
        if(!gate_mode) {
            if(!gate_selftest()) return F_PRE_HW;
            gate_mode=1;
            gate_set(o.pre_counts);
            CWG1AS0=0x28;
        } else {
            if(gate_mode!=1u) return F_PRE_HW;
            /* Не допускаем полного открытия после незамеченного trip. */
            if(o.pre_counts==PRE_FULL && (CWG1AS0&0x80u)) return F_PRE_PROOF;
            gate_set(o.pre_counts);
            /* Повтор только после зарегистрированного импульсного ограничения.
             * Если CO/DO успел измениться, CWG аппаратно остаётся закрытым. */
            if((CWG1AS0&0x80u) && s && s->pre_trip &&
               !(CMOUT&1u) && s->rs1<=SHUNT_IDLE_MAX && !gate_hw_reason())
                CWG1AS0=0x28;
        }
    } else {
        /* Полная проводимость уже подтверждена в течение PRE_PROOF_TICKS.
         * Силовой PWM6 остаётся 100%; C1 только для предзаряда.
         * CO/DO остаются аппаратными источниками shutdown. */
        if(gate_mode==1u) {
            if(gate_counts!=PRE_FULL || (CWG1AS0&0x80u) || (CMOUT&1u))
                return F_PRE_PROOF;
            CWG1AS1=0x08;
            gate_mode=2;
        }
        if(gate_mode!=2u || (CWG1AS0&0x80u)) return F_PRE_HW;
        why=gate_hw_reason();
        if(why) return why;
        pwm_set(o.duty);
        LATAbits.LATA2=o.qs1;
    }
    return gate_hw_reason();
}

/* Неблокирующая телеметрия. Нет ожидания TX при активных выходах.
 * Не более одной строки за 250 мс; при необходимости кадры пропускаются. */
static char txbuf[300];
static uint16_t txlen,txpos;
static uint8_t reset_flags;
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
    {
        int16_t t=ntc_temperature(s->ntc);
        put(',');
        if(t==TEMP_INVALID) str("NA");
        else dec((uint32_t)t);
    }
    csv((uint32_t)c->boot_ok*TICK_MS);
    csv(is_running(c->state)?(c->state==TURBO?100u:50u):0u);
    csv(s->ref_error); csv(reset_flags);
    csv((uint32_t)c->pre_elapsed*TICK_MS); csv(c->pre_stage);
    csv(gate_counts); csv(c->pre_hits); csv(s->pre_trip);
    put('\r'); put('\n');
}
void main(void)
{
    Control c; Sample s; Outputs o={0,0,0,0,1,0};
    uint8_t div=0; uint32_t seq=0;
    /* PCON0: только флаг POR равен нулю, остальные неактивны.
       BOR может быть нулём при POR, поэтому бит 0 не учитываем. */
    uint8_t cold;
    reset_flags=PCON0;
    cold=(uint8_t)((reset_flags & 0xDEu)==0x1Cu);
    PCON0=0x1F;
    gpio_init(); pwm_init(); uart_init(); adc_init(); pre_hw_init(); init(&c,cold);
    (void)apply(o,0); CLRWDT();
    str("SD_BMS,v1.3,MONITOR,PRECHARGE_CWG,FVR2048_RS\r\n");
    str("seq,CO,DO,key,pack,ntc,chg,rs1,rs2,pack_mV,chg_mV,state,reason,QM1,QS1,PWM_pct,Q7,brush_fault,latch,chg_elapsed_s,temp_ok_s,temp_C,boot_ok_ms,PWM_target_pct,ref_err,reset_flags,pre_ms,pre_stage,gate_pwm_ticks,pre_hits,pre_trip\r\n");
    tick_init();
    for(;;) {
        tx_service();
        if(PIR2bits.TMR4IF) {
            PIR2bits.TMR4IF=0;
            CLRWDT();
            sample_read(&s);
            o=step(&c,&s);
            /* Повторная проверка аварий банок перед установкой физических выходов. */
            if((o.qm1 || o.pre_counts || o.duty || o.charge) && (PORTAbits.RA5 || PORTAbits.RA4)) {
                enter(&c,o.charge?CHG_DONE:FAULT,PORTAbits.RA5?F_CO:F_DO);
                o=(Outputs){0,0,0,0,1,0};
            }
            {
                uint8_t why=apply(o,&s);
                if(why) {
                    gate_off(); LATAbits.LATA2=0; pwm_set(0);
                    LATCbits.LATC7=0;
                    enter(&c,FAULT,why);
                    o=(Outputs){0,0,0,0,1,0};
                    (void)apply(o,0);
                }
            }
            if(++div>=50u) {
                div=0;
                LATCbits.LATC5^=1;
                report(seq++,&s,&c,o);
            }
        }
        /* WDT сбрасывается только при опросе; останов таймера вызывает сброс. */
    }
}
#endif /* BMS_HOST_TEST */
