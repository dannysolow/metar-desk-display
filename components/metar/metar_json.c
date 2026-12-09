#include "metar_json.h"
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
