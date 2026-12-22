#include "ui.h"
#include "ui_fonts.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/* ---- Teal spec (design canvas, Dec 8) ---- */
#define C_BG        0x0B0F14
#define C_TILE      0x161B22
#define C_TILE_LINE 0x262D36
#define C_STRIP     0x1F2630
#define C_RING      0x3B4552
#define C_LABEL     0x94A3B8
#define C_VALUE     0xF8FAFC
#define C_SUB       0xCBD5E1
#define C_VFR       0x15803D
#define C_MVFR      0x1D4ED8
#define C_IFR       0xB91C1C
#define C_LIFR      0xA21CAF
#define C_UNKNOWN   0x3F4651
#define C_STALE_BG  0x3F4651
#define C_STALE     0xFBBF24
#define C_BUTTON    0x1D4ED8

#define SCR_W 800
#define SCR_H 480
#define BODY_H 424
#define LEFT_W 264
#define STRIP_H 56
#define TILE_W 160
#define TILE_H 190
#define TILE_GAP 12
#define TILE_PAD 16

static ui_callbacks_t s_cb;

/* ------------------------------------------------------------------ helpers */

static lv_obj_t *make_screen(void)
{
    lv_obj_t *s = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(s, lv_color_hex(C_BG), 0);
    lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(s, lv_color_hex(C_VALUE), 0);
    lv_obj_set_style_text_font(s, &font_inter_400_15, 0);
    lv_obj_remove_flag(s, LV_OBJ_FLAG_SCROLLABLE);
    return s;
}

static lv_obj_t *box(lv_obj_t *parent)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE); /* taps fall through to the screen */
    return o;
}

static lv_obj_t *label(lv_obj_t *parent, const lv_font_t *font, uint32_t color)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    lv_label_set_text(l, "");
    return l;
}

static lv_obj_t *spacer(lv_obj_t *parent)
{
    lv_obj_t *s = box(parent);
    lv_obj_set_width(s, 1);
    lv_obj_set_flex_grow(s, 1);
    return s;
}

static void set_text(lv_obj_t *l, const char *t)
{
    /* Avoid needless redraws when nothing changed (the screen updates every minute). */
    const char *cur = lv_label_get_text(l);
    if (!cur || strcmp(cur, t) != 0) lv_label_set_text(l, t);
}

static uint32_t cat_color(flight_cat_t c)
{
    switch (c) {
    case FLT_CAT_VFR: return C_VFR;
    case FLT_CAT_MVFR: return C_MVFR;
    case FLT_CAT_IFR: return C_IFR;
    case FLT_CAT_LIFR: return C_LIFR;
    default: return C_UNKNOWN;
    }
}

static void clicked_open_setup(lv_event_t *e)
{
    (void)e;
    if (s_cb.on_open_setup) s_cb.on_open_setup();
}

static void clicked_cancel_setup(lv_event_t *e)
{
    (void)e;
    if (s_cb.on_cancel_setup) s_cb.on_cancel_setup();
}

static void clicked_screen(lv_event_t *e)
{
    (void)e;
    if (s_cb.on_tap) s_cb.on_tap();
}

/* ------------------------------------------------------------------ pager */

typedef struct {
    lv_obj_t *row, *dots[UI_MAX_PAGES];
} pager_t;

static void pager_build(lv_obj_t *parent, pager_t *p)
{
    p->row = box(parent);
    lv_obj_set_size(p->row, LV_SIZE_CONTENT, 24);
    lv_obj_set_flex_flow(p->row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(p->row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(p->row, 8, 0);
    for (int i = 0; i < UI_MAX_PAGES; i++) {
        p->dots[i] = box(p->row);
        lv_obj_set_size(p->dots[i], 8, 8);
        lv_obj_set_style_radius(p->dots[i], 4, 0);
        lv_obj_set_style_bg_opa(p->dots[i], LV_OPA_COVER, 0);
    }
}

static void pager_set(pager_t *p, ui_pager_t pg)
{
    if (!p->row) return;
    if (pg.pages <= 1) {
        lv_obj_add_flag(p->row, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_remove_flag(p->row, LV_OBJ_FLAG_HIDDEN);
    for (int i = 0; i < UI_MAX_PAGES; i++) {
        if (i >= pg.pages) {
            lv_obj_add_flag(p->dots[i], LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        lv_obj_remove_flag(p->dots[i], LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_bg_color(p->dots[i], lv_color_hex(i == pg.page ? C_VALUE : C_RING), 0);
    }
}

static void clicked_hw_test(lv_event_t *e)
{
    (void)e;
    if (s_cb.on_hw_test) s_cb.on_hw_test();
}

static lv_obj_t *button(lv_obj_t *parent, const char *text, bool filled, int h, lv_event_cb_t cb)
{
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_set_height(b, h);
    lv_obj_set_width(b, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_hor(b, filled ? 32 : 24, 0);
    lv_obj_set_style_radius(b, 12, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    if (filled) {
        lv_obj_set_style_bg_color(b, lv_color_hex(C_BUTTON), 0);
    } else {
        lv_obj_set_style_bg_opa(b, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(b, 1, 0);
        lv_obj_set_style_border_color(b, lv_color_hex(C_RING), 0);
    }
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *l = label(b, &font_inter_600_18, C_VALUE);
    lv_label_set_text(l, text);
    lv_obj_center(l);
    return b;
}

/* -------------------------------------------------------------- wind compass */

typedef struct {
    bool arrow;
    int deg;
} compass_state_t;

static compass_state_t s_compass;

static void rot(float cx, float cy, float x, float y, float s, float c, lv_point_precise_t *out)
{
    out->x = (lv_value_precise_t)(cx + (x - cx) * c - (y - cy) * s);
    out->y = (lv_value_precise_t)(cy + (x - cx) * s + (y - cy) * c);
}

/* 64x64 dial: ring, N marker, and an arrow pointing the way the wind blows
 * (rotation = direction it comes from, as in the mockup). */
static void compass_draw(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(obj, &a);
    const float cx = a.x1 + 32, cy = a.y1 + 32;

    lv_draw_arc_dsc_t ring;
    lv_draw_arc_dsc_init(&ring);
    ring.color = lv_color_hex(C_RING);
    ring.width = 2;
    ring.center.x = (int32_t)cx;
    ring.center.y = (int32_t)cy;
    ring.radius = 27;
    ring.start_angle = 0;
    ring.end_angle = 360;
    lv_draw_arc(layer, &ring);

    if (!s_compass.arrow) return;
    float r = s_compass.deg * 3.14159265f / 180.0f, s = sinf(r), c = cosf(r);

    lv_draw_line_dsc_t ln;
    lv_draw_line_dsc_init(&ln);
    ln.color = lv_color_hex(C_VALUE);
    ln.width = 3;
    ln.round_start = ln.round_end = 1;
    rot(cx, cy, cx, a.y1 + 18, s, c, &ln.p1); /* short tail keeps the N clear */
    rot(cx, cy, cx, a.y1 + 40, s, c, &ln.p2);
    lv_draw_line(layer, &ln);

    lv_draw_triangle_dsc_t tri;
    lv_draw_triangle_dsc_init(&tri);
    tri.color = lv_color_hex(C_VALUE);
    rot(cx, cy, a.x1 + 24, a.y1 + 34, s, c, &tri.p[0]);
    rot(cx, cy, cx, a.y1 + 47, s, c, &tri.p[1]);
    rot(cx, cy, a.x1 + 40, a.y1 + 34, s, c, &tri.p[2]);
    lv_draw_triangle(layer, &tri);
}

/* ---------------------------------------------------------------- main screen */

typedef struct {
    lv_obj_t *box, *label, *value, *sub;
} tile_t;

enum { T_WIND, T_VIS, T_CEIL, T_TEMP, T_ALT, T_AGE, T_COUNT };

static struct {
    lv_obj_t *scr;
    lv_obj_t *left, *icao, *name, *source, *last_known, *cat, *cat_sub, *greeting, *time, *date;
    tile_t tiles[T_COUNT];
    lv_obj_t *compass;
    lv_obj_t *raw, *wifi;
    pager_t pager;
} M;

static void build_tile(int idx, const char *title)
{
    tile_t *t = &M.tiles[idx];
    int col = idx % 3, row = idx / 3;
    t->box = box(M.scr);
    lv_obj_set_pos(t->box, LEFT_W + TILE_PAD + col * (TILE_W + TILE_GAP), TILE_PAD + row * (TILE_H + TILE_GAP));
    lv_obj_set_size(t->box, TILE_W, TILE_H);
    lv_obj_set_style_bg_color(t->box, lv_color_hex(C_TILE), 0);
    lv_obj_set_style_bg_opa(t->box, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(t->box, lv_color_hex(C_TILE_LINE), 0);
    lv_obj_set_style_border_width(t->box, 1, 0);
    lv_obj_set_style_radius(t->box, 12, 0);
    lv_obj_set_style_pad_all(t->box, 16, 0);
    lv_obj_set_flex_flow(t->box, LV_FLEX_FLOW_COLUMN);

    t->label = label(t->box, &font_inter_600_13, C_LABEL);
    lv_obj_set_style_text_letter_space(t->label, 1, 0);
    lv_label_set_text(t->label, title);
    spacer(t->box);
    t->value = label(t->box, &font_inter_700_40, C_VALUE);
    lv_label_set_long_mode(t->value, LV_LABEL_LONG_CLIP);
    lv_obj_set_width(t->value, LV_PCT(100));
    t->sub = label(t->box, &font_inter_400_15, C_SUB);
    lv_obj_set_size(t->sub, LV_PCT(100), 40); /* always two lines, so values line up */
    lv_label_set_long_mode(t->sub, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_line_space(t->sub, 2, 0);
    lv_obj_set_style_margin_top(t->sub, 4, 0);
}

static void build_main(void)
{
    M.scr = make_screen();
    lv_obj_add_event_cb(M.scr, clicked_screen, LV_EVENT_CLICKED, NULL);

    /* Left category block */
    M.left = box(M.scr);
    lv_obj_set_size(M.left, LEFT_W, BODY_H);
    lv_obj_set_style_bg_opa(M.left, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(M.left, 24, 0);
    lv_obj_set_flex_flow(M.left, LV_FLEX_FLOW_COLUMN);

    M.icao = label(M.left, &font_inter_700_36, 0xFFFFFF);
    M.name = label(M.left, &font_inter_400_15, 0xFFFFFF);
    lv_obj_set_width(M.name, LV_PCT(100));
    lv_label_set_long_mode(M.name, LV_LABEL_LONG_DOT);
    lv_obj_set_style_max_height(M.name, 40, 0);
    lv_obj_set_style_margin_top(M.name, 4, 0);
    M.source = label(M.left, &font_inter_400_14, 0xFFFFFF);
    lv_obj_set_style_text_opa(M.source, LV_OPA_80, 0);
    lv_obj_set_width(M.source, LV_PCT(100));
    lv_obj_set_style_margin_top(M.source, 6, 0);
    spacer(M.left);
    M.last_known = label(M.left, &font_inter_600_13, C_STALE);
    lv_obj_set_style_text_letter_space(M.last_known, 1, 0);
    lv_label_set_text(M.last_known, "LAST KNOWN");
    lv_obj_set_style_margin_bottom(M.last_known, 4, 0);
    M.cat = label(M.left, &font_inter_700_72, 0xFFFFFF);
    lv_obj_set_style_text_letter_space(M.cat, -1, 0);
    M.cat_sub = label(M.left, &font_inter_400_15, 0xFFFFFF);
    lv_obj_set_width(M.cat_sub, LV_PCT(100));
    M.greeting = label(M.left, &font_inter_400_15, 0xFFFFFF);
    lv_obj_set_width(M.greeting, LV_PCT(100));
    lv_obj_set_style_text_opa(M.greeting, LV_OPA_80, 0);
    lv_obj_set_style_margin_top(M.greeting, 16, 0);
    lv_label_set_long_mode(M.greeting, LV_LABEL_LONG_DOT);
    lv_obj_set_style_max_height(M.greeting, 40, 0);
    spacer(M.left);
    M.time = label(M.left, &font_inter_600_28, 0xFFFFFF);
    M.date = label(M.left, &font_inter_400_14, 0xFFFFFF);

    /* Tiles */
    static const char *titles[T_COUNT] = { "WIND", "VISIBILITY", "CEILING", "TEMP", "ALTIMETER", "REPORT AGE" };
    for (int i = 0; i < T_COUNT; i++) build_tile(i, titles[i]);

    M.compass = box(M.tiles[T_WIND].box);
    lv_obj_add_flag(M.compass, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_size(M.compass, 64, 64);
    lv_obj_align(M.compass, LV_ALIGN_TOP_RIGHT, 4, -4);
    lv_obj_add_event_cb(M.compass, compass_draw, LV_EVENT_DRAW_MAIN, NULL);
    lv_obj_t *n = label(M.compass, &font_inter_600_13, C_LABEL);
    lv_label_set_text(n, "N");
    lv_obj_align(n, LV_ALIGN_TOP_MID, 0, 9);

    /* Bottom strip */
    lv_obj_t *strip = box(M.scr);
    lv_obj_set_pos(strip, 0, BODY_H);
    lv_obj_set_size(strip, SCR_W, STRIP_H);
    lv_obj_set_style_border_side(strip, LV_BORDER_SIDE_TOP, 0);
    lv_obj_set_style_border_width(strip, 1, 0);
    lv_obj_set_style_border_color(strip, lv_color_hex(C_STRIP), 0);
    lv_obj_set_style_pad_left(strip, 24, 0);
    lv_obj_set_style_pad_right(strip, 8, 0);
    lv_obj_set_style_pad_column(strip, 16, 0);
    lv_obj_set_flex_flow(strip, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(strip, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    M.raw = label(strip, &font_mono_400_14, C_LABEL);
    lv_label_set_long_mode(M.raw, LV_LABEL_LONG_DOT);
    lv_obj_set_flex_grow(M.raw, 1);
    lv_obj_set_height(M.raw, 20);

    pager_build(strip, &M.pager);
    lv_obj_add_flag(M.pager.row, LV_OBJ_FLAG_HIDDEN);

    M.wifi = label(strip, &lv_font_montserrat_20, C_LABEL);
    lv_label_set_text(M.wifi, LV_SYMBOL_WIFI);

    lv_obj_t *gear = lv_button_create(strip);
    lv_obj_remove_style_all(gear);
    lv_obj_set_size(gear, 44, 44);
    lv_obj_set_style_radius(gear, 10, 0);
    lv_obj_set_style_bg_color(gear, lv_color_hex(C_TILE), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(gear, LV_OPA_COVER, LV_STATE_PRESSED);
    lv_obj_add_event_cb(gear, clicked_open_setup, LV_EVENT_CLICKED, NULL);
    /* Generous touch area: the whole bottom-right corner counts. */
    lv_obj_set_ext_click_area(gear, 8);
    lv_obj_t *gl = label(gear, &lv_font_montserrat_20, C_SUB);
    lv_label_set_text(gl, LV_SYMBOL_SETTINGS);
    lv_obj_center(gl);
}

static void set_tile(int idx, const char *value, const char *sub, uint32_t accent, bool accent_border)
{
    tile_t *t = &M.tiles[idx];
    /* Long values ("25,000") drop to a smaller size instead of clipping. */
    const int avail = TILE_W - 2 * 16 - 2;
    const lv_font_t *font = &font_inter_700_40;
    lv_point_t sz;
    lv_text_get_size(&sz, value, font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    if (sz.x > avail) font = &font_inter_700_32;
    lv_obj_set_style_text_font(t->value, font, 0);
    set_text(t->value, value);
    set_text(t->sub, sub);
    lv_obj_set_style_text_color(t->value, lv_color_hex(accent), 0);
    lv_obj_set_style_border_color(t->box, lv_color_hex(accent_border ? accent : C_TILE_LINE), 0);
}

void ui_show_main(const metar_view_t *v, bool wifi_ok)
{
    if (!M.scr) build_main();

    lv_obj_set_style_bg_color(M.left, lv_color_hex(v->stale ? C_STALE_BG : cat_color(v->cat)), 0);
    set_text(M.icao, v->icao);
    set_text(M.name, v->name);
    set_text(M.source, v->source);
    if (v->source[0]) lv_obj_remove_flag(M.source, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(M.source, LV_OBJ_FLAG_HIDDEN);
    if (v->stale) lv_obj_remove_flag(M.last_known, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(M.last_known, LV_OBJ_FLAG_HIDDEN);
    set_text(M.cat, v->cat_code);
    set_text(M.cat_sub, v->cat_sub);
    set_text(M.greeting, v->greeting);
    if (v->greeting[0]) lv_obj_remove_flag(M.greeting, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(M.greeting, LV_OBJ_FLAG_HIDDEN);
    set_text(M.time, v->time);
    set_text(M.date, v->date);

    set_tile(T_WIND, v->wind, v->wind_sub, C_VALUE, false);
    set_tile(T_VIS, v->vis, v->vis_sub, C_VALUE, false);
    set_tile(T_CEIL, v->ceil, v->ceil_sub, C_VALUE, false);
    set_tile(T_TEMP, v->temp, v->temp_sub, C_VALUE, false);
    set_tile(T_ALT, v->alt, v->alt_sub, C_VALUE, false);
    set_tile(T_AGE, v->age, v->age_sub, v->stale ? C_STALE : C_VALUE, v->stale);

    if (s_compass.arrow != v->wind_arrow || s_compass.deg != v->wind_dir_deg) {
        s_compass.arrow = v->wind_arrow;
        s_compass.deg = v->wind_dir_deg;
        lv_obj_invalidate(M.compass);
    }

    set_text(M.raw, v->raw);
    lv_obj_set_style_text_color(M.wifi, lv_color_hex(wifi_ok ? C_LABEL : C_STALE), 0);

    if (lv_screen_active() != M.scr) lv_screen_load(M.scr);
}

void ui_main_set_pager(ui_pager_t pg)
{
    if (!M.scr) build_main();
    pager_set(&M.pager, pg);
}

/* ------------------------------------------------- forecast and daylight screens */

typedef struct {
    lv_obj_t *scr, *title, *sub, *right, *clock, *date;
    pager_t pager;
} frame_t;

/* Bottom strip: clock, date, dots, gear. */
static void strip_build(frame_t *f)
{
    lv_obj_t *strip = box(f->scr);
    lv_obj_set_pos(strip, 0, BODY_H);
    lv_obj_set_size(strip, SCR_W, STRIP_H);
    lv_obj_set_style_border_side(strip, LV_BORDER_SIDE_TOP, 0);
    lv_obj_set_style_border_width(strip, 1, 0);
    lv_obj_set_style_border_color(strip, lv_color_hex(C_STRIP), 0);
    lv_obj_set_style_pad_left(strip, 24, 0);
    lv_obj_set_style_pad_right(strip, 8, 0);
    lv_obj_set_style_pad_column(strip, 16, 0);
    lv_obj_set_flex_flow(strip, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(strip, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    f->clock = label(strip, &font_inter_600_18, C_VALUE);
    f->date = label(strip, &font_inter_400_14, C_LABEL);
    lv_obj_set_height(spacer(strip), 1);
    pager_build(strip, &f->pager);
    lv_obj_set_height(spacer(strip), 1);

    lv_obj_t *gear = lv_button_create(strip);
    lv_obj_remove_style_all(gear);
    lv_obj_set_size(gear, 44, 44);
    lv_obj_set_style_radius(gear, 10, 0);
    lv_obj_set_style_bg_color(gear, lv_color_hex(C_TILE), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(gear, LV_OPA_COVER, LV_STATE_PRESSED);
    lv_obj_add_event_cb(gear, clicked_open_setup, LV_EVENT_CLICKED, NULL);
    lv_obj_set_ext_click_area(gear, 8);
    lv_obj_t *gl = label(gear, &lv_font_montserrat_20, C_SUB);
    lv_label_set_text(gl, LV_SYMBOL_SETTINGS);
    lv_obj_center(gl);
}

/* Header (title, subtitle, right note) and bottom strip (clock, date, dots, gear). */
static void frame_build(frame_t *f, const char *title)
{
    f->scr = make_screen();
    lv_obj_add_event_cb(f->scr, clicked_screen, LV_EVENT_CLICKED, NULL);

    lv_obj_t *head = box(f->scr);
    lv_obj_set_pos(head, 0, 0);
    lv_obj_set_size(head, SCR_W, 72);
    lv_obj_set_style_pad_hor(head, 24, 0);
    lv_obj_set_style_pad_top(head, 20, 0);
    lv_obj_set_style_pad_column(head, 14, 0);
    lv_obj_set_flex_flow(head, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(head, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_START);
    f->title = label(head, &font_inter_600_28, C_VALUE);
    lv_label_set_text(f->title, title);
    f->sub = label(head, &font_inter_400_18, C_SUB);
    lv_obj_set_style_pad_bottom(f->sub, 3, 0);
    lv_obj_set_height(spacer(head), 1);
    f->right = label(head, &font_inter_400_15, C_LABEL);
    lv_obj_set_style_pad_bottom(f->right, 4, 0);
    strip_build(f);
}

static void frame_set(frame_t *f, const char *sub, const char *right, const char *clock,
                      const char *date, ui_pager_t pg)
{
    set_text(f->sub, sub ? sub : "");
    set_text(f->right, right ? right : "");
    set_text(f->clock, clock ? clock : "");
    set_text(f->date, date ? date : "");
    pager_set(&f->pager, pg);
}

/* Forecast table: columns at these x offsets inside the 24 px margins. */
#define TC_TIME 0
#define TC_CAT  156
#define TC_WIND 248
#define TC_VIS  398
#define TC_SKY  530
#define T_ROW_H 74
#define T_ROW_NOTE_H 100

typedef struct {
    lv_obj_t *box, *from, *to, *chip, *chip_l, *wind, *wind_sub, *vis, *vis_sub, *sky, *sky_sub, *note;
} taf_row_ui_t;

static struct {
    frame_t f;
    taf_row_ui_t rows[TAF_ROWS];
} TF;

static lv_obj_t *cell(lv_obj_t *parent, int x, int y, int w, const lv_font_t *font, uint32_t color)
{
    lv_obj_t *l = label(parent, font, color);
    lv_obj_set_pos(l, x, y);
    lv_obj_set_width(l, w);
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    return l;
}

static void build_taf(void)
{
    frame_build(&TF.f, "Forecast");
    lv_obj_t *table = box(TF.f.scr);
    lv_obj_set_pos(table, 24, 72);
    lv_obj_set_size(table, SCR_W - 48, BODY_H - 72);
    lv_obj_set_flex_flow(table, LV_FLEX_FLOW_COLUMN);

    lv_obj_t *head = box(table);
    lv_obj_set_size(head, LV_PCT(100), 28);
    lv_obj_set_style_border_side(head, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_width(head, 1, 0);
    lv_obj_set_style_border_color(head, lv_color_hex(C_TILE_LINE), 0);
    static const struct { int x; const char *t; } cols[] = {
        { TC_TIME, "LOCAL TIME" }, { TC_CAT, "RULES" }, { TC_WIND, "WIND" }, { TC_VIS, "VISIBILITY" }, { TC_SKY, "CLOUDS" },
    };
    for (size_t i = 0; i < sizeof cols / sizeof cols[0]; i++) {
        lv_obj_t *l = label(head, &font_inter_600_13, C_LABEL);
        lv_obj_set_style_text_letter_space(l, 1, 0);
        lv_label_set_text(l, cols[i].t);
        lv_obj_set_pos(l, cols[i].x, 6);
    }

    for (int i = 0; i < TAF_ROWS; i++) {
        taf_row_ui_t *r = &TF.rows[i];
        r->box = box(table);
        lv_obj_set_size(r->box, LV_PCT(100), T_ROW_H);
        lv_obj_set_style_border_side(r->box, LV_BORDER_SIDE_BOTTOM, 0);
        lv_obj_set_style_border_width(r->box, 1, 0);
        lv_obj_set_style_border_color(r->box, lv_color_hex(C_STRIP), 0);
        r->from = cell(r->box, TC_TIME, 0, 150, &font_inter_700_20, C_VALUE);
        r->to = cell(r->box, TC_TIME, 0, 150, &font_inter_400_14, C_LABEL);
        r->chip = box(r->box);
        lv_obj_set_size(r->chip, 72, 28);
        lv_obj_set_style_radius(r->chip, 8, 0);
        lv_obj_set_style_bg_opa(r->chip, LV_OPA_COVER, 0);
        r->chip_l = label(r->chip, &font_inter_600_18, 0xFFFFFF);
        lv_obj_center(r->chip_l);
        r->wind = cell(r->box, TC_WIND, 0, 146, &font_inter_700_20, C_VALUE);
        r->wind_sub = cell(r->box, TC_WIND, 0, 146, &font_inter_400_14, C_SUB);
        r->vis = cell(r->box, TC_VIS, 0, 128, &font_inter_700_20, C_VALUE);
        r->vis_sub = cell(r->box, TC_VIS, 0, 128, &font_inter_400_14, C_SUB);
        r->sky = cell(r->box, TC_SKY, 0, SCR_W - 48 - TC_SKY, &font_inter_700_20, C_VALUE);
        r->sky_sub = cell(r->box, TC_SKY, 0, SCR_W - 48 - TC_SKY, &font_inter_400_14, C_SUB);
        r->note = cell(r->box, TC_CAT, 0, SCR_W - 48 - TC_CAT, &font_inter_400_14, C_STALE);
    }
}

void ui_show_taf(const taf_view_t *v, const char *source, const char *clock, const char *date,
                 ui_pager_t pg)
{
    if (!TF.f.scr) build_taf();
    frame_set(&TF.f, source, v->issued, clock, date, pg);
    for (int i = 0; i < TAF_ROWS; i++) {
        taf_row_ui_t *r = &TF.rows[i];
        if (i >= v->n) {
            lv_obj_add_flag(r->box, LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        const taf_row_t *d = &v->rows[i];
        lv_obj_remove_flag(r->box, LV_OBJ_FLAG_HIDDEN);
        bool note = d->note[0] != 0;
        int h = note ? T_ROW_NOTE_H : T_ROW_H;
        int top = (h - (note ? 68 : 44)) / 2;
        lv_obj_set_height(r->box, h);
        lv_obj_set_y(r->from, top);
        lv_obj_set_y(r->to, top + 26);
        lv_obj_set_pos(r->chip, TC_CAT, top + 8);
        lv_obj_set_y(r->wind, top);
        lv_obj_set_y(r->wind_sub, top + 26);
        lv_obj_set_y(r->vis, top);
        lv_obj_set_y(r->vis_sub, top + 26);
        lv_obj_set_y(r->sky, top);
        lv_obj_set_y(r->sky_sub, top + 26);
        lv_obj_set_y(r->note, top + 50);
        set_text(r->from, d->from);
        set_text(r->to, d->to);
        lv_obj_set_style_bg_color(r->chip, lv_color_hex(cat_color(d->cat)), 0);
        set_text(r->chip_l, d->cat_code ? d->cat_code : "---");
        set_text(r->wind, d->wind);
        set_text(r->wind_sub, d->wind_sub);
        set_text(r->vis, d->vis);
        set_text(r->vis_sub, d->vis_sub);
        set_text(r->sky, d->sky);
        set_text(r->sky_sub, d->sky_sub);
        set_text(r->note, d->note);
        if (note) lv_obj_remove_flag(r->note, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(r->note, LV_OBJ_FLAG_HIDDEN);
    }
    if (lv_screen_active() != TF.f.scr) lv_screen_load(TF.f.scr);
}

/* Daylight: arc 752x150 at y 72, four tiles below. */
#define ARC_W 752
#define ARC_H 150
#define ARC_BASE 128
#define ARC_X0 156
#define ARC_X1 596
#define ARC_CTRL_Y (-20)
#define ARC_TWI 23

static struct {
    frame_t f;
    lv_obj_t *arc;
    tile_t tiles[4];
    sun_view_t v;
} SN;

static void arc_point(float t, float ox, float oy, float *x, float *y)
{
    float u = 1 - t;
    *x = ox + u * u * ARC_X0 + 2 * u * t * ((ARC_X0 + ARC_X1) / 2.0f) + t * t * ARC_X1;
    *y = oy + u * u * ARC_BASE + 2 * u * t * ARC_CTRL_Y + t * t * ARC_BASE;
}

static void draw_text(lv_layer_t *layer, const char *txt, int cx, int y, uint32_t color, const lv_font_t *font)
{
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    d.color = lv_color_hex(color);
    d.font = font;
    d.text = txt;
    d.align = LV_TEXT_ALIGN_CENTER;
    lv_area_t a = { cx - 60, y, cx + 60, y + 18 };
    lv_draw_label(layer, &d, &a);
}

static void sun_arc_draw(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(obj, &a);
    const float ox = a.x1, oy = a.y1;
    const sun_view_t *v = &SN.v;

    lv_draw_line_dsc_t ln;
    lv_draw_line_dsc_init(&ln);
    ln.color = lv_color_hex(C_RING);
    ln.width = 2;
    ln.p1.x = ox; ln.p1.y = oy + ARC_BASE;
    ln.p2.x = ox + ARC_W; ln.p2.y = oy + ARC_BASE;
    lv_draw_line(layer, &ln);

    /* Civil twilight on either side of the day */
    ln.color = lv_color_hex(0x92400E);
    ln.width = 6;
    ln.round_start = ln.round_end = 1;
    ln.p1.x = ox + ARC_X0 - ARC_TWI; ln.p2.x = ox + ARC_X0;
    lv_draw_line(layer, &ln);
    ln.p1.x = ox + ARC_X1; ln.p2.x = ox + ARC_X1 + ARC_TWI;
    lv_draw_line(layer, &ln);

    ln.color = lv_color_hex(v->day ? C_STALE : C_RING);
    ln.width = 4;
    const int seg = 32;
    for (int i = 0; i < seg; i++) {
        float x0, y0, x1, y1;
        arc_point((float)i / seg, ox, oy, &x0, &y0);
        arc_point((float)(i + 1) / seg, ox, oy, &x1, &y1);
        ln.p1.x = x0; ln.p1.y = y0;
        ln.p2.x = x1; ln.p2.y = y1;
        lv_draw_line(layer, &ln);
    }

    draw_text(layer, v->rise_label, (int)ox + ARC_X0, (int)oy + ARC_BASE + 4, C_LABEL, &font_inter_400_14);
    draw_text(layer, v->set_label, (int)ox + ARC_X1, (int)oy + ARC_BASE + 4, C_LABEL, &font_inter_400_14);

    if (v->day) {
        float sx, sy;
        arc_point(v->sun_pos, ox, oy, &sx, &sy);
        lv_draw_rect_dsc_t r;
        lv_draw_rect_dsc_init(&r);
        r.bg_color = lv_color_hex(C_STALE);
        r.bg_opa = LV_OPA_COVER;
        r.radius = LV_RADIUS_CIRCLE;
        lv_area_t c = { (int)sx - 14, (int)sy - 14, (int)sx + 14, (int)sy + 14 };
        lv_draw_rect(layer, &r, &c);
        draw_text(layer, v->now_label, (int)sx, (int)sy - 38, C_VALUE, &font_inter_600_13);
    }
}

static void build_sun(void)
{
    frame_build(&SN.f, "Daylight");
    SN.arc = box(SN.f.scr);
    lv_obj_set_pos(SN.arc, 24, 72);
    lv_obj_set_size(SN.arc, ARC_W, ARC_H);
    lv_obj_add_event_cb(SN.arc, sun_arc_draw, LV_EVENT_DRAW_MAIN, NULL);

    static const char *titles[4] = { "FIRST LIGHT", "SUNRISE", "SUNSET", "LAST LIGHT" };
    const int tw = (SCR_W - 2 * TILE_PAD - 3 * TILE_GAP) / 4;
    for (int i = 0; i < 4; i++) {
        tile_t *t = &SN.tiles[i];
        t->box = box(SN.f.scr);
        lv_obj_set_pos(t->box, TILE_PAD + i * (tw + TILE_GAP), 72 + ARC_H + TILE_PAD);
        lv_obj_set_size(t->box, tw, BODY_H - 72 - ARC_H - 2 * TILE_PAD);
        lv_obj_set_style_bg_color(t->box, lv_color_hex(C_TILE), 0);
        lv_obj_set_style_bg_opa(t->box, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(t->box, 1, 0);
        lv_obj_set_style_radius(t->box, 12, 0);
        lv_obj_set_style_pad_all(t->box, 16, 0);
        lv_obj_set_flex_flow(t->box, LV_FLEX_FLOW_COLUMN);
        t->label = label(t->box, &font_inter_600_13, C_LABEL);
        lv_obj_set_style_text_letter_space(t->label, 1, 0);
        lv_label_set_text(t->label, titles[i]);
        spacer(t->box);
        t->value = label(t->box, &font_inter_700_36, C_VALUE);
        t->sub = label(t->box, &font_inter_400_15, C_SUB);
        lv_obj_set_size(t->sub, LV_PCT(100), 40);
        lv_label_set_long_mode(t->sub, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_line_space(t->sub, 2, 0);
        lv_obj_set_style_margin_top(t->sub, 4, 0);
    }
}

void ui_show_sun(const sun_view_t *v, const char *place, const char *clock, const char *date,
                 ui_pager_t pg)
{
    if (!SN.f.scr) build_sun();
    SN.v = *v;
    frame_set(&SN.f, place, v->daylight, clock, date, pg);
    for (int i = 0; i < 4; i++) {
        tile_t *t = &SN.tiles[i];
        set_text(t->value, v->value[i]);
        set_text(t->sub, v->sub[i]);
        lv_obj_set_style_border_color(t->box, lv_color_hex(i == v->highlight ? C_STALE : C_TILE_LINE), 0);
    }
    lv_obj_invalidate(SN.arc);
    if (lv_screen_active() != SN.f.scr) lv_screen_load(SN.f.scr);
}

/* ---------------------------------------------------------------- quote screen */

extern const lv_image_dsc_t quote_img; /* quote_img.c, from tools/gen_quote_art.py */

#define Q_ART_W 320
#define Q_PAD   32

static struct {
    frame_t f;
    lv_obj_t *text, *by;
} Q;

static void build_quote(void)
{
    Q.f.scr = make_screen();
    lv_obj_add_event_cb(Q.f.scr, clicked_screen, LV_EVENT_CLICKED, NULL);
    lv_obj_t *img = lv_image_create(Q.f.scr);
    lv_image_set_src(img, &quote_img);
    lv_obj_set_pos(img, 0, 0);
    lv_obj_remove_flag(img, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *col = box(Q.f.scr);
    lv_obj_set_pos(col, Q_ART_W, 0);
    lv_obj_set_size(col, SCR_W - Q_ART_W, BODY_H);
    lv_obj_set_style_pad_all(col, Q_PAD, 0);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_t *who = label(col, &font_inter_600_13, C_LABEL);
    lv_obj_set_style_text_letter_space(who, 1, 0);
    lv_label_set_text(who, "WORDS FROM YOUR CO-PILOT");
    spacer(col);
    Q.text = label(col, &font_inter_700_36, C_VALUE);
    lv_obj_set_width(Q.text, LV_PCT(100));
    lv_obj_set_style_text_line_space(Q.text, 4, 0);
    Q.by = label(col, &font_inter_400_18, 0xFDE68A);
    lv_obj_set_width(Q.by, LV_PCT(100));
    lv_obj_set_style_margin_top(Q.by, 20, 0);
    spacer(col);
    strip_build(&Q.f);
}

void ui_show_quote(const quote_t *q, const char *clock, const char *date, ui_pager_t pg)
{
    if (!Q.f.scr) build_quote();
    char text[QUOTE_MAX_LEN + 8];
    snprintf(text, sizeof text, "\xE2\x80\x9C%s\xE2\x80\x9D", q->text);
    /* Long quotes drop a size so they never run into the edges. */
    const lv_font_t *font = &font_inter_700_36;
    lv_point_t sz;
    lv_text_get_size(&sz, text, font, 0, 4, SCR_W - Q_ART_W - 2 * Q_PAD, LV_TEXT_FLAG_NONE);
    if (sz.y > 230) font = &font_inter_600_28;
    lv_obj_set_style_text_font(Q.text, font, 0);
    set_text(Q.text, text);
    set_text(Q.by, q->by);
    if (q->by[0]) lv_obj_remove_flag(Q.by, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(Q.by, LV_OBJ_FLAG_HIDDEN);
    set_text(Q.f.clock, clock);
    set_text(Q.f.date, date);
    pager_set(&Q.f.pager, pg);
    if (lv_screen_active() != Q.f.scr) lv_screen_load(Q.f.scr);
}

/* ------------------------------------------------------------ no Wi-Fi screen */

static struct {
    lv_obj_t *scr, *icao, *time, *body;
} W;

static void build_no_wifi(void)
{
    W.scr = make_screen();

    lv_obj_t *bar = box(W.scr);
    lv_obj_set_size(bar, SCR_W, STRIP_H);
    lv_obj_set_style_pad_hor(bar, 24, 0);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_border_color(bar, lv_color_hex(C_STRIP), 0);
    W.icao = label(bar, &font_inter_700_20, C_VALUE);
    lv_obj_align(W.icao, LV_ALIGN_LEFT_MID, 0, 0);
    W.time = label(bar, &font_inter_700_20, C_VALUE);
    lv_obj_align(W.time, LV_ALIGN_RIGHT_MID, 0, 0);

    lv_obj_t *col = box(W.scr);
    lv_obj_set_pos(col, 0, STRIP_H);
    lv_obj_set_size(col, SCR_W, SCR_H - STRIP_H);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(col, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(col, 16, 0);

    lv_obj_t *icon = label(col, &lv_font_montserrat_48, C_STALE);
    lv_label_set_text(icon, LV_SYMBOL_WIFI);
    /* Strike-through to say "no Wi-Fi". */
    static lv_point_precise_t slash[] = { { 2, 2 }, { 58, 46 } };
    lv_obj_t *ln = lv_line_create(icon);
    lv_line_set_points(ln, slash, 2);
    lv_obj_set_style_line_width(ln, 5, 0);
    lv_obj_set_style_line_color(ln, lv_color_hex(C_STALE), 0);
    lv_obj_set_style_line_rounded(ln, true, 0);
    lv_obj_add_flag(ln, LV_OBJ_FLAG_IGNORE_LAYOUT);

    lv_obj_t *title = label(col, &font_inter_700_36, C_VALUE);
    lv_label_set_text(title, "No Wi-Fi connection");

    W.body = label(col, &font_inter_400_18, C_SUB);
    lv_obj_set_width(W.body, 560);
    lv_obj_set_style_text_align(W.body, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_line_space(W.body, 8, 0);

    lv_obj_t *b = button(col, "Set up Wi-Fi", true, 56, clicked_open_setup);
    lv_obj_set_style_margin_top(b, 8, 0);
}

void ui_show_no_wifi(const char *icao, const char *time, const char *ssid, const char *last)
{
    if (!W.scr) build_no_wifi();
    set_text(W.icao, icao);
    set_text(W.time, time);
    char body[200];
    snprintf(body, sizeof body,
             "Can\xE2\x80\x99t reach \xE2\x80\x9C%s\xE2\x80\x9D. Retrying every 30 seconds.%s%s",
             ssid, (last && last[0]) ? " " : "", last ? last : "");
    set_text(W.body, body);
    if (lv_screen_active() != W.scr) lv_screen_load(W.scr);
}

/* -------------------------------------------------------------- setup screen */

static struct {
    lv_obj_t *scr, *qr, *net, *status, *info;
} S;

static void build_setup(void)
{
    S.scr = make_screen();
    lv_obj_set_style_pad_all(S.scr, 32, 0);
    lv_obj_set_flex_flow(S.scr, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(S.scr, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(S.scr, 40, 0);

    lv_obj_t *left = box(S.scr);
    lv_obj_set_size(left, 296, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(left, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(left, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(left, 12, 0);

    lv_obj_t *card = box(left);
    lv_obj_set_size(card, 272, 272);
    lv_obj_set_style_bg_color(card, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(card, 12, 0);
    S.qr = lv_qrcode_create(card);
    lv_qrcode_set_size(S.qr, 248);
    lv_qrcode_set_dark_color(S.qr, lv_color_hex(C_BG));
    lv_qrcode_set_light_color(S.qr, lv_color_white());
    lv_obj_center(S.qr);

    lv_obj_t *cap = label(left, &font_inter_400_14, C_LABEL);
    lv_label_set_text(cap, "Scan with your phone camera");

    S.info = label(left, &font_mono_400_14, C_LABEL);
    lv_obj_set_width(S.info, LV_PCT(100));
    lv_obj_set_style_text_align(S.info, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_line_space(S.info, 4, 0);
    lv_obj_set_style_margin_top(S.info, 12, 0);

    lv_obj_t *right = box(S.scr);
    lv_obj_set_flex_grow(right, 1);
    lv_obj_set_height(right, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(right, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(right, 20, 0);

    lv_obj_t *title = label(right, &font_inter_700_32, C_VALUE);
    lv_label_set_text(title, "Set up with your phone");

    static const char *steps[] = {
        "Point your phone camera at the code to join the display\xE2\x80\x99s Wi-Fi.",
        "A setup page opens on its own. If it doesn\xE2\x80\x99t, open the address below.",
        "Pick your home Wi-Fi, enter the password and airport, then tap Save.",
    };
    for (int i = 0; i < 3; i++) {
        lv_obj_t *row = box(right);
        lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_style_pad_column(row, 14, 0);

        lv_obj_t *dot = box(row);
        lv_obj_set_size(dot, 32, 32);
        lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(dot, lv_color_hex(C_BUTTON), 0);
        lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
        lv_obj_t *n = label(dot, &font_inter_600_18, C_VALUE);
        lv_label_set_text_fmt(n, "%d", i + 1);
        lv_obj_center(n);

        lv_obj_t *t = label(row, &font_inter_400_18, C_SUB);
        lv_obj_set_flex_grow(t, 1);
        lv_obj_set_style_text_line_space(t, 6, 0);
        lv_obj_set_style_pad_top(t, 4, 0);
        lv_label_set_text(t, steps[i]);
    }

    S.net = label(right, &font_mono_400_14, C_LABEL);
    lv_obj_set_width(S.net, LV_PCT(100));
    lv_obj_set_style_text_line_space(S.net, 6, 0);

    S.status = label(right, &font_inter_600_18, C_MVFR);
    lv_obj_set_width(S.status, LV_PCT(100));
    lv_obj_add_flag(S.status, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t *btns = box(right);
    lv_obj_set_size(btns, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(btns, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(btns, 12, 0);
    button(btns, "Cancel", false, 48, clicked_cancel_setup);
    button(btns, "Hardware test", false, 48, clicked_hw_test);
}

void ui_setup_info(const char *text)
{
    if (S.scr) set_text(S.info, text ? text : "");
}

void ui_setup_status(const char *text)
{
    if (!S.scr) return;
    if (text && text[0]) {
        set_text(S.status, text);
        lv_obj_remove_flag(S.status, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(S.status, LV_OBJ_FLAG_HIDDEN);
    }
}

void ui_show_setup(const char *qr_payload, const char *ap_ssid, const char *ap_pass, const char *url)
{
    if (!S.scr) build_setup();
    lv_qrcode_update(S.qr, qr_payload, (uint32_t)strlen(qr_payload));
    char net[160];
    snprintf(net, sizeof net, "Network: %s \xC2\xB7 Password: %s\nPage: %s", ap_ssid, ap_pass, url);
    set_text(S.net, net);
    if (lv_screen_active() != S.scr) lv_screen_load(S.scr);
}

/* ------------------------------------------------------------- welcome splash */

extern const lv_image_dsc_t splash_img; /* splash_img.c, from tools/gen_splash.py */

static struct {
    lv_obj_t *scr, *hello, *name, *sub;
} WS;

void ui_show_splash(const char *name)
{
    if (!WS.scr) {
        WS.scr = make_screen();
        lv_obj_add_flag(WS.scr, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(WS.scr, clicked_screen, LV_EVENT_CLICKED, NULL);
        lv_obj_t *img = lv_image_create(WS.scr);
        lv_image_set_src(img, &splash_img);
        lv_obj_set_pos(img, 0, 0);
        lv_obj_remove_flag(img, LV_OBJ_FLAG_CLICKABLE);
        WS.hello = label(WS.scr, &font_inter_600_28, 0xFDE68A);
        lv_obj_set_pos(WS.hello, 48, 56);
        lv_label_set_text(WS.hello, "Welcome aboard,");
        WS.name = label(WS.scr, &font_inter_700_72, C_VALUE);
        lv_obj_set_pos(WS.name, 44, 92);
        WS.sub = label(WS.scr, &font_inter_400_18, C_SUB);
        lv_label_set_text(WS.sub, "Blue skies and tailwinds.");
    }
    char who[48];
    snprintf(who, sizeof who, "Captain %s", name);
    /* The big font has letters only; a long name or an apostrophe drops to 40 pt. */
    const lv_font_t *font = &font_inter_700_72;
    lv_point_t sz;
    lv_text_get_size(&sz, who, font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    if (strchr(who, '\'') || sz.x > SCR_W - 88) font = &font_inter_700_40;
    lv_obj_set_style_text_font(WS.name, font, 0);
    set_text(WS.name, who);
    lv_obj_set_pos(WS.sub, 48, font == &font_inter_700_72 ? 186 : 148);
    if (lv_screen_active() != WS.scr) lv_screen_load(WS.scr);
}

/* ------------------------------------------------------------ message screen */

static struct {
    lv_obj_t *scr, *title, *body;
} G;

void ui_show_message(const char *title, const char *body)
{
    if (!G.scr) {
        G.scr = make_screen();
        lv_obj_set_flex_flow(G.scr, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(G.scr, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(G.scr, 16, 0);
        G.title = label(G.scr, &font_inter_700_36, C_VALUE);
        G.body = label(G.scr, &font_inter_400_18, C_SUB);
        lv_obj_set_width(G.body, 560);
        lv_obj_set_style_text_align(G.body, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_line_space(G.body, 8, 0);
    }
    set_text(G.title, title);
    set_text(G.body, body ? body : "");
    if (lv_screen_active() != G.scr) lv_screen_load(G.scr);
}

void ui_init(const ui_callbacks_t *cb)
{
    if (cb) s_cb = *cb;
}
