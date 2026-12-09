#pragma once
/* Helpers for setup: look up an airport and find the nearest weather stations
 * when the airport has none of its own (like KVKX). */
#include <stdbool.h>
#include <stddef.h>
#include "metar.h"

typedef struct {
    char icao[8];
    char name[48]; /* tidied, e.g. "Potomac Airfield" */
    double lat, lon;
} airport_info_t;

/* Parses GET /api/data/airport?ids=XXXX&format=json. False if not found. */
bool airport_parse_json(const char *json, airport_info_t *out);

/* "FRIENDLY/POTOMAC AIRFIELD " -> "Potomac Airfield",
 * "Andrews AFB, MD" -> "Andrews AFB",
 * "Washington/Reagan-National Arpt, VA" -> "Reagan-National Arpt". */
void station_tidy_name(const char *in, char *out, size_t len);

/* Great-circle distance in nautical miles. */
double station_distance_nm(double lat1, double lon1, double lat2, double lon2);

/* From reports (e.g. GET /api/data/metar?bbox=...), the up-to-k distinct stations
 * nearest to lat/lon, nearest first. Fills icao[i] and dist_nm[i]; returns the count. */
int station_nearest(const metar_t *reports, int n, double lat, double lon,
                    char icao[][8], double *dist_nm, int k);
