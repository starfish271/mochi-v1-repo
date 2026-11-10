/*
 * power.h - the screen's idle behavior. After 30 seconds with no activity the
 * screen dims. After 10 more it goes to sleep, and the next touch wakes it.
 * The touch that wakes it does nothing else: it shows the watch view. An arrow
 * button wakes it to Home.
 *
 * This only controls the screen. The chip keeps running, so timers still count.
 */
#ifndef POWER_H
#define POWER_H

#include <stdbool.h>
#include <stdint.h>

#define POWER_DIM_AFTER_MS   30000
#define POWER_DIM_FOR_MS     10000
#define POWER_DIM_PERCENT    25

typedef enum { POWER_BRIGHT, POWER_DIM, POWER_ASLEEP } power_state_t;

/* Sets the backlight, 0 to 100. The board and the simulator each supply their own. */
typedef void (*power_backlight_cb_t)(uint8_t percent);

void power_init(power_backlight_cb_t backlight);
power_state_t power_state(void);

/* Counts as activity and brightens the screen. Returns true if it was asleep. */
bool power_wake(void);

/* Screen off right now, as when the board is about to turn off. A touch wakes it as usual. */
void power_screen_off(void);

#endif /* POWER_H */
