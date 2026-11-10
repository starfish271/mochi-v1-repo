#include "pet.h"
#include "pet_config.h"
#include <string.h>

#define DAY_S   86400
#define MIN(h, m) ((h) * 60 + (m))

/* ---------- dates (no time zones; see pet.h) ---------- */

/* Days since 1970-01-01 for a calendar date, and back. Howard Hinnant's algorithms. */
static int64_t days_from_civil(int y, int m, int d)
{
    y -= m <= 2;
    int64_t era = (y >= 0 ? y : y - 399) / 400;
    int64_t yoe = y - era * 400;
    int64_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

static void civil_from_days(int64_t z, int *y, int *m, int *d)
{
    z += 719468;
    int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    int64_t doe = z - era * 146097;
    int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    int64_t mp = (5 * doy + 2) / 153;
    *d = (int)(doy - (153 * mp + 2) / 5 + 1);
    *m = (int)(mp < 10 ? mp + 3 : mp - 9);
    *y = (int)(yoe + era * 400 + (*m <= 2));
}

static int64_t floor_div(int64_t a, int64_t b) { return a / b - ((a % b) != 0 && ((a < 0) != (b < 0))); }

int pet_day_number(pet_time_t t) { return (int)floor_div(t, DAY_S); }

static int wday_of(int day) { int w = (day + 4) % 7; return w < 0 ? w + 7 : w; }   /* 1970-01-01 was a Thursday */

pet_date_t pet_date(pet_time_t t)
{
    pet_date_t d;
    int day = pet_day_number(t);
    int64_t s = t - (int64_t)day * DAY_S;
    civil_from_days(day, &d.year, &d.month, &d.day);
    d.wday = wday_of(day);
    d.hour = (int)(s / 3600);
    d.minute = (int)(s / 60 % 60);
    d.second = (int)(s % 60);
    return d;
}

pet_time_t pet_time(int year, int month, int day, int hour, int minute, int second)
{
    return days_from_civil(year, month, day) * DAY_S + hour * 3600 + minute * 60 + second;
}

/* ---------- the plan ---------- */

static void add_task(pet_plan_t *p, const char *name, pet_icon_t icon, task_kind_t kind,
                     int time_min, int seconds, uint8_t days, uint8_t flags)
{
    pet_task_t *t = &p->tasks[p->task_count];
    memset(t, 0, sizeof(*t));
    t->id = (uint8_t)(p->task_count + 1);
    strncpy(t->name, name, PET_NAME_LEN - 1);
    t->icon = icon;
    t->kind = kind;
    t->time_min = (uint16_t)time_min;
    t->seconds = (uint16_t)seconds;
    t->days = days;
    t->flags = flags;
    p->task_count++;
}

/* Until the parent app sends a plan, the device starts with this one. */
void pet_default_plan(pet_plan_t *p)
{
    memset(p, 0, sizeof(*p));
    add_task(p, "Brush teeth",       PET_ICON_TOOTH, TASK_GUIDED, MIN(7, 30),  PET_BRUSH_SECONDS,    PET_EVERY_DAY, 0);
    add_task(p, "Pack your bag",     PET_ICON_BAG,   TASK_PLAIN,  MIN(7, 45),  0,                    PET_WEEKDAYS,  0);
    add_task(p, "Do homework",       PET_ICON_BOOK,  TASK_TIMER,  MIN(16, 0),  PET_HOMEWORK_SECONDS, PET_WEEKDAYS,  0);
    add_task(p, "Feed the cat",      PET_ICON_BOWL,  TASK_PLAIN,  MIN(17, 30), 0,                    PET_EVERY_DAY, 0);
    add_task(p, "Get ready for bed", PET_ICON_MOON,  TASK_PLAIN,  MIN(19, 30), 0,                    PET_EVERY_DAY, PET_TASK_BEDTIME);
    p->schedule = (pet_schedule_t){
        .wake_min = MIN(7, 0), .bedtime_min = MIN(20, 0),
        .school_start_min = MIN(8, 30), .school_end_min = MIN(15, 0), .school_days = PET_WEEKDAYS,
    };
}

bool pet_plan_valid(const pet_plan_t *p)
{
    if (p->task_count > PET_MAX_TASKS) return false;
    uint32_t ids = 0;
    for (int i = 0; i < p->task_count; i++) {
        const pet_task_t *t = &p->tasks[i];
        if (t->id >= 32 || (ids & (1u << t->id))) return false;          /* ids fit a 32-bit mask, no repeats */
        ids |= 1u << t->id;
        if (!memchr(t->name, 0, PET_NAME_LEN) || !t->name[0]) return false;
        if (t->icon >= PET_ICON_COUNT || t->kind >= TASK_KIND_COUNT) return false;
        if (t->time_min >= 1440 || (t->days & 0x80)) return false;
        if (t->kind != TASK_PLAIN && (t->seconds == 0 || t->seconds > 4 * 3600)) return false;
    }
    const pet_schedule_t *s = &p->schedule;
    if (s->wake_min >= 1440 || s->bedtime_min >= 1440) return false;
    if (s->school_start_min >= 1440 || s->school_end_min >= 1440 || (s->school_days & 0x80)) return false;
    return true;
}

/* ---------- today ---------- */

static uint32_t done_ids(const pet_state_t *pet)
{
    uint32_t ids = 0;
    for (int i = 0; i < pet->today_count; i++) {
        if (pet->done[i]) ids |= 1u << pet->plan.tasks[pet->today[i]].id;
    }
    return ids;
}

/* Today's list for `day`, in time order, keeping tasks in `keep` (by id) done. */
static void build_today(pet_state_t *pet, int day, uint32_t keep)
{
    uint8_t bit = (uint8_t)PET_DAY(wday_of(day));
    pet->day = day;
    pet->today_count = 0;
    for (int i = 0; i < pet->plan.task_count; i++) {
        if (!(pet->plan.tasks[i].days & bit)) continue;
        int k = pet->today_count++;
        while (k > 0 && pet->plan.tasks[pet->today[k - 1]].time_min > pet->plan.tasks[i].time_min) {
            pet->today[k] = pet->today[k - 1];        /* insertion sort by time */
            k--;
        }
        pet->today[k] = i;
    }
    for (int i = 0; i < pet->today_count; i++) {
        pet->done[i] = (keep >> pet->plan.tasks[pet->today[i]].id) & 1u;
    }
    pet->list_rev++;
    pet->rev++;
}

int pet_minute_of_day(const pet_state_t *pet)
{
    return (int)((pet->now - (int64_t)pet_day_number(pet->now) * DAY_S) / 60);
}

static void update_due(pet_state_t *pet)
{
    int minute = pet_minute_of_day(pet);
    bool due = false;
    if (pet->day == pet_day_number(pet->now)) {
        for (int i = 0; i < pet->today_count && !due; i++) {
            due = !pet->done[i] && pet_task(pet, i)->time_min <= minute;
        }
    }
    if (due != pet->due) { pet->due = due; pet->rev++; }
}

/* ---------- the pet ---------- */

static int32_t s_saved_done_day = -1;      /* from a restored save, applied in pet_start() */
static uint32_t s_saved_done_ids;

void pet_init(pet_state_t *pet, pet_time_t now)
{
    memset(pet, 0, sizeof(*pet));
    pet_default_plan(&pet->plan);
    pet->now = now;
    pet->day = pet_day_number(now);
    pet->level = PET_START_LEVEL;
    pet->xp = PET_START_XP;
    pet->mode = PET_MODE_DAY;
    for (int i = 0; i < GEAR_CAT_COUNT; i++) pet->wear[i] = -1;
    pet->rev = 1;
    s_saved_done_day = -1;
    s_saved_done_ids = 0;
}

pet_mode_t pet_scheduled_mode(const pet_state_t *pet)
{
    const pet_schedule_t *s = &pet->plan.schedule;
    int m = pet_minute_of_day(pet);
    bool asleep = s->bedtime_min > s->wake_min ? (m >= s->bedtime_min || m < s->wake_min)
                                               : (m >= s->bedtime_min && m < s->wake_min);
    if (s->bedtime_min == s->wake_min) asleep = false;
    if (asleep) return PET_MODE_SLEEP;
    bool school_day = s->school_days & PET_DAY(wday_of(pet_day_number(pet->now)));
    if (school_day && m >= s->school_start_min && m < s->school_end_min) return PET_MODE_SCHOOL;
    return PET_MODE_DAY;
}

void pet_start(pet_state_t *pet)
{
    int today = pet_day_number(pet->now);
    build_today(pet, today, s_saved_done_day == today ? s_saved_done_ids : 0);
    pet->mode = pet_scheduled_mode(pet);
    pet->events = 0;
    update_due(pet);
}

/* Schedule times passed between `from` (exclusive) and `to` (inclusive), in order. */
static void run_schedule(pet_state_t *pet, pet_time_t from, pet_time_t to)
{
    const pet_schedule_t *s = &pet->plan.schedule;
    int first = pet_day_number(from), last = pet_day_number(to);
    if (last - first > 2) first = last - 2;          /* a big jump: only the last couple of days matter */
    for (int d = first; d <= last; d++) {
        pet_time_t base = (pet_time_t)d * DAY_S;
        bool school_day = s->school_days & PET_DAY(wday_of(d));
        struct { int min; int what; } ev[5] = {
            { 0, 0 }, { s->wake_min, 1 }, { s->school_start_min, 2 }, { s->school_end_min, 3 }, { s->bedtime_min, 4 },
        };
        for (int a = 1; a < 5; a++) {                 /* sort by time; midnight stays first */
            for (int b = a; b > 1 && ev[b - 1].min > ev[b].min; b--) {
                int tm = ev[b].min, tw = ev[b].what;
                ev[b] = ev[b - 1];
                ev[b - 1].min = tm; ev[b - 1].what = tw;
            }
        }
        for (int i = 0; i < 5; i++) {
            pet_time_t t = base + ev[i].min * 60;
            if (t <= from || t > to) continue;
            switch (ev[i].what) {
            case 0:   /* midnight: a new list, unless asleep (the alarm starts the new day then) */
                if (pet->mode == PET_MODE_DAY || pet->mode == PET_MODE_SCHOOL) {
                    build_today(pet, d, 0);
                    pet->events |= PET_EVENT_NEW_DAY;
                }
                break;
            case 1: if (pet->mode == PET_MODE_SLEEP) pet->events |= PET_EVENT_ALARM; break;
            case 2: if (school_day && pet->mode == PET_MODE_DAY) pet->events |= PET_EVENT_SCHOOL_START; break;
            case 3: if (pet->mode == PET_MODE_SCHOOL) pet->events |= PET_EVENT_SCHOOL_END; break;
            case 4: if (pet->mode == PET_MODE_DAY || pet->mode == PET_MODE_SCHOOL) pet->events |= PET_EVENT_BEDTIME; break;
            }
        }
    }
}

void pet_advance(pet_state_t *pet, double seconds)
{
    if (seconds <= 0) return;
    pet->now_frac += seconds;
    int64_t whole = (int64_t)pet->now_frac;
    if (whole == 0) return;
    pet->now_frac -= (double)whole;
    pet_time_t from = pet->now;
    pet->now += whole;
    if (pet_minute_of_day(pet) != (int)((from - (int64_t)pet_day_number(from) * DAY_S) / 60)) pet->rev++;   /* clocks on screen */
    run_schedule(pet, from, pet->now);
    update_due(pet);
}

void pet_set_time(pet_state_t *pet, pet_time_t now)
{
    int old_day = pet_day_number(pet->now);
    pet->now = now;
    pet->now_frac = 0;
    if (pet_day_number(now) != old_day && (pet->mode == PET_MODE_DAY || pet->mode == PET_MODE_SCHOOL)) {
        build_today(pet, pet_day_number(now), 0);
        pet->events |= PET_EVENT_NEW_DAY;
    }
    pet->rev++;
    update_due(pet);
}

uint32_t pet_take_events(pet_state_t *pet)
{
    uint32_t e = pet->events;
    pet->events = 0;
    return e;
}

int pet_task_count(const pet_state_t *pet) { return pet->today_count; }

const pet_task_t *pet_task(const pet_state_t *pet, int index)
{
    return &pet->plan.tasks[pet->today[index]];
}

int pet_remaining(const pet_state_t *pet, int out[PET_MAX_TASKS])
{
    int n = 0;
    for (int i = 0; i < pet->today_count; i++) {
        if (!pet->done[i]) out[n++] = i;
    }
    return n;
}

int pet_done_count(const pet_state_t *pet)
{
    int n = 0;
    for (int i = 0; i < pet->today_count; i++) n += pet->done[i];
    return n;
}

pet_log_t pet_finish_task(pet_state_t *pet, int task)
{
    pet_log_t log = { .task = task, .level = pet->level, .xp = pet->xp };
    pet->done[task] = true;
    pet->xp += PET_XP_PER_TASK;
    if (pet->xp >= PET_XP_PER_LEVEL) {
        pet->xp -= PET_XP_PER_LEVEL;
        pet->level++;
        log.leveled_up = true;
    }
    pet->rev++;
    update_due(pet);
    return log;
}

void pet_undo_log(pet_state_t *pet, const pet_log_t *log)
{
    pet->done[log->task] = false;
    pet->level = log->level;
    pet->xp = log->xp;
    pet->rev++;
    update_due(pet);
}

void pet_skip_to_next_task(pet_state_t *pet)
{
    int minute = pet_minute_of_day(pet);
    for (int i = 0; i < pet->today_count; i++) {
        int t = pet_task(pet, i)->time_min;
        if (!pet->done[i] && t > minute) {
            pet_advance(pet, (double)(t - minute) * 60 - (double)((pet->now % 60 + 60) % 60));
            return;
        }
    }
}

void pet_set_mode(pet_state_t *pet, pet_mode_t mode)
{
    pet->mode = mode;
    pet->rev++;
    update_due(pet);
}

void pet_new_day(pet_state_t *pet)
{
    build_today(pet, pet_day_number(pet->now), 0);
    pet->mode = PET_MODE_DAY;
    update_due(pet);
}

void pet_set_wear(pet_state_t *pet, gear_cat_t cat, int item)
{
    pet->wear[cat] = item;
    pet->rev++;
}

bool pet_set_plan(pet_state_t *pet, const pet_plan_t *plan)
{
    if (!pet_plan_valid(plan)) return false;
    uint32_t keep = done_ids(pet);
    pet->plan = *plan;
    build_today(pet, pet->day, keep);
    update_due(pet);
    return true;
}

/* ---------- saving ---------- */

void pet_save(const pet_state_t *pet, pet_save_t *out)
{
    memset(out, 0, sizeof(*out));      /* zeroed padding, so two saves can be compared byte by byte */
    out->magic = PET_SAVE_MAGIC;
    out->version = PET_SAVE_VERSION;
    out->size = sizeof(*out);
    out->level = pet->level;
    out->xp = pet->xp;
    for (int c = 0; c < GEAR_CAT_COUNT; c++) out->wear[c] = (int8_t)pet->wear[c];
    out->done_day = pet->day;
    out->done_ids = done_ids(pet);
}

/* The first save format (level, XP and clothes only) still loads, so progress
 * made before the schedule existed isn't lost. */
typedef struct {
    uint32_t magic;
    uint16_t version, size;
    int32_t  level, xp;
    int8_t   wear[GEAR_CAT_COUNT];
} pet_save_v1_t;

bool pet_restore(pet_state_t *pet, const void *data, size_t size)
{
    pet_save_t s;
    memset(&s, 0, sizeof(s));
    s.done_day = -1;
    if (size == sizeof(pet_save_v1_t)) {
        pet_save_v1_t v1;
        memcpy(&v1, data, sizeof(v1));
        if (v1.magic != PET_SAVE_MAGIC || v1.version != 1 || v1.size != sizeof(v1)) return false;
        s.level = v1.level;
        s.xp = v1.xp;
        memcpy(s.wear, v1.wear, sizeof(s.wear));
    } else if (size == sizeof(s)) {
        memcpy(&s, data, sizeof(s));
        if (s.magic != PET_SAVE_MAGIC || s.version != PET_SAVE_VERSION || s.size != sizeof(s)) return false;
    } else {
        return false;
    }
    if (s.level < 1 || s.level > 9999 || s.xp < 0 || s.xp >= PET_XP_PER_LEVEL) return false;
    pet->level = s.level;
    pet->xp = s.xp;
    for (int c = 0; c < GEAR_CAT_COUNT; c++) pet->wear[c] = s.wear[c] < -1 ? -1 : s.wear[c];
    s_saved_done_day = s.done_day;
    s_saved_done_ids = s.done_ids;
    pet->rev++;
    return true;
}

void pet_plan_save(const pet_state_t *pet, pet_plan_save_t *out)
{
    memset(out, 0, sizeof(*out));
    out->magic = PET_PLAN_MAGIC;
    out->version = PET_PLAN_VERSION;
    out->size = sizeof(*out);
    out->plan = pet->plan;
}

bool pet_plan_restore(pet_state_t *pet, const void *data, size_t size)
{
    pet_plan_save_t s;
    if (size != sizeof(s)) return false;
    memcpy(&s, data, sizeof(s));
    if (s.magic != PET_PLAN_MAGIC || s.version != PET_PLAN_VERSION || s.size != sizeof(s)) return false;
    if (!pet_plan_valid(&s.plan)) return false;
    pet->plan = s.plan;
    return true;
}
