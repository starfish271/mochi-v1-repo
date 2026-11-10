/*
 * board_power.c - the battery and the power button (PWR).
 *
 * How the board's power circuit works (Waveshare schematic, newer pin layout):
 *   - Pressing PWR connects the battery. The board stays on only while PWR is
 *     held, unless SYS_EN is high, so main.c sets SYS_EN high first thing.
 *   - SYS_OUT reads PWR: low while pressed.
 *   - Setting SYS_EN low turns the board off when PWR is let go. On USB it
 *     can't turn off, so the code notices it's still running and carries on.
 *   - BAT_ADC is the battery voltage divided by 3 (200k over 100k).
 *
 * The button:  short press: left arrow (also wakes the screen).
 *              hold 2 seconds: asks "Power off?". Yes saves and turns off.
 * Low battery: below BATTERY_SHUTDOWN_MV for a while, it saves and turns itself off.
 */
#include "board_power.h"
#include "driver/gpio.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"
#include "lvgl.h"

#include "ui/ui.h"
#include "ui/power.h"
#include "ui/battery.h"

static const char *TAG = "power";

#define PIN_SYS_EN        GPIO_NUM_41
#define PIN_SYS_OUT       GPIO_NUM_40
#define PIN_BAT_ADC       1              /* GPIO1 */
#define BAT_DIVIDER       3

#define BUTTON_POLL_MS    30
#define OFF_HOLD_MS       2000
#define USB_CHECK_MS      2000           /* still running this long after letting go: on USB */
#define BATTERY_POLL_MS   1000
#define BATTERY_SAMPLES   16
#define BATTERY_AVERAGE   10             /* readings averaged, so one dip doesn't count */
#define LOW_READINGS      10             /* this many low averages in a row turns it off */
#define BATTERY_LOG_MS    30000

static adc_oneshot_unit_handle_t s_adc;
static adc_cali_handle_t s_cali;
static adc_channel_t s_chan;
static int s_avg[BATTERY_AVERAGE], s_avg_n, s_avg_i, s_low_count, s_last_pct = -2;
static bool s_shutdown_refused;
static uint32_t s_last_log;

/* Turning off: on battery the board dies when PWR is let go (or at once, if
 * PWR isn't held). If it's still running a moment later, it's on USB. */
static bool s_turning_off;
static uint32_t s_off_at;

static void turn_off(const char *why)
{
    ESP_LOGI(TAG, "turning off: %s", why);
    power_screen_off();
    gpio_set_level(PIN_SYS_EN, 0);
    s_turning_off = true;
    s_off_at = lv_tick_get();
}

static void check_still_on(void)
{
    if (!s_turning_off || gpio_get_level(PIN_SYS_OUT) == 0) {
        if (s_turning_off) s_off_at = lv_tick_get();   /* PWR still held: time from release */
        return;
    }
    if (lv_tick_elaps(s_off_at) < USB_CHECK_MS) return;
    /* Still here, so USB is powering the board. Hold power again in case USB is unplugged later. */
    gpio_set_level(PIN_SYS_EN, 1);
    s_turning_off = false;
    ESP_LOGI(TAG, "still on: USB is connected, so the board can't turn off. Screen stays asleep until touched.");
}

static void button_cb(lv_timer_t *t)
{
    (void)t;
    static bool armed, was_down, off_fired;
    static uint32_t down_at;
    bool down = gpio_get_level(PIN_SYS_OUT) == 0;

    check_still_on();
    /* The press that powered the board on is still held at startup. Ignore it. */
    if (!armed) { armed = !down; was_down = down; return; }

    if (down && !was_down) {
        down_at = lv_tick_get();
        off_fired = false;
    } else if (down && !off_fired && !s_turning_off && lv_tick_elaps(down_at) >= OFF_HOLD_MS) {
        off_fired = true;
        ui_ask_power_off();
    } else if (!down && was_down && !off_fired) {
        ui_press_left();
    }
    was_down = down;
}

static int read_battery_mv(void)
{
    int sum = 0, ok = 0;
    for (int i = 0; i < BATTERY_SAMPLES; i++) {
        int raw, mv;
        if (adc_oneshot_read(s_adc, s_chan, &raw) != ESP_OK) continue;
        if (s_cali) adc_cali_raw_to_voltage(s_cali, raw, &mv);
        else mv = raw * 3300 / 4095;          /* uncalibrated fallback */
        sum += mv;
        ok++;
    }
    return ok ? sum / ok * BAT_DIVIDER : 0;
}

static void battery_cb(lv_timer_t *t)
{
    (void)t;
    s_avg[s_avg_i] = read_battery_mv();
    s_avg_i = (s_avg_i + 1) % BATTERY_AVERAGE;
    if (s_avg_n < BATTERY_AVERAGE) s_avg_n++;
    int sum = 0;
    for (int i = 0; i < s_avg_n; i++) sum += s_avg[i];
    int mv = sum / s_avg_n;
    int pct = battery_percent(mv);

    if (pct != s_last_pct) { ui_set_battery(pct); s_last_pct = pct; }
    if (s_last_log == 0 || lv_tick_elaps(s_last_log) >= BATTERY_LOG_MS) {
        s_last_log = lv_tick_get();
        if (s_last_log == 0) s_last_log = 1;
        ESP_LOGI(TAG, "battery %d.%02d V, %d%%", mv / 1000, (mv % 1000) / 10, pct);
    }

    if (s_shutdown_refused && mv > BATTERY_RESUME_MV) s_shutdown_refused = false;
    bool low = pct >= 0 && mv < BATTERY_SHUTDOWN_MV && s_avg_n == BATTERY_AVERAGE;
    s_low_count = low ? s_low_count + 1 : 0;
    if (s_low_count >= LOW_READINGS && !s_shutdown_refused && !s_turning_off) {
        s_low_count = 0;
        s_shutdown_refused = true;      /* if USB keeps it on, don't try again until it charges */
        moshi_save_pet();
        turn_off("battery empty");
    }
}

static void adc_init(void)
{
    adc_unit_t unit;
    ESP_ERROR_CHECK(adc_oneshot_io_to_channel(PIN_BAT_ADC, &unit, &s_chan));
    const adc_oneshot_unit_init_cfg_t unit_cfg = { .unit_id = unit };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&unit_cfg, &s_adc));
    const adc_oneshot_chan_cfg_t chan_cfg = { .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT };
    ESP_ERROR_CHECK(adc_oneshot_config_channel(s_adc, s_chan, &chan_cfg));
    const adc_cali_curve_fitting_config_t cali_cfg = {
        .unit_id = unit, .chan = s_chan, .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    if (adc_cali_create_scheme_curve_fitting(&cali_cfg, &s_cali) != ESP_OK) {
        s_cali = NULL;
        ESP_LOGW(TAG, "ADC calibration unavailable; battery readings will be rough");
    }
}

static void on_power_off_yes(void)
{
    moshi_save_pet();
    turn_off("chosen from the popup");
}

int board_battery_percent(void) { return s_last_pct < -1 ? -1 : s_last_pct; }

void board_power_start(void)
{
    ui_set_power_off_cb(on_power_off_yes);
    gpio_set_direction(PIN_SYS_OUT, GPIO_MODE_INPUT);    /* the board has its own pull-up */
    adc_init();
    battery_cb(NULL);
    lv_timer_create(battery_cb, BATTERY_POLL_MS, NULL);
    lv_timer_create(button_cb, BUTTON_POLL_MS, NULL);
}
