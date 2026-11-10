#include "haptics.h"
#include <stdio.h>

static bool s_silent;

void haptic_set_silent(bool silent) { s_silent = silent; }

void haptic_play(haptic_t pattern)
{
    static const char *const NAMES[] = { "knock", "tick", "hold", "hop", "brush", "purr", "alarm" };
    if (s_silent) return;
    printf("[haptic] %s\n", NAMES[pattern]);
}
