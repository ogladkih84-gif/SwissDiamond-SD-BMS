/* Swiss Diamond SD-SVC 002 G — v1.2.4 RGB BRIGHTNESS MONITOR, база v1.2.3; RC6 RGB, RC4 low-battery LED.
 * PIC16F18346, Fosc=32 MHz. Основа v0.4.2.
 * Зарядка разрешена, штатные защиты сохранены. Аппаратная проверка обязательна.
 * Требуется внешний источник с корректным CC/CV для данной сборки.
 * BMS_BENCH_CHARGE=1 выбирает короткий испытательный таймер 300 с.
 */
#include <stdint.h>

enum { IDLE, STARTING, ECO, TURBO, CHG_WAIT, CHARGING, CHG_DONE, FAULT, OFF, CHG_PAUSE, BOOT_WAIT, RGB_SETUP };
enum { KEY_BAD, KEY_UP, KEY_SPEED, KEY_ON };
enum { F_NONE, F_CO, F_DO, F_PACK, F_NTC, F_MAIN_OC, F_CHG_HIGH,
       F_SHUNT_IDLE, F_RUN_TIME, F_BRUSH_OC, F_CHG_END, F_CHG_TIME,
       F_USER_STOP, F_CHG_LOST, F_ADC_REF, F_NTC_SENSOR, F_BOOT_TIMEOUT };
#ifndef BMS_BENCH_CHARGE
#define BMS_BENCH_CHARGE 0
#endif
#define TICK_MS 5u
#define KEY_DEBOUNCE 6u
#define DOUBLE_TICKS 80u             /* 400 мс */
#define BOOT_OK_TICKS 40u            /* 200 мс стабильных CO=DO=0 и FVR готов */
#define RAMP_STEP_TICKS 4u           /* +/−1 процентный пункт каждые 20 мс */
#define START_TICKS 30u              /* 150 мс: ШИМ перед QM1 */
#define START_PWM_PCT 1u             /* начальное заполнение ШИМ до QM1 */
#define BRUSH_DELAY 50u              /* 250 мс после открытия QM1 */
#define BRUSH_CLEAR_TICKS 100u       /* 500 мс нормального тока до ручного повторного запуска */
#define OC_TICKS 20u                 /* 100 мс длительной перегрузки (стенд) */
#define BOOT_HOLD_MAX 600u          /* 3 с: максимум удержания кнопки при включении */
#define RGB_HOLD_TICKS 800u         /* 4 с от холодного включения */
#define RGB_REPEAT_TICKS 200u       /* 1 с на следующую ступень удержания */
#define RGB_PREVIEW_TICKS 200u      /* 1 с после отпускания до OFF */
#define RGB_BRIGHT_MAX 3u
#define RGB_BRIGHT_DEFAULT 1u       /* 20, 80, 128, 255; default 80 */
#define RGB_EE_TAG 0xA0u            /* EEPROM 0: A0..A3, прочее = default */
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
    uint8_t co, do_level, ref_error;
} Sample;
typedef struct {
    uint8_t state, reason, brush, brush_fault, key_stable, key_candidate,
            key_count, key_armed, click, main_oc, brush_oc, brush_clear;
    uint8_t boot_pending, boot_held, boot_ok, pwm_now, ramp_ticks, power_idx;
    uint16_t elapsed, brush_delay, charge_qualify, charge_absent, boot_ticks;
    uint32_t charge_ticks;
    uint16_t temp_ok_ticks;
    uint8_t rgb_brightness, rgb_setup_key, rgb_changed, rgb_save, rgb_hold_broken, rgb_original;
    uint16_t rgb_setup_ticks;
} Control;
typedef struct { uint8_t qm1, qs1, charge, duty, latch; } Outputs;

static uint8_t is_running(uint8_t st)
{ return st==STARTING || st==ECO || st==TURBO; }

/* Сохраняем числовые коды состояний и формат CSV: ECO=40/60/80,
 * TURBO=100. Точную ступень показывает PWM_target_pct. */
static uint8_t power_target(const Control *c)
{
    return is_running(c->state)?(uint8_t)(40u+20u*c->power_idx):0u;
}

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
    c->rgb_brightness=RGB_BRIGHT_DEFAULT;
}
static void enter(Control *c,uint8_t st,uint8_t reason)
{
    if(c->state==RGB_SETUP && st!=RGB_SETUP && c->rgb_changed) {
        c->rgb_brightness=c->rgb_original;
        c->rgb_changed=0;
    }
    c->state=st; c->reason=reason; c->elapsed=0; c->click=0;
    c->charge_qualify=0; c->charge_absent=0; c->temp_ok_ticks=0;
    if(!is_running(st)) {
        c->brush=0; c->brush_fault=0; c->main_oc=0; c->brush_oc=0;
        c->brush_clear=0; c->brush_delay=0;
        c->pwm_now=0; c->ramp_ticks=0; c->power_idx=0;
    }
}

static uint8_t base_fault(const Sample *s)
{
    if(s->ref_error) return F_ADC_REF;
    if(s->co) return F_CO;
    if(s->do_level) return F_DO;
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

/* Индекс яркости ограничен; EEPROM записывается только при отпускании. */
static uint8_t brightness_decode(uint8_t v)
{
    return (v>=RGB_EE_TAG && v<=RGB_EE_TAG+RGB_BRIGHT_MAX)?
        (uint8_t)(v-RGB_EE_TAG):RGB_BRIGHT_DEFAULT;
}
static void brightness_adjust(Control *c)
{
    uint8_t before=c->rgb_brightness;
    if(c->rgb_setup_key==KEY_ON && before<RGB_BRIGHT_MAX) ++c->rgb_brightness;
    if(c->rgb_setup_key==KEY_SPEED && before>0u) --c->rgb_brightness;
    if(before!=c->rgb_brightness) c->rgb_changed=1;
}
/* Конечный автомат: один шаг на каждые номинальные 5 мс. */
static Outputs step(Control *c,const Sample *s)
{
    uint8_t press=key_update(c,s->key), f=base_fault(s);
    Outputs o={0,0,0,0,1};

    /* При включении CO/DO могут быть высокими до установления питания.
       Выходы строго выключены. Требуется 200 мс подряд нормальных входов.
       Кнопка, отпущенная до готовности, не запоминается как команда пуска.
       На холодном POR допускается удержание ON до готовности, затем
       отпускание в пределах общего окна 3 с. После иных reset — новый клик. */
    if(c->state==BOOT_WAIT) {
        ++c->boot_ticks;
        if(c->boot_pending) {
            uint8_t raw=key_class(s->key);
            if(c->boot_ticks==1u) c->boot_held=raw;
            if(s->chg>CHG_ABSENT ||
               (c->boot_held!=KEY_ON && c->boot_held!=KEY_SPEED) ||
               raw!=c->boot_held) c->boot_pending=0;
        }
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

    /* Холодное включение: короткий ON как прежде запускает при отпускании
       до 3 с. Непрерывное удержание 4 с -- настройка, не команда мотора.
       После WDT/MCLR/BOR этот путь недоступен. */
    if(c->boot_pending) {
        uint8_t raw=key_class(s->key);
        uint8_t held=c->boot_held;
        if(c->boot_ticks<RGB_HOLD_TICKS) ++c->boot_ticks;
        if(raw!=held) c->rgb_hold_broken=1;
        if(f || s->chg>CHG_ABSENT || c->state!=IDLE ||
           (raw!=held && raw!=KEY_UP)) c->boot_pending=0;
        else if(raw==held && c->key_stable==held && !c->rgb_hold_broken &&
                c->boot_ticks>=RGB_HOLD_TICKS) {
            c->boot_pending=0;
            enter(c,RGB_SETUP,F_NONE);
            c->rgb_setup_key=held;
            c->rgb_setup_ticks=0;
            c->rgb_changed=0;
            c->rgb_original=c->rgb_brightness;
            brightness_adjust(c);
            return o;
        } else if(raw==KEY_UP && c->key_stable==KEY_UP) {
            c->boot_pending=0;
            if(held==KEY_ON && c->boot_ticks<BOOT_HOLD_MAX) press=KEY_ON;
            else if(held==KEY_SPEED) { enter(c,OFF,F_NONE); return o; }
        }
        /* Запрещаем любые команды при незавершённом холодном удержании. */
        if(c->boot_pending) return o;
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
       После 500 мс отсутствия CH+ переходим в OFF, а не IDLE.
       Этот шаг оставляет latch=1: RGB погаснет, затем обычная ветка
       OFF снимет самоподхват после отпускания кнопки. */
    if(c->state==CHG_WAIT || c->state==CHARGING ||
       c->state==CHG_PAUSE || c->state==CHG_DONE) {
        if(c->state!=CHG_DONE) enter(c,CHG_DONE,F_CHG_LOST);
        if(++c->charge_absent<CHG_REMOVE_TICKS) return o;
        enter(c,OFF,c->reason); c->charge_ticks=0; c->key_armed=0;
        c->boot_pending=0;
        return o;
    }

    /* Локальная настройка, только без зарядки (ветка CH+ выше).
       Ни один силовой выход здесь не разрешается. */
    if(c->state==RGB_SETUP) {
        uint8_t raw=key_class(s->key);
        if(f) { enter(c,FAULT,f); return o; }
        if(c->rgb_setup_key==KEY_UP) {
            if(++c->rgb_setup_ticks>=RGB_PREVIEW_TICKS) enter(c,OFF,F_NONE);
        } else if(raw==KEY_UP && c->key_stable==KEY_UP) {
            c->rgb_setup_key=KEY_UP;
            c->rgb_setup_ticks=0;
            c->rgb_save=c->rgb_changed;
            c->rgb_changed=0;
        } else if(raw==c->rgb_setup_key && c->key_stable==raw) {
            if(++c->rgb_setup_ticks>=RGB_REPEAT_TICKS) {
                c->rgb_setup_ticks=0;
                brightness_adjust(c);
            }
        } else {
            c->rgb_setup_ticks=0;
            if(c->key_stable!=c->rgb_setup_key && c->key_stable!=KEY_UP) {
                enter(c,OFF,F_NONE);
            }
        }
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
            enter(c,STARTING,F_NONE); c->power_idx=0; c->pwm_now=START_PWM_PCT; c->ramp_ticks=0;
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
        /* На первом шаге PWM уже ненулевой, QM1 и QS1 выключены.
           30 полных межшаговых интервалов (150 мс) до QM1.
           Защиты выше выполняются на каждом шаге, без блокирующей задержки. */
        if(c->elapsed++<START_TICKS) {
            o.duty=c->pwm_now;
            return o;
        }
        enter(c,ECO,F_NONE);
        c->brush_delay=0;
    }
    o.qm1=1;
    /* Двойное нажатие имеет приоритет. Одиночное меняет мощность после
       окна ожидания. Отпускание и удержание не повторяют команду. */
    if(press==KEY_SPEED) {
        if(c->click) { c->click=0; brush_retry_or_toggle(c); }
        else c->click=DOUBLE_TICKS;
    } else if(c->click && --c->click==0) {
        if(++c->power_idx>=4u) c->power_idx=0;
        c->state=(uint8_t)(c->power_idx==3u?TURBO:ECO);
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
        uint8_t target=power_target(c);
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

/* RGB показывает ориентировочный уровень напряжения, не измеренный SOC.
 * Уровни: 810=32,0 В; 770=30,4 В; 730=28,8 В; 669=26,4 В.
 * Инициализация при первом замере, затем IIR 1/8 каждые 250 мс.
 * Гистерезис 8 отсчётов (~0,32 В); индикация не влияет на защиту. */
enum { RGB_OFF, RGB_RED, RGB_ORANGE, RGB_YELLOW, RGB_GREEN,
       RGB_CYAN, RGB_MAGENTA, RGB_BLUE };
static const uint16_t rgb_thresholds[4]={669u,730u,770u,810u};
typedef struct { uint16_t filtered8, phase; uint8_t level, ready, div; } Indicator;
static uint8_t indicator_step(Indicator *i,const Sample *s,const Control *c,Outputs o)
{
    if(!i->ready) {
        i->filtered8=(uint16_t)(s->pack*8u);
        i->level=0;
        while(i->level<4u && s->pack>=rgb_thresholds[i->level]) ++i->level;
        i->ready=1;
    } else if(++i->div>=50u) {
        uint16_t a;
        i->div=0;
        i->filtered8=(uint16_t)(i->filtered8-i->filtered8/8u+s->pack);
        a=i->filtered8/8u;
        while(i->level<4u && a>=rgb_thresholds[i->level]+8u) ++i->level;
        while(i->level>0u && a+8u<rgb_thresholds[i->level-1u]) --i->level;
    }
    if(++i->phase>=200u) i->phase=0;
    if(!o.latch || c->state==OFF || c->state==BOOT_WAIT) return RGB_OFF;
    if(c->state==RGB_SETUP) return (uint8_t)(RGB_RED+i->level);
    if(c->state==FAULT || c->brush_fault ||
       (c->state==CHG_DONE && c->reason!=F_CHG_END))
        return (i->phase<25u || (i->phase>=50u && i->phase<75u))?RGB_MAGENTA:RGB_OFF;
    if(c->state==CHG_PAUSE) return i->phase<100u?RGB_BLUE:RGB_OFF;
    if(c->state==CHG_DONE && c->reason==F_CHG_END) return RGB_CYAN;
    if(c->state==CHG_WAIT || c->state==CHARGING)
        return i->phase<100u?(uint8_t)(RGB_RED+i->level):RGB_OFF;
    if(i->level==0u) return i->phase<100u?RGB_RED:RGB_OFF;
    return (uint8_t)(RGB_RED+i->level);
}

/* Штатная красная секция LD1 (RC4) — предупреждение о низком уровне,
 * тот же фильтр/гистерезис RGB, без изменения порогов защиты.
 * В режимах зарядки, OFF, BOOT_WAIT и при прочих авариях выключена. */
static uint8_t red_led_step(const Indicator *i,const Sample *s,const Control *c,Outputs o)
{
    if(!o.latch || !i->ready || s->chg>CHG_ABSENT) return 0;
    if(c->state==FAULT && c->reason==F_PACK &&
       (s->pack<PACK_START_MIN || (i->level==0u && s->pack<=PACK_MAX)))
        return (uint8_t)(i->phase<100u);
    if(c->state==IDLE || is_running(c->state))
        return (uint8_t)(i->level==0u);
    return 0;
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
    TRISA = 0x38;
    /* RB7/RB6: АЦП; RB5: самоподхват; RB4: TX (сначала вход). */
    TRISB = 0xD0;
    /* RC7: Q7=0; RC6 (8) DIN RGB; RC5 (5) зелёный; RC4 (6) красный LD1. Все изначально выключены.
       RC3..0: АЦП. */
    TRISC = 0x0F;
    LATBbits.LATB5 = 1; /* самоподхват питания для стенда */
}

static void uart_init(void)
{
    /* После сброса PPS разблокирован. Направляем EUSART1 TX на RB4, вывод 13. */
    LATBbits.LATB4 = 1;
    RB4PPS = 0x14;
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
    FVRCON = 0x82; /* FVREN, опорное напряжение АЦП 2,048 В */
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


static void sample_read(Sample *s)
{
    s->co=PORTAbits.RA5; s->do_level=PORTAbits.RA4;
    s->ref_error=(uint8_t)((FVRCON & 0x40u)==0);
    ADCON1=0xE3; /* положительная опора FVR, отрицательная — VSS */
    s->rs1=adc_fast(ADC_RS1); s->rs2=adc_fast(ADC_RS2);
    ADCON1=0xE0; /* остальные каналы используют опору VDD */
    s->chg=adc_fast(ADC_CHARGER); s->pack=adc_fast(ADC_PACK);
    s->ntc=adc_fast(ADC_NTC); s->key=adc_fast(ADC_BUTTON);
    s->co|=PORTAbits.RA5; s->do_level|=PORTAbits.RA4;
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
/* Timer4: предделитель 16, PR4=249, постделитель 10 — период опроса 5 мс. */
static void tick_init(void)
{
    T4CON=0; PR4=249; TMR4=0;
    PIR2bits.TMR4IF=0; T4CON=0x4E;
}
static void apply(Outputs o)
{
    /* Сначала отключаем прежние выходы: заряд и разряд взаимоисключающие. */
    if(o.charge) {
        LATAbits.LATA0=0; LATAbits.LATA2=0; pwm_set(0);
        LATCbits.LATC7=1;
    } else {
        LATCbits.LATC7=0;
        if(!o.qm1) {
            LATAbits.LATA0=0; LATAbits.LATA2=0;
            /* Ненулевое o.duty при QM1=0 допускается только в STARTING. */
            pwm_set(o.duty);
        } else {
            LATAbits.LATA0=1;
            pwm_set(o.duty);
            LATAbits.LATA2=o.qs1;
        }
    }
    LATBbits.LATB5=o.latch;
}

/* RC6 (pin 8) is a dedicated LED data pin. UART stays on RB4.
 * One 24-bit frame = 30 us at 32 MHz. Reset-low is provided naturally
 * by idle until the next 5ms sample; no delay or UART/PPS switching.
 * The following fixed frames use 10 instruction cycles per bit.
 */
/* Fixed-color SK6812-style GRB frames, RC6/pin 8, 32 MHz PIC16F18346.
 * asm() is used only in XC8 target build. Each instruction is explicit.
 * BANKMASK selects the bank-local SFR operand after BANKSEL. */
#ifndef RGB_WAVE_H
#define RGB_WAVE_H
#define RGB_NOP() asm("nop")
#define RGB_HIGH() asm("bsf " ___mkstr(BANKMASK(LATC)) ",6")
#define RGB_LOW() asm("bcf " ___mkstr(BANKMASK(LATC)) ",6")
#define RGB_BIT0() do { RGB_HIGH(); RGB_NOP(); RGB_NOP(); RGB_LOW(); RGB_NOP(); RGB_NOP(); RGB_NOP(); RGB_NOP(); RGB_NOP(); RGB_NOP(); } while(0)
#define RGB_BIT1() do { RGB_HIGH(); RGB_NOP(); RGB_NOP(); RGB_NOP(); RGB_NOP(); RGB_NOP(); RGB_NOP(); RGB_LOW(); RGB_NOP(); RGB_NOP(); } while(0)
/* Каждый байт развёрнут в 8 фиксированных битов без ветвлений. */
#define RGB_BYTE_0() RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0();
#define RGB_BYTE_6() RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT1(); RGB_BIT1(); RGB_BIT0();
#define RGB_BYTE_16() RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT1(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0();
#define RGB_BYTE_20() RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT1(); RGB_BIT0(); RGB_BIT1(); RGB_BIT0(); RGB_BIT0();
#define RGB_BYTE_24() RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT1(); RGB_BIT1(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0();
#define RGB_BYTE_38() RGB_BIT0(); RGB_BIT0(); RGB_BIT1(); RGB_BIT0(); RGB_BIT0(); RGB_BIT1(); RGB_BIT1(); RGB_BIT0();
#define RGB_BYTE_64() RGB_BIT0(); RGB_BIT1(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0();
#define RGB_BYTE_77() RGB_BIT0(); RGB_BIT1(); RGB_BIT0(); RGB_BIT0(); RGB_BIT1(); RGB_BIT1(); RGB_BIT0(); RGB_BIT1();
#define RGB_BYTE_80() RGB_BIT0(); RGB_BIT1(); RGB_BIT0(); RGB_BIT1(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0();
#define RGB_BYTE_102() RGB_BIT0(); RGB_BIT1(); RGB_BIT1(); RGB_BIT0(); RGB_BIT0(); RGB_BIT1(); RGB_BIT1(); RGB_BIT0();
#define RGB_BYTE_128() RGB_BIT1(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0(); RGB_BIT0();
#define RGB_BYTE_204() RGB_BIT1(); RGB_BIT1(); RGB_BIT0(); RGB_BIT0(); RGB_BIT1(); RGB_BIT1(); RGB_BIT0(); RGB_BIT0();
#define RGB_BYTE_255() RGB_BIT1(); RGB_BIT1(); RGB_BIT1(); RGB_BIT1(); RGB_BIT1(); RGB_BIT1(); RGB_BIT1(); RGB_BIT1();
static void rgb_frame_0(void)
{
    asm("movf BSR,w");
    asm("BANKSEL (LATC)");
    RGB_BYTE_0();
    RGB_BYTE_0();
    RGB_BYTE_0();
    asm("movwf BSR");
}
static void rgb_frame_0_1(void)
{
    asm("movf BSR,w");
    asm("BANKSEL (LATC)");
    RGB_BYTE_0();
    RGB_BYTE_20();
    RGB_BYTE_0();
    asm("movwf BSR");
}
static void rgb_frame_0_2(void)
{
    asm("movf BSR,w");
    asm("BANKSEL (LATC)");
    RGB_BYTE_6();
    RGB_BYTE_20();
    RGB_BYTE_0();
    asm("movwf BSR");
}
static void rgb_frame_0_3(void)
{
    asm("movf BSR,w");
    asm("BANKSEL (LATC)");
    RGB_BYTE_16();
    RGB_BYTE_20();
    RGB_BYTE_0();
    asm("movwf BSR");
}
static void rgb_frame_0_4(void)
{
    asm("movf BSR,w");
    asm("BANKSEL (LATC)");
    RGB_BYTE_20();
    RGB_BYTE_0();
    RGB_BYTE_0();
    asm("movwf BSR");
}
static void rgb_frame_0_5(void)
{
    asm("movf BSR,w");
    asm("BANKSEL (LATC)");
    RGB_BYTE_16();
    RGB_BYTE_0();
    RGB_BYTE_20();
    asm("movwf BSR");
}
static void rgb_frame_0_6(void)
{
    asm("movf BSR,w");
    asm("BANKSEL (LATC)");
    RGB_BYTE_0();
    RGB_BYTE_16();
    RGB_BYTE_16();
    asm("movwf BSR");
}
static void rgb_frame_0_7(void)
{
    asm("movf BSR,w");
    asm("BANKSEL (LATC)");
    RGB_BYTE_0();
    RGB_BYTE_0();
    RGB_BYTE_20();
    asm("movwf BSR");
}
static void rgb_frame_1_1(void)
{
    asm("movf BSR,w");
    asm("BANKSEL (LATC)");
    RGB_BYTE_0();
    RGB_BYTE_80();
    RGB_BYTE_0();
    asm("movwf BSR");
}
static void rgb_frame_1_2(void)
{
    asm("movf BSR,w");
    asm("BANKSEL (LATC)");
    RGB_BYTE_24();
    RGB_BYTE_80();
    RGB_BYTE_0();
    asm("movwf BSR");
}
static void rgb_frame_1_3(void)
{
    asm("movf BSR,w");
    asm("BANKSEL (LATC)");
    RGB_BYTE_64();
    RGB_BYTE_80();
    RGB_BYTE_0();
    asm("movwf BSR");
}
static void rgb_frame_1_4(void)
{
    asm("movf BSR,w");
    asm("BANKSEL (LATC)");
    RGB_BYTE_80();
    RGB_BYTE_0();
    RGB_BYTE_0();
    asm("movwf BSR");
}
static void rgb_frame_1_5(void)
{
    asm("movf BSR,w");
    asm("BANKSEL (LATC)");
    RGB_BYTE_64();
    RGB_BYTE_0();
    RGB_BYTE_80();
    asm("movwf BSR");
}
static void rgb_frame_1_6(void)
{
    asm("movf BSR,w");
    asm("BANKSEL (LATC)");
    RGB_BYTE_0();
    RGB_BYTE_64();
    RGB_BYTE_64();
    asm("movwf BSR");
}
static void rgb_frame_1_7(void)
{
    asm("movf BSR,w");
    asm("BANKSEL (LATC)");
    RGB_BYTE_0();
    RGB_BYTE_0();
    RGB_BYTE_80();
    asm("movwf BSR");
}
static void rgb_frame_2_1(void)
{
    asm("movf BSR,w");
    asm("BANKSEL (LATC)");
    RGB_BYTE_0();
    RGB_BYTE_128();
    RGB_BYTE_0();
    asm("movwf BSR");
}
static void rgb_frame_2_2(void)
{
    asm("movf BSR,w");
    asm("BANKSEL (LATC)");
    RGB_BYTE_38();
    RGB_BYTE_128();
    RGB_BYTE_0();
    asm("movwf BSR");
}
static void rgb_frame_2_3(void)
{
    asm("movf BSR,w");
    asm("BANKSEL (LATC)");
    RGB_BYTE_102();
    RGB_BYTE_128();
    RGB_BYTE_0();
    asm("movwf BSR");
}
static void rgb_frame_2_4(void)
{
    asm("movf BSR,w");
    asm("BANKSEL (LATC)");
    RGB_BYTE_128();
    RGB_BYTE_0();
    RGB_BYTE_0();
    asm("movwf BSR");
}
static void rgb_frame_2_5(void)
{
    asm("movf BSR,w");
    asm("BANKSEL (LATC)");
    RGB_BYTE_102();
    RGB_BYTE_0();
    RGB_BYTE_128();
    asm("movwf BSR");
}
static void rgb_frame_2_6(void)
{
    asm("movf BSR,w");
    asm("BANKSEL (LATC)");
    RGB_BYTE_0();
    RGB_BYTE_102();
    RGB_BYTE_102();
    asm("movwf BSR");
}
static void rgb_frame_2_7(void)
{
    asm("movf BSR,w");
    asm("BANKSEL (LATC)");
    RGB_BYTE_0();
    RGB_BYTE_0();
    RGB_BYTE_128();
    asm("movwf BSR");
}
static void rgb_frame_3_1(void)
{
    asm("movf BSR,w");
    asm("BANKSEL (LATC)");
    RGB_BYTE_0();
    RGB_BYTE_255();
    RGB_BYTE_0();
    asm("movwf BSR");
}
static void rgb_frame_3_2(void)
{
    asm("movf BSR,w");
    asm("BANKSEL (LATC)");
    RGB_BYTE_77();
    RGB_BYTE_255();
    RGB_BYTE_0();
    asm("movwf BSR");
}
static void rgb_frame_3_3(void)
{
    asm("movf BSR,w");
    asm("BANKSEL (LATC)");
    RGB_BYTE_204();
    RGB_BYTE_255();
    RGB_BYTE_0();
    asm("movwf BSR");
}
static void rgb_frame_3_4(void)
{
    asm("movf BSR,w");
    asm("BANKSEL (LATC)");
    RGB_BYTE_255();
    RGB_BYTE_0();
    RGB_BYTE_0();
    asm("movwf BSR");
}
static void rgb_frame_3_5(void)
{
    asm("movf BSR,w");
    asm("BANKSEL (LATC)");
    RGB_BYTE_204();
    RGB_BYTE_0();
    RGB_BYTE_255();
    asm("movwf BSR");
}
static void rgb_frame_3_6(void)
{
    asm("movf BSR,w");
    asm("BANKSEL (LATC)");
    RGB_BYTE_0();
    RGB_BYTE_204();
    RGB_BYTE_204();
    asm("movwf BSR");
}
static void rgb_frame_3_7(void)
{
    asm("movf BSR,w");
    asm("BANKSEL (LATC)");
    RGB_BYTE_0();
    RGB_BYTE_0();
    RGB_BYTE_255();
    asm("movwf BSR");
}
static void rgb_send(uint8_t color,uint8_t brightness)
{
    if(!color || color>7u) { rgb_frame_0(); return; }
    switch((uint8_t)(brightness*8u+color)) {
    case 1: rgb_frame_0_1(); break;
    case 2: rgb_frame_0_2(); break;
    case 3: rgb_frame_0_3(); break;
    case 4: rgb_frame_0_4(); break;
    case 5: rgb_frame_0_5(); break;
    case 6: rgb_frame_0_6(); break;
    case 7: rgb_frame_0_7(); break;
    case 9: rgb_frame_1_1(); break;
    case 10: rgb_frame_1_2(); break;
    case 11: rgb_frame_1_3(); break;
    case 12: rgb_frame_1_4(); break;
    case 13: rgb_frame_1_5(); break;
    case 14: rgb_frame_1_6(); break;
    case 15: rgb_frame_1_7(); break;
    case 17: rgb_frame_2_1(); break;
    case 18: rgb_frame_2_2(); break;
    case 19: rgb_frame_2_3(); break;
    case 20: rgb_frame_2_4(); break;
    case 21: rgb_frame_2_5(); break;
    case 22: rgb_frame_2_6(); break;
    case 23: rgb_frame_2_7(); break;
    case 25: rgb_frame_3_1(); break;
    case 26: rgb_frame_3_2(); break;
    case 27: rgb_frame_3_3(); break;
    case 28: rgb_frame_3_4(); break;
    case 29: rgb_frame_3_5(); break;
    case 30: rgb_frame_3_6(); break;
    case 31: rgb_frame_3_7(); break;
    default: rgb_frame_0(); break;
    }
}
#endif

/* Неблокирующая телеметрия. Нет ожидания TX при активных выходах.
 * Не более одной строки за 250 мс; при необходимости кадры пропускаются. */
static char txbuf[240];
static uint8_t txlen,txpos,reset_flags;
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
static void report(uint32_t n,const Sample *s,const Control *c,Outputs o,uint8_t rgb_color)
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
    csv(power_target(c));
    csv(s->ref_error); csv(reset_flags); csv(rgb_color);
    put('\r'); put('\n');
}
/* Data EEPROM #0 (NVM address 0x7000). GIE is already disabled in
 * gpio_init; unlock sequence per DS40001839F. Write is asynchronous. */
static uint8_t rgb_eeprom_read(void)
{
    NVMADRH=0x70u; NVMADRL=0;
    NVMCON1bits.NVMREGS=1;
    NVMCON1bits.RD=1;
    return brightness_decode(NVMDATL);
}
static void rgb_eeprom_write(uint8_t level)
{
    NVMADRH=0x70u; NVMADRL=0;
    NVMDATL=(uint8_t)(RGB_EE_TAG+level);
    NVMCON1bits.NVMREGS=1;
    NVMCON1bits.FREE=0;
    NVMCON1bits.WREN=1;
    asm("BANKSEL (NVMCON1)");
    asm("movlw 0x55");
    asm("movwf " ___mkstr(BANKMASK(NVMCON2)));
    asm("movlw 0xAA");
    asm("movwf " ___mkstr(BANKMASK(NVMCON2)));
    asm("bsf " ___mkstr(BANKMASK(NVMCON1)) ",1"); /* WR */

    NVMCON1bits.WREN=0;
}
void main(void)
{
    Control c; Sample s; Outputs o={0,0,0,0,1};
    uint8_t div=0; uint32_t seq=0;
    Indicator indicator={0};
    uint8_t last_rgb=255u, last_bright=255u;
    /* PCON0: только флаг POR равен нулю, остальные неактивны.
       BOR может быть нулём при POR, поэтому бит 0 не учитываем. */
    uint8_t cold;
    reset_flags=PCON0;
    cold=(uint8_t)((reset_flags & 0xDEu)==0x1Cu);
    PCON0=0x1F;
    gpio_init(); pwm_init(); uart_init(); adc_init(); init(&c,cold);
    c.rgb_brightness=rgb_eeprom_read();
    apply(o); CLRWDT();
    str("SD_BMS,v1.2.4,RGB_BRIGHTNESS_MONITOR,PWM_FIRST_150MS,FVR2048_RS\r\n");
    str("seq,CO,DO,key,pack,ntc,chg,rs1,rs2,pack_mV,chg_mV,state,reason,QM1,QS1,PWM_pct,Q7,brush_fault,latch,chg_elapsed_s,temp_ok_s,temp_C,boot_ok_ms,PWM_target_pct,ref_err,reset_flags,rgb_color\r\n");
    tick_init();
    for(;;) {
        tx_service();
        if(PIR2bits.TMR4IF) {
            PIR2bits.TMR4IF=0;
            CLRWDT();
            sample_read(&s);
            o=step(&c,&s);
            /* Повторная проверка аварий банок перед установкой физических выходов. */
            if((o.qm1 || o.duty || o.charge) && (PORTAbits.RA5 || PORTAbits.RA4)) {
                enter(&c,o.charge?CHG_DONE:FAULT,PORTAbits.RA5?F_CO:F_DO);
                o=(Outputs){0,0,0,0,1};
            }
            /* EEPROM не задерживает проверки защит; при нормальном отпускании
               настройка держит latch ещё 1 с. WR завершается аппаратно. */
            if(c.rgb_save && !NVMCON1bits.WR) {
                c.rgb_save=0;
                rgb_eeprom_write(c.rgb_brightness);
            }
            if(!o.latch && NVMCON1bits.WR) o.latch=1;
            apply(o);
            /* Только после проверки защит и установки силовых выходов.
               Передача независимо от UART; DIN остаётся низким между кадрами. */
            {
                uint8_t color=indicator_step(&indicator,&s,&c,o);
                /* Обновление при изменении и раз в 250 мс: отдельный DC-DC
                   может включиться позже PIC. Никаких блокирующих задержек. */
                if(color!=last_rgb || c.rgb_brightness!=last_bright || div>=49u) {
                    rgb_send(color,c.rgb_brightness);
                    last_rgb=color;
                    last_bright=c.rgb_brightness;
                }
                LATCbits.LATC4=red_led_step(&indicator,&s,&c,o);
            }
            if(++div>=50u) {
                div=0;
                LATCbits.LATC5^=1;
                report(seq++,&s,&c,o,last_rgb);
            }
        }
        /* WDT сбрасывается только при опросе; останов таймера вызывает сброс. */
    }
}
#endif /* BMS_HOST_TEST */
