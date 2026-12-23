#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "metar_fixtures.h"
#include "metar_view.h"
#include "metar_json.h"
#include "station.h"
#include "taf.h"
#include "sun.h"
#include "greeting.h"
#include "quotes.h"

static int s_fail;

#define EXPECT_STR(got, want)                                                          \
    do {                                                                               \
        if (strcmp((got), (want)) != 0) {                                              \
            fprintf(stderr, "%s:%d: %s = \"%s\", want \"%s\"\n", __FILE__, __LINE__, #got, \
                    (got), (want));                                                    \
            s_fail++;                                                                  \
        }                                                                              \
    } while (0)

#define EXPECT_INT(got, want)                                                                  \
    do {                                                                                       \
        if ((long)(got) != (long)(want)) {                                                     \
            fprintf(stderr, "%s:%d: %s = %ld, want %ld\n", __FILE__, __LINE__, #got, (long)(got), \
                    (long)(want));                                                             \
            s_fail++;                                                                          \
        }                                                                                      \
    } while (0)

static metar_t base(void)
{
    metar_t m = { .icao = "KADW", .has_visib = true, .visib_sm = 10, .visib_plus = true };
    return m;
}

static void add_cloud(metar_t *m, const char *cover, int ft)
{
    snprintf(m->clouds[m->n_clouds].cover, 4, "%s", cover);
    m->clouds[m->n_clouds++].base_ft = ft;
}

static void test_categories(void)
{
    metar_t m = base();
    add_cloud(&m, "CLR", -1);
    EXPECT_INT(metar_compute_category(&m), FLT_CAT_VFR);

    m = base(); add_cloud(&m, "OVC", 3000);
    EXPECT_INT(metar_compute_category(&m), FLT_CAT_MVFR); /* 3000 is MVFR */
    m = base(); add_cloud(&m, "OVC", 3100);
    EXPECT_INT(metar_compute_category(&m), FLT_CAT_VFR);
    m = base(); add_cloud(&m, "BKN", 999);
    EXPECT_INT(metar_compute_category(&m), FLT_CAT_IFR);
    m = base(); add_cloud(&m, "BKN", 1000);
    EXPECT_INT(metar_compute_category(&m), FLT_CAT_MVFR);
    m = base(); add_cloud(&m, "VV", 400);
    EXPECT_INT(metar_compute_category(&m), FLT_CAT_LIFR);
    m = base(); add_cloud(&m, "BKN", 500);
    EXPECT_INT(metar_compute_category(&m), FLT_CAT_IFR);

    /* FEW/SCT are not ceilings */
    m = base(); add_cloud(&m, "SCT", 400); add_cloud(&m, "FEW", 200);
    EXPECT_INT(metar_compute_category(&m), FLT_CAT_VFR);
    /* lowest ceiling layer wins regardless of order */
    m = base(); add_cloud(&m, "OVC", 5000); add_cloud(&m, "BKN", 800);
    EXPECT_INT(metar_compute_category(&m), FLT_CAT_IFR);

    /* visibility drives it when worse */
    m = base(); m.visib_plus = false; m.visib_sm = 5; add_cloud(&m, "CLR", -1);
    EXPECT_INT(metar_compute_category(&m), FLT_CAT_MVFR);
    m.visib_sm = 6;
    EXPECT_INT(metar_compute_category(&m), FLT_CAT_VFR);
    m.visib_sm = 2.5f;
    EXPECT_INT(metar_compute_category(&m), FLT_CAT_IFR);
    m.visib_sm = 0.75f;
    EXPECT_INT(metar_compute_category(&m), FLT_CAT_LIFR);

    /* reported category wins over computed */
    m = base(); add_cloud(&m, "CLR", -1); m.cat = FLT_CAT_IFR;
    EXPECT_INT(metar_category(&m), FLT_CAT_IFR);

    /* nothing to go on */
    metar_t empty = { .icao = "KADW" };
    EXPECT_INT(metar_compute_category(&empty), FLT_CAT_UNKNOWN);
}

static const fixture_t *fx(const char *name)
{
    const fixture_t *all;
    int n = fixtures_all(&all);
    for (int i = 0; i < n; i++) if (!strcmp(all[i].name, name)) return &all[i];
    fprintf(stderr, "no fixture %s\n", name);
    exit(2);
}

static metar_view_t view(const char *name)
{
    const fixture_t *f = fx(name);
    metar_view_t v;
    metar_view_build(&f->metar, f->now, "Eastern", &v);
    return v;
}

static void test_views(void)
{
    metar_view_t v = view("main_vfr");
    EXPECT_STR(v.cat_code, "VFR");
    EXPECT_STR(v.cat_sub, "Visual flight rules");
    EXPECT_STR(v.time, "6:47 PM");
    EXPECT_STR(v.date, "Tue, Dec 8 \xC2\xB7 Eastern");
    EXPECT_STR(v.wind, "12 kt");
    EXPECT_STR(v.wind_sub, "From 310\xC2\xB0, gusts 20");
    EXPECT_INT(v.wind_arrow, 1);
    EXPECT_STR(v.vis, "10+");
    EXPECT_STR(v.vis_sub, "Statute miles");
    EXPECT_STR(v.ceil, "None");
    EXPECT_STR(v.ceil_sub, "Sky clear");
    EXPECT_STR(v.temp, "4\xC2\xB0" "C");
    EXPECT_STR(v.temp_sub, "Dew \xE2\x88\x92" "8\xC2\xB0, spread 12\xC2\xB0");
    EXPECT_STR(v.alt, "30.12");
    EXPECT_STR(v.age, "12");
    EXPECT_STR(v.age_sub, "Min ago (6:35 PM)");
    EXPECT_INT(v.stale, 0);

    v = view("main_mvfr");
    EXPECT_STR(v.cat_code, "MVFR");
    EXPECT_STR(v.time, "10:04 AM");
    EXPECT_STR(v.vis, "4");
    EXPECT_STR(v.vis_sub, "Miles, mist");
    EXPECT_STR(v.ceil, "2,500");
    EXPECT_STR(v.ceil_sub, "Feet, overcast");
    EXPECT_STR(v.alt, "29.98");

    v = view("main_ifr");
    EXPECT_STR(v.cat_code, "IFR");
    EXPECT_STR(v.vis_sub, "Miles, light rain, mist");
    EXPECT_STR(v.ceil, "800");

    v = view("main_lifr");
    EXPECT_STR(v.cat_code, "LIFR");
    EXPECT_STR(v.wind, "Calm");
    EXPECT_INT(v.wind_arrow, 0);
    EXPECT_STR(v.vis, "1/4");
    EXPECT_STR(v.vis_sub, "Miles, fog");
    EXPECT_STR(v.ceil_sub, "Feet, sky obscured");
    EXPECT_STR(v.temp_sub, "Dew 3\xC2\xB0, spread 0\xC2\xB0");

    v = view("main_stale");
    EXPECT_INT(v.stale, 1);
    EXPECT_STR(v.cat_sub, "From a report 97 min old");
    EXPECT_STR(v.age, "97");
    EXPECT_STR(v.age_sub, "Min ago. Retrying\xE2\x80\xA6");
    EXPECT_STR(v.ceil_sub, "Few clouds 4,500 ft");

    v = view("edge_api_name_variable_wind");
    EXPECT_STR(v.time, "2:20 PM"); /* July: EDT */
    EXPECT_STR(v.wind_sub, "Variable direction");
    EXPECT_INT(v.wind_arrow, 0);
    EXPECT_STR(v.ceil, "25,000");
    EXPECT_STR(v.vis_sub, "Miles, thunderstorm nearby");

    v = view("edge_missing_fields");
    EXPECT_STR(v.cat_code, "---");
    EXPECT_STR(v.wind, "--");
    EXPECT_STR(v.vis, "--");
    EXPECT_STR(v.ceil, "--");
    EXPECT_STR(v.temp, "\xE2\x88\x92" "12\xC2\xB0" "C");
    EXPECT_STR(v.temp_sub, "Dew point not reported");

    v = view("edge_very_old_snow");
    EXPECT_INT(v.stale, 1);
    EXPECT_STR(v.age, "4 h");
    EXPECT_STR(v.vis, "3/4");
    EXPECT_STR(v.vis_sub, "Miles, heavy snow, freezing fog");
    EXPECT_STR(v.ceil, "600");
    EXPECT_STR(v.wind_sub, "From 020\xC2\xB0, gusts 27");
}

/* Real responses from aviationweather.gov (Dec 9 2026), trimmed to the fields we read,
 * plus hand-made cases for what the API sends in bad weather. */
static const char *k_json =
    "[{\"icaoId\":\"KADW\",\"obsTime\":1796777700,\"temp\":3.2,\"dewp\":-1.6,"
    "\"wdir\":210,\"wspd\":4,\"visib\":\"10+\",\"altim\":1022.4,\"metarType\":\"METAR\","
    "\"rawOb\":\"METAR KADW 090055Z AUTO 21004KT 10SM CLR 03/M02 A3019 RMK AO2 SLP233 T00321016 $\","
    "\"name\":\"Andrews AFB, MD, US\",\"cover\":\"CLR\",\"clouds\":[],\"fltCat\":\"VFR\"},"
    "{\"icaoId\":\"KDCA\",\"obsTime\":1796777520,\"temp\":6.7,\"dewp\":-0.6,\"wdir\":200,"
    "\"wspd\":6,\"visib\":\"10+\",\"altim\":1022.1,"
    "\"rawOb\":\"METAR KDCA 090052Z 20006KT 10SM FEW250 07/M01 A3020 RMK AO2 SLP226 T00671006\","
    "\"name\":\"Washington/Reagan-National Arpt, VA, US\",\"cover\":\"FEW\","
    "\"clouds\":[{\"cover\":\"FEW\",\"base\":25000}],\"fltCat\":\"VFR\"},"
    "{\"icaoId\":\"KADW\",\"obsTime\":1796774100,\"temp\":5.1,\"dewp\":-2.7,\"wdir\":180,"
    "\"wspd\":3,\"visib\":\"10+\",\"altim\":1022.4,\"rawOb\":\"METAR KADW 082355Z AUTO 18003KT 10SM CLR\","
    "\"name\":\"Andrews AFB, MD, US\",\"cover\":\"CLR\",\"clouds\":[],\"fltCat\":\"VFR\"},"
    "{\"icaoId\":\"KDCA\",\"obsTime\":1796770000,\"temp\":2,\"dewp\":1,\"wdir\":\"VRB\","
    "\"wspd\":3,\"wgst\":null,\"visib\":\"1 1/2\",\"altim\":1009,\"wxString\":\"-RA BR\","
    "\"rawOb\":\"SPECI KDCA 082246Z VRB03KT 1 1/2SM -RA BR BKN007 OVC012 02/01 A2980\","
    "\"name\":\"Washington/Reagan-National Arpt, VA, US\",\"cover\":\"OVC\","
    "\"clouds\":[{\"cover\":\"BKN\",\"base\":700},{\"cover\":\"OVC\",\"base\":1200}]},"
    "{\"obsTime\":1796770000}]";

static void test_json(void)
{
    metar_t r[8];
    int n = metar_parse_json(k_json, r, 8);
    EXPECT_INT(n, 4); /* last record has no icaoId and is skipped */

    EXPECT_STR(r[0].icao, "KADW");
    EXPECT_STR(r[0].name, "Andrews AFB, MD");
    EXPECT_INT(r[0].obs_time, 1796777700);
    EXPECT_INT(r[0].wind_dir_deg, 210);
    EXPECT_INT(r[0].wind_kt, 4);
    EXPECT_INT(r[0].visib_plus, 1);
    EXPECT_INT(r[0].n_clouds, 1);
    EXPECT_STR(r[0].clouds[0].cover, "CLR");
    EXPECT_INT(r[0].cat, FLT_CAT_VFR);
    EXPECT_STR(r[0].raw, "KADW 090055Z AUTO 21004KT 10SM CLR 03/M02 A3019 RMK AO2 SLP233 T00321016 $");

    EXPECT_INT(r[1].clouds[0].base_ft, 25000);

    /* bad-weather record */
    EXPECT_INT(r[3].wind_dir_deg, METAR_WIND_VARIABLE);
    EXPECT_INT(r[3].gust_kt, 0);
    EXPECT_INT(r[3].visib_plus, 0);
    EXPECT_INT((int)(r[3].visib_sm * 100), 150);
    EXPECT_STR(r[3].wx, "-RA BR");
    EXPECT_INT(r[3].cat, FLT_CAT_UNKNOWN);         /* no fltCat in the record ... */
    EXPECT_INT(metar_category(&r[3]), FLT_CAT_IFR); /* ... so it's computed */
    EXPECT_STR(r[3].raw, "KDCA 082246Z VRB03KT 1 1/2SM -RA BR BKN007 OVC012 02/01 A2980");

    metar_view_t v;
    metar_view_build(&r[0], 1796777700 + 10 * 60, "Eastern", &v);
    metar_view_set_home(&v, "KVKX", "Potomac Airfield", "Andrews");
    EXPECT_STR(v.icao, "KVKX");
    EXPECT_STR(v.name, "Potomac Airfield");
    EXPECT_STR(v.source, "Weather from Andrews (KADW)");
    EXPECT_STR(v.alt, "30.19");
    EXPECT_STR(v.temp, "3\xC2\xB0" "C");

    metar_view_set_home(&v, "KVKX", "Potomac Airfield", "Andrews"); /* home == shown: no source line */
    EXPECT_STR(v.source, "");

    EXPECT_INT(metar_parse_json("{\"error\":\"bad\"}", r, 8), -1);
    EXPECT_INT(metar_parse_json("not json", r, 8), -1);
    EXPECT_INT(metar_parse_json("[]", r, 8), 0);
}

static void test_pick(void)
{
    metar_t r[8];
    int n = metar_parse_json(k_json, r, 8);
    const char *const pref[] = { "KADW", "KDCA" };

    /* Andrews fresh: newest Andrews */
    const metar_t *m = metar_pick(r, n, pref, 2, 1796777700 + 30 * 60, 90);
    EXPECT_STR(m->icao, "KADW");
    EXPECT_INT(m->obs_time, 1796777700);

    /* Andrews 2 h old, Reagan also stale -> newest of either (Andrews) */
    m = metar_pick(r, n, pref, 2, 1796777700 + 120 * 60, 90);
    EXPECT_STR(m->icao, "KADW");

    /* Only Reagan in the response -> Reagan */
    metar_t only_dca[1] = { r[1] };
    m = metar_pick(only_dca, 1, pref, 2, 1796777520 + 5 * 60, 90);
    EXPECT_STR(m->icao, "KDCA");

    /* Andrews stale but Reagan fresh -> Reagan */
    metar_t mix[2] = { r[2], r[1] }; /* Andrews 23:55Z, Reagan 00:52Z */
    m = metar_pick(mix, 2, pref, 2, 1796777520 + 60 * 60, 90);
    EXPECT_STR(m->icao, "KDCA");

    EXPECT_INT(metar_pick(r, 0, pref, 2, 0, 90) == NULL, 1);
}

static void test_station(void)
{
    char out[48];
    station_tidy_name("FRIENDLY/POTOMAC AIRFIELD ", out, sizeof out);
    EXPECT_STR(out, "Potomac Airfield");
    station_tidy_name("Andrews AFB, MD", out, sizeof out);
    EXPECT_STR(out, "Andrews AFB");
    station_tidy_name("Washington/Reagan-National Arpt, VA", out, sizeof out);
    EXPECT_STR(out, "Reagan-National Arpt");
    station_tidy_name("MONTGOMERY COUNTY AIRPARK", out, sizeof out);
    EXPECT_STR(out, "Montgomery County Airpark");

    airport_info_t a;
    EXPECT_INT(airport_parse_json("[{\"icaoId\":\"KVKX\",\"name\":\"FRIENDLY/POTOMAC AIRFIELD \","
                                  "\"lat\":38.7486,\"lon\":-76.9559}]", &a), 1);
    EXPECT_STR(a.icao, "KVKX");
    EXPECT_STR(a.name, "Potomac Airfield");
    EXPECT_INT(a.lat * 1000, 38748);
    EXPECT_INT(airport_parse_json("", &a), 0);
    EXPECT_INT(airport_parse_json("[]", &a), 0);

    /* bbox result around KVKX (coordinates from aviationweather.gov) */
    metar_t r[7] = {
        { .icao = "KCGS", .lat = 38.9806, .lon = -76.9223 },
        { .icao = "KFME", .lat = 39.0854, .lon = -76.7594 },
        { .icao = "KADW", .lat = 38.8108, .lon = -76.8670 },
        { .icao = "KDAA", .lat = 38.7150, .lon = -77.1810 },
        { .icao = "KDCA", .lat = 38.8521, .lon = -77.0377 },
        { .icao = "KADW", .lat = 38.8108, .lon = -76.8670 }, /* older report, same station */
        { .icao = "XNOP" },                                  /* no position */
    };
    char icao[2][8];
    double d[2];
    EXPECT_INT(station_nearest(r, 7, 38.7486, -76.9559, icao, d, 2), 2);
    EXPECT_STR(icao[0], "KADW");
    EXPECT_STR(icao[1], "KDCA");
    EXPECT_INT(d[0] >= 5 && d[0] <= 7, 1);
    EXPECT_INT(d[1] >= 6 && d[1] <= 8, 1);
    EXPECT_INT(station_nearest(r, 1, 38.7486, -76.9559, icao, d, 2), 1);
    EXPECT_STR(icao[0], "KCGS");
}

static char *slurp(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    rewind(f);
    char *b = malloc(n + 1);
    b[fread(b, 1, n, f)] = 0;
    fclose(f);
    return b;
}

static void test_taf(const char *path)
{
    char *json = slurp(path);
    EXPECT_INT(json != NULL, 1);
    if (!json) return;
    static taf_t t[4];
    int n = taf_parse_json(json, t, 4);
    free(json);
    EXPECT_INT(n, 2);
    EXPECT_STR(t[0].icao, "KADW");
    EXPECT_INT(t[0].n, 5);
    EXPECT_INT(t[0].p[3].change, TAF_TEMPO);
    EXPECT_INT(t[0].p[4].change, TAF_BECMG);
    EXPECT_INT(t[0].issued, 1796769600); /* 2026-12-08 22:40Z */

    const char *const pref[] = { "KADW", "KDCA" };
    time_t now = 1796773620; /* Tue Dec 8, 6:47 PM EST */
    const taf_t *p = taf_pick(t, n, pref, 2, now);
    EXPECT_STR(p->icao, "KADW");
    const char *const only_dca[] = { "KXXX", "KDCA" };
    EXPECT_STR(taf_pick(t, n, only_dca, 2, now)->icao, "KDCA");
    EXPECT_INT(taf_pick(t, n, pref, 2, 1796900000) == NULL, 1); /* all expired */

    taf_view_t v;
    taf_view_build(p, now, &v);
    EXPECT_STR(v.issued, "Issued 5:40 PM");
    EXPECT_INT(v.n, 4);
    EXPECT_STR(v.rows[0].from, "Now");
    EXPECT_STR(v.rows[0].to, "to 7 AM Wed");
    EXPECT_STR(v.rows[0].cat_code, "VFR");
    EXPECT_STR(v.rows[0].wind, "12 kt");
    EXPECT_STR(v.rows[0].wind_sub, "From 310\xC2\xB0, gusts 20");
    EXPECT_STR(v.rows[0].vis, "6+ mi");
    EXPECT_STR(v.rows[0].sky, "Few 5,000");
    EXPECT_STR(v.rows[0].note, "");
    EXPECT_STR(v.rows[1].from, "7 AM");
    EXPECT_STR(v.rows[1].sky, "Scattered 4,000");
    EXPECT_STR(v.rows[2].from, "1 PM");
    EXPECT_STR(v.rows[2].to, "to 7 PM Wed");
    EXPECT_STR(v.rows[2].cat_code, "MVFR");
    EXPECT_STR(v.rows[2].vis, "5 mi");
    EXPECT_STR(v.rows[2].vis_sub, "Light rain");
    EXPECT_STR(v.rows[2].sky, "Broken 2,500");
    EXPECT_STR(v.rows[2].sky_sub, "Ceiling");
    EXPECT_STR(v.rows[2].note, "At times 3\xE2\x80\x93" "6 PM: 2 mi, rain, mist, overcast 800 (IFR)");
    EXPECT_STR(v.rows[3].cat_code, "IFR");
    EXPECT_STR(v.rows[3].to, "to 1 AM Thu");

    /* Later in the day the first two periods have ended. */
    taf_view_build(p, 1796847000, &v); /* Wed 3:10 PM */
    EXPECT_INT(v.n, 2);
    EXPECT_STR(v.rows[0].from, "Now");
    EXPECT_STR(v.rows[0].to, "to 7 PM");
    EXPECT_STR(v.rows[0].cat_code, "MVFR");
}

static void near(time_t got, time_t want, const char *what)
{
    long d = (long)(got - want);
    if (d < -90 || d > 90) {
        fprintf(stderr, "%s off by %ld s\n", what, d);
        s_fail++;
    }
}

static greet_mood_t mood_of(const char *name)
{
    const fixture_t *f = fx(name);
    metar_view_t v;
    metar_view_build(&f->metar, f->now, "Eastern", &v);
    return greeting_mood(&f->metar, v.cat, v.stale);
}

static void test_greeting(void)
{
    EXPECT_INT(mood_of("main_vfr_calm"), GREET_FAIR);
    EXPECT_INT(mood_of("main_vfr"), GREET_WINDY);       /* gusts 20 */
    EXPECT_INT(mood_of("main_mvfr"), GREET_MVFR);
    EXPECT_INT(mood_of("main_ifr"), GREET_LOW);
    EXPECT_INT(mood_of("main_lifr"), GREET_LOW);
    EXPECT_INT(mood_of("main_stale"), GREET_NONE);
    EXPECT_INT(mood_of("edge_very_old_snow"), GREET_NONE); /* stale beats snow */

    metar_t ts = { .icao = "KADW", .has_wind = true, .wind_kt = 10, .wx = "TSRA" };
    EXPECT_INT(greeting_mood(&ts, FLT_CAT_VFR, 0), GREET_STORM);
    metar_t sn = { .icao = "KADW", .wx = "-SN" };
    EXPECT_INT(greeting_mood(&sn, FLT_CAT_VFR, 0), GREET_SNOW);

    const fixture_t *f = fx("main_vfr");
    char a[96], b[96];
    greeting_build(&f->metar, FLT_CAT_VFR, 0, "Matt", 3600 * 999, a, sizeof a);
    EXPECT_STR(a, "Weather looks a bit choppy today, Captain Matt.");
    greeting_build(&f->metar, FLT_CAT_VFR, 0, "Matt", 3600 * 999 + 3599, b, sizeof b);
    EXPECT_STR(b, a);                                    /* same within the hour */
    greeting_build(&f->metar, FLT_CAT_VFR, 0, "Matt", 3600 * 1000, b, sizeof b);
    EXPECT_INT(strcmp(a, b) != 0, 1);                    /* changes next hour */
    greeting_build(&f->metar, FLT_CAT_VFR, 0, "", 0, a, sizeof a);
    EXPECT_STR(a, "");                                   /* no name, no line */
}

static void test_sun(void)
{
    /* KVKX, Wed Dec 9 2026. Reference from the NOAA solar calculator equations:
     * civil dawn 6:44, sunrise 7:14, sunset 4:46, civil dusk 5:15 EST. */
    const double lat = 38.7486, lon = -76.9559;
    sun_times_t s = sun_times_for_day(lat, lon, 1796835600); /* 12:00 EST */
    EXPECT_INT(s.ok, 1);
    near(s.first_light, 1796816640, "first light");
    near(s.sunrise, 1796818440, "sunrise");
    near(s.sunset, 1796852760, "sunset");
    near(s.last_light, 1796854500, "last light");
    /* Same answer from early morning and late evening of that local day. */
    sun_times_t a = sun_times_for_day(lat, lon, 1796835600 - 11 * 3600);
    sun_times_t b = sun_times_for_day(lat, lon, 1796835600 + 11 * 3600);
    EXPECT_INT(a.sunrise, s.sunrise);
    EXPECT_INT(b.sunset, s.sunset);
    /* Polar night */
    EXPECT_INT(sun_times_for_day(80.0, 0.0, 1796835600).ok, 0);

    sun_view_t v;
    sun_view_build(lat, lon, 1796847000, &v); /* 3:10 PM */
    EXPECT_INT(v.day, 1);
    EXPECT_INT(v.highlight, 2); /* sunset is next */
    EXPECT_STR(v.now_label, "Now 3:10 PM");
    EXPECT_INT(v.sun_pos > 0.7f && v.sun_pos < 0.9f, 1);
    EXPECT_STR(v.value[2], "4:46");
    EXPECT_STR(v.sub[2], "PM. Position lights on");

    sun_view_build(lat, lon, 1796856000, &v); /* 5:40 PM, after last light */
    EXPECT_INT(v.day, 0);
    EXPECT_INT(strncmp(v.daylight, "Tomorrow: ", 10), 0);
    EXPECT_INT(v.highlight, 0);
}

static const quote_t *quote_on(int y, int m, int d, int hour)
{
    struct tm tm = { .tm_year = y - 1900, .tm_mon = m - 1, .tm_mday = d, .tm_hour = hour, .tm_isdst = -1 };
    return quote_for(mktime(&tm));
}

static void test_quotes(void)
{
    EXPECT_INT(quotes_count() >= 100, 1);
    int too_long = 0, repeats = 0, uncredited = 0;
    for (int i = 0; i < quotes_count(); i++) {
        if (strlen(quote_get(i)->text) > QUOTE_MAX_LEN) too_long++;
        if (!quote_get(i)->by[0]) uncredited++;
        for (int j = 0; j < i; j++)
            if (!strcmp(quote_get(i)->text, quote_get(j)->text)) repeats++;
    }
    EXPECT_INT(too_long, 0);
    EXPECT_INT(repeats, 0);
    EXPECT_INT(uncredited, 0);

    EXPECT_INT(quote_on(2026, 12, 9, 0) == quote_on(2026, 12, 9, 23), 1);
    EXPECT_INT(quote_on(2026, 12, 9, 23) == quote_on(2026, 12, 10, 0), 0);
    /* Dates keep their quote in leap years. */
    EXPECT_INT(quote_on(2027, 3, 1, 9) == quote_on(2028, 3, 1, 9), 1);
    EXPECT_INT(quote_on(2027, 11, 5, 9) == quote_on(2028, 11, 5, 9), 1);
    /* Some dates have their own quote, which shows on no other day. */
    EXPECT_INT(strstr(quote_on(2026, 12, 25, 9)->text, "Merry Christmas") != NULL, 1);
    EXPECT_INT(strstr(quote_on(2026, 12, 17, 9)->text, "four flights") != NULL, 1);
    EXPECT_STR(quote_on(2026, 7, 20, 9)->by, "Neil Armstrong, 1969");
    EXPECT_INT(quote_on(2026, 12, 24, 9) == quote_on(2026, 12, 25, 9), 0);
    /* Every quote comes up in a year. */
    int unseen = 0;
    for (int i = 0; i < quotes_count(); i++) {
        int seen = 0;
        for (int d = 1; d <= 365; d++) seen |= quote_on(2027, 1, d, 12) == quote_get(i);
        unseen += !seen;
    }
    EXPECT_INT(unseen, 0);
}

int main(int argc, char **argv)
{
    setenv("TZ", "EST5EDT,M3.2.0,M11.1.0", 1);
    tzset();
    test_categories();
    test_views();
    test_json();
    test_pick();
    test_station();
    test_taf(argc > 1 ? argv[1] : "fixtures/taf_kadw_kdca.json");
    test_sun();
    test_greeting();
    test_quotes();
    if (s_fail) {
        fprintf(stderr, "%d failures\n", s_fail);
        return 1;
    }
    printf("all metar tests passed\n");
    return 0;
}
