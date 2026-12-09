#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "metar_fixtures.h"
#include "metar_view.h"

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
    metar_t m = { .icao = "KGAI", .has_visib = true, .visib_sm = 10, .visib_plus = true };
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
    metar_t empty = { .icao = "KGAI" };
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

int main(void)
{
    setenv("TZ", "EST5EDT,M3.2.0,M11.1.0", 1);
    tzset();
    test_categories();
    test_views();
    if (s_fail) {
        fprintf(stderr, "%d failures\n", s_fail);
        return 1;
    }
    printf("all metar tests passed\n");
    return 0;
}
