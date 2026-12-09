#include "metar_view.h"

/* All formatting goes through snprintf into fixed buffers sized for real reports;
 * truncating an absurd value is the intended behaviour. */
#pragma GCC diagnostic ignored "-Wformat-truncation"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define DEG "\xC2\xB0"         /* ° */
#define MINUS "\xE2\x88\x92"   /* − typographic minus */
#define MIDDOT "\xC2\xB7"      /* · */
#define ELLIPSIS "\xE2\x80\xA6"

void metar_format_clock(time_t t, char *buf, int len)
{
    struct tm tm;
    localtime_r(&t, &tm);
    int h = tm.tm_hour % 12;
    snprintf(buf, len, "%d:%02d %s", h ? h : 12, tm.tm_min, tm.tm_hour < 12 ? "AM" : "PM");
}

void metar_format_date(time_t t, char *buf, int len)
{
    static const char *wd[] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
    static const char *mo[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    struct tm tm;
    localtime_r(&t, &tm);
    snprintf(buf, len, "%s, %s %d", wd[tm.tm_wday], mo[tm.tm_mon], tm.tm_mday);
}

static void fmt_thousands(int v, char *buf, int len)
{
    if (v >= 1000) snprintf(buf, len, "%d,%03d", v / 1000, v % 1000);
    else snprintf(buf, len, "%d", v);
}

/* Signed integer with a typographic minus. */
static void fmt_signed(float v, char *buf, int len)
{
    int r = (int)lroundf(v);
    if (r < 0) snprintf(buf, len, MINUS "%d", -r);
    else snprintf(buf, len, "%d", r);
}

/* ---- present weather -> words ---- */
typedef struct { const char *code, *word; } wx_word_t;
static const wx_word_t k_wx_phen[] = {
    { "TS", "thunderstorm" }, { "DZ", "drizzle" }, { "RA", "rain" }, { "SN", "snow" },
    { "SG", "snow grains" }, { "PL", "ice pellets" }, { "GR", "hail" }, { "GS", "small hail" },
    { "UP", "precipitation" }, { "BR", "mist" }, { "FG", "fog" }, { "FU", "smoke" },
    { "HZ", "haze" }, { "DU", "dust" }, { "SA", "sand" }, { "VA", "volcanic ash" },
    { "SQ", "squalls" }, { "FC", "funnel cloud" }, { "SS", "sandstorm" }, { "DS", "duststorm" },
};

static const char *wx_lookup(const char *two)
{
    for (size_t i = 0; i < sizeof k_wx_phen / sizeof k_wx_phen[0]; i++) {
        if (!strncmp(k_wx_phen[i].code, two, 2)) return k_wx_phen[i].word;
    }
    return NULL;
}

/* "-RA BR" -> "light rain, mist". Unknown groups are skipped. */
static void wx_to_words(const char *wx, char *out, int len)
{
    out[0] = 0;
    char buf[32];
    snprintf(buf, sizeof buf, "%s", wx);
    char *save = NULL;
    for (char *g = strtok_r(buf, " ", &save); g; g = strtok_r(NULL, " ", &save)) {
        char words[48] = "";
        const char *p = g;
        const char *intensity = "";
        if (*p == '-') { intensity = "light "; p++; }
        else if (*p == '+') { intensity = "heavy "; p++; }
        bool vc = false, fz = false, sh = false, bl = false, mi = false;
        if (!strncmp(p, "VC", 2)) { vc = true; p += 2; }
        for (;;) {
            if (!strncmp(p, "FZ", 2)) { fz = true; p += 2; }
            else if (!strncmp(p, "SH", 2)) { sh = true; p += 2; }
            else if (!strncmp(p, "BL", 2)) { bl = true; p += 2; }
            else if (!strncmp(p, "MI", 2)) { mi = true; p += 2; }
            else if (!strncmp(p, "BC", 2) || !strncmp(p, "PR", 2) || !strncmp(p, "DR", 2)) { p += 2; }
            else break;
        }
        bool ts = false;
        if (!strncmp(p, "TS", 2) && p[2]) { ts = true; p += 2; }
        const char *w = wx_lookup(p);
        if (!w && !ts) continue;
        snprintf(words, sizeof words, "%s%s%s%s%s%s%s%s",
                 intensity, fz ? "freezing " : "", mi ? "shallow " : "", bl ? "blowing " : "",
                 w ? w : "", sh ? " showers" : "", ts ? (w ? " with thunder" : "thunderstorm") : "",
                 vc ? " nearby" : "");
        if (out[0]) strncat(out, ", ", len - strlen(out) - 1);
        strncat(out, words, len - strlen(out) - 1);
    }
}

static const char *cover_word(const char *c)
{
    if (!strcmp(c, "FEW")) return "few clouds";
    if (!strcmp(c, "SCT")) return "scattered";
    if (!strcmp(c, "BKN")) return "broken";
    if (!strcmp(c, "OVC")) return "overcast";
    if (!strcmp(c, "OVX") || !strcmp(c, "VV")) return "sky obscured";
    return "";
}

static void build_wind(const metar_t *m, metar_view_t *v)
{
    v->wind_arrow = false;
    if (!m->has_wind) {
        strcpy(v->wind, "--");
        strcpy(v->wind_sub, "Not reported");
        return;
    }
    if (m->wind_kt == 0) {
        strcpy(v->wind, "Calm");
        strcpy(v->wind_sub, "Under 1 knot");
        return;
    }
    snprintf(v->wind, sizeof v->wind, "%d kt", m->wind_kt);
    char gust[16] = "";
    if (m->gust_kt > 0) snprintf(gust, sizeof gust, ", gusts %d", m->gust_kt);
    if (m->wind_dir_deg == METAR_WIND_VARIABLE) {
        snprintf(v->wind_sub, sizeof v->wind_sub, "Variable direction%s", gust);
    } else {
        int d = m->wind_dir_deg % 360;
        snprintf(v->wind_sub, sizeof v->wind_sub, "From %03d" DEG "%s", m->wind_dir_deg, gust);
        v->wind_arrow = true;
        v->wind_dir_deg = d;
    }
}

static void fmt_vis_value(float sm, bool plus, char *buf, int len)
{
    if (plus) { snprintf(buf, len, "%d+", (int)lroundf(sm)); return; }
    static const struct { float v; const char *s; } fr[] = {
        { 0.0f, "0" }, { 0.125f, "1/8" }, { 0.25f, "1/4" }, { 0.5f, "1/2" }, { 0.75f, "3/4" },
        { 1.25f, "1 1/4" }, { 1.5f, "1 1/2" }, { 1.75f, "1 3/4" }, { 2.5f, "2 1/2" },
    };
    for (size_t i = 0; i < sizeof fr / sizeof fr[0]; i++) {
        if (fabsf(sm - fr[i].v) < 0.01f) { snprintf(buf, len, "%s", fr[i].s); return; }
    }
    if (fabsf(sm - lroundf(sm)) < 0.05f) snprintf(buf, len, "%d", (int)lroundf(sm));
    else snprintf(buf, len, "%.1f", sm);
}

static void build_visibility(const metar_t *m, metar_view_t *v)
{
    char words[48];
    wx_to_words(m->wx, words, sizeof words);
    if (!m->has_visib) {
        strcpy(v->vis, "--");
        snprintf(v->vis_sub, sizeof v->vis_sub, "%s", words[0] ? words : "Not reported");
    } else {
        fmt_vis_value(m->visib_sm, m->visib_plus, v->vis, sizeof v->vis);
        bool one = !m->visib_plus && fabsf(m->visib_sm - 1.0f) < 0.01f;
        if (words[0]) snprintf(v->vis_sub, sizeof v->vis_sub, "%s, %s", one ? "Mile" : "Miles", words);
        else snprintf(v->vis_sub, sizeof v->vis_sub, "%s", one ? "Statute mile" : "Statute miles");
    }
    /* Capitalise the first letter of the sub line. */
    if (v->vis_sub[0] >= 'a' && v->vis_sub[0] <= 'z') v->vis_sub[0] -= 32;
}

static void build_ceiling(const metar_t *m, metar_view_t *v)
{
    const char *cover = NULL;
    int ft = metar_ceiling_ft(m, &cover);
    if (ft >= 0) {
        fmt_thousands(ft, v->ceil, sizeof v->ceil);
        snprintf(v->ceil_sub, sizeof v->ceil_sub, "Feet, %s", cover_word(cover));
        return;
    }
    if (m->n_clouds == 0) {
        strcpy(v->ceil, "--");
        strcpy(v->ceil_sub, "Not reported");
        return;
    }
    strcpy(v->ceil, "None");
    /* No ceiling: mention the lowest FEW/SCT layer if any. */
    const metar_cloud_t *low = NULL;
    for (int i = 0; i < m->n_clouds; i++) {
        const metar_cloud_t *c = &m->clouds[i];
        if ((!strcmp(c->cover, "FEW") || !strcmp(c->cover, "SCT")) && c->base_ft >= 0 &&
            (!low || c->base_ft < low->base_ft)) {
            low = c;
        }
    }
    if (low) {
        char ft_s[12];
        fmt_thousands(low->base_ft, ft_s, sizeof ft_s);
        snprintf(v->ceil_sub, sizeof v->ceil_sub, "%s %s ft",
                 !strcmp(low->cover, "FEW") ? "Few clouds" : "Scattered", ft_s);
    } else {
        strcpy(v->ceil_sub, "Sky clear");
    }
}

static void build_temp(const metar_t *m, metar_view_t *v)
{
    if (!m->has_temp) {
        strcpy(v->temp, "--");
        strcpy(v->temp_sub, "Not reported");
        return;
    }
    char t[12];
    fmt_signed(m->temp_c, t, sizeof t);
    snprintf(v->temp, sizeof v->temp, "%s" DEG "C", t);
    if (m->has_dewp) {
        char d[12];
        fmt_signed(m->dewp_c, d, sizeof d);
        int spread = (int)lroundf(m->temp_c) - (int)lroundf(m->dewp_c);
        if (spread < 0) spread = 0;
        snprintf(v->temp_sub, sizeof v->temp_sub, "Dew %s" DEG ", spread %d" DEG, d, spread);
    } else {
        strcpy(v->temp_sub, "Dew point not reported");
    }
}

static void build_altimeter(const metar_t *m, metar_view_t *v)
{
    if (!m->has_altim) {
        strcpy(v->alt, "--");
        strcpy(v->alt_sub, "Not reported");
        return;
    }
    snprintf(v->alt, sizeof v->alt, "%.2f", m->altim_hpa * 0.0295300f);
    strcpy(v->alt_sub, "inHg");
}

static void build_age(const metar_t *m, time_t now, metar_view_t *v)
{
    if (!m->obs_time) {
        strcpy(v->age, "--");
        strcpy(v->age_sub, "Time not reported");
        v->stale = false;
        return;
    }
    long min = (long)((now - m->obs_time) / 60);
    if (min < 0) min = 0;
    v->stale = min > METAR_STALE_MIN;
    char obs[16];
    metar_format_clock(m->obs_time, obs, sizeof obs);
    if (min < 120) {
        snprintf(v->age, sizeof v->age, "%ld", min);
        if (v->stale) snprintf(v->age_sub, sizeof v->age_sub, "Min ago. Retrying" ELLIPSIS);
        else snprintf(v->age_sub, sizeof v->age_sub, "Min ago (%s)", obs);
    } else if (min < 48 * 60) {
        snprintf(v->age, sizeof v->age, "%ld h", min / 60);
        snprintf(v->age_sub, sizeof v->age_sub, "Ago (%s). Retrying" ELLIPSIS, obs);
    } else {
        long days = min / (24 * 60);
        snprintf(v->age, sizeof v->age, "%d d", (int)(days > 99 ? 99 : days));
        snprintf(v->age_sub, sizeof v->age_sub, "Ago. Retrying" ELLIPSIS);
    }
}

void metar_view_build(const metar_t *m, time_t now, const char *tz_label, metar_view_t *out)
{
    memset(out, 0, sizeof *out);
    snprintf(out->icao, sizeof out->icao, "%s", m->icao);
    snprintf(out->name, sizeof out->name, "%s", m->name);
    snprintf(out->raw, sizeof out->raw, "%s", m->raw);

    out->cat = metar_category(m);
    out->cat_code = metar_category_code(out->cat);

    metar_format_clock(now, out->time, sizeof out->time);
    char d[24];
    metar_format_date(now, d, sizeof d);
    if (tz_label && tz_label[0]) snprintf(out->date, sizeof out->date, "%s " MIDDOT " %s", d, tz_label);
    else snprintf(out->date, sizeof out->date, "%s", d);

    build_wind(m, out);
    build_visibility(m, out);
    build_ceiling(m, out);
    build_temp(m, out);
    build_altimeter(m, out);
    build_age(m, now, out);

    if (out->stale) {
        long min = (long)((now - m->obs_time) / 60);
        if (min < 120) snprintf(out->cat_sub, sizeof out->cat_sub, "From a report %ld min old", min);
        else snprintf(out->cat_sub, sizeof out->cat_sub, "From a report %ld h old", min / 60);
    } else {
        snprintf(out->cat_sub, sizeof out->cat_sub, "%s", metar_category_name(out->cat));
    }
}

void metar_view_set_home(metar_view_t *v, const char *home_icao, const char *home_name,
                         const char *station_label)
{
    if (!home_icao || !home_icao[0] || !strcmp(home_icao, v->icao)) {
        v->source[0] = 0;
        return;
    }
    char station[8];
    snprintf(station, sizeof station, "%s", v->icao);
    snprintf(v->icao, sizeof v->icao, "%s", home_icao);
    snprintf(v->name, sizeof v->name, "%s", home_name ? home_name : "");
    if (station_label && station_label[0])
        snprintf(v->source, sizeof v->source, "Weather from %s (%s)", station_label, station);
    else
        snprintf(v->source, sizeof v->source, "Weather from %s", station);
}
