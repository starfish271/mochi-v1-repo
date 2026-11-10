/*
 * battery.h - turning a battery voltage into a level, plus the thresholds the
 * board uses. Plain C, so the simulator can test it too.
 *
 * Tuned for a single-cell 3.7 V LiPo (the 380 mAh 702030 cell).
 */
#ifndef BATTERY_H
#define BATTERY_H

#define BATTERY_LOW_PERCENT   20     /* at or below this, Home shows the low-battery icon */
#define BATTERY_SHUTDOWN_MV   3400   /* below this for a while, the board saves itself by turning off */
#define BATTERY_RESUME_MV     3500   /* after a refused shutdown (on USB), wait until above this */
#define BATTERY_NONE_MV       2500   /* below this, there is no battery plugged in */

/* Percent, 0..100, or -1 when no battery is plugged in. */
int battery_percent(int millivolts);

#endif /* BATTERY_H */
