#include "screen_preview.h"
#include "metar_fixtures.h"
#include "ui.h"

#define STEP_MS 4000

static lv_obj_t *s_back;
static lv_timer_t *s_timer;
static int s_step;

static void show_step(int step)
{
    const fixture_t *fx;
    int n = fixtures_all(&fx);
    if (step < n) {
        metar_view_t v;
        metar_view_build(&fx[step].metar, fx[step].now, "Eastern", &v);
        ui_show_main(&v, true);
    } else if (step == n) {
        ui_show_no_wifi("KGAI", "6:47 PM", "HomeNetwork", "Last report was VFR at 6:35 PM.");
    } else if (step == n + 1) {
        ui_show_setup("WIFI:T:WPA;S:METAR-Setup-4F2A;P:kite-7342;;", "METAR-Setup-4F2A",
                      "kite-7342", "http://192.168.4.1");
    } else if (step == n + 2) {
        ui_show_message("Getting weather for KGAI", "Connected to HomeNetwork. This takes a few seconds.");
    } else {
        lv_timer_delete(s_timer);
        s_timer = NULL;
        lv_screen_load(s_back);
    }
}

static void tick(lv_timer_t *t)
{
    (void)t;
    show_step(++s_step);
}

void screen_preview_start(lv_obj_t *back)
{
    if (s_timer) return;
    static bool inited;
    if (!inited) {
        ui_init(NULL); /* buttons do nothing during the preview */
        inited = true;
    }
    s_back = back;
    s_step = 0;
    show_step(0);
    s_timer = lv_timer_create(tick, STEP_MS, NULL);
}
