#pragma once
/* Turns a decoded METAR into the strings the screen shows. Pure C, no LVGL. */
#include <stdbool.h>
#include <time.h>
#include "metar.h"

#define METAR_STALE_MIN 90

typedef struct {
    char icao[8];
    char name[64];
    char source[64];        /* "Weather from Andrews (KADW)" when it isn't the home field */
    flight_cat_t cat;
    const char *cat_code;   /* "VFR" */
    char cat_sub[48];       /* "Visual flight rules" or "From a report 97 min old" */
    bool stale;
    char greeting[96];      /* "Gusty one out there, Captain Matt." or "" (see greeting.h) */

    char time[16];          /* "6:47 PM" (local) */
    char date[40];          /* "Tue, Dec 8 · Eastern" */

    bool wind_arrow;        /* false when calm, variable or missing */
    int wind_dir_deg;
    char wind[16], wind_sub[48];
    char vis[12], vis_sub[64];
    char ceil[12], ceil_sub[48];
    char temp[16], temp_sub[48];
    char alt[12], alt_sub[16];
    char age[12], age_sub[48];
    char raw[256];
} metar_view_t;

/* now: current UTC time. tz_label: shown after the date, e.g. "Eastern".
 * Local time uses the process TZ (setenv("TZ", ...); tzset()). */
void metar_view_build(const metar_t *m, time_t now, const char *tz_label, metar_view_t *out);

/* Shows the home field's code and name, and says which station the weather is from
 * when that's a different airport. station_label: e.g. "Andrews". */
void metar_view_set_home(metar_view_t *v, const char *home_icao, const char *home_name,
                         const char *station_label);

/* "6:47 PM" for t in local time. */
void metar_format_clock(time_t t, char *buf, int len);
/* "Tue, Dec 8" for t in local time. */
void metar_format_date(time_t t, char *buf, int len);
/* "-RA BR" -> "light rain, mist". */
void metar_wx_words(const char *wx, char *out, int len);
