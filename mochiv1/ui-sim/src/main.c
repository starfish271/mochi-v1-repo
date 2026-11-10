/*
 * main.c - desktop simulator entry point.
 *
 * Opens a 280x240 window (the pendant held sideways), uses the mouse as
 * the touchscreen, and runs the pet clock. Only this file is simulator-specific;
 * src/pet/ and src/ui/ are meant to move to the pendant.
 *
 * Keyboard (simulator only, not part of the pendant UI):
 *   Left / Right arrow keys - the PWR (left) and BOOT (right) buttons
 *   P  - hold PWR: asks "Power off?" (yes saves and closes the simulator)
 *   M  - hold BOOT: logs the task on screen, next mode on Agenda, or Mochi emotes
 *   D  - jump the clock to the next task's time
 *   F  - toggle fast-forward (time x PET_SIM_FAST_FORWARD)
 *   L  - battery level: full, low, no battery (the simulator has no battery)
 *
 * Command line:
 *   ./build/moshi_sim                       run interactively
 *   ./build/moshi_sim --selftest <dir>      run a scripted day with a fake finger,
 *                                           checking results and saving .bmp screenshots
 */
#include "lvgl.h"
#include "pet/pet.h"
#include "pet/pet_config.h"
#include "ui/ui.h"
#include "ui/screens.h"
#include "ui/theme.h"
#include "ui/mochi.h"
#include "ui/power.h"
#include "ui/parts.h"
#include "ui/battery.h"
#include "sync/sync.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#define WINDOW_ZOOM     2      /* draw each pixel 2x2 so it's not tiny on a laptop screen */
#define PET_TICK_MS     250    /* how often pet time advances */

static pet_state_t s_pet;
static lv_display_t *s_disp;
static float s_speed = 1.0f;
static uint32_t s_last_tick;

/* The simulator has no backlight, so a black sheet over the window stands in. */
static void sim_backlight(uint8_t percent)
{
    static lv_obj_t *sheet;
    if (!sheet) {
        sheet = lv_obj_create(lv_layer_sys());
        lv_obj_remove_style_all(sheet);
        lv_obj_set_size(sheet, SCREEN_W, SCREEN_H);
        lv_obj_set_style_bg_color(sheet, lv_color_black(), 0);
        lv_obj_set_clickable(sheet, false);
    }
    lv_obj_set_style_bg_opa(sheet, (lv_opa_t)(255 - 255 * percent / 100), 0);
}

/* Saving: the board uses flash; the simulator keeps a small file in the folder it runs from. */
#define SAVE_FILE "mochi_sim_save.bin"
#define AUTOSAVE_MS 5000
static pet_save_t s_saved;
static uint32_t s_last_save;

#define PLAN_FILE "mochi_sim_plan.bin"

static void load_pet(void)
{
    pet_plan_save_t ps;
    FILE *pf = fopen(PLAN_FILE, "rb");
    size_t pn = pf ? fread(&ps, 1, sizeof(ps), pf) : 0;
    if (pf) fclose(pf);
    if (pn && pet_plan_restore(&s_pet, &ps, pn)) printf("[sim] loaded plan: %d tasks\n", s_pet.plan.task_count);

    pet_save_t sv;
    FILE *f = fopen(SAVE_FILE, "rb");
    size_t n = f ? fread(&sv, 1, sizeof(sv), f) : 0;
    if (f) fclose(f);
    if (n && pet_restore(&s_pet, &sv, n)) printf("[sim] loaded save: level %d, %d/100\n", s_pet.level, s_pet.xp);
    else printf("[sim] no save found, starting fresh\n");
    pet_save(&s_pet, &s_saved);
}

static void save_pet(void)
{
    pet_save_t sv;
    pet_save(&s_pet, &sv);
    if (!memcmp(&sv, &s_saved, sizeof(sv))) return;     /* nothing new */
    FILE *f = fopen(SAVE_FILE, "wb");
    if (!f) { fprintf(stderr, "can't write %s\n", SAVE_FILE); return; }
    fwrite(&sv, 1, sizeof(sv), f);
    fclose(f);
    s_saved = sv;
    printf("[sim] saved: level %d, %d/100\n", s_pet.level, s_pet.xp);
}

static void power_off(void)
{
    save_pet();
    printf("[sim] powered off\n");
    exit(0);
}

static void update_title(void)
{
#ifdef __EMSCRIPTEN__
    return;          /* in the browser demo the page keeps its own title */
#endif
    char title[64];
    snprintf(title, sizeof(title), "Mochi v1 sim - %.0fx speed", s_speed);
    lv_sdl_window_set_title(s_disp, title);
}

static void pet_tick_cb(lv_timer_t *t)
{
    (void)t;
    uint32_t elapsed_ms = lv_tick_elaps(s_last_tick);
    s_last_tick = lv_tick_get();
    pet_advance(&s_pet, (elapsed_ms / 1000.0) * s_speed);
    ui_refresh();
    if (lv_tick_elaps(s_last_save) >= AUTOSAVE_MS) { s_last_save = lv_tick_get(); save_pet(); }
}

static void sim_boot_held(lv_timer_t *t) { (void)t; ui_hold_right(); ui_right_released(true); }

static void toggle_speed(void)
{
    s_speed = (s_speed == 1.0f) ? PET_SIM_FAST_FORWARD : 1.0f;
    ui_set_time_scale(s_speed);
    update_title();
    printf("[sim] speed %.0fx\n", s_speed);
}

/* The simulator has no battery: cycle through full, low and none to see each. */
static void cycle_battery(void)
{
    static const int LEVELS[] = { 100, 15, -1 };
    static int i;
    i = (i + 1) % 3;
    ui_set_battery(LEVELS[i]);
    printf("[sim] battery %d%%\n", LEVELS[i]);
}

static void on_key(lv_event_t *e)
{
    uint32_t key = lv_event_get_key(e);
    if (key == 'f' || key == 'F') {
        toggle_speed();
    } else if (key == LV_KEY_LEFT) {
        ui_press_left();
    } else if (key == LV_KEY_RIGHT) {
        ui_press_right();
    } else if (key == 'p' || key == 'P') {
        ui_ask_power_off();
    } else if (key == 'm' || key == 'M') {
        /* Act out a full BOOT hold, so the bubble visibly fills */
        ui_right_pressed();
        lv_timer_t *t = lv_timer_create(sim_boot_held, HOLD_MS + 100, NULL);
        lv_timer_set_repeat_count(t, 1);
    } else if (key == 'l' || key == 'L') {
        cycle_battery();
    } else if (key == 'd' || key == 'D') {
        pet_skip_to_next_task(&s_pet);
        ui_refresh();
    }
}

/* Keyboard keys go to whatever object has focus in an LVGL "group".
 * This invisible object exists only to receive them. */
static void setup_keyboard(void)
{
    lv_indev_t *kb = lv_sdl_keyboard_create();
    lv_group_t *g = lv_group_create();
    lv_indev_set_group(kb, g);

    lv_obj_t *sink = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(sink);
    lv_obj_set_size(sink, 0, 0);
    lv_obj_add_event_cb(sink, on_key, LV_EVENT_KEY, NULL);
    lv_group_add_obj(g, sink);
}

/* Write an LVGL RGB888 snapshot (stored B,G,R) as a 24-bit .bmp file. */
static int write_bmp(const char *path, const lv_draw_buf_t *buf)
{
    const uint32_t w = buf->header.w, h = buf->header.h;
    const uint32_t row = (w * 3 + 3) & ~3u;
    const uint32_t size = 54 + row * h;
    uint8_t hdr[54] = {'B', 'M'};
    #define PUT32(o, v) do { hdr[o] = (v) & 0xFF; hdr[o+1] = ((v) >> 8) & 0xFF; \
                             hdr[o+2] = ((v) >> 16) & 0xFF; hdr[o+3] = ((v) >> 24) & 0xFF; } while (0)
    PUT32(2, size); PUT32(10, 54); PUT32(14, 40); PUT32(18, w); PUT32(22, h);
    hdr[26] = 1; hdr[28] = 24; PUT32(34, row * h);
    #undef PUT32

    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    fwrite(hdr, 1, sizeof(hdr), f);
    uint8_t pad[3] = {0};
    for (int32_t y = h - 1; y >= 0; y--) {          /* BMP rows go bottom-up */
        fwrite(buf->data + y * buf->header.stride, 1, w * 3, f);
        fwrite(pad, 1, row - w * 3, f);
    }
    fclose(f);
    return 0;
}

static int snap(const char *dir, const char *name)
{
    lv_refr_now(NULL);
    lv_draw_buf_t *snap = lv_snapshot_take(lv_screen_active(), LV_COLOR_FORMAT_RGB888);
    if (!snap) { fprintf(stderr, "snapshot failed\n"); return 1; }
    char path[512];
    snprintf(path, sizeof(path), "%s/%s.bmp", dir, name);
    int rc = write_bmp(path, snap);
    if (rc != 0) fprintf(stderr, "can't write %s\n", path);
    else printf("[sim] saved %s\n", path);
    lv_draw_buf_destroy(snap);
    return rc;
}

/* ---------- self-test: a scripted finger, going through LVGL's real touch handling ---------- */

static int32_t s_fx, s_fy;
static bool s_fdown;
static int s_fails;

static void finger_read(lv_indev_t *i, lv_indev_data_t *d)
{
    (void)i;
    d->point.x = s_fx; d->point.y = s_fy;
    d->state = s_fdown ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static void run_ms(uint32_t ms)
{
    uint32_t start = lv_tick_get();
    while (lv_tick_elaps(start) < ms) { lv_timer_handler(); usleep(5000); }
}

static void drag(int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
    s_fx = x0; s_fy = y0; s_fdown = true;
    run_ms(60);
    for (int i = 1; i <= 10; i++) {
        s_fx = x0 + (x1 - x0) * i / 10;
        s_fy = y0 + (y1 - y0) * i / 10;
        run_ms(25);
    }
    s_fdown = false;
    run_ms(500);
}

static void press_for(int32_t x, int32_t y, uint32_t ms)
{
    s_fx = x; s_fy = y; s_fdown = true;
    run_ms(ms);
    s_fdown = false;
    run_ms(80);
}

static void tap(int32_t x, int32_t y) { press_for(x, y, 80); }

#define CHECK(cond, what) do { \
    bool ok_ = (cond); printf("%s %s\n", ok_ ? "[ ok ]" : "[FAIL]", what); if (!ok_) s_fails++; } while (0)
#define HOLD_MS_FULL  1100
#define BUBBLE        140, 50                     /* middle of a task bubble */
#define ON_TASK(n)    (ui_current_screen() == UI_SCREEN_HOME && log_page() == (n))   /* 0 is Home itself */
#define UP()          drag(140, 200, 140, 40)     /* finger moves up: the next task */
#define DOWN()        drag(140, 40, 140, 200)
/* Holding BOOT the way the board reports it: down, held long enough, up */
#define HOLD_BOOT()   do { ui_right_pressed(); run_ms(HOLD_MS + 100); ui_hold_right(); ui_right_released(true); } while (0)
#define MOVE_MS       600                         /* long enough for a screen change to finish */
#define RIGHT()       do { ui_press_right(); run_ms(MOVE_MS); } while (0)
#define LEFT()        do { ui_press_left(); run_ms(MOVE_MS); } while (0)
#define OOPS          238, 214                    /* the Oops tag during a celebration */
#define POPUP_NO      92, 148
#define POPUP_YES     188, 148

static bool s_power_off_called;

/* For the sync checks: collects what Mochi would send back over Bluetooth */
static char s_sent[SYNC_MAX_MSG + 1];
static size_t s_sent_len;
static int s_sent_count;
static void test_send(const char *data, size_t len)
{
    if (len > SYNC_MAX_MSG) len = SYNC_MAX_MSG;
    memcpy(s_sent, data, len);
    s_sent[len] = 0;
    s_sent_len = len;
    s_sent_count++;
}
static void test_power_off(void) { s_power_off_called = true; }

static int selftest(const char *dir)
{
    lv_indev_t *f = lv_indev_create();
    lv_indev_set_type(f, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(f, finger_read);
    s_fx = 5; s_fy = 5;
    ui_set_power_off_cb(test_power_off);

    /* ---- The clock and schedule (rules only, on a separate pet) ---- */
    {
        pet_date_t d = pet_date(pet_time(2026, 11, 9, 7, 35, 0));
        CHECK(d.year == 2026 && d.month == 11 && d.day == 9 && d.wday == 1 && d.hour == 7 && d.minute == 35,
              "dates: 9 November 2026 is a Monday");
        pet_state_t t;
        pet_init(&t, pet_time(2026, 11, 9, 6, 59, 30));
        pet_start(&t);
        CHECK(t.mode == PET_MODE_SLEEP && pet_task_count(&t) == 5, "before 7:00 on a Monday: asleep, five tasks today");
        pet_advance(&t, 60);
        CHECK(pet_take_events(&t) == PET_EVENT_ALARM, "7:00: the alarm rings");
        pet_new_day(&t);
        pet_set_time(&t, pet_time(2026, 11, 9, 7, 29, 0));
        CHECK(!t.due, "7:29: brushing (7:30) isn't due yet");
        pet_advance(&t, 90);
        CHECK(t.due, "7:30: brushing is due");
        pet_set_time(&t, pet_time(2026, 11, 9, 8, 29, 30));
        pet_take_events(&t);
        pet_advance(&t, 60);
        CHECK(pet_take_events(&t) == PET_EVENT_SCHOOL_START, "8:30 on a weekday: school starts");
        pet_set_mode(&t, PET_MODE_SCHOOL);
        pet_set_time(&t, pet_time(2026, 11, 9, 14, 59, 30));
        pet_advance(&t, 60);
        CHECK(pet_take_events(&t) == PET_EVENT_SCHOOL_END, "15:00: school's out");
        pet_set_mode(&t, PET_MODE_DAY);
        pet_finish_task(&t, 0);
        pet_save_t sv;
        pet_save(&t, &sv);
        pet_set_time(&t, pet_time(2026, 11, 9, 19, 59, 30));
        pet_advance(&t, 60);
        CHECK(pet_take_events(&t) == PET_EVENT_BEDTIME, "20:00: bedtime");
        pet_set_time(&t, pet_time(2026, 11, 9, 23, 59, 30));
        pet_advance(&t, 60);
        CHECK((pet_take_events(&t) & PET_EVENT_NEW_DAY) && pet_done_count(&t) == 0, "midnight while awake: a new day, nothing done");

        pet_state_t r;
        pet_init(&r, pet_time(2026, 11, 9, 12, 0, 0));
        CHECK(pet_restore(&r, &sv, sizeof(sv)), "progress save loads");
        pet_start(&r);
        CHECK(r.done[0] && pet_done_count(&r) == 1, "restarting the same day keeps today's finished tasks");
        pet_init(&r, pet_time(2026, 11, 10, 12, 0, 0));
        pet_restore(&r, &sv, sizeof(sv));
        pet_start(&r);
        CHECK(pet_done_count(&r) == 0, "restarting the next day starts fresh");

        pet_init(&r, pet_time(2026, 11, 14, 8, 29, 30));      /* a Saturday */
        pet_start(&r);
        pet_advance(&r, 60);
        CHECK(pet_task_count(&r) == 3 && pet_take_events(&r) == 0, "Saturday: three tasks, no school");

        pet_plan_t plan = r.plan;
        plan.tasks[0].icon = 99;
        CHECK(!pet_set_plan(&r, &plan), "a plan with a bad icon is refused");
        plan = r.plan;
        plan.tasks[plan.task_count] = plan.tasks[0];
        plan.tasks[plan.task_count].id = 9;
        strcpy(plan.tasks[plan.task_count].name, "Read a book");
        plan.tasks[plan.task_count].time_min = 18 * 60;
        plan.task_count++;
        CHECK(pet_set_plan(&r, &plan) && pet_task_count(&r) == 4 && !strcmp(pet_task(&r, 2)->name, "Read a book"),
              "adding a task to the plan puts it in today's list, in time order");
    }

    /* ---- Sync: the messages the app will send (on a separate pet) ---- */
    {
        pet_state_t t;
        pet_init(&t, pet_time(2026, 11, 9, 7, 35, 0));
        pet_start(&t);
        sync_init(&t, NULL, "Pip");
        static char reply[SYNC_MAX_MSG];
        sync_handle("{\"cmd\":\"hello\"}", reply, sizeof(reply));
        CHECK(strstr(reply, "\"ok\":true") && strstr(reply, "\"name\":\"Pip\"") && strstr(reply, "\"tasks_today\":5"),
              "sync hello: name, and five tasks today");
        sync_handle("{\"cmd\":\"get_plan\"}", reply, sizeof(reply));
        CHECK(strstr(reply, "\"name\":\"Brush teeth\"") && strstr(reply, "\"time\":\"07:30\"") && strstr(reply, "\"wake\":\"07:00\""),
              "sync get_plan: tasks and schedule as JSON");
        /* send the plan straight back, with one task added */
        static char req[SYNC_MAX_MSG];
        const char *plan = strstr(reply, "\"plan\":") + 7;
        char *end = strrchr(reply, '}');
        int plan_len = (int)(strrchr(plan, '}') - plan);   /* the plan object ends at the reply's second-to-last brace */
        (void)end;
        snprintf(req, sizeof(req), "{\"cmd\":\"set_plan\",\"plan\":%.*s}", plan_len + 1 - 1, plan);
        size_t n = sync_handle(req, reply, sizeof(reply));
        CHECK(n && strstr(reply, "\"ok\":true") && pet_task_count(&t) == 5, "sync set_plan: the same plan goes back in unchanged");
        sync_handle("{\"cmd\":\"set_plan\",\"plan\":{\"tasks\":[{\"name\":\"Read a book\",\"icon\":\"book\",\"kind\":\"timer\",\"time\":\"18:00\",\"seconds\":900,\"days\":[\"mon\"]}],"
                    "\"schedule\":{\"wake\":\"06:45\",\"bedtime\":\"20:30\",\"school_start\":\"08:00\",\"school_end\":\"14:30\",\"school_days\":[\"mon\",\"fri\"]}}}", reply, sizeof(reply));
        CHECK(strstr(reply, "\"ok\":true") && pet_task_count(&t) == 1 && !strcmp(pet_task(&t, 0)->name, "Read a book")
              && t.plan.schedule.wake_min == 6 * 60 + 45, "sync set_plan: a new plan replaces today's list and the schedule");
        sync_handle("{\"cmd\":\"set_plan\",\"plan\":{\"tasks\":[{\"name\":\"X\",\"icon\":\"rocket\",\"kind\":\"plain\",\"time\":\"09:00\",\"days\":[]}],\"schedule\":{}}}", reply, sizeof(reply));
        CHECK(strstr(reply, "\"ok\":false") && strstr(reply, "unknown icon") && pet_task_count(&t) == 1, "sync set_plan: a bad plan is refused, nothing changes");
        sync_handle("{\"cmd\":\"set_time\",\"time\":\"2026-11-10T06:30:00\"}", reply, sizeof(reply));
        pet_date_t d = pet_date(t.now);
        CHECK(strstr(reply, "\"ok\":true") && d.day == 10 && d.hour == 6 && d.minute == 30, "sync set_time sets the clock");
        sync_handle("{\"cmd\":\"set_name\",\"name\":\"Biscuit\"}", reply, sizeof(reply));
        CHECK(!strcmp(sync_name(), "Biscuit"), "sync set_name");
        sync_handle("not json", reply, sizeof(reply));
        CHECK(strstr(reply, "\"ok\":false"), "sync: something that isn't JSON gets an error");
        s_sent_count = 0;
        sync_reset();
        sync_receive("{\"cmd\":\"st", 10, test_send);
        CHECK(s_sent_count == 0, "sync: half a message waits for the rest");
        sync_receive("atus\"}\n", 7, test_send);
        CHECK(s_sent_count == 1 && strstr(s_sent, "\"today\":[") && s_sent[s_sent_len - 1] == '\n', "sync: a message split in pieces gets one reply, ending in a newline");
    }

    run_ms(200);
    CHECK(ui_current_screen() == UI_SCREEN_HOME, "starts on Home");
    CHECK(!home_big_time_shown() && home_status_shown(), "a task is due: Mochi's alert, with the status bar");
    snap(dir, "01_home");

    /* Swiping no longer changes screens; the arrows do */
    drag(240, 200, 60, 200);
    CHECK(ui_current_screen() == UI_SCREEN_HOME, "swiping left doesn't change screens");
    drag(60, 200, 240, 200);
    CHECK(ui_current_screen() == UI_SCREEN_HOME, "swiping right doesn't change screens");

    /* Three screens. The shared Mochi stays still between Home and Mochi, and slides away toward Agenda */
    ui_press_right();
    run_ms(80);
    CHECK(ui_mochi_screen_x() == MOCHI_X, "Mochi holds still mid-move, Home to Mochi");
    snap(dir, "01a_mid_home_mochi");
    run_ms(MOVE_MS);
    CHECK(ui_current_screen() == UI_SCREEN_MOCHI, "right arrow: Home to Mochi");
    RIGHT();
    CHECK(ui_current_screen() == UI_SCREEN_MOCHI, "right arrow stops at the last screen");
    LEFT();
    CHECK(ui_current_screen() == UI_SCREEN_HOME && ui_mochi_screen_x() == MOCHI_X, "left arrow back to Home");
    ui_press_left();
    run_ms(80);
    CHECK(ui_mochi_screen_x() > MOCHI_X, "Mochi slides away mid-move, Home to Agenda");
    snap(dir, "01c_mid_home_agenda");
    run_ms(MOVE_MS);
    CHECK(ui_current_screen() == UI_SCREEN_AGENDA && ui_mochi_screen_x() >= SCREEN_W, "Mochi fully off the Agenda screen");
    snap(dir, "02_agenda_today");
    LEFT();
    CHECK(ui_current_screen() == UI_SCREEN_AGENDA, "left arrow stops at the first screen");

    tap(200, 30);
    run_ms(100);
    snap(dir, "03_agenda_week");
    tap(60, 30);
    run_ms(100);
    tap(60, 110);    /* tapping a row must not check anything off */
    CHECK(pet_done_count(&s_pet) == 0, "Agenda rows can't check off a task");
    RIGHT();
    CHECK(ui_current_screen() == UI_SCREEN_HOME && ui_mochi_screen_x() == MOCHI_X, "right arrow back to Home, Mochi in place");

    /* Touches on Mochi: a tap pets. A drag across Mochi also pets (like stroking), and no longer changes screens. */
    uint32_t stage_items = lv_obj_get_child_count(ui_stage());
    tap(140, 170);
    CHECK(lv_obj_get_child_count(ui_stage()) == stage_items + 1, "tapping Mochi on Home pets (heart appears)");
    run_ms(1000);
    drag(190, 170, 20, 170);
    CHECK(ui_current_screen() == UI_SCREEN_HOME, "a drag across Mochi doesn't change screen");
    run_ms(1000);

    /* The tasks are under Home */
    UP();
    CHECK(ON_TASK(1), "scrolling up from Home shows the next task");
    CHECK(ui_mochi_screen_x() == MOCHI_X, "Mochi stays in place");
    CHECK(log_timeline_selected() == 1, "the timeline outlines that task");
    DOWN();
    CHECK(ON_TASK(0), "scrolling down returns to Home");
    CHECK(log_timeline_selected() == 0 && log_timeline_first() == 0, "the timeline outlines the house, at the top");

    /* Further down the list, the timeline slides so the outlined task stays in view */
    UP(); UP(); UP(); UP();
    run_ms(300);
    CHECK(ON_TASK(4) && log_timeline_selected() == 4 && log_timeline_first() == 3, "the timeline slides down with the list");
    snap(dir, "04a_timeline_slid");
    DOWN(); DOWN(); DOWN(); DOWN();
    run_ms(300);
    CHECK(ON_TASK(0) && log_timeline_first() == 0, "and slides back up");

    tap(120, 66);   /* Mochi's "Time for a task!" bubble on Home */
    run_ms(MOVE_MS);
    CHECK(ON_TASK(1), "tapping Mochi's message bubble goes to the next task");
    RIGHT();
    LEFT();
    CHECK(ON_TASK(1), "on a task, the arrows don't change screens");
    snap(dir, "04_log_purple");

    press_for(BUBBLE, 300);
    CHECK(!log_running() && pet_done_count(&s_pet) == 0, "short press on a bubble does nothing");

    /* Dragging up or down still loads other tasks */
    drag(140, 150, 140, 40);
    snap(dir, "05_log_white");
    press_for(BUBBLE, 500);
    CHECK(pet_done_count(&s_pet) == 0, "half a hold doesn't finish");
    drag(140, 150, 140, 40);
    snap(dir, "06_log_yellow");

    /* Yellow: hold starts the timer; an arrow leaves it; hold again finishes early */
    press_for(BUBBLE, HOLD_MS_FULL);
    CHECK(log_running() && pet_done_count(&s_pet) == 0, "holding yellow starts its timer, not done yet");
    run_ms(300);
    snap(dir, "07_log_timer_running");
    LEFT();
    CHECK(!log_running() && ON_TASK(3), "an arrow leaves the timer and stays on that task");
    press_for(BUBBLE, HOLD_MS_FULL);
    press_for(BUBBLE, HOLD_MS_FULL);
    CHECK(!log_running() && s_pet.done[2], "holding again finishes homework early");
    run_ms(500);
    snap(dir, "08_celebration");
    tap(OOPS);
    run_ms(100);
    CHECK(!s_pet.done[2] && ON_TASK(3), "Oops undoes and returns to that task");

    /* Back to the first task; purple runs and finishes by itself */
    DOWN();
    DOWN();
    CHECK(ON_TASK(1), "scrolling down goes back through the tasks");
    ui_set_time_scale(60.0f);
    press_for(BUBBLE, HOLD_MS_FULL);
    CHECK(log_running() || s_pet.done[0], "holding purple starts its experience");
    snap(dir, "09_log_experience");
    run_ms(2500);
    CHECK(s_pet.done[0], "the experience finishes by itself");
    ui_set_time_scale(1.0f);
    run_ms(2500);
    CHECK(ON_TASK(0), "returns to Home after celebrating");
    snap(dir, "10_home_trail_moved");
    CHECK(home_big_time_shown() && !home_status_shown(), "no alert: Home shows the big time, and the status bar steps aside");
    UP();
    CHECK(home_status_shown(), "scrolling to a task brings the status bar back");
    DOWN();
    CHECK(s_pet.due == false, "attention icon gone until the next task is due");

    /* Dress up */
    RIGHT();
    CHECK(ui_current_screen() == UI_SCREEN_MOCHI, "one right press reaches the Mochi screen");
    tap(242, 110);   /* second item in the list: first hat */
    run_ms(100);
    CHECK(s_pet.wear[GEAR_HAT] == 0, "tapping an item wears it");
    tap(36, 110);    /* scarves */
    run_ms(100);
    tap(242, 110);
    run_ms(100);
    CHECK(s_pet.wear[GEAR_SCARF] == 0, "scarves work too");
    tap(36, 176);    /* glasses */
    run_ms(100);
    snap(dir, "11_mochi_screen");

    /* Holding BOOT (the right button) */
    uint32_t items = lv_obj_get_child_count(ui_stage());
    HOLD_BOOT();
    run_ms(100);
    CHECK(lv_obj_get_child_count(ui_stage()) == items + 1 && s_pet.mode == PET_MODE_DAY,
          "holding BOOT on the Mochi screen makes Mochi emote");
    run_ms(1500);
    LEFT();
    snap(dir, "12_home_dressed");
    HOLD_BOOT();
    run_ms(300);
    CHECK(lv_obj_get_child_count(ui_stage()) == items + 1, "holding BOOT on Home makes Mochi emote");
    snap(dir, "12a_emote");
    run_ms(1500);
    UP();
    int before_hold = pet_done_count(&s_pet);
    ui_right_pressed();
    run_ms(450);
    CHECK(pet_done_count(&s_pet) == before_hold, "half a BOOT hold: the bubble is filling, nothing logged yet");
    snap(dir, "12b_boot_filling");
    run_ms(650);
    ui_hold_right();
    ui_right_released(true);
    run_ms(200);
    CHECK(pet_done_count(&s_pet) == before_hold + 1, "holding BOOT long enough fills the bubble and logs the task");
    run_ms(2500);
    CHECK(ON_TASK(0), "back to Home after celebrating");
    LEFT();
    HOLD_BOOT();
    run_ms(200);

    /* Saving */
    pet_save_t sv;
    pet_save(&s_pet, &sv);
    pet_state_t copy;
    pet_init(&copy, s_pet.now);
    CHECK(pet_restore(&copy, &sv, sizeof(sv)) && copy.level == s_pet.level && copy.xp == s_pet.xp
          && copy.wear[GEAR_HAT] == 0 && copy.wear[GEAR_SCARF] == 0, "a save brings back level, XP and clothes");
    CHECK(!pet_restore(&copy, &sv, sizeof(sv) - 1), "a save of the wrong size is ignored");
    sv.magic = 0;
    CHECK(!pet_restore(&copy, &sv, sizeof(sv)), "something that isn't a save is ignored");

    /* School */
    CHECK(s_pet.mode == PET_MODE_SCHOOL && ui_current_screen() == UI_SCREEN_HOME, "holding BOOT on Agenda switches mode: school, on Home");
    snap(dir, "13_school_home");
    items = lv_obj_get_child_count(ui_stage());
    HOLD_BOOT();
    run_ms(100);
    CHECK(lv_obj_get_child_count(ui_stage()) == items && s_pet.mode == PET_MODE_SCHOOL, "no emoting at school");
    UP();
    CHECK(ON_TASK(1), "tasks still reachable at school");
    snap(dir, "14_school_log");
    int before = pet_done_count(&s_pet);
    press_for(BUBBLE, HOLD_MS_FULL);
    CHECK(pet_done_count(&s_pet) == before + 1 && !log_running(), "hold logs right away at school");
    run_ms(200);
    snap(dir, "15_school_logged");
    run_ms(1300);
    RIGHT();
    RIGHT();
    CHECK(ui_current_screen() != UI_SCREEN_MOCHI, "dress-up can't be reached at school");

    /* Sleep ignores everything */
    HOLD_BOOT();
    run_ms(100);
    CHECK(s_pet.mode == PET_MODE_SCHOOL, "holding BOOT on Home at school does nothing");
    LEFT();
    HOLD_BOOT();
    run_ms(200);
    CHECK(s_pet.mode == PET_MODE_SLEEP, "holding BOOT on Agenda again: bedtime sleeps");
    snap(dir, "16_full_sleep");
    tap(140, 120);
    press_for(BUBBLE, HOLD_MS_FULL);
    ui_press_left();
    ui_press_right();
    run_ms(100);
    CHECK(s_pet.mode == PET_MODE_SLEEP, "nothing works during full sleep");

    /* Alarm */
    HOLD_BOOT();
    run_ms(200);
    CHECK(s_pet.mode == PET_MODE_ALARM, "holding BOOT in full sleep rings the alarm");
    snap(dir, "17_alarm");
    press_for(BUBBLE, 300);
    CHECK(s_pet.mode == PET_MODE_ALARM, "short press doesn't stop the alarm");
    press_for(BUBBLE, HOLD_MS_FULL);
    run_ms(200);
    CHECK(s_pet.mode == PET_MODE_DAY && ui_current_screen() == UI_SCREEN_HOME
          && pet_done_count(&s_pet) == 0 && s_pet.due, "holding starts the day on Home, first task due");
    snap(dir, "18_morning_home");

    /* Battery level */
    CHECK(battery_percent(4200) == 100 && battery_percent(BATTERY_SHUTDOWN_MV) == 0, "battery: full and empty ends");
    CHECK(battery_percent(3840) == 50 && battery_percent(3000) == 0, "battery: middle, and below empty");
    CHECK(battery_percent(1200) == -1, "battery: very low voltage means no battery");
    CHECK(!home_battery_shown(), "no battery shown without one (the simulator has none)");
    ui_set_battery(15);
    run_ms(100);
    snap(dir, "19_battery_low");
    CHECK(home_battery_shown() && home_battery_low(), "low battery: the percentage turns red, with a battery icon");
    ui_set_battery(BATTERY_LOW_PERCENT + 1);
    CHECK(home_battery_shown() && !home_battery_low(), "above the low mark: just the percentage");
    ui_set_battery(-1);
    CHECK(!home_battery_shown(), "no battery, nothing shown");

    /* Pairing code */
    ui_show_pair_code(42);
    run_ms(100);
    CHECK(ui_pair_code_shown(), "pairing shows the code on screen");
    snap(dir, "19a_pair_code");
    ui_hide_pair_code();
    CHECK(!ui_pair_code_shown(), "and hides it after");

    /* Power off */
    ui_ask_power_off();
    run_ms(100);
    CHECK(ui_power_popup_open(), "holding PWR asks \"Power off?\"");
    snap(dir, "20_power_off");
    ui_press_right();
    run_ms(MOVE_MS);
    CHECK(ui_power_popup_open() && ui_current_screen() == UI_SCREEN_HOME, "arrows wait while the popup is up");
    tap(POPUP_NO);
    run_ms(100);
    CHECK(!ui_power_popup_open() && !s_power_off_called, "the red X closes it and stays on");
    ui_ask_power_off();
    run_ms(100);
    tap(POPUP_YES);
    run_ms(100);
    CHECK(!ui_power_popup_open() && s_power_off_called, "the green check saves and powers off");

    /* Dimming and sleeping, at the real timings */
    CHECK(power_state() == POWER_BRIGHT, "bright after activity");
    RIGHT();
    run_ms(29000);
    CHECK(power_state() == POWER_BRIGHT, "still bright just before 30 seconds");
    run_ms(2000);
    CHECK(power_state() == POWER_DIM, "dim after 30 seconds");
    tap(5, 230);
    CHECK(power_state() == POWER_BRIGHT, "a touch while dim brightens");
    ui_ask_power_off();
    run_ms(31000);
    CHECK(power_state() == POWER_DIM, "dims again after another 30 seconds");
    run_ms(8000);
    CHECK(power_state() == POWER_DIM, "still dim just before 10 seconds");
    run_ms(2000);
    CHECK(power_state() == POWER_ASLEEP, "asleep after 10 seconds of dim");
    CHECK(!ui_power_popup_open(), "an unanswered popup closes when the screen sleeps");
    press_for(BUBBLE, HOLD_MS_FULL);
    CHECK(power_state() == POWER_BRIGHT && pet_done_count(&s_pet) == 0 && !log_running(),
          "a touch wakes the screen and presses nothing underneath");
    CHECK(ui_watch_shown(), "a touch while asleep shows the watch");
    snap(dir, "21_watch");
    tap(140, 120);
    CHECK(ui_watch_shown(), "tapping the watch keeps the watch");
    drag(140, 200, 140, 60);
    CHECK(!ui_watch_shown() && ON_TASK(0), "sliding up on the watch opens Home");
    run_ms(41000);
    CHECK(power_state() == POWER_ASLEEP, "asleep again");
    tap(140, 120);
    CHECK(ui_watch_shown(), "a tap shows the watch again");
    drag(140, 60, 140, 200);
    CHECK(ui_watch_shown(), "sliding down doesn't open it");
    LEFT();
    CHECK(!ui_watch_shown() && ui_current_screen() == UI_SCREEN_HOME, "an arrow still leaves the watch for Home");
    UP();
    CHECK(ON_TASK(1), "the tasks work normally after that");

    /* A purple experience keeps the screen on */
    press_for(BUBBLE, HOLD_MS_FULL);
    CHECK(log_running(), "experience started");
    run_ms(35000);
    CHECK(power_state() == POWER_BRIGHT, "an experience doesn't dim");
    LEFT();

    /* A yellow timer may sleep; an arrow only wakes; time's up wakes the screen */
    UP();
    UP();
    press_for(BUBBLE, HOLD_MS_FULL);
    CHECK(log_running_timer(), "timer started");
    run_ms(41000);
    CHECK(power_state() == POWER_ASLEEP && log_running_timer(), "the screen sleeps while a timer keeps running");
    ui_press_left();
    run_ms(100);
    CHECK(power_state() == POWER_BRIGHT && log_running_timer() && ON_TASK(3)
          && !ui_watch_shown(), "an arrow wakes the screen without leaving the timer");
    run_ms(41000);
    CHECK(power_state() == POWER_ASLEEP, "asleep again");
    ui_set_time_scale(3000.0f);
    run_ms(1500);
    ui_set_time_scale(1.0f);
    CHECK(power_state() == POWER_BRIGHT && ON_TASK(3), "time's up wakes the screen on its task");
    LEFT();

    printf("%s: %d failed\n", s_fails ? "SELF-TEST FAILED" : "SELF-TEST PASSED", s_fails);
    return s_fails ? 1 : 0;
}

#ifdef __EMSCRIPTEN__
/* ---------- the browser demo (built into ../demo; see demo/README.md) ----------
 * The page's PWR and BOOT buttons call web_button(), and they behave like the
 * board's buttons: a quick press is an arrow, and a hold does the hold action.
 * Presses and releases are handled the moment they happen, so a slow or busy
 * browser can't turn a hold into a quick press; a timer only finishes long holds. */
#define WEB_PWR_HOLD_MS 2000
static bool s_web_down[2], s_web_fired[2];          /* 0 = PWR, 1 = BOOT */
static uint32_t s_web_at[2];

static void web_long(int which)
{
    s_web_fired[which] = true;
    if (which == 1) ui_hold_right();
    else ui_ask_power_off();
}

EMSCRIPTEN_KEEPALIVE void web_button(int which, int down)
{
    if (which != 0 && which != 1) return;
    uint32_t hold_ms = which == 1 ? HOLD_MS : WEB_PWR_HOLD_MS;
    if (down && !s_web_down[which]) {
        s_web_down[which] = true;
        s_web_fired[which] = false;
        s_web_at[which] = lv_tick_get();
        if (which == 1) ui_right_pressed();          /* on a task page, its bubble starts filling */
    } else if (!down && s_web_down[which]) {
        s_web_down[which] = false;
        if (!s_web_fired[which] && lv_tick_elaps(s_web_at[which]) >= hold_ms) web_long(which);
        if (which == 1) ui_right_released(s_web_fired[1]);
        else if (!s_web_fired[0]) ui_press_left();
    }
}

static void web_buttons_cb(lv_timer_t *t)
{
    (void)t;
    if (s_web_down[1] && !s_web_fired[1] && lv_tick_elaps(s_web_at[1]) >= HOLD_MS) web_long(1);
    if (s_web_down[0] && !s_web_fired[0] && lv_tick_elaps(s_web_at[0]) >= WEB_PWR_HOLD_MS) web_long(0);
}

/* The page's demo controls */
EMSCRIPTEN_KEEPALIVE void web_action(int what)
{
    switch (what) {
    case 0: toggle_speed(); break;
    case 1: pet_skip_to_next_task(&s_pet); ui_refresh(); break;
    case 2: cycle_battery(); break;
    case 3: ui_demo_next_mode(); break;
    }
}

EMSCRIPTEN_KEEPALIVE int web_speed(void) { return (int)s_speed; }


/* There's nothing to turn off in a browser: the screen goes dark, like a Mochi on USB. */
static void web_power_off(void)
{
    printf("[demo] power off: the screen goes dark. Tap it to wake.\n");
    power_screen_off();
}

static void web_loop(void) { lv_timer_handler(); }
#endif

int main(int argc, char **argv)
{
    lv_init();

    s_disp = lv_sdl_window_create(SCREEN_W, SCREEN_H);
    lv_sdl_window_set_zoom(s_disp, WINDOW_ZOOM);
    bool testing = argc == 3 && strcmp(argv[1], "--selftest") == 0;
    if (!testing) lv_sdl_mouse_create();     /* a stray click would upset a scripted test */
    setup_keyboard();
    update_title();

    /* The clock: your computer's local time. The self-test always starts fresh,
     * on a school day (Monday 9 November 2026) at 7:35, just after brushing time. */
    time_t host = time(NULL);
    struct tm lt;
    localtime_r(&host, &lt);
    pet_time_t now = testing ? pet_time(2026, 11, 9, 7, 35, 0)
                             : pet_time(lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday, lt.tm_hour, lt.tm_min, lt.tm_sec);
#ifdef __EMSCRIPTEN__
    now = pet_time(2026, 11, 9, 7, 35, 0);   /* the demo always starts on a school-day morning */
#endif
    pet_init(&s_pet, now);
#ifndef __EMSCRIPTEN__
    if (!testing) load_pet();
#endif
    pet_start(&s_pet);
    ui_init(&s_pet);
    ui_set_power_off_cb(power_off);
    power_init(sim_backlight);

    if (testing) {
        return selftest(argv[2]);
    }

    printf("[sim] keys: Left/Right arrows  P power off  M hold BOOT  D next task's time  F fast-forward  L battery\n");

    s_last_tick = lv_tick_get();
    lv_timer_create(pet_tick_cb, PET_TICK_MS, NULL);

#ifdef __EMSCRIPTEN__
    ui_set_power_off_cb(web_power_off);
    lv_timer_create(web_buttons_cb, 30, NULL);
    emscripten_set_main_loop(web_loop, 0, 1);      /* the browser runs the loop */
#endif
    while (1) {
        uint32_t idle_ms = lv_timer_handler();
        if (idle_ms > 30) idle_ms = 30;
        usleep(idle_ms * 1000);
    }
    return 0;
}
