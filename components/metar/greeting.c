#include "greeting.h"
#include <stdio.h>
#include <string.h>

/* %s is "Captain <name>". Keep each under ~50 characters to fit two lines. */
static const char *const k_fair[] = {
    "Nice one out there, %s.",
    "Light winds over the field, %s.",
    "Easy weather today, %s.",
};
static const char *const k_windy[] = {
    "Weather looks a bit choppy today, %s.",
    "Windsock's busy today, %s.",
    "Gusty one out there, %s.",
};
static const char *const k_snow[] = {
    "Snow in the air, %s.",
    "Bit of snow around, %s.",
};
static const char *const k_mvfr[] = {
    "A little murky today, %s.",
    "Clouds are hanging low-ish, %s.",
};
static const char *const k_low[] = {
    "Pretty soupy out there, %s.",
    "Gray and low today, %s.",
};
static const char *const k_storm[] = {
    "Thunderstorms around, %s.",
};

#define N(a) (int)(sizeof(a) / sizeof(a[0]))

greet_mood_t greeting_mood(const metar_t *m, flight_cat_t cat, int stale)
{
    if (stale || cat == FLT_CAT_UNKNOWN) return GREET_NONE;
    if (strstr(m->wx, "TS")) return GREET_STORM;
    if (cat == FLT_CAT_IFR || cat == FLT_CAT_LIFR) return GREET_LOW;
    if (cat == FLT_CAT_MVFR) return GREET_MVFR;
    if (strstr(m->wx, "SN")) return GREET_SNOW;
    if (m->has_wind && (m->wind_kt >= 15 || m->gust_kt >= 20)) return GREET_WINDY;
    return GREET_FAIR;
}

void greeting_build(const metar_t *m, flight_cat_t cat, int stale, const char *name, time_t now,
                    char *out, int len)
{
    out[0] = '\0';
    if (!name || !name[0]) return;
    const char *const *set;
    int n;
    greet_mood_t mood = greeting_mood(m, cat, stale);
    switch (mood) {
    case GREET_FAIR:  set = k_fair;  n = N(k_fair);  break;
    case GREET_WINDY: set = k_windy; n = N(k_windy); break;
    case GREET_SNOW:  set = k_snow;  n = N(k_snow);  break;
    case GREET_MVFR:  set = k_mvfr;  n = N(k_mvfr);  break;
    case GREET_LOW:   set = k_low;   n = N(k_low);   break;
    case GREET_STORM: set = k_storm; n = N(k_storm); break;
    default: return;
    }
    char who[48];
    snprintf(who, sizeof who, "Captain %s", name);
    long hour = (long)(now / 3600);
    snprintf(out, len, set[hour % n], who);
}
