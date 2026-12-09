#include "metar.h"
#include <string.h>

static bool is_ceiling_cover(const char *c)
{
    return !strcmp(c, "BKN") || !strcmp(c, "OVC") || !strcmp(c, "OVX") || !strcmp(c, "VV");
}

int metar_ceiling_ft(const metar_t *m, const char **cover)
{
    int best = -1;
    const char *best_cover = NULL;
    for (int i = 0; i < m->n_clouds; i++) {
        const metar_cloud_t *c = &m->clouds[i];
        if (!is_ceiling_cover(c->cover) || c->base_ft < 0) continue;
        if (best < 0 || c->base_ft < best) {
            best = c->base_ft;
            best_cover = c->cover;
        }
    }
    if (cover) *cover = best_cover;
    return best;
}

/* FAA (AIM 7-1-7) thresholds:
 *   LIFR: ceiling < 500 ft or vis < 1 SM
 *   IFR:  ceiling 500 to < 1000 ft or vis 1 to < 3 SM
 *   MVFR: ceiling 1000-3000 ft or vis 3-5 SM
 *   VFR:  ceiling > 3000 ft and vis > 5 SM */
static flight_cat_t cat_for_ceiling(int ft)
{
    if (ft < 0) return FLT_CAT_VFR;
    if (ft < 500) return FLT_CAT_LIFR;
    if (ft < 1000) return FLT_CAT_IFR;
    if (ft <= 3000) return FLT_CAT_MVFR;
    return FLT_CAT_VFR;
}

static flight_cat_t cat_for_visibility(float sm, bool plus)
{
    if (plus) return FLT_CAT_VFR;
    if (sm < 1.0f) return FLT_CAT_LIFR;
    if (sm < 3.0f) return FLT_CAT_IFR;
    if (sm <= 5.0f) return FLT_CAT_MVFR;
    return FLT_CAT_VFR;
}

flight_cat_t metar_compute_category(const metar_t *m)
{
    bool have_sky = m->n_clouds > 0;
    if (!have_sky && !m->has_visib) return FLT_CAT_UNKNOWN;
    flight_cat_t c = have_sky ? cat_for_ceiling(metar_ceiling_ft(m, NULL)) : FLT_CAT_VFR;
    if (m->has_visib) {
        flight_cat_t v = cat_for_visibility(m->visib_sm, m->visib_plus);
        if (v > c) c = v; /* enum is ordered from best to worst */
    }
    return c;
}

flight_cat_t metar_category(const metar_t *m)
{
    return m->cat != FLT_CAT_UNKNOWN ? m->cat : metar_compute_category(m);
}

const char *metar_category_code(flight_cat_t c)
{
    switch (c) {
    case FLT_CAT_VFR: return "VFR";
    case FLT_CAT_MVFR: return "MVFR";
    case FLT_CAT_IFR: return "IFR";
    case FLT_CAT_LIFR: return "LIFR";
    default: return "---";
    }
}

const char *metar_category_name(flight_cat_t c)
{
    switch (c) {
    case FLT_CAT_VFR: return "Visual flight rules";
    case FLT_CAT_MVFR: return "Marginal VFR";
    case FLT_CAT_IFR: return "Instrument flight rules";
    case FLT_CAT_LIFR: return "Low IFR";
    default: return "Category unknown";
    }
}
