/*
 * haptics.h - the vibration vocabulary. No motor is connected yet, so
 * haptic_play() only prints what would be felt. When motors exist, the board
 * code replaces the body in haptics.c and nothing else changes.
 */
#ifndef HAPTICS_H
#define HAPTICS_H

#include <stdbool.h>

typedef enum { HAPTIC_KNOCK, HAPTIC_TICK, HAPTIC_HOLD, HAPTIC_HOP, HAPTIC_BRUSH, HAPTIC_PURR, HAPTIC_ALARM } haptic_t;

void haptic_play(haptic_t pattern);
void haptic_set_silent(bool silent);   /* school quiet time */

#endif /* HAPTICS_H */
