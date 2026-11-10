/*
 * main.c - pendant entry point (Waveshare ESP32-S3-Touch-LCD-1.69).
 *
 * This file is the pendant's equivalent of ../ui-sim/src/main.c: it brings up
 * the real screen and touch panel instead of a desktop window, then starts the
 * exact same rules (src/pet) and screens (src/ui).
 *
 * BOOT button:
 *   short press  right arrow (next screen to the right; also wakes the screen)
 *   hold 1 s     on a task: logs it. On Agenda (or in full sleep): next mode. Elsewhere: Mochi emotes.
 *
 * PWR button (left arrow, and "Power off?") and the battery: see board_power.c.
 * Level, XP and clothes are saved in flash (NVS) and come back after a restart.
 *
 * Display/touch settings are taken from Waveshare's own working example
 * (examples/esp-idf/02_ESP_IDF_ST7789_LVGL in their ESP32-S3-Touch-LCD-1.69 repo).
 */
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/ledc.h"
#include "driver/spi_master.h"
#include "esp_check.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lcd_touch_cst816s.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "esp_heap_caps.h"
#include <string.h>
#include <stdlib.h>

#include "pet/pet.h"
#include "ui/ui.h"
#include "ui/power.h"
#include "ui/parts.h"
#include "board_power.h"
#include "rtc.h"
#include "ble.h"
#include "sync/sync.h"

static const char *TAG = "moshi";

/* ---- Board pins (Waveshare docs + example) ---- */
#define PIN_LCD_SCLK    GPIO_NUM_6
#define PIN_LCD_MOSI    GPIO_NUM_7
#define PIN_LCD_RST     GPIO_NUM_8
#define PIN_LCD_DC      GPIO_NUM_4
#define PIN_LCD_CS      GPIO_NUM_5
#define PIN_LCD_BL      GPIO_NUM_15
#define PIN_TOUCH_SCL   GPIO_NUM_10
#define PIN_TOUCH_SDA   GPIO_NUM_11
#define PIN_TOUCH_RST   GPIO_NUM_13
#define PIN_TOUCH_INT   GPIO_NUM_14
#define PIN_BOOT_BUTTON GPIO_NUM_0
#define PIN_SYS_EN      GPIO_NUM_41   /* power hold: keeps the board on when running from battery */

/* ---- Display ----
 * The panel is physically 240 wide x 280 tall. The UI is turned 90 degrees
 * counterclockwise (landscape), so LVGL sees a 280 x 240 screen. */
#define PANEL_W         240           /* physical panel, portrait */
#define PANEL_H         280
#define LCD_H_RES       280           /* what the UI sees: landscape */
#define LCD_V_RES       240
#define LCD_SPI_HOST    SPI2_HOST
#define LCD_PIXEL_CLK   (40 * 1000 * 1000)
#define LCD_ROW_OFFSET  20            /* controller is 240x320; this panel shows rows 20..299 */

/* Orientation (counterclockwise landscape), confirmed working on the device 2026-10-20.
 * Portrait upright was: swap 0, mirror 1/1, gap (0, 20), touch mirror 1/1, no swap.
 * Flipping both LCD_MIRROR_* turns the picture 180 degrees; touch must then be
 * turned too (flip both TOUCH_MIRROR_*), or swipes come out reversed. */
#define LCD_SWAP_XY     true
#define LCD_MIRROR_X    true
#define LCD_MIRROR_Y    false
#define TOUCH_SWAP_XY   1
#define TOUCH_MIRROR_X  1
#define TOUCH_MIRROR_Y  0
#define LCD_BUF_LINES   50            /* LVGL draws in strips this tall */

#define BL_PWM_HZ       5000
#define BL_PWM_MAX      1023          /* 10-bit duty */

#define PET_TICK_MS     250
#define BOOT_POLL_MS    30
#define BOOT_LONG_MS    HOLD_MS     /* the same as holding a bubble with a finger */

static pet_state_t s_pet;
static uint32_t s_last_tick, s_last_rtc_check;
static i2c_master_bus_handle_t s_i2c;     /* touch panel and clock chip */
#define RTC_CHECK_MS    (10 * 60 * 1000)   /* re-read the clock chip now and then, so the time doesn't drift */

/* ---- Saving ---- */
#define SAVE_NAMESPACE  "mochi"
#define SAVE_KEY        "pet"
#define PLAN_KEY        "plan"
#define NAME_KEY        "name"
#define AUTOSAVE_MS     5000          /* also saved every few seconds when something changed, in case of a reset */

static pet_save_t s_saved;
static uint32_t s_last_save;

static void storage_init(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
}

static void load_pet(void)
{
    nvs_handle_t h;
    pet_save_t sv;
    size_t n = sizeof(sv);
    bool ok = nvs_open(SAVE_NAMESPACE, NVS_READONLY, &h) == ESP_OK;
    if (ok) {
        static pet_plan_save_t ps;        /* about 600 bytes: keep it off the stack */
        size_t pn = sizeof(ps);
        if (nvs_get_blob(h, PLAN_KEY, &ps, &pn) == ESP_OK && pet_plan_restore(&s_pet, &ps, pn)) {
            ESP_LOGI(TAG, "loaded plan: %d tasks", s_pet.plan.task_count);
        }
        n = sizeof(sv);
        ok = nvs_get_blob(h, SAVE_KEY, &sv, &n) == ESP_OK && pet_restore(&s_pet, &sv, n);
        nvs_close(h);
    }
    if (ok) ESP_LOGI(TAG, "loaded save: level %d, %d/100", s_pet.level, s_pet.xp);
    else ESP_LOGI(TAG, "no save found, starting fresh");
    pet_save(&s_pet, &s_saved);
}

/* The parent's plan, saved when it changes (from the app). */
void moshi_save_plan(void)
{
    static pet_plan_save_t ps;
    pet_plan_save(&s_pet, &ps);
    nvs_handle_t h;
    if (nvs_open(SAVE_NAMESPACE, NVS_READWRITE, &h) != ESP_OK) return;
    if (nvs_set_blob(h, PLAN_KEY, &ps, sizeof(ps)) == ESP_OK && nvs_commit(h) == ESP_OK) {
        ESP_LOGI(TAG, "saved plan: %d tasks", s_pet.plan.task_count);
    }
    nvs_close(h);
}

/* The time from the clock chip. If it lost the time (it had no power), start from
 * when this firmware was built, and write that back; the app will set it properly. */
static pet_time_t read_clock(void)
{
    pet_time_t t;
    if (clock_chip_read(&t)) return t;
    static const char *MONTHS = "JanFebMarAprMayJunJulAugSepOctNovDec";
    char mon[4] = { __DATE__[0], __DATE__[1], __DATE__[2], 0 };
    int month = (int)((strstr(MONTHS, mon) - MONTHS) / 3) + 1;
    int day = atoi(__DATE__ + 4), year = atoi(__DATE__ + 7);
    int hour = atoi(__TIME__), minute = atoi(__TIME__ + 3), second = atoi(__TIME__ + 6);
    t = pet_time(year, month, day, hour, minute, second);
    ESP_LOGW(TAG, "the clock chip lost the time; starting from the firmware build time");
    clock_chip_write(t);
    return t;
}

/* The pet's name (set from the app), which is also its Bluetooth name. */
static void load_name(char *name, size_t cap)
{
    nvs_handle_t h;
    size_t n = cap;
    if (nvs_open(SAVE_NAMESPACE, NVS_READONLY, &h) == ESP_OK) {
        if (nvs_get_str(h, NAME_KEY, name, &n) != ESP_OK) name[0] = 0;
        nvs_close(h);
    }
    if (!name[0]) snprintf(name, cap, "Mochi");
}

static void on_name_changed(const char *name)
{
    nvs_handle_t h;
    if (nvs_open(SAVE_NAMESPACE, NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_str(h, NAME_KEY, name);
        nvs_commit(h);
        nvs_close(h);
    }
    ble_set_name(name);
    ESP_LOGI(TAG, "name: %s", name);
}

static void on_time_set(pet_time_t t) { clock_chip_write(t); ESP_LOGI(TAG, "time set by the app"); }

static const sync_hooks_t SYNC_HOOKS = {
    .battery_percent = board_battery_percent,
    .time_set = on_time_set,
    .plan_changed = moshi_save_plan,
    .name_changed = on_name_changed,
};

void moshi_save_pet(void)
{
    pet_save_t sv;
    pet_save(&s_pet, &sv);
    if (!memcmp(&sv, &s_saved, sizeof(sv))) return;      /* nothing new: don't wear the flash */
    nvs_handle_t h;
    if (nvs_open(SAVE_NAMESPACE, NVS_READWRITE, &h) != ESP_OK) return;
    if (nvs_set_blob(h, SAVE_KEY, &sv, sizeof(sv)) == ESP_OK && nvs_commit(h) == ESP_OK) {
        s_saved = sv;
        ESP_LOGI(TAG, "saved: level %d, %d/100", s_pet.level, s_pet.xp);
    }
    nvs_close(h);
}

static void backlight_init(void)
{
    const ledc_timer_config_t timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LEDC_TIMER_10_BIT,
        .timer_num = LEDC_TIMER_0,
        .freq_hz = BL_PWM_HZ,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer));
    const ledc_channel_config_t channel = {
        .gpio_num = PIN_LCD_BL,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_0,
        .timer_sel = LEDC_TIMER_0,
        .duty = 0,
    };
    ESP_ERROR_CHECK(ledc_channel_config(&channel));
}

static void set_backlight(uint8_t percent)
{
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, BL_PWM_MAX * percent / 100);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

static esp_err_t lcd_init(esp_lcd_panel_io_handle_t *io, esp_lcd_panel_handle_t *panel)
{
    const spi_bus_config_t bus = {
        .sclk_io_num = PIN_LCD_SCLK,
        .mosi_io_num = PIN_LCD_MOSI,
        .miso_io_num = GPIO_NUM_NC,
        .quadwp_io_num = GPIO_NUM_NC,
        .quadhd_io_num = GPIO_NUM_NC,
        .max_transfer_sz = LCD_H_RES * LCD_BUF_LINES * sizeof(uint16_t),
    };
    ESP_RETURN_ON_ERROR(spi_bus_initialize(LCD_SPI_HOST, &bus, SPI_DMA_CH_AUTO), TAG, "SPI bus");

    const esp_lcd_panel_io_spi_config_t io_cfg = {
        .dc_gpio_num = PIN_LCD_DC,
        .cs_gpio_num = PIN_LCD_CS,
        .pclk_hz = LCD_PIXEL_CLK,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .spi_mode = 0,
        .trans_queue_depth = 10,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)LCD_SPI_HOST, &io_cfg, io),
                        TAG, "panel IO");

    const esp_lcd_panel_dev_config_t panel_cfg = {
        .reset_gpio_num = PIN_LCD_RST,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_st7789(*io, &panel_cfg, panel), TAG, "ST7789");

    esp_lcd_panel_reset(*panel);
    esp_lcd_panel_init(*panel);
    esp_lcd_panel_swap_xy(*panel, LCD_SWAP_XY);
    esp_lcd_panel_mirror(*panel, LCD_MIRROR_X, LCD_MIRROR_Y);
    /* After swapping axes, the 20-row offset is on the x axis */
    esp_lcd_panel_set_gap(*panel, LCD_ROW_OFFSET, 0);
    esp_lcd_panel_invert_color(*panel, true);
    esp_lcd_panel_disp_on_off(*panel, true);
    return ESP_OK;
}

static esp_err_t touch_init(esp_lcd_touch_handle_t *tp)
{
    const i2c_master_bus_config_t bus_cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = PIN_TOUCH_SDA,
        .scl_io_num = PIN_TOUCH_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    i2c_master_bus_handle_t bus;
    ESP_RETURN_ON_ERROR(i2c_new_master_bus(&bus_cfg, &bus), TAG, "I2C bus");
    s_i2c = bus;

    esp_lcd_panel_io_handle_t io;
    const esp_lcd_panel_io_i2c_config_t io_cfg = ESP_LCD_TOUCH_IO_I2C_CST816S_CONFIG();
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_i2c(bus, &io_cfg, &io), TAG, "touch IO");

    const esp_lcd_touch_config_t cfg = {
        .x_max = PANEL_W,                 /* touch reports in the panel's own portrait frame */
        .y_max = PANEL_H,
        .rst_gpio_num = PIN_TOUCH_RST,
        .int_gpio_num = PIN_TOUCH_INT,
        /* Must match the display orientation, or swipes and taps come out
         * reversed. The driver mirrors first, then swaps. */
        .flags = { .swap_xy = TOUCH_SWAP_XY, .mirror_x = TOUCH_MIRROR_X, .mirror_y = TOUCH_MIRROR_Y },
    };
    return esp_lcd_touch_new_i2c_cst816s(io, &cfg, tp);
}

/* Same pet clock as the simulator (always real time here: no fast-forward). */
static void pet_tick_cb(lv_timer_t *t)
{
    (void)t;
    uint32_t elapsed_ms = lv_tick_elaps(s_last_tick);
    s_last_tick = lv_tick_get();
    pet_advance(&s_pet, elapsed_ms / 1000.0);
    if (lv_tick_elaps(s_last_rtc_check) >= RTC_CHECK_MS) {
        s_last_rtc_check = lv_tick_get();
        pet_time_t t;
        if (clock_chip_read(&t) && (t > s_pet.now + 2 || t < s_pet.now - 2)) pet_set_time(&s_pet, t);
    }
    ui_refresh();
    if (lv_tick_elaps(s_last_save) >= AUTOSAVE_MS) { s_last_save = lv_tick_get(); moshi_save_pet(); }
}

/* Runs in the LVGL task, so it may call the UI directly. */
static void boot_button_cb(lv_timer_t *t)
{
    (void)t;
    static bool was_down, long_fired;
    static uint32_t down_at;
    bool down = gpio_get_level(PIN_BOOT_BUTTON) == 0;
    if (down && !was_down) {
        down_at = lv_tick_get();
        long_fired = false;
        ui_right_pressed();              /* on a task page, its bubble starts filling */
    } else if (down && !long_fired && lv_tick_elaps(down_at) >= BOOT_LONG_MS) {
        long_fired = true;
        ui_hold_right();
    } else if (!down && was_down) {
        ui_right_released(long_fired);   /* a quick press is the right arrow */
    }
    was_down = down;
}

void app_main(void)
{
    /* Keep power on (needed on battery; harmless on USB) */
    gpio_set_direction(PIN_SYS_EN, GPIO_MODE_OUTPUT);
    gpio_set_level(PIN_SYS_EN, 1);

    storage_init();

    esp_lcd_panel_io_handle_t lcd_io;
    esp_lcd_panel_handle_t lcd_panel;
    ESP_ERROR_CHECK(lcd_init(&lcd_io, &lcd_panel));

    esp_lcd_touch_handle_t touch;
    ESP_ERROR_CHECK(touch_init(&touch));

    /* LVGL runs in its own task; lvgl_port handles its timing and locking */
    lvgl_port_cfg_t port_cfg = ESP_LVGL_PORT_INIT_CONFIG();
    port_cfg.task_stack = 16 * 1024;     /* the default 7 KB overflowed drawing Home inside the task scroller */
    ESP_ERROR_CHECK(lvgl_port_init(&port_cfg));

    const lvgl_port_display_cfg_t disp_cfg = {
        .io_handle = lcd_io,
        .panel_handle = lcd_panel,
        .buffer_size = LCD_H_RES * LCD_BUF_LINES,
        .double_buffer = true,
        .hres = LCD_H_RES,
        .vres = LCD_V_RES,
        .rotation = { .swap_xy = LCD_SWAP_XY, .mirror_x = LCD_MIRROR_X, .mirror_y = LCD_MIRROR_Y },
        .color_format = LV_COLOR_FORMAT_RGB565,
        .flags = { .buff_dma = true, .swap_bytes = true },   /* SPI sends high byte first */
    };
    lv_display_t *disp = lvgl_port_add_disp(&disp_cfg);

    const lvgl_port_touch_cfg_t touch_cfg = { .disp = disp, .handle = touch };
    lvgl_port_add_touch(&touch_cfg);

    /* Build the UI (LVGL calls must hold the port lock outside the LVGL task) */
    lvgl_port_lock(0);
    clock_chip_init(s_i2c);
    pet_time_t now = read_clock();
    pet_date_t d = pet_date(now);
    ESP_LOGI(TAG, "time: %04d-%02d-%02d %02d:%02d", d.year, d.month, d.day, d.hour, d.minute);
    pet_init(&s_pet, now);
    load_pet();
    pet_start(&s_pet);
    ui_init(&s_pet);
    s_last_tick = lv_tick_get();
    lv_timer_create(pet_tick_cb, PET_TICK_MS, NULL);
    gpio_set_direction(PIN_BOOT_BUTTON, GPIO_MODE_INPUT);
    gpio_set_pull_mode(PIN_BOOT_BUTTON, GPIO_PULLUP_ONLY);
    lv_timer_create(boot_button_cb, BOOT_POLL_MS, NULL);
    /* Backlight on last, so the first thing you see is the finished screen */
    backlight_init();
    power_init(set_backlight);
    board_power_start();
    char name[SYNC_NAME_LEN];
    load_name(name, sizeof(name));
    sync_init(&s_pet, &SYNC_HOOKS, name);
    ESP_LOGI(TAG, "internal RAM before Bluetooth: %u free, largest piece %u",
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));
    ble_start(name);
    lvgl_port_unlock();

    ESP_LOGI(TAG, "Mochi v1 running. Level %d, %d tasks today.", s_pet.level, pet_task_count(&s_pet));
}
