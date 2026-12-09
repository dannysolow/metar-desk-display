#pragma once
/* Decoded METAR, independent of ESP-IDF so it builds in the desktop simulator
 * and unit tests. Parsing from the aviationweather.gov JSON lands in M2. */
#include <stdbool.h>
#include <time.h>

typedef enum {
    FLT_CAT_UNKNOWN = 0,
    FLT_CAT_VFR,
    FLT_CAT_MVFR,
    FLT_CAT_IFR,
    FLT_CAT_LIFR,
} flight_cat_t;

#define METAR_MAX_CLOUDS 6
#define METAR_WIND_VARIABLE (-1)

typedef struct {
    char cover[4]; /* FEW SCT BKN OVC OVX VV CLR SKC CAVOK */
    int base_ft;   /* AGL, -1 if not reported */
} metar_cloud_t;

typedef struct {
    char icao[8];
    char name[64];
    double lat, lon; /* station position, 0/0 if unknown */
    time_t obs_time; /* 0 if unknown */

    bool has_temp, has_dewp;
    float temp_c, dewp_c;

    bool has_wind;
    int wind_dir_deg; /* 0-360, or METAR_WIND_VARIABLE */
    int wind_kt;
    int gust_kt;      /* 0 if none */

    bool has_visib;
    float visib_sm;
    bool visib_plus;  /* "10+" */

    bool has_altim;
    float altim_hpa;

    int n_clouds;
    metar_cloud_t clouds[METAR_MAX_CLOUDS];

    char wx[32];      /* present weather, e.g. "-RA BR" */
    char raw[256];

    flight_cat_t cat; /* as reported by the API; FLT_CAT_UNKNOWN to compute */
} metar_t;

/* Lowest BKN/OVC/OVX/VV layer in feet, or -1 for no ceiling. cover may be NULL. */
int metar_ceiling_ft(const metar_t *m, const char **cover);

/* FAA category from ceiling and visibility (the worse of the two). */
flight_cat_t metar_compute_category(const metar_t *m);

/* The reported category if present, otherwise the computed one. */
flight_cat_t metar_category(const metar_t *m);

const char *metar_category_code(flight_cat_t c);   /* "VFR" ... "---" */
const char *metar_category_name(flight_cat_t c);   /* "Visual flight rules" ... */
