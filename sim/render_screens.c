/* Renders every screen to PNG: render_screens <out_dir> */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#include "lvgl.h"
#include "src/libs/lodepng/lodepng.h"
#include "metar_fixtures.h"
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

    const fixture_t *fx;
    int n = fixtures_all(&fx);
    for (int i = 0; i < n; i++) {
        metar_view_t v;
        metar_view_build(&fx[i].metar, fx[i].now, "Eastern", &v);
        metar_view_set_home(&v, "KVKX", "Potomac Airfield", "Andrews");
        ui_show_main(&v, true);
        render(disp, dir, fx[i].name);
    }

    ui_show_no_wifi("KVKX", "6:47 PM", "HomeNetwork", "Last report was VFR at 6:35 PM.");
    render(disp, dir, "no_wifi");

    ui_show_setup("WIFI:T:WPA;S:METAR-Setup-4F2A;P:kite-7342;;", "METAR-Setup-4F2A", "kite-7342",
                  "http://192.168.4.1");
    render(disp, dir, "setup");
    ui_setup_status("Checking HomeNetwork\xE2\x80\xA6");
    render(disp, dir, "setup_checking");
    ui_setup_status("");

    ui_show_message("Getting weather for KVKX", "Connected to HomeNetwork. This takes a few seconds.");
    render(disp, dir, "message_first_boot");
    return 0;
}
