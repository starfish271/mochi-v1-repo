/*
 * sync.c - see sync.h.
 */
#include "sync.h"
#include "third_party/cjson/cJSON.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define FW_VERSION "1.0"

static pet_state_t *s_pet;
static const sync_hooks_t *s_hooks;
static char s_name[SYNC_NAME_LEN] = "Mochi";

static const char *const ICONS[PET_ICON_COUNT] = { "tooth", "bag", "book", "bowl", "moon", "ball" };
static const char *const KINDS[TASK_KIND_COUNT] = { "plain", "timer", "guided" };
static const char *const DAYS[7] = { "sun", "mon", "tue", "wed", "thu", "fri", "sat" };
static const char *const MODES[] = { "day", "school", "sleep", "alarm" };

void sync_init(pet_state_t *pet, const sync_hooks_t *hooks, const char *name)
{
    s_pet = pet;
    s_hooks = hooks;
    if (name && name[0]) snprintf(s_name, sizeof(s_name), "%s", name);
}

const char *sync_name(void) { return s_name; }

/* ---------- small helpers ---------- */

static int find(const char *const *list, int n, const char *s)
{
    for (int i = 0; s && i < n; i++) if (!strcmp(list[i], s)) return i;
    return -1;
}

static void put_hhmm(cJSON *o, const char *key, int minutes)
{
    char t[8];
    unsigned m = (unsigned)minutes % 1440;
    snprintf(t, sizeof(t), "%02u:%02u", m / 60, m % 60);
    cJSON_AddStringToObject(o, key, t);
}

static int get_hhmm(const cJSON *o, const char *key)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, key);
    int h, m;
    if (!cJSON_IsString(v) || sscanf(v->valuestring, "%d:%d", &h, &m) != 2) return -1;
    if (h < 0 || h > 23 || m < 0 || m > 59) return -1;
    return h * 60 + m;
}

static void put_days(cJSON *o, const char *key, uint8_t bits)
{
    cJSON *a = cJSON_AddArrayToObject(o, key);
    for (int d = 0; d < 7; d++) if (bits & PET_DAY(d)) cJSON_AddItemToArray(a, cJSON_CreateString(DAYS[d]));
}

static int get_days(const cJSON *o, const char *key)
{
    const cJSON *a = cJSON_GetObjectItemCaseSensitive(o, key), *d;
    if (!cJSON_IsArray(a)) return -1;
    int bits = 0;
    cJSON_ArrayForEach(d, a) {
        int i = cJSON_IsString(d) ? find(DAYS, 7, d->valuestring) : -1;
        if (i < 0) return -1;
        bits |= PET_DAY(i);
    }
    return bits;
}

static void put_time(cJSON *o, const char *key, pet_time_t t)
{
    pet_date_t d = pet_date(t);
    char s[40];
    snprintf(s, sizeof(s), "%04d-%02d-%02dT%02d:%02d:%02d", d.year, d.month, d.day, d.hour, d.minute, d.second);
    cJSON_AddStringToObject(o, key, s);
}

/* Copy a name, keeping only characters the device can draw. */
static bool copy_name(char *dst, size_t cap, const char *src)
{
    size_t n = 0;
    for (const unsigned char *p = (const unsigned char *)src; *p && n + 1 < cap; p++) {
        dst[n++] = (*p >= 32 && *p < 127) ? (char)*p : '?';
    }
    dst[n] = 0;
    return n > 0;
}

/* ---------- the plan as JSON ---------- */

static cJSON *plan_to_json(const pet_plan_t *p)
{
    cJSON *plan = cJSON_CreateObject(), *tasks = cJSON_AddArrayToObject(plan, "tasks");
    for (int i = 0; i < p->task_count; i++) {
        const pet_task_t *t = &p->tasks[i];
        cJSON *o = cJSON_CreateObject();
        cJSON_AddNumberToObject(o, "id", t->id);
        cJSON_AddStringToObject(o, "name", t->name);
        cJSON_AddStringToObject(o, "icon", ICONS[t->icon]);
        cJSON_AddStringToObject(o, "kind", KINDS[t->kind]);
        put_hhmm(o, "time", t->time_min);
        cJSON_AddNumberToObject(o, "seconds", t->seconds);
        put_days(o, "days", t->days);
        cJSON_AddBoolToObject(o, "bedtime", (t->flags & PET_TASK_BEDTIME) != 0);
        cJSON_AddItemToArray(tasks, o);
    }
    const pet_schedule_t *s = &p->schedule;
    cJSON *sch = cJSON_AddObjectToObject(plan, "schedule");
    put_hhmm(sch, "wake", s->wake_min);
    put_hhmm(sch, "bedtime", s->bedtime_min);
    put_hhmm(sch, "school_start", s->school_start_min);
    put_hhmm(sch, "school_end", s->school_end_min);
    put_days(sch, "school_days", s->school_days);
    return plan;
}

/* Returns NULL on success, or what's wrong. */
static const char *plan_from_json(const cJSON *plan, pet_plan_t *p)
{
    memset(p, 0, sizeof(*p));
    const cJSON *tasks = cJSON_GetObjectItemCaseSensitive(plan, "tasks"), *t;
    if (!cJSON_IsArray(tasks)) return "plan needs a tasks list";
    if (cJSON_GetArraySize(tasks) > PET_MAX_TASKS) return "too many tasks";
    uint32_t used = 0;
    cJSON_ArrayForEach(t, tasks) {
        pet_task_t *k = &p->tasks[p->task_count++];
        const cJSON *id = cJSON_GetObjectItemCaseSensitive(t, "id");
        const cJSON *name = cJSON_GetObjectItemCaseSensitive(t, "name");
        const cJSON *icon = cJSON_GetObjectItemCaseSensitive(t, "icon");
        const cJSON *kind = cJSON_GetObjectItemCaseSensitive(t, "kind");
        const cJSON *secs = cJSON_GetObjectItemCaseSensitive(t, "seconds");
        if (cJSON_IsNumber(id)) {
            if (id->valueint < 0 || id->valueint > 31) return "task id must be 0 to 31";
            k->id = (uint8_t)id->valueint;
        } else {                                     /* no id: take the first free one */
            int free_id = 1;
            while (free_id < 32 && (used & (1u << free_id))) free_id++;
            k->id = (uint8_t)free_id;
        }
        used |= 1u << k->id;
        if (!cJSON_IsString(name) || !copy_name(k->name, PET_NAME_LEN, name->valuestring)) return "every task needs a name";
        int i = cJSON_IsString(icon) ? find(ICONS, PET_ICON_COUNT, icon->valuestring) : -1;
        if (i < 0) return "unknown icon";
        k->icon = (uint8_t)i;
        i = cJSON_IsString(kind) ? find(KINDS, TASK_KIND_COUNT, kind->valuestring) : -1;
        if (i < 0) return "unknown kind";
        k->kind = (uint8_t)i;
        int tm = get_hhmm(t, "time");
        if (tm < 0) return "task time must be HH:MM";
        k->time_min = (uint16_t)tm;
        k->seconds = cJSON_IsNumber(secs) && secs->valuedouble > 0 ? (uint16_t)secs->valueint : 0;
        int days = get_days(t, "days");
        if (days < 0) return "task days must be a list like [\"mon\",\"tue\"]";
        k->days = (uint8_t)days;
        if (cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(t, "bedtime"))) k->flags |= PET_TASK_BEDTIME;
    }
    const cJSON *sch = cJSON_GetObjectItemCaseSensitive(plan, "schedule");
    if (!cJSON_IsObject(sch)) return "plan needs a schedule";
    int wake = get_hhmm(sch, "wake"), bed = get_hhmm(sch, "bedtime");
    int ss = get_hhmm(sch, "school_start"), se = get_hhmm(sch, "school_end"), sd = get_days(sch, "school_days");
    if (wake < 0 || bed < 0 || ss < 0 || se < 0) return "schedule times must be HH:MM";
    if (sd < 0) return "school_days must be a list of days";
    p->schedule = (pet_schedule_t){ (uint16_t)wake, (uint16_t)bed, (uint16_t)ss, (uint16_t)se, (uint8_t)sd };
    if (!pet_plan_valid(p)) return "the plan has a mistake (repeated ids, or a timer with no length?)";
    return NULL;
}

/* ---------- requests ---------- */

static void add_basics(cJSON *r)
{
    cJSON_AddStringToObject(r, "name", s_name);
    cJSON_AddNumberToObject(r, "level", s_pet->level);
    cJSON_AddNumberToObject(r, "xp", s_pet->xp);
    int batt = s_hooks && s_hooks->battery_percent ? s_hooks->battery_percent() : -1;
    if (batt >= 0) cJSON_AddNumberToObject(r, "battery", batt);
    else cJSON_AddNullToObject(r, "battery");
    put_time(r, "time", s_pet->now);
    cJSON_AddStringToObject(r, "mode", MODES[s_pet->mode]);
}

static cJSON *handle(const cJSON *req)
{
    cJSON *r = cJSON_CreateObject();
    const cJSON *cmd = cJSON_GetObjectItemCaseSensitive(req, "cmd");
    const char *c = cJSON_IsString(cmd) ? cmd->valuestring : "";
    cJSON_AddStringToObject(r, "cmd", c);
    const char *err = NULL;

    if (!strcmp(c, "hello")) {
        cJSON_AddNumberToObject(r, "proto", SYNC_PROTOCOL);
        cJSON_AddStringToObject(r, "fw", FW_VERSION);
        add_basics(r);
        cJSON_AddNumberToObject(r, "tasks_today", pet_task_count(s_pet));
        cJSON_AddNumberToObject(r, "done_today", pet_done_count(s_pet));
    } else if (!strcmp(c, "status")) {
        add_basics(r);
        cJSON_AddBoolToObject(r, "due", s_pet->due);
        cJSON *today = cJSON_AddArrayToObject(r, "today");
        for (int i = 0; i < pet_task_count(s_pet); i++) {
            const pet_task_t *t = pet_task(s_pet, i);
            cJSON *o = cJSON_CreateObject();
            cJSON_AddNumberToObject(o, "id", t->id);
            cJSON_AddStringToObject(o, "name", t->name);
            cJSON_AddStringToObject(o, "icon", ICONS[t->icon]);
            put_hhmm(o, "time", t->time_min);
            cJSON_AddBoolToObject(o, "done", s_pet->done[i]);
            cJSON_AddItemToArray(today, o);
        }
    } else if (!strcmp(c, "get_plan")) {
        cJSON_AddItemToObject(r, "plan", plan_to_json(&s_pet->plan));
    } else if (!strcmp(c, "set_plan")) {
        static pet_plan_t plan;              /* about 600 bytes: keep it off the stack */
        const cJSON *p = cJSON_GetObjectItemCaseSensitive(req, "plan");
        err = cJSON_IsObject(p) ? plan_from_json(p, &plan) : "set_plan needs a plan";
        if (!err && !pet_set_plan(s_pet, &plan)) err = "the plan has a mistake";
        if (!err && s_hooks && s_hooks->plan_changed) s_hooks->plan_changed();
        if (!err) cJSON_AddNumberToObject(r, "tasks_today", pet_task_count(s_pet));
    } else if (!strcmp(c, "set_time")) {
        const cJSON *t = cJSON_GetObjectItemCaseSensitive(req, "time");
        int y, mo, d, h, mi, se;
        if (!cJSON_IsString(t) || sscanf(t->valuestring, "%d-%d-%dT%d:%d:%d", &y, &mo, &d, &h, &mi, &se) != 6
            || y < 2000 || y > 2099 || mo < 1 || mo > 12 || d < 1 || d > 31 || h > 23 || mi > 59 || se > 59) {
            err = "time must look like 2026-11-09T15:40:00";
        } else {
            pet_time_t now = pet_time(y, mo, d, h, mi, se);
            pet_set_time(s_pet, now);
            if (s_hooks && s_hooks->time_set) s_hooks->time_set(now);
            put_time(r, "time", now);
        }
    } else if (!strcmp(c, "set_name")) {
        const cJSON *n = cJSON_GetObjectItemCaseSensitive(req, "name");
        char name[SYNC_NAME_LEN];
        if (!cJSON_IsString(n) || !copy_name(name, sizeof(name), n->valuestring)) err = "name can't be empty";
        else {
            memcpy(s_name, name, sizeof(s_name));
            if (s_hooks && s_hooks->name_changed) s_hooks->name_changed(s_name);
            cJSON_AddStringToObject(r, "name", s_name);
        }
    } else {
        err = "unknown cmd";
    }

    cJSON_AddBoolToObject(r, "ok", err == NULL);
    if (err) cJSON_AddStringToObject(r, "error", err);
    return r;
}

size_t sync_handle(const char *request, char *reply, size_t cap)
{
    cJSON *req = cJSON_Parse(request), *r;
    if (!cJSON_IsObject(req)) {
        r = cJSON_CreateObject();
        cJSON_AddBoolToObject(r, "ok", false);
        cJSON_AddStringToObject(r, "error", "not JSON");
    } else {
        r = handle(req);
    }
    cJSON_Delete(req);
    bool fits = cJSON_PrintPreallocated(r, reply, (int)cap, false);
    cJSON_Delete(r);
    if (!fits) return (size_t)snprintf(reply, cap, "{\"ok\":false,\"error\":\"reply too long\"}");
    return strlen(reply);
}

/* ---------- framing: lines ---------- */

static char s_in[SYNC_MAX_MSG];
static size_t s_in_len;
static bool s_overflow;

void sync_reset(void) { s_in_len = 0; s_overflow = false; }

void sync_receive(const char *data, size_t len, sync_send_t send)
{
    static char out[SYNC_MAX_MSG + 1];
    for (size_t i = 0; i < len; i++) {
        char ch = data[i];
        if (ch == '\r' || ch == 0) continue;          /* stray carriage returns and zero bytes */
        if (ch != '\n') {
            if (s_in_len + 1 < sizeof(s_in)) s_in[s_in_len++] = ch;
            else s_overflow = true;
            continue;
        }
        if (s_in_len == 0 && !s_overflow) continue;            /* blank line */
        size_t n;
        if (s_overflow) n = (size_t)snprintf(out, sizeof(out) - 1, "{\"ok\":false,\"error\":\"message too long\"}");
        else { s_in[s_in_len] = 0; n = sync_handle(s_in, out, sizeof(out) - 1); }
        out[n++] = '\n';
        send(out, n);
        sync_reset();
    }
}
