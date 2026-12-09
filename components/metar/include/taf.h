#pragma once
/* Terminal aerodrome forecasts (TAF) from
 *   GET https://aviationweather.gov/api/data/taf?ids=KADW,KDCA&format=json
 * and the rows the forecast screen shows. Pure C, no LVGL or ESP-IDF. */
#include <stdbool.h>
#include <time.h>
#include "metar.h"

typedef enum { TAF_BASE, TAF_FM, TAF_BECMG, TAF_TEMPO, TAF_PROB } taf_change_t;

typedef struct {
    time_t from, to;
    taf_change_t change;
    int prob;      /* 30 or 40 for PROB groups, else 0 */
    metar_t wx;    /* wind, visibility, clouds, weather. Main periods (base, FM, BECMG)
                      carry forward anything the group leaves out. */
} taf_period_t;

#define TAF_MAX_PERIODS 12

typedef struct {
    char icao[8];
    time_t issued, valid_from, valid_to;
    int n;
    taf_period_t p[TAF_MAX_PERIODS];
} taf_t;

/* Returns the number of forecasts written (at most max), or -1 if not a JSON array. */
int taf_parse_json(const char *json, taf_t *out, int max);

/* First station in order whose forecast covers now; NULL if none does. */
const taf_t *taf_pick(const taf_t *tafs, int n, const char *const *stations, int n_stations,
                      time_t now);

#define TAF_ROWS 4

typedef struct {
    char from[16];      /* "Now", "7 AM" */
    char to[24];        /* "to 1 PM", "to 7 AM Wed" */
    flight_cat_t cat;
    const char *cat_code;
    char wind[16], wind_sub[40];
    char vis[16], vis_sub[40];
    char sky[24], sky_sub[16];
    char note[96];      /* TEMPO/PROB, e.g. "At times 3–6 PM: 2 mi, rain, overcast 800 (IFR)" */
} taf_row_t;

typedef struct {
    char issued[32];    /* "Issued 5:40 PM" */
    int n;
    taf_row_t rows[TAF_ROWS];
} taf_view_t;

/* Main periods that haven't ended by now, up to TAF_ROWS. Times in the local TZ. */
void taf_view_build(const taf_t *t, time_t now, taf_view_t *out);
