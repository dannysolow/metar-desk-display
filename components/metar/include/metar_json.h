#pragma once
/* Parses the aviationweather.gov Data API response:
 *   GET https://aviationweather.gov/api/data/metar?ids=KADW,KDCA&format=json&hours=3
 * which is a JSON array of reports, newest first. */
#include <time.h>
#include "metar.h"

/* Returns the number of reports written to out (at most max), or -1 if the text
 * isn't a JSON array. Reports missing icaoId or obsTime are skipped. */
int metar_parse_json(const char *json, metar_t *out, int max);

/* Picks the report to show. Goes through `stations` in order and returns the newest
 * report of the first station that has one no older than `fresh_min` minutes at
 * `now`. If none is fresh, returns the newest report of any listed station.
 * NULL if there are none. */
const metar_t *metar_pick(const metar_t *reports, int n, const char *const *stations,
                          int n_stations, time_t now, int fresh_min);
