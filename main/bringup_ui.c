/* M0 hardware test screen: 1 px alignment grid + white edge border (drift shows as
 * a shifted grid), touch dots, live stress-test stats. Colors follow the teal spec. */
#include "bringup_ui.h"
#include "stress_test.h"
#include "board.h"
#include "screen_preview.h"

#include <stdio.h>
#include "esp_app_desc.h"
#include "esp_flash.h"
#include "esp_heap_caps.h"
#include "esp_psram.h"
#include "esp_timer.h"

#define C_BG      0x0B0F14
#define C_TILE    0x161B22
#define C_BORDER  0x262D36
#define C_LABEL   0x94A3B8
#define C_VALUE   0xF8FAFC
#define C_VFR     0x15803D
#define C_IFR     0xB91C1C
#define C_STALE   0xFBBF24
#define GRID_STEP 40

static lv_obj_t *s_scr;
static void (*s_on_exit)(void);
static lv_obj_t *s_stats, *s_status, *s_btn_label, *s_touch_label, *s_phase;

static void grid_draw_cb(lv_event_t *e)
{
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.width = 1;
    d.color = lv_color_hex(C_BORDER);
    for (int x = GRID_STEP; x < BOARD_LCD_H_RES; x += GRID_STEP) {
        d.p1.x = x; d.p1.y = 0; d.p2.x = x; d.p2.y = BOARD_LCD_V_RES - 1;
        lv_draw_line(layer, &d);
    }
    for (int y = GRID_STEP; y < BOARD_LCD_V_RES; y += GRID_STEP) {
        d.p1.x = 0; d.p1.y = y; d.p2.x = BOARD_LCD_H_RES - 1; d.p2.y = y;
        lv_draw_line(layer, &d);
    }
    /* Edge border: exactly on the first/last pixel row and column. */
    d.color = lv_color_hex(C_VALUE);
    const int r = BOARD_LCD_H_RES - 1, b = BOARD_LCD_V_RES - 1;
    const int pts[4][4] = { {0, 0, r, 0}, {0, b, r, b}, {0, 0, 0, b}, {r, 0, r, b} };
    for (int i = 0; i < 4; i++) {
        d.p1.x = pts[i][0]; d.p1.y = pts[i][1]; d.p2.x = pts[i][2]; d.p2.y = pts[i][3];
        lv_draw_line(layer, &d);
    }
}

static void touch_cb(lv_event_t *e)
{
    lv_point_t p;
    lv_indev_get_point(lv_indev_active(), &p);
    lv_obj_t *dot = lv_obj_create(lv_screen_active());
    lv_obj_remove_style_all(dot);
    lv_obj_set_size(dot, 12, 12);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(dot, lv_color_hex(C_STALE), 0);
    lv_obj_set_pos(dot, p.x - 6, p.y - 6);
    lv_obj_remove_flag(dot, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_delete_delayed(dot, 3000);
    lv_label_set_text_fmt(s_touch_label, "Last touch: %d, %d", (int)p.x, (int)p.y);
}

static void start_cb(lv_event_t *e)
{
    if (g_stress.running) {
        stress_test_stop();
    } else {
        stress_test_start();
    }
}

static void exit_cb(lv_event_t *e)
{
    (void)e;
    if (g_stress.running) stress_test_stop();
    if (s_on_exit) s_on_exit();
}

static void preview_cb(lv_event_t *e)
{
    (void)e;
    screen_preview_start(lv_screen_active());
}

typedef struct {
    const char *text;
    volatile bool *flag;
} toggle_def_t;

static void toggle_cb(lv_event_t *e)
{
    lv_obj_t *btn = lv_event_get_target(e);
    volatile bool *flag = lv_event_get_user_data(e);
    *flag = lv_obj_has_state(btn, LV_STATE_CHECKED);
}

static void make_toggle(lv_obj_t *parent, const char *text, volatile bool *flag)
{
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CHECKABLE);
    if (*flag) lv_obj_add_state(b, LV_STATE_CHECKED);
    lv_obj_set_height(b, 44);
    lv_obj_set_flex_grow(b, 1);
    lv_obj_set_style_radius(b, 10, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_set_style_pad_hor(b, 4, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x334155), 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(C_VFR), LV_STATE_CHECKED);
    lv_obj_add_event_cb(b, toggle_cb, LV_EVENT_VALUE_CHANGED, (void *)flag);
    lv_obj_t *l = lv_label_create(b);
    lv_obj_set_style_text_font(l, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(l, text);
    lv_obj_center(l);
}

static void stats_timer_cb(lv_timer_t *t)
{
    uint32_t up = (uint32_t)(esp_timer_get_time() / 1000000);
    uint32_t free_int = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    uint32_t free_ps = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    lv_label_set_text_fmt(s_stats,
        "Uptime %lu:%02lu    Free SRAM %lu KB    Free PSRAM %lu KB\n"
        "Stress %lu:%02lu / 30:00    Flash cycles %lu (errors %lu)\n"
        "NVS commits %lu    Wi-Fi scans %lu    Hotspot starts %lu    PSRAM copied %lu MB",
        (unsigned long)(up / 60), (unsigned long)(up % 60),
        (unsigned long)(free_int / 1024), (unsigned long)(free_ps / 1024),
        (unsigned long)(g_stress.elapsed_s / 60), (unsigned long)(g_stress.elapsed_s % 60),
        (unsigned long)g_stress.flash_cycles, (unsigned long)g_stress.flash_errors,
        (unsigned long)g_stress.nvs_commits, (unsigned long)g_stress.wifi_scans,
        (unsigned long)g_stress.ap_toggles, (unsigned long)g_stress.psram_copies_mb);

    lv_label_set_text_fmt(s_phase, "Now: %s", (const char *)g_stress.phase);

    if (g_stress.running) {
        lv_label_set_text(s_btn_label, "Stop stress test");
        lv_label_set_text(s_status, "RUNNING: note which step is shown when the screen glitches");
        lv_obj_set_style_text_color(s_status, lv_color_hex(C_STALE), 0);
    } else {
        lv_label_set_text(s_btn_label, "Start 30 min stress test");
        if (g_stress.finished) {
            bool ok = g_stress.flash_errors == 0;
            lv_label_set_text(s_status, ok ? "FINISHED: no flash errors. Did the grid ever move?"
                                           : "FINISHED WITH FLASH ERRORS: see serial log");
            lv_obj_set_style_text_color(s_status, lv_color_hex(ok ? 0x4ADE80 : 0xF87171), 0);
        } else {
            lv_label_set_text(s_status, "Idle. Tap anywhere to test touch.");
            lv_obj_set_style_text_color(s_status, lv_color_hex(C_LABEL), 0);
        }
    }
}

/* A small square sweeping along the bottom keeps LVGL redrawing, like the real UI. */
static void sweep_anim_cb(void *obj, int32_t v) { lv_obj_set_x(obj, v); }

static lv_obj_t *make_button(lv_obj_t *parent, uint32_t color, lv_event_cb_t cb, lv_obj_t **label)
{
    lv_obj_t *btn = lv_button_create(parent);
    lv_obj_set_height(btn, 56);
    lv_obj_set_style_bg_color(btn, lv_color_hex(color), 0);
    lv_obj_set_style_radius(btn, 12, 0);
    lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, NULL);
    *label = lv_label_create(btn);
    lv_obj_set_style_text_font(*label, &lv_font_montserrat_20, 0);
    lv_obj_center(*label);
    return btn;
}

static void build(void)
{
    lv_obj_t *scr = s_scr = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr, lv_color_hex(C_BG), 0);
    lv_obj_set_style_text_color(scr, lv_color_hex(C_VALUE), 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(scr, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(scr, grid_draw_cb, LV_EVENT_DRAW_MAIN, NULL);
    lv_obj_add_event_cb(scr, touch_cb, LV_EVENT_PRESSED, NULL);

    lv_obj_t *card = lv_obj_create(scr);
    lv_obj_set_size(card, 760, 432);
    lv_obj_align(card, LV_ALIGN_TOP_MID, 0, 8);
    lv_obj_set_style_bg_color(card, lv_color_hex(C_TILE), 0);
    lv_obj_set_style_border_color(card, lv_color_hex(C_BORDER), 0);
    lv_obj_set_style_radius(card, 12, 0);
    lv_obj_set_style_pad_all(card, 16, 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(card, 8, 0);
    lv_obj_remove_flag(card, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *title = lv_label_create(card);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_28, 0);
    lv_label_set_text(title, "Hardware test (M0)");

    uint32_t flash = 0;
    esp_flash_get_size(NULL, &flash);
    lv_obj_t *info = lv_label_create(card);
    lv_obj_set_style_text_color(info, lv_color_hex(C_LABEL), 0);
    lv_label_set_text_fmt(info, "Firmware %s    IDF %s    Flash %lu MB    PSRAM %u MB",
                          esp_app_get_description()->version, esp_app_get_description()->idf_ver,
                          (unsigned long)(flash >> 20), (unsigned)(esp_psram_get_size() >> 20));

    s_stats = lv_label_create(card);
    lv_obj_set_style_text_line_space(s_stats, 6, 0);

    s_phase = lv_label_create(card);
    lv_obj_set_style_text_font(s_phase, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(s_phase, lv_color_hex(C_STALE), 0);

    s_status = lv_label_create(card);
    lv_obj_set_style_text_font(s_status, &lv_font_montserrat_20, 0);

    s_touch_label = lv_label_create(card);
    lv_obj_set_style_text_color(s_touch_label, lv_color_hex(C_LABEL), 0);
    lv_label_set_text(s_touch_label, "Last touch: none");

    lv_obj_t *trow = lv_obj_create(card);
    lv_obj_remove_style_all(trow);
    lv_obj_set_size(trow, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(trow, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(trow, 8, 0);
    make_toggle(trow, "Flash", &g_stress.do_flash);
    make_toggle(trow, "NVS", &g_stress.do_nvs);
    make_toggle(trow, "Wi-Fi scan", &g_stress.do_scan);
    make_toggle(trow, "Hotspot", &g_stress.do_hotspot);
    make_toggle(trow, "PSRAM", &g_stress.do_psram);
    make_toggle(trow, "Clock drop", &g_stress.pclk_drop);

    lv_obj_t *row = lv_obj_create(card);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(row, 12, 0);
    lv_obj_t *b1 = make_button(row, C_VFR, start_cb, &s_btn_label);
    lv_obj_set_flex_grow(b1, 1);
    lv_obj_t *preview_label;
    lv_obj_t *b3 = make_button(row, 0x1D4ED8, preview_cb, &preview_label);
    lv_obj_set_flex_grow(b3, 1);
    lv_label_set_text(preview_label, "Preview screens");
    lv_obj_t *exit_label;
    lv_obj_t *b4 = make_button(row, 0x334155, exit_cb, &exit_label);
    lv_obj_set_flex_grow(b4, 1);
    lv_label_set_text(exit_label, "Exit");

    lv_obj_t *sq = lv_obj_create(scr);
    lv_obj_remove_style_all(sq);
    lv_obj_set_size(sq, 26, 26);
    lv_obj_set_style_bg_opa(sq, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(sq, lv_color_hex(0x1D4ED8), 0);
    lv_obj_set_y(sq, BOARD_LCD_V_RES - 34);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, sq);
    lv_anim_set_exec_cb(&a, sweep_anim_cb);
    lv_anim_set_values(&a, 20, BOARD_LCD_H_RES - 50);
    lv_anim_set_duration(&a, 4000);
    lv_anim_set_playback_duration(&a, 4000);
    lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&a);

    stats_timer_cb(NULL);
    lv_timer_create(stats_timer_cb, 500, NULL);
}

void bringup_ui_show(void (*on_exit)(void))
{
    s_on_exit = on_exit;
    if (!s_scr) build();
    lv_screen_load(s_scr);
}
