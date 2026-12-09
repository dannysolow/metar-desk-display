#include "taf.h"
#include "metar_view.h"

#pragma GCC diagnostic ignored "-Wformat-truncation"
#include <stdio.h>
#include <string.h>

#define ENDASH "\xE2\x80\x93"

/* "7 AM", "7:30 AM" */
static void hour_label(time_t t, char *buf, int len)
{
    struct tm tm;
    localtime_r(&t, &tm);
    int h = tm.tm_hour % 12;
    if (h == 0) h = 12;
    const char *ap = tm.tm_hour < 12 ? "AM" : "PM";
    if (tm.tm_min) snprintf(buf, len, "%d:%02d %s", h, tm.tm_min, ap);
    else snprintf(buf, len, "%d %s", h, ap);
}

static int local_day(time_t t)
{
    struct tm tm;
    localtime_r(&t, &tm);
    return tm.tm_year * 400 + tm.tm_yday;
}

static void weekday(time_t t, char *buf, int len)
{
    static const char *wd[] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
    struct tm tm;
    localtime_r(&t, &tm);
    snprintf(buf, len, "%s", wd[tm.tm_wday]);
}

static void thousands(int v, char *buf, int len)
{
    if (v >= 1000) snprintf(buf, len, "%d,%03d", v / 1000, v % 1000);
    else snprintf(buf, len, "%d", v);
}

static const char *cover_title(const char *c)
{
    if (!strcmp(c, "FEW")) return "Few";
    if (!strcmp(c, "SCT")) return "Scattered";
    if (!strcmp(c, "BKN")) return "Broken";
    if (!strcmp(c, "OVC")) return "Overcast";
    if (!strcmp(c, "OVX") || !strcmp(c, "VV")) return "Obscured";
    return NULL;
}

/* "Broken 2,500" + "Ceiling", "Few 5,000", "Clear". Returns false if no clouds given. */
static bool sky_text(const metar_t *m, char *sky, int slen, char *sub, int sublen)
{
    sub[0] = 0;
    const char *cover = NULL;
    int ceil = metar_ceiling_ft(m, &cover);
    char ft[12];
    if (ceil >= 0 && cover && cover_title(cover)) {
        thousands(ceil, ft, sizeof ft);
        snprintf(sky, slen, "%s %s", cover_title(cover), ft);
        snprintf(sub, sublen, "Ceiling");
        return true;
    }
    const metar_cloud_t *low = NULL;
    for (int i = 0; i < m->n_clouds; i++)
        if (m->clouds[i].base_ft >= 0 && cover_title(m->clouds[i].cover) &&
            (!low || m->clouds[i].base_ft < low->base_ft))
            low = &m->clouds[i];
    if (low) {
        thousands(low->base_ft, ft, sizeof ft);
        snprintf(sky, slen, "%s %s", cover_title(low->cover), ft);
        return true;
    }
    if (m->n_clouds > 0) {
        snprintf(sky, slen, "Clear");
        return true;
    }
    snprintf(sky, slen, "--");
    return false;
}

/* A TEMPO/PROB group applied over its main period, for the category. */
static metar_t overlay(const metar_t *base, const metar_t *t)
{
    metar_t m = *base;
    if (t->has_wind) {
        m.has_wind = true;
        m.wind_dir_deg = t->wind_dir_deg;
        m.wind_kt = t->wind_kt;
        m.gust_kt = t->gust_kt;
    }
    if (t->has_visib) {
        m.has_visib = true;
        m.visib_sm = t->visib_sm;
        m.visib_plus = t->visib_plus;
    }
    if (t->n_clouds) {
        m.n_clouds = t->n_clouds;
        memcpy(m.clouds, t->clouds, sizeof m.clouds);
    }
    if (t->wx[0]) snprintf(m.wx, sizeof m.wx, "%s", t->wx);
    m.cat = FLT_CAT_UNKNOWN;
    return m;
}

static void append(char *buf, int len, const char *s)
{
    if (!s[0]) return;
    if (buf[0]) strncat(buf, ", ", len - strlen(buf) - 1);
    strncat(buf, s, len - strlen(buf) - 1);
}

static void build_note(const taf_period_t *g, const metar_t *base, char *out, int len)
{
    char from[16], to[16];
    hour_label(g->from, from, sizeof from);
    hour_label(g->to, to, sizeof to);
    /* "3–6 PM" when both share AM/PM */
    size_t fl = strlen(from), tl = strlen(to);
    if (fl > 3 && tl > 3 && !strcmp(from + fl - 2, to + tl - 2)) from[fl - 3] = 0;

    char what[80] = "", part[40];
    const metar_t *t = &g->wx;
    if (t->has_wind) {
        if (t->gust_kt) snprintf(part, sizeof part, "wind %d gusting %d kt", t->wind_kt, t->gust_kt);
        else snprintf(part, sizeof part, "wind %d kt", t->wind_kt);
        append(what, sizeof what, part);
    }
    if (t->has_visib) {
        metar_view_t v;
        metar_view_build(t, 0, NULL, &v);
        snprintf(part, sizeof part, "%s mi", v.vis);
        append(what, sizeof what, part);
    }
    if (t->wx[0]) {
        metar_wx_words(t->wx, part, sizeof part);
        append(what, sizeof what, part);
    }
    if (t->n_clouds) {
        char sky[24], sub[16];
        sky_text(t, sky, sizeof sky, sub, sizeof sub);
        if (sky[0] >= 'A' && sky[0] <= 'Z') sky[0] += 32;
        append(what, sizeof what, sky);
    }
    metar_t m = overlay(base, t);
    flight_cat_t c = metar_compute_category(&m);
    char lead[32];
    if (g->change == TAF_PROB) snprintf(lead, sizeof lead, "%d%% chance", g->prob ? g->prob : 30);
    else snprintf(lead, sizeof lead, "At times");
    snprintf(out, len, "%s %s" ENDASH "%s: %s (%s)", lead, from, to, what[0] ? what : "changes",
             metar_category_code(c));
}

void taf_view_build(const taf_t *t, time_t now, taf_view_t *out)
{
    memset(out, 0, sizeof *out);
    char clock[16];
    metar_format_clock(t->issued, clock, sizeof clock);
    if (t->issued) snprintf(out->issued, sizeof out->issued, "Issued %s", clock);

    for (int i = 0; i < t->n && out->n < TAF_ROWS; i++) {
        const taf_period_t *p = &t->p[i];
        if (p->change == TAF_TEMPO || p->change == TAF_PROB) continue;
        if (p->to <= now) continue;
        taf_row_t *r = &out->rows[out->n++];

        if (p->from <= now) snprintf(r->from, sizeof r->from, "Now");
        else hour_label(p->from, r->from, sizeof r->from);
        char to[16], day[8] = "";
        hour_label(p->to, to, sizeof to);
        if (local_day(p->to) != local_day(now)) weekday(p->to, day, sizeof day);
        snprintf(r->to, sizeof r->to, "to %s%s%s", to, day[0] ? " " : "", day);

        metar_t m = p->wx;
        m.cat = FLT_CAT_UNKNOWN;
        r->cat = metar_compute_category(&m);
        r->cat_code = metar_category_code(r->cat);

        metar_view_t v;
        metar_view_build(&m, now, NULL, &v);
        snprintf(r->wind, sizeof r->wind, "%s", v.wind);
        snprintf(r->wind_sub, sizeof r->wind_sub, "%s", m.has_wind && m.wind_kt ? v.wind_sub : "");
        if (m.has_visib) snprintf(r->vis, sizeof r->vis, "%s mi", v.vis);
        else snprintf(r->vis, sizeof r->vis, "--");
        metar_wx_words(m.wx, r->vis_sub, sizeof r->vis_sub);
        if (r->vis_sub[0] >= 'a' && r->vis_sub[0] <= 'z') r->vis_sub[0] -= 32;
        sky_text(&m, r->sky, sizeof r->sky, r->sky_sub, sizeof r->sky_sub);

        /* The first TEMPO/PROB group that starts inside this period. */
        for (int j = i + 1; j < t->n; j++) {
            const taf_period_t *g = &t->p[j];
            if (g->change != TAF_TEMPO && g->change != TAF_PROB) continue;
            if (g->from < p->from || g->from >= p->to || g->to <= now) continue;
            build_note(g, &p->wx, r->note, sizeof r->note);
            break;
        }
    }
}
