/*
 * rtc.h - the board's real-time clock chip (PCF85063), which keeps the time.
 * It shares the touch panel's I2C bus.
 */
#ifndef RTC_H
#define RTC_H

#include <stdbool.h>
#include "driver/i2c_master.h"
#include "pet/pet.h"

bool clock_chip_init(i2c_master_bus_handle_t bus);
bool clock_chip_read(pet_time_t *out);     /* false if the chip lost the time (or isn't answering) */
bool clock_chip_write(pet_time_t t);

#endif /* RTC_H */
