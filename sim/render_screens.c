/* Renders every screen to PNG: render_screens <out_dir> */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#include "lvgl.h"
#include "src/libs/lodepng/lodepng.h"
#include "metar_fixtures.h"
#include "metar_view.h"
#include "greeting.h"
#include "quotes.h"
#include "sun.h"
#include "taf.h"
#include "ui.h"

#define W 800
#define H 480

static uint16_t s_fb[W * H];
static uint32_t s_tick;

static uint32_t tick_cb(void) { return s_tick; }

static void flush_cb(lv_display_t *d, const lv_area_t *a, uint8_t *px)
{
    /* Direct mode: px is the full-screen buffer, already in place. */
    (void)a; (void)px;
    lv_display_flush_ready(d);
}

static void save_png(const char *dir, const char *name)
{
    static uint8_t rgb[W * H * 3];
    for (int i = 0; i < W * H; i++) {
        uint16_t c = s_fb[i];
        uint8_t r = (c >> 11) & 0x1F, g = (c >> 5) & 0x3F, b = c & 0x1F;
        rgb[i * 3 + 0] = (uint8_t)((r << 3) | (r >> 2));
        rgb[i * 3 + 1] = (uint8_t)((g << 2) | (g >> 4));
        rgb[i * 3 + 2] = (uint8_t)((b << 3) | (b >> 2));
    }
    char path[512];
    snprintf(path, sizeof path, "%s/%s.png", dir, name);
    unsigned char *png = NULL;
    size_t png_size = 0;
    unsigned err = lodepng_encode24(&png, &png_size, rgb, W, H);
    FILE *f = err ? NULL : fopen(path, "wb");
    if (!f || fwrite(png, 1, png_size, f) != png_size) {
        fprintf(stderr, "png %s: %s\n", path, err ? lodepng_error_text(err) : "write failed");
        exit(1);
    }
    fclose(f);
    lv_free(png);
    printf("wrote %s\n", path);
}

static void render(lv_display_t *disp, const char *dir, const char *name)
{
    /* Let layouts and any animations settle. */
    for (int i = 0; i < 20; i++) {
        s_tick += 50;
        lv_timer_handler();
    }
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(disp);
    save_png(dir, name);
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : "out";
    mkdir(dir, 0755);
    setenv("TZ", "EST5EDT,M3.2.0,M11.1.0", 1);
    tzset();

    lv_init();
    lv_tick_set_cb(tick_cb);
    lv_display_t *disp = lv_display_create(W, H);
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(disp, s_fb, NULL, sizeof s_fb, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(disp, flush_cb);

    ui_init(NULL);

    ui_main_set_pager((ui_pager_t){ .page = 0, .pages = 4 });
    const fixture_t *fx;
    int n = fixtures_all(&fx);
    for (int i = 0; i < n; i++) {
        metar_view_t v;
        metar_view_build(&fx[i].metar, fx[i].now, "Eastern", &v);
        metar_view_set_home(&v, "KVKX", "Potomac Airfield", "Andrews");
        greeting_build(&fx[i].metar, v.cat, v.stale, "Matt", fx[i].now, v.greeting, sizeof v.greeting);
        ui_show_main(&v, true);
        render(disp, dir, fx[i].name);
    }

    /* Forecast, from a TAF in the aviationweather.gov format */
    {
        static char json[16384];
        FILE *f = fopen(FIXTURE_DIR "/taf_kadw_kdca.json", "rb");
        size_t len = f ? fread(json, 1, sizeof json - 1, f) : 0;
        if (f) fclose(f);
        json[len] = 0;
        static taf_t tafs[2];
        int nt = taf_parse_json(json, tafs, 2);
        if (nt < 1) {
            fprintf(stderr, "taf fixture missing\n");
            return 1;
        }
        const time_t now = 1796773620; /* Tue Dec 8, 6:47 PM EST */
        taf_view_t tv;
        taf_view_build(&tafs[0], now, &tv);
        char clock[16], date[48], d[24];
        metar_format_clock(now, clock, sizeof clock);
        metar_format_date(now, d, sizeof d);
        snprintf(date, sizeof date, "%s \xC2\xB7 Eastern", d);
        ui_show_taf(&tv, "Andrews (KADW) for Potomac Airfield", clock, date,
                    (ui_pager_t){ .page = 1, .pages = 4 });
        render(disp, dir, "forecast");
    }

    /* Daylight at KVKX: afternoon, and after dark (shows tomorrow) */
    {
        static const struct { time_t now; const char *name; } cases[] = {
            { 1796847000, "daylight" },       /* Wed Dec 9, 3:10 PM */
            { 1796857200, "daylight_night" },  /* Wed Dec 9, 6:00 PM */
        };
        for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
            sun_view_t sv;
            sun_view_build(38.7486, -76.9559, cases[i].now, &sv);
            char clock[16], date[48], d[24];
            metar_format_clock(cases[i].now, clock, sizeof clock);
            metar_format_date(cases[i].now, d, sizeof d);
            snprintf(date, sizeof date, "%s \xC2\xB7 Eastern", d);
            ui_show_sun(&sv, "Potomac Airfield (KVKX)", clock, date,
                        (ui_pager_t){ .page = 2, .pages = 4 });
            render(disp, dir, cases[i].name);
        }
    }

    /* Quote of the day: Christmas, a named quote and the longest one */
    {
        int longest = 0;
        for (int i = 0; i < quotes_count(); i++)
            if (strlen(quote_get(i)->text) > strlen(quote_get(longest)->text)) longest = i;
        const quote_t *picks[] = { quote_for(1798221600), quote_for(1797516000), quote_get(longest) };
        static const char *names[] = { "quote", "quote_first_flight", "quote_longest" };
        static const char *dates[] = { "Fri, Dec 25", "Thu, Dec 17", "Wed, Dec 9" };
        for (int i = 0; i < 3; i++) {
            char date[48];
            snprintf(date, sizeof date, "%s \xC2\xB7 Eastern", dates[i]);
            ui_show_quote(picks[i], "3:10 PM", date, (ui_pager_t){ .page = 3, .pages = 4 });
            render(disp, dir, names[i]);
        }
    }

    ui_show_no_wifi("KVKX", "6:47 PM", "HomeNetwork", "Last report was VFR at 6:35 PM.");
    render(disp, dir, "no_wifi");

    ui_show_setup("WIFI:T:WPA;S:METAR-Setup-4F2A;P:kite-7342;;", "METAR-Setup-4F2A", "kite-7342",
                  "http://192.168.4.1");
    ui_setup_info("v0.0.7 \xC2\xB7 up 2d 03:14 (power on)\nheap 123 low 98 big 60 KB\nweather 3 min ago\n412 ok, 2 failed\n0 fails in a row: none");
    render(disp, dir, "setup");
    ui_setup_status("Checking HomeNetwork\xE2\x80\xA6");
    render(disp, dir, "setup_checking");
    ui_setup_status("");

    ui_show_splash("Matt");
    render(disp, dir, "splash");
    ui_show_splash("Amelia O'Hara");
    render(disp, dir, "splash_long_name");

    ui_show_message("Getting weather for KVKX", "Connected to HomeNetwork. This takes a few seconds.");
    render(disp, dir, "message_first_boot");
    ui_show_message("Starting setup\xE2\x80\xA6", "Looking for Wi-Fi networks nearby.\nv0.0.14");
    render(disp, dir, "setup_starting");
    ui_show_message("Settings couldn\xE2\x80\x99t open",
                    "Unplug the display, plug it back in, and try again.\n"
                    "v0.0.14 \xC2\xB7 web page: ESP_ERR_HTTPD_TASK \xC2\xB7 heap 24 big 7");
    render(disp, dir, "setup_failed");
    return 0;
}
