/*
 * pet.h - tasks, the daily schedule, the clock, levels and what Mochi wears.
 * Plain C: no LVGL, no ESP-IDF.
 *
 * The UI only reads state from here and calls these functions; it never
 * changes the rules itself.
 *
 * The parent's plan (pet_plan_t) is data: a list of tasks, each with a time of
 * day and the days of the week it happens, plus the schedule (wake-up, school,
 * bedtime). It's saved on the device and, later, sent by the phone app. Each day
 * the device picks today's tasks from the plan, in time order.
 */
#ifndef PET_H
#define PET_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    PET_ICON_TOOTH, PET_ICON_BAG, PET_ICON_BOOK, PET_ICON_BOWL, PET_ICON_MOON, PET_ICON_BALL,
    PET_ICON_COUNT
} pet_icon_t;

typedef enum {
    TASK_PLAIN,   /* white bubble: hold to finish                         */
    TASK_TIMER,   /* yellow bubble: hold to start a timer                 */
    TASK_GUIDED,  /* purple bubble: hold to start an animation with timer */
    TASK_KIND_COUNT
} task_kind_t;

/* ---------- the parent's plan ---------- */

#define PET_MAX_TASKS     24       /* in the whole plan, and so in any one day */
#define PET_NAME_LEN      24       /* including the closing zero */
#define PET_TASK_BEDTIME  0x01     /* flag: finishing this task starts full sleep */

/* Days of the week, as bits: Sunday is bit 0. */
#define PET_DAY(wday)     (1u << (wday))
#define PET_WEEKDAYS      0x3E     /* Monday to Friday */
#define PET_EVERY_DAY     0x7F

typedef struct {
    uint8_t  id;                   /* stable, so the app and saved progress can refer to it */
    char     name[PET_NAME_LEN];
    uint8_t  icon;                 /* pet_icon_t */
    uint8_t  kind;                 /* task_kind_t */
    uint8_t  days;                 /* PET_DAY bits */
    uint8_t  flags;                /* PET_TASK_BEDTIME */
    uint16_t time_min;             /* when it's due: minutes after midnight */
    uint16_t seconds;              /* timer length, for TASK_TIMER and TASK_GUIDED */
} pet_task_t;

typedef struct {
    uint16_t wake_min;             /* the morning alarm */
    uint16_t bedtime_min;          /* full sleep starts */
    uint16_t school_start_min;
    uint16_t school_end_min;
    uint8_t  school_days;          /* PET_DAY bits; 0 for no school */
} pet_schedule_t;

typedef struct {
    uint8_t        task_count;
    pet_task_t     tasks[PET_MAX_TASKS];
    pet_schedule_t schedule;
} pet_plan_t;

/* ---------- the clock ----------
 * Local time, as seconds since 1970-01-01 00:00. The device has no time zones:
 * the phone (and, for now, the firmware build) gives it local time directly. */
typedef int64_t pet_time_t;

typedef struct { int year, month, day, wday, hour, minute, second; } pet_date_t;   /* month 1-12, wday 0 = Sunday */

pet_date_t pet_date(pet_time_t t);
pet_time_t pet_time(int year, int month, int day, int hour, int minute, int second);
int pet_day_number(pet_time_t t);          /* days since 1970-01-01 */

/* ---------- the pet ---------- */

typedef enum {
    PET_MODE_DAY,     /* normal                                            */
    PET_MODE_SCHOOL,  /* silent, Mochi reads, tasks can still be logged    */
    PET_MODE_SLEEP,   /* device does nothing until the alarm               */
    PET_MODE_ALARM    /* Mochi wakes the child; hold the bubble to start   */
} pet_mode_t;

/* Things the schedule did during pet_advance(); the UI acts on them. */
#define PET_EVENT_ALARM        0x01   /* wake-up time, while asleep          */
#define PET_EVENT_SCHOOL_START 0x02
#define PET_EVENT_SCHOOL_END   0x04
#define PET_EVENT_BEDTIME      0x08
#define PET_EVENT_NEW_DAY      0x10   /* midnight passed while awake: today's list changed */

typedef enum { GEAR_HAT, GEAR_SCARF, GEAR_GLASSES, GEAR_CAT_COUNT } gear_cat_t;

typedef struct {
    pet_plan_t plan;

    pet_time_t now;
    double     now_frac;               /* fractions of a second, so small steps add up */
    int        day;                    /* which day today's list is for (pet_day_number) */
    int        today[PET_MAX_TASKS];   /* today's tasks, as indexes into plan.tasks, in time order */
    int        today_count;
    bool       done[PET_MAX_TASKS];    /* by position in today[] */
    bool       due;                    /* a task's time has come and it isn't done */
    uint32_t   events;                 /* PET_EVENT bits waiting for the UI */
    uint32_t   list_rev;               /* changes when today's list changes */

    int        level;
    int        xp;                     /* 0..PET_XP_PER_LEVEL-1 */
    pet_mode_t mode;
    int        wear[GEAR_CAT_COUNT];   /* item index, or -1 for none */
    uint32_t   rev;                    /* changes whenever the UI should redraw */
} pet_state_t;

/* Receipt for one finished task, so it can be undone. */
typedef struct {
    int  task;
    bool leveled_up;
    int  level, xp;
} pet_log_t;

void pet_default_plan(pet_plan_t *plan);   /* the five starter tasks and a school-week schedule */

/* Start at time `now` with the default plan. Call pet_start() after restoring any saves. */
void pet_init(pet_state_t *pet, pet_time_t now);

/* Settles the day and the mode for the current time: today's list, finished
 * tasks from a different day cleared, and asleep, at school or awake. */
void pet_start(pet_state_t *pet);

/* Advance time by `seconds`. Schedule changes are left in pet->events. */
void pet_advance(pet_state_t *pet, double seconds);
void pet_set_time(pet_state_t *pet, pet_time_t now);    /* a real clock reading (no events fire) */
uint32_t pet_take_events(pet_state_t *pet);
int pet_minute_of_day(const pet_state_t *pet);

/* Today's tasks, by position (0 is the earliest). */
int pet_task_count(const pet_state_t *pet);
const pet_task_t *pet_task(const pet_state_t *pet, int index);

/* Unfinished tasks today, in order. Returns how many were written to `out`. */
int pet_remaining(const pet_state_t *pet, int out[PET_MAX_TASKS]);
int pet_done_count(const pet_state_t *pet);

pet_log_t pet_finish_task(pet_state_t *pet, int task);
void pet_undo_log(pet_state_t *pet, const pet_log_t *log);

void pet_skip_to_next_task(pet_state_t *pet);   /* simulator D key: jump the clock to the next task's time */
void pet_set_mode(pet_state_t *pet, pet_mode_t mode);
pet_mode_t pet_scheduled_mode(const pet_state_t *pet);   /* what the schedule says right now */
void pet_new_day(pet_state_t *pet);    /* the morning: today's list for today, nothing done; keeps level and clothes */
void pet_set_wear(pet_state_t *pet, gear_cat_t cat, int item);

/* Replace the plan (from the app). Today's list is rebuilt; tasks already done stay done. */
bool pet_set_plan(pet_state_t *pet, const pet_plan_t *plan);
bool pet_plan_valid(const pet_plan_t *plan);

/* ---------- saving ----------
 * Two separate saves: the plan (changes when the parent edits it), and progress
 * (level, XP, clothes, and what's done today). The board keeps them in flash
 * (NVS); the simulator in files. */
#define PET_SAVE_MAGIC   0x4D4F4348u    /* "MOCH" */
#define PET_SAVE_VERSION 2              /* bump when the struct changes */
typedef struct {
    uint32_t magic;
    uint16_t version, size;
    int32_t  level, xp;
    int8_t   wear[GEAR_CAT_COUNT];
    int32_t  done_day;                  /* which day `done_ids` is for */
    uint32_t done_ids;                  /* bit n: the task with id n is done */
} pet_save_t;

#define PET_PLAN_MAGIC   0x4D4F504Cu    /* "MOPL" */
#define PET_PLAN_VERSION 1
typedef struct {
    uint32_t   magic;
    uint16_t   version, size;
    pet_plan_t plan;
} pet_plan_save_t;

void pet_save(const pet_state_t *pet, pet_save_t *out);
bool pet_restore(pet_state_t *pet, const void *data, size_t size);   /* false: not a usable save */
void pet_plan_save(const pet_state_t *pet, pet_plan_save_t *out);
bool pet_plan_restore(pet_state_t *pet, const void *data, size_t size);

#endif /* PET_H */
