#include "sun.h"
#include "metar_view.h"

#pragma GCC diagnostic ignored "-Wformat-truncation"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define D2R (3.14159265358979323846 / 180.0)

/* Sunrise equation (as in the Wikipedia "Sunrise equation" article), with h0 the
 * altitude of the sun's centre: -0.833° for rise/set, -6° for civil twilight. */
static bool event_pair(double lat, double lon, double jd_noon, double h0, double *jrise, double *jset)
{
    double n = ceil(jd_noon - 2451545.0 + 0.0008 - 0.5);
    double jstar = n - lon / 360.0;
    double M = fmod(357.5291 + 0.98560028 * jstar, 360.0);
    double C = 1.9148 * sin(M * D2R) + 0.0200 * sin(2 * M * D2R) + 0.0003 * sin(3 * M * D2R);
    double lam = fmod(M + C + 180.0 + 102.9372, 360.0);
    double jtransit = 2451545.0 + jstar + 0.0053 * sin(M * D2R) - 0.0069 * sin(2 * lam * D2R);
    double sind = sin(lam * D2R) * sin(23.4397 * D2R);
    double cosd = cos(asin(sind));
    double cosw = (sin(h0 * D2R) - sin(lat * D2R) * sind) / (cos(lat * D2R) * cosd);
    if (cosw < -1.0 || cosw > 1.0) return false;
    double w = acos(cosw) / D2R;
    *jrise = jtransit - w / 360.0;
    *jset = jtransit + w / 360.0;
    return true;
}

static time_t from_jd(double jd) { return (time_t)llround((jd - 2440587.5) * 86400.0); }

sun_times_t sun_times_for_day(double lat, double lon, time_t t)
{
    sun_times_t s = { 0 };
    struct tm tm;
    localtime_r(&t, &tm);
    tm.tm_hour = 12;
    tm.tm_min = tm.tm_sec = 0;
    tm.tm_isdst = -1;
    time_t noon = mktime(&tm);
    /* Solar noon at this longitude is near 12:00 UTC - lon/15 h; use the UTC date of local noon. */
    double jd_noon = (double)noon / 86400.0 + 2440587.5;
    double r, st, fr, ls;
    if (!event_pair(lat, lon, jd_noon, -0.833, &r, &st)) return s;
    if (!event_pair(lat, lon, jd_noon, -6.0, &fr, &ls)) return s;
    s.ok = true;
    s.sunrise = from_jd(r);
    s.sunset = from_jd(st);
    s.first_light = from_jd(fr);
    s.last_light = from_jd(ls);
    return s;
}

static void split_clock(time_t t, char *val, int vlen, const char **ampm)
{
    struct tm tm;
    localtime_r(&t, &tm);
    int h = tm.tm_hour % 12;
    snprintf(val, vlen, "%d:%02d", h ? h : 12, tm.tm_min);
    *ampm = tm.tm_hour < 12 ? "AM" : "PM";
}

void sun_view_build(double lat, double lon, time_t now, sun_view_t *out)
{
    memset(out, 0, sizeof *out);
    out->highlight = -1;
    sun_times_t s = sun_times_for_day(lat, lon, now);
    bool tomorrow = false;
    if (s.ok && now > s.last_light) {
        s = sun_times_for_day(lat, lon, now + 86400);
        tomorrow = true;
    }
    if (!s.ok) {
        snprintf(out->daylight, sizeof out->daylight, "No sunrise or sunset today");
        for (int i = 0; i < 4; i++) snprintf(out->value[i], sizeof out->value[i], "--");
        return;
    }
    const time_t t[4] = { s.first_light, s.sunrise, s.sunset, s.last_light };
    static const char *what[4] = { "civil dawn", "", "Position lights on", "Night logging starts" };
    for (int i = 0; i < 4; i++) {
        const char *ap;
        split_clock(t[i], out->value[i], sizeof out->value[i], &ap);
        if (what[i][0]) snprintf(out->sub[i], sizeof out->sub[i], "%s%s %s", ap, i == 0 ? "," : ".", what[i]);
        else snprintf(out->sub[i], sizeof out->sub[i], "%s", ap);
        if (out->highlight < 0 && t[i] > now) out->highlight = i;
    }
    long mins = (long)((s.sunset - s.sunrise) / 60);
    snprintf(out->daylight, sizeof out->daylight, "%s%ld h %ld min of daylight%s",
             tomorrow ? "Tomorrow: " : "", mins / 60, mins % 60, tomorrow ? "" : " today");

    out->day = !tomorrow && now >= s.sunrise && now <= s.sunset;
    if (out->day) out->sun_pos = (float)(now - s.sunrise) / (float)(s.sunset - s.sunrise);
    char clock[16];
    metar_format_clock(now, clock, sizeof clock);
    snprintf(out->now_label, sizeof out->now_label, "Now %s", clock);
    const char *ap;
    split_clock(s.sunrise, out->rise_label, sizeof out->rise_label, &ap);
    split_clock(s.sunset, out->set_label, sizeof out->set_label, &ap);
}
