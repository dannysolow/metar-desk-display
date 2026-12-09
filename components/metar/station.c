#include "station.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "cJSON.h"

#pragma GCC diagnostic ignored "-Wformat-truncation"

void station_tidy_name(const char *in, char *out, size_t len)
{
    char buf[96];
    snprintf(buf, sizeof buf, "%s", in);
    char *comma = strchr(buf, ',');
    if (comma) *comma = 0;
    char *p = strrchr(buf, '/');
    p = p ? p + 1 : buf;
    while (*p == ' ') p++;
    size_t n = strlen(p);
    while (n && p[n - 1] == ' ') p[--n] = 0;

    bool has_lower = false;
    for (size_t i = 0; i < n; i++) if (islower((unsigned char)p[i])) has_lower = true;
    if (!has_lower) { /* ALL CAPS from the FAA database: title-case it */
        bool start = true;
        for (size_t i = 0; i < n; i++) {
            unsigned char c = (unsigned char)p[i];
            p[i] = start ? (char)toupper(c) : (char)tolower(c);
            start = (c == ' ' || c == '-' || c == '(');
        }
    }
    snprintf(out, len, "%s", p);
}

bool airport_parse_json(const char *json, airport_info_t *out)
{
    memset(out, 0, sizeof *out);
    cJSON *root = cJSON_Parse(json);
    const cJSON *a = cJSON_IsArray(root) ? cJSON_GetArrayItem(root, 0) : NULL;
    const cJSON *icao = a ? cJSON_GetObjectItemCaseSensitive(a, "icaoId") : NULL;
    const cJSON *name = a ? cJSON_GetObjectItemCaseSensitive(a, "name") : NULL;
    const cJSON *lat = a ? cJSON_GetObjectItemCaseSensitive(a, "lat") : NULL;
    const cJSON *lon = a ? cJSON_GetObjectItemCaseSensitive(a, "lon") : NULL;
    bool ok = cJSON_IsString(icao) && cJSON_IsNumber(lat) && cJSON_IsNumber(lon);
    if (ok) {
        snprintf(out->icao, sizeof out->icao, "%s", icao->valuestring);
        if (cJSON_IsString(name)) station_tidy_name(name->valuestring, out->name, sizeof out->name);
        out->lat = lat->valuedouble;
        out->lon = lon->valuedouble;
    }
    cJSON_Delete(root);
    return ok;
}

double station_distance_nm(double lat1, double lon1, double lat2, double lon2)
{
    const double r = 3440.065; /* earth radius in nm */
    const double d2r = 3.14159265358979 / 180.0;
    double dlat = (lat2 - lat1) * d2r, dlon = (lon2 - lon1) * d2r;
    double a = sin(dlat / 2) * sin(dlat / 2) +
               cos(lat1 * d2r) * cos(lat2 * d2r) * sin(dlon / 2) * sin(dlon / 2);
    return 2 * r * atan2(sqrt(a), sqrt(1 - a));
}

int station_nearest(const metar_t *reports, int n, double lat, double lon,
                    char icao[][8], double *dist_nm, int k)
{
    int found = 0;
    for (int i = 0; i < n; i++) {
        const metar_t *m = &reports[i];
        if (m->lat == 0 && m->lon == 0) continue;
        bool dup = false;
        for (int j = 0; j < found; j++) if (!strcmp(icao[j], m->icao)) dup = true;
        if (dup) continue;
        double d = station_distance_nm(lat, lon, m->lat, m->lon);
        /* insertion into the sorted top-k */
        int pos = found;
        while (pos > 0 && dist_nm[pos - 1] > d) pos--;
        if (pos >= k) continue;
        int last = found < k ? found : k - 1;
        for (int j = last; j > pos; j--) {
            memcpy(icao[j], icao[j - 1], 8);
            dist_nm[j] = dist_nm[j - 1];
        }
        snprintf(icao[pos], 8, "%s", m->icao);
        dist_nm[pos] = d;
        if (found < k) found++;
    }
    return found;
}
