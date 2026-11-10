/*
 * battery.c - see battery.h.
 *
 * A LiPo's voltage doesn't fall evenly as it empties: it drops fast near full
 * and near empty, and slowly in the middle. This table follows a typical
 * resting curve, measured under light load.
 */
#include "battery.h"

static const struct { int mv, pct; } CURVE[] = {
    { 4200, 100 }, { 4150, 95 }, { 4110, 90 }, { 4020, 80 }, { 3950, 70 }, { 3870, 60 },
    { 3840, 50 },  { 3800, 40 }, { 3770, 30 }, { 3730, 20 }, { 3690, 10 }, { 3610, 5 },
    { BATTERY_SHUTDOWN_MV, 0 },
};
#define POINTS ((int)(sizeof(CURVE) / sizeof(CURVE[0])))

int battery_percent(int mv)
{
    if (mv < BATTERY_NONE_MV) return -1;
    if (mv >= CURVE[0].mv) return 100;
    for (int i = 1; i < POINTS; i++) {
        if (mv >= CURVE[i].mv) {
            int span = CURVE[i - 1].mv - CURVE[i].mv;
            return CURVE[i].pct + (CURVE[i - 1].pct - CURVE[i].pct) * (mv - CURVE[i].mv) / span;
        }
    }
    return 0;
}
