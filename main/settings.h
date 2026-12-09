#pragma once
/* User settings, kept in NVS (namespace "cfg"). Defaults are for the gift:
 * home field KVKX (no weather station), weather from KADW, falling back to KDCA. */
#include <stdbool.h>

#define SETTINGS_MAX_STATIONS 2

typedef struct {
    char wifi_ssid[33];
    char wifi_pass[65];
    char home_icao[8];
    char home_name[48];
    double home_lat, home_lon;  /* for sunrise/sunset */
    char station[SETTINGS_MAX_STATIONS][8];        /* weather sources, in order of preference */
    char station_label[SETTINGS_MAX_STATIONS][24];
    char tz[48];        /* POSIX TZ string */
    char tz_label[16];  /* shown after the date */
    char pilot[24];     /* "Matt" -> "..., Captain Matt." on the main screen; "" turns it off */
} settings_t;

void settings_load(settings_t *s);        /* defaults for anything not stored */
bool settings_save(const settings_t *s);  /* writes changed keys only */
bool settings_has_wifi(const settings_t *s);
