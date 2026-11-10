/*
 * board_power.h - the battery and the power button (PWR) on the Waveshare board.
 * See board_power.c.
 */
#ifndef BOARD_POWER_H
#define BOARD_POWER_H

/* Call with the LVGL lock held, after ui_init(). */
void board_power_start(void);

/* The last battery reading, 0..100, or -1 with no battery. */
int board_battery_percent(void);

/* Saves level, XP and clothes now, if they changed. In main.c. */
void moshi_save_pet(void);
void moshi_save_plan(void);

#endif /* BOARD_POWER_H */
