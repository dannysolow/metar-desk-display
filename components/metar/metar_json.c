#include "metar_json.h"
#include "taf.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cJSON.h"

static void copy_str(char *dst, size_t len, const cJSON *item)
{
    if (cJSON_IsString(item) && item->valuestring) snprintf(dst, len, "%s", item->valuestring);
}

static bool get_num(const cJSON *obj, const char *key, float *out)
{
    const cJSON *it = cJSON_GetObjectItemCaseSensitive(obj, key);
    if (cJSON_IsNumber(it)) {
        *out = (float)it->valuedouble;
        return true;
    }
    if (cJSON_IsString(it) && it->valuestring) { /* some fields arrive as numeric strings */
        char *end;
        float v = strtof(it->valuestring, &end);
        if (end != it->valuestring) {
            *out = v;
            return true;
        }
    }
    return false;
}

static flight_cat_t parse_cat(const char *s)
{
    if (!s) return FLT_CAT_UNKNOWN;
    if (!strcmp(s, "VFR")) return FLT_CAT_VFR;
    if (!strcmp(s, "MVFR")) return FLT_CAT_MVFR;
    if (!strcmp(s, "IFR")) return FLT_CAT_IFR;
    if (!strcmp(s, "LIFR")) return FLT_CAT_LIFR;
    return FLT_CAT_UNKNOWN;
}

/* "Andrews AFB, MD, US" -> "Andrews AFB, MD" */
static void tidy_name(char *name)
{
    size_t n = strlen(name);
    if (n > 4 && !strcmp(name + n - 4, ", US")) name[n - 4] = 0;
}

/* Wind, visibility, altimeter, clouds and weather: shared by METARs and TAF periods. */
static void parse_fields(const cJSON *r, metar_t *m)
{
    float f;
    const cJSON *wdir = cJSON_GetObjectItemCaseSensitive(r, "wdir");
    if (get_num(r, "wspd", &f)) {
        m->has_wind = true;
        m->wind_kt = (int)(f + 0.5f);
        if (cJSON_IsString(wdir) && wdir->valuestring && !strcmp(wdir->valuestring, "VRB")) {
            m->wind_dir_deg = METAR_WIND_VARIABLE;
        } else if (get_num(r, "wdir", &f)) {
            m->wind_dir_deg = (int)(f + 0.5f);
        } else {
            m->wind_dir_deg = METAR_WIND_VARIABLE;
        }
        if (get_num(r, "wgst", &f)) m->gust_kt = (int)(f + 0.5f);
    }

    const cJSON *vis = cJSON_GetObjectItemCaseSensitive(r, "visib");
    if (cJSON_IsString(vis) && vis->valuestring) {
        const char *s = vis->valuestring;
        m->visib_plus = strchr(s, '+') != NULL;
        char *end;
        float v = strtof(s, &end);
        if (end != s) {
            m->has_visib = true;
            m->visib_sm = v;
            /* "1 1/2" or "1/2" style strings */
            int a, b, c;
            if (sscanf(s, "%d %d/%d", &a, &b, &c) == 3 && c) m->visib_sm = a + (float)b / c;
            else if (sscanf(s, "%d/%d", &b, &c) == 2 && c) m->visib_sm = (float)b / c;
        }
    } else if (get_num(r, "visib", &f)) {
        m->has_visib = true;
        m->visib_sm = f;
    }

    m->has_altim = get_num(r, "altim", &m->altim_hpa);

    const cJSON *clouds = cJSON_GetObjectItemCaseSensitive(r, "clouds");
    const cJSON *c;
    cJSON_ArrayForEach(c, clouds) {
        if (m->n_clouds >= METAR_MAX_CLOUDS) break;
        metar_cloud_t *mc = &m->clouds[m->n_clouds];
        copy_str(mc->cover, sizeof mc->cover, cJSON_GetObjectItemCaseSensitive(c, "cover"));
        mc->base_ft = get_num(c, "base", &f) ? (int)f : -1;
        if (mc->cover[0]) m->n_clouds++;
    }
    if (m->n_clouds == 0) {
        /* Clear sky comes as clouds: [] with a top-level cover of CLR/SKC/CAVOK. */
        const cJSON *cover = cJSON_GetObjectItemCaseSensitive(r, "cover");
        if (cJSON_IsString(cover) && cover->valuestring && cover->valuestring[0]) {
            snprintf(m->clouds[0].cover, sizeof m->clouds[0].cover, "%.3s", cover->valuestring);
            m->clouds[0].base_ft = -1;
            m->n_clouds = 1;
        }
    }

    copy_str(m->wx, sizeof m->wx, cJSON_GetObjectItemCaseSensitive(r, "wxString"));
}

static bool parse_one(const cJSON *r, metar_t *m)
{
    memset(m, 0, sizeof *m);
    copy_str(m->icao, sizeof m->icao, cJSON_GetObjectItemCaseSensitive(r, "icaoId"));
    const cJSON *obs = cJSON_GetObjectItemCaseSensitive(r, "obsTime"); /* epoch seconds */
    if (!m->icao[0] || !cJSON_IsNumber(obs)) return false;
    m->obs_time = (time_t)obs->valuedouble;

    copy_str(m->name, sizeof m->name, cJSON_GetObjectItemCaseSensitive(r, "name"));
    tidy_name(m->name);
    const cJSON *lat = cJSON_GetObjectItemCaseSensitive(r, "lat");
    const cJSON *lon = cJSON_GetObjectItemCaseSensitive(r, "lon");
    if (cJSON_IsNumber(lat) && cJSON_IsNumber(lon)) {
        m->lat = lat->valuedouble;
        m->lon = lon->valuedouble;
    }

    m->has_temp = get_num(r, "temp", &m->temp_c);
    m->has_dewp = get_num(r, "dewp", &m->dewp_c);
    parse_fields(r, m);

    char raw[sizeof m->raw] = "";
    copy_str(raw, sizeof raw, cJSON_GetObjectItemCaseSensitive(r, "rawOb"));
    const char *p = raw;
    if (!strncmp(p, "METAR ", 6) || !strncmp(p, "SPECI ", 6)) p += 6;
    snprintf(m->raw, sizeof m->raw, "%s", p);

    const cJSON *cat = cJSON_GetObjectItemCaseSensitive(r, "fltCat");
    m->cat = parse_cat(cJSON_IsString(cat) ? cat->valuestring : NULL);
    return true;
}

int metar_parse_json(const char *json, metar_t *out, int max)
{
    cJSON *root = cJSON_Parse(json);
    if (!cJSON_IsArray(root)) {
        cJSON_Delete(root);
        return -1;
    }
    int n = 0;
    const cJSON *r;
    cJSON_ArrayForEach(r, root) {
        if (n >= max) break;
        if (parse_one(r, &out[n])) n++;
    }
    cJSON_Delete(root);
    return n;
}

static const metar_t *newest_for(const metar_t *list, int n, const char *icao)
{
    const metar_t *best = NULL;
    for (int i = 0; i < n; i++) {
        if (strcmp(list[i].icao, icao) != 0) continue;
        if (!best || list[i].obs_time > best->obs_time) best = &list[i];
    }
    return best;
}

const metar_t *metar_pick(const metar_t *reports, int n, const char *const *stations,
                          int n_stations, time_t now, int fresh_min)
{
    const metar_t *newest = NULL;
    for (int s = 0; s < n_stations; s++) {
        const metar_t *m = newest_for(reports, n, stations[s]);
        if (!m) continue;
        if (now - m->obs_time <= (time_t)fresh_min * 60) return m;
        if (!newest || m->obs_time > newest->obs_time) newest = m;
    }
    return newest;
}

/* ------------------------------------------------------------------ TAF */

static taf_change_t parse_change(const cJSON *c)
{
    const char *s = cJSON_IsString(c) ? c->valuestring : NULL;
    if (!s) return TAF_BASE;
    if (!strcmp(s, "FM")) return TAF_FM;
    if (!strcmp(s, "BECMG")) return TAF_BECMG;
    if (!strcmp(s, "TEMPO")) return TAF_TEMPO;
    if (!strncmp(s, "PROB", 4)) return TAF_PROB;
    return TAF_BASE;
}

/* A BECMG group lists only what changes, so it inherits the rest. FM restates
 * everything except that leaving out weather means none. */
static void inherit(metar_t *m, const metar_t *prev, taf_change_t ch)
{
    if (!m->has_wind && prev->has_wind) {
        m->has_wind = true;
        m->wind_dir_deg = prev->wind_dir_deg;
        m->wind_kt = prev->wind_kt;
        m->gust_kt = prev->gust_kt;
    }
    if (!m->has_visib && prev->has_visib) {
        m->has_visib = true;
        m->visib_sm = prev->visib_sm;
        m->visib_plus = prev->visib_plus;
    }
    if (m->n_clouds == 0) {
        m->n_clouds = prev->n_clouds;
        memcpy(m->clouds, prev->clouds, sizeof m->clouds);
    }
    if (ch == TAF_BECMG && !m->wx[0]) snprintf(m->wx, sizeof m->wx, "%s", prev->wx);
    if (ch == TAF_BECMG && !m->has_altim && prev->has_altim) {
        m->has_altim = true;
        m->altim_hpa = prev->altim_hpa;
    }
}

static time_t get_time(const cJSON *obj, const char *key)
{
    float f;
    const cJSON *it = cJSON_GetObjectItemCaseSensitive(obj, key);
    if (cJSON_IsNumber(it)) return (time_t)it->valuedouble;
    return get_num(obj, key, &f) ? (time_t)f : 0;
}

static bool parse_taf(const cJSON *r, taf_t *t)
{
    memset(t, 0, sizeof *t);
    copy_str(t->icao, sizeof t->icao, cJSON_GetObjectItemCaseSensitive(r, "icaoId"));
    t->valid_from = get_time(r, "validTimeFrom");
    t->valid_to = get_time(r, "validTimeTo");
    /* issueTime is ISO 8601 ("2026-12-09T01:00:00.000Z") */
    const cJSON *it = cJSON_GetObjectItemCaseSensitive(r, "issueTime");
    struct tm tm = { 0 };
    if (cJSON_IsString(it) &&
        sscanf(it->valuestring, "%d-%d-%dT%d:%d", &tm.tm_year, &tm.tm_mon, &tm.tm_mday,
               &tm.tm_hour, &tm.tm_min) == 5) {
        tm.tm_year -= 1900;
        tm.tm_mon -= 1;
        /* timegm without timegm: days from civil (Howard Hinnant) */
        int y = tm.tm_year + 1900, m = tm.tm_mon + 1, d = tm.tm_mday;
        y -= m <= 2;
        int era = (y >= 0 ? y : y - 399) / 400;
        unsigned yoe = (unsigned)(y - era * 400);
        unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
        unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
        long days = (long)era * 146097 + (long)doe - 719468;
        t->issued = (time_t)days * 86400 + tm.tm_hour * 3600 + tm.tm_min * 60;
    }
    if (!t->icao[0] || !t->valid_to) return false;

    const metar_t *prev = NULL;
    const cJSON *f;
    cJSON_ArrayForEach(f, cJSON_GetObjectItemCaseSensitive(r, "fcsts")) {
        if (t->n >= TAF_MAX_PERIODS) break;
        taf_period_t *p = &t->p[t->n];
        memset(p, 0, sizeof *p);
        p->change = parse_change(cJSON_GetObjectItemCaseSensitive(f, "fcstChange"));
        p->from = get_time(f, "timeFrom");
        p->to = get_time(f, "timeTo");
        float prob;
        if (get_num(f, "probability", &prob)) {
            p->prob = (int)prob;
            if (p->change == TAF_BASE) p->change = TAF_PROB;
        }
        if (!p->from || !p->to) continue;
        memcpy(p->wx.icao, t->icao, sizeof p->wx.icao);
        parse_fields(f, &p->wx);
        bool main = p->change == TAF_BASE || p->change == TAF_FM || p->change == TAF_BECMG;
        if (main) {
            if (prev) inherit(&p->wx, prev, p->change);
            prev = &p->wx;
        }
        t->n++;
    }
    return t->n > 0;
}

int taf_parse_json(const char *json, taf_t *out, int max)
{
    cJSON *root = cJSON_Parse(json);
    if (!cJSON_IsArray(root)) {
        cJSON_Delete(root);
        return -1;
    }
    int n = 0;
    const cJSON *r;
    cJSON_ArrayForEach(r, root) {
        if (n >= max) break;
        if (parse_taf(r, &out[n])) n++;
    }
    cJSON_Delete(root);
    return n;
}

const taf_t *taf_pick(const taf_t *tafs, int n, const char *const *stations, int n_stations,
                      time_t now)
{
    for (int s = 0; s < n_stations; s++)
        for (int i = 0; i < n; i++)
            if (!strcmp(tafs[i].icao, stations[s]) && tafs[i].valid_to > now &&
                tafs[i].valid_from <= now + 3600)
                return &tafs[i];
    return NULL;
}
