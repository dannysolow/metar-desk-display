/* Sample reports. The first five match the design mockups; the rest are edge cases. */
#include "metar_fixtures.h"
#include <string.h>

time_t fx_utc(int y, int mon, int d, int h, int min)
{
    /* Days from civil (Howard Hinnant), avoids timegm portability issues. */
    y -= mon <= 2;
    long era = (y >= 0 ? y : y - 399) / 400;
    long yoe = y - era * 400;
    long doy = (153 * (mon + (mon > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    long days = era * 146097 + doe - 719468;
    return (time_t)(days * 86400 + h * 3600 + min * 60);
}

#define CLOUD(c, ft) { c, ft }

static fixture_t k_fx[12];

int fixtures_all(const fixture_t **out)
{
    int n = 0;
    fixture_t *f;

    f = &k_fx[n++];
    *f = (fixture_t){ .name = "main_vfr", .now = fx_utc(2026, 12, 8, 23, 47),
        .metar = { .icao = "KADW", .name = "Andrews AFB, MD",
            .obs_time = fx_utc(2026, 12, 8, 23, 35),
            .has_temp = true, .temp_c = 4, .has_dewp = true, .dewp_c = -8,
            .has_wind = true, .wind_dir_deg = 310, .wind_kt = 12, .gust_kt = 20,
            .has_visib = true, .visib_sm = 10, .visib_plus = true,
            .has_altim = true, .altim_hpa = 1020.0f,
            .n_clouds = 1, .clouds = { CLOUD("CLR", -1) },
            .raw = "KADW 082335Z AUTO 31012G20KT 10SM CLR 04/M08 A3012 RMK AO2",
            .cat = FLT_CAT_VFR } };

    f = &k_fx[n++];
    *f = (fixture_t){ .name = "main_vfr_calm", .now = fx_utc(2026, 12, 8, 17, 10),
        .metar = { .icao = "KADW", .name = "Andrews AFB, MD",
            .obs_time = fx_utc(2026, 12, 8, 16, 55),
            .has_temp = true, .temp_c = 9, .has_dewp = true, .dewp_c = -3,
            .has_wind = true, .wind_dir_deg = 200, .wind_kt = 5,
            .has_visib = true, .visib_sm = 10, .visib_plus = true,
            .has_altim = true, .altim_hpa = 1022.0f,
            .n_clouds = 1, .clouds = { CLOUD("FEW", 25000) },
            .raw = "KADW 081655Z AUTO 20005KT 10SM FEW250 09/M03 A3018 RMK AO2" } };

    f = &k_fx[n++];
    *f = (fixture_t){ .name = "main_mvfr", .now = fx_utc(2026, 12, 8, 15, 4),
        .metar = { .icao = "KADW", .name = "Andrews AFB, MD",
            .obs_time = fx_utc(2026, 12, 8, 14, 55),
            .has_temp = true, .temp_c = 7, .has_dewp = true, .dewp_c = 5,
            .has_wind = true, .wind_dir_deg = 180, .wind_kt = 8,
            .has_visib = true, .visib_sm = 4,
            .has_altim = true, .altim_hpa = 1015.2f,
            .n_clouds = 1, .clouds = { CLOUD("OVC", 2500) }, .wx = "BR",
            .raw = "KADW 081455Z AUTO 18008KT 4SM BR OVC025 07/05 A2998 RMK AO2" } };

    f = &k_fx[n++];
    *f = (fixture_t){ .name = "main_ifr", .now = fx_utc(2026, 12, 8, 12, 3),
        .metar = { .icao = "KADW", .name = "Andrews AFB, MD",
            .obs_time = fx_utc(2026, 12, 8, 11, 55),
            .has_temp = true, .temp_c = 6, .has_dewp = true, .dewp_c = 5,
            .has_wind = true, .wind_dir_deg = 90, .wind_kt = 6,
            .has_visib = true, .visib_sm = 2,
            .has_altim = true, .altim_hpa = 1011.5f,
            .n_clouds = 1, .clouds = { CLOUD("OVC", 800) }, .wx = "-RA BR",
            .raw = "KADW 081155Z AUTO 09006KT 2SM -RA BR OVC008 06/05 A2987 RMK AO2" } };

    f = &k_fx[n++];
    *f = (fixture_t){ .name = "main_lifr", .now = fx_utc(2026, 12, 8, 11, 1),
        .metar = { .icao = "KADW", .name = "Andrews AFB, MD",
            .obs_time = fx_utc(2026, 12, 8, 10, 55),
            .has_temp = true, .temp_c = 3, .has_dewp = true, .dewp_c = 3,
            .has_wind = true, .wind_dir_deg = 0, .wind_kt = 0,
            .has_visib = true, .visib_sm = 0.25f,
            .has_altim = true, .altim_hpa = 1016.6f,
            .n_clouds = 1, .clouds = { CLOUD("VV", 200) }, .wx = "FG",
            .raw = "KADW 081055Z AUTO 00000KT 1/4SM FG VV002 03/03 A3001 RMK AO2" } };

    f = &k_fx[n++];
    *f = (fixture_t){ .name = "main_stale", .now = fx_utc(2026, 12, 8, 22, 47),
        .metar = { .icao = "KADW", .name = "Andrews AFB, MD",
            .obs_time = fx_utc(2026, 12, 8, 21, 10),
            .has_temp = true, .temp_c = 6, .has_dewp = true, .dewp_c = -7,
            .has_wind = true, .wind_dir_deg = 300, .wind_kt = 10,
            .has_visib = true, .visib_sm = 10, .visib_plus = true,
            .has_altim = true, .altim_hpa = 1019.0f,
            .n_clouds = 1, .clouds = { CLOUD("FEW", 4500) },
            .raw = "KADW 082110Z AUTO 30010KT 10SM FEW045 06/M07 A3009 RMK AO2" } };

    /* Edge cases */
    f = &k_fx[n++];
    *f = (fixture_t){ .name = "edge_api_name_variable_wind", .now = fx_utc(2026, 7, 4, 18, 20),
        .metar = { .icao = "KADW", .name = "Andrews AFB, MD",
            .obs_time = fx_utc(2026, 7, 4, 17, 56),
            .has_temp = true, .temp_c = 33, .has_dewp = true, .dewp_c = 21,
            .has_wind = true, .wind_dir_deg = METAR_WIND_VARIABLE, .wind_kt = 4,
            .has_visib = true, .visib_sm = 10, .visib_plus = true,
            .has_altim = true, .altim_hpa = 1013.0f,
            .n_clouds = 2, .clouds = { CLOUD("SCT", 5500), CLOUD("BKN", 25000) }, .wx = "VCTS",
            .raw = "KADW 041756Z AUTO VRB04KT 10SM VCTS SCT055 BKN250 33/21 A2991 RMK AO2 LTG DSNT W SLP127" } };

    f = &k_fx[n++];
    *f = (fixture_t){ .name = "edge_missing_fields", .now = fx_utc(2026, 1, 15, 12, 10),
        .metar = { .icao = "KADW", .name = "Andrews AFB, MD",
            .obs_time = fx_utc(2026, 1, 15, 11, 55),
            .has_temp = true, .temp_c = -12, .has_dewp = false,
            .has_wind = false, .has_visib = false, .has_altim = true, .altim_hpa = 1035.0f,
            .n_clouds = 0,
            .raw = "KADW 151155Z AUTO M12/ A3056 RMK AO2 PWINO TSNO" } };

    f = &k_fx[n++];
    *f = (fixture_t){ .name = "edge_very_old_snow", .now = fx_utc(2026, 2, 2, 16, 0),
        .metar = { .icao = "KADW", .name = "Andrews AFB, MD",
            .obs_time = fx_utc(2026, 2, 2, 11, 55),
            .has_temp = true, .temp_c = -1, .has_dewp = true, .dewp_c = -2,
            .has_wind = true, .wind_dir_deg = 20, .wind_kt = 18, .gust_kt = 27,
            .has_visib = true, .visib_sm = 0.75f,
            .has_altim = true, .altim_hpa = 1001.0f,
            .n_clouds = 2, .clouds = { CLOUD("BKN", 600), CLOUD("OVC", 1200) }, .wx = "+SN FZFG",
            .raw = "KADW 021155Z AUTO 02018G27KT 3/4SM +SN FZFG BKN006 OVC012 M01/M02 A2956 RMK AO2" } };

    *out = k_fx;
    return n;
}
