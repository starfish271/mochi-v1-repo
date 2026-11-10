/*
 * rtc.c - see rtc.h. The PCF85063 keeps local time as BCD digits in seven
 * registers starting at 0x04: seconds, minutes, hours (24-hour), day, weekday,
 * month, year (00-99). Bit 7 of seconds is set when the oscillator stopped,
 * meaning the time can't be trusted.
 */
#include "rtc.h"
#include "esp_log.h"

#define RTC_ADDR      0x51
#define REG_SECONDS   0x04
#define RTC_TIMEOUT   100      /* ms */

static const char *TAG = "rtc";
static i2c_master_dev_handle_t s_dev;

static int from_bcd(uint8_t v) { return (v >> 4) * 10 + (v & 0x0F); }
static uint8_t to_bcd(int v)   { return (uint8_t)(((v / 10) << 4) | (v % 10)); }

bool clock_chip_init(i2c_master_bus_handle_t bus)
{
    const i2c_device_config_t cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = RTC_ADDR,
        .scl_speed_hz = 100000,
    };
    if (i2c_master_bus_add_device(bus, &cfg, &s_dev) != ESP_OK) {
        s_dev = NULL;
        ESP_LOGW(TAG, "clock chip not found");
        return false;
    }
    return true;
}

bool clock_chip_read(pet_time_t *out)
{
    uint8_t reg = REG_SECONDS, b[7];
    if (!s_dev || i2c_master_transmit_receive(s_dev, &reg, 1, b, sizeof(b), RTC_TIMEOUT) != ESP_OK) return false;
    if (b[0] & 0x80) return false;                    /* oscillator stopped: the time was lost */
    int sec = from_bcd(b[0] & 0x7F), min = from_bcd(b[1] & 0x7F), hour = from_bcd(b[2] & 0x3F);
    int day = from_bcd(b[3] & 0x3F), mon = from_bcd(b[5] & 0x1F), year = 2000 + from_bcd(b[6]);
    if (mon < 1 || mon > 12 || day < 1 || day > 31 || hour > 23 || min > 59 || sec > 59) return false;
    *out = pet_time(year, mon, day, hour, min, sec);
    return true;
}

bool clock_chip_write(pet_time_t t)
{
    pet_date_t d = pet_date(t);
    if (d.year < 2000 || d.year > 2099) return false;
    uint8_t b[8] = { REG_SECONDS, to_bcd(d.second), to_bcd(d.minute), to_bcd(d.hour), to_bcd(d.day),
                     (uint8_t)d.wday, to_bcd(d.month), to_bcd(d.year - 2000) };   /* writing seconds also clears "time lost" */
    return s_dev && i2c_master_transmit(s_dev, b, sizeof(b), RTC_TIMEOUT) == ESP_OK;
}
