#pragma once
/* A short friendly line for the main screen, e.g. "Gusty one today, Captain Matt."
 * Pure C, no LVGL. Lines describe the weather only; none says whether to fly. */
#include <time.h>
#include "metar.h"

typedef enum {
    GREET_NONE,   /* stale or unknown: no line */
    GREET_FAIR,   /* VFR, light wind */
    GREET_WINDY,  /* VFR, wind 15+ kt or gusts 20+ kt */
    GREET_SNOW,   /* VFR with snow */
    GREET_MVFR,
    GREET_LOW,    /* IFR or LIFR */
    GREET_STORM,  /* thunderstorm reported */
} greet_mood_t;

greet_mood_t greeting_mood(const metar_t *m, flight_cat_t cat, int stale);

/* name: e.g. "Matt" (shown as "Captain Matt"); "" gives an empty line.
 * The pick changes once an hour so it doesn't flicker on each refresh. */
void greeting_build(const metar_t *m, flight_cat_t cat, int stale, const char *name, time_t now,
                    char *out, int len);
