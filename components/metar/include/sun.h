#pragma once
/* Sunrise, sunset and civil twilight, computed locally (no network). */
#include <stdbool.h>
#include <time.h>

typedef struct {
    bool ok;               /* false in polar day/night */
    time_t first_light;    /* morning civil twilight (sun 6° below the horizon) */
    time_t sunrise, sunset;
    time_t last_light;     /* evening civil twilight: FAA night starts (14 CFR 1.1) */
} sun_times_t;

/* Times for the local calendar day containing t (process TZ). lat/lon in degrees,
 * east positive. Accurate to about a minute at mid latitudes. */
sun_times_t sun_times_for_day(double lat, double lon, time_t t);

typedef struct {
    char title_sub[64];     /* "Potomac Airfield (KVKX)" */
    char daylight[48];      /* "9 h 34 min of daylight today" */
    char value[4][12];      /* "6:42" */
    char sub[4][40];        /* "AM, civil dawn" */
    int highlight;          /* tile index of the next event, -1 if none */
    bool day;               /* sun is up */
    float sun_pos;          /* 0 at sunrise .. 1 at sunset, while day */
    char now_label[24];     /* "Now 3:10 PM" */
    char rise_label[12], set_label[12];
} sun_view_t;

/* After last light it shows tomorrow's times. */
void sun_view_build(double lat, double lon, time_t now, sun_view_t *out);
