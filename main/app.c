#include "app.h"
#include "bringup_ui.h"
#include "net.h"
#include "ota.h"
#include "portal.h"
#include "settings.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "esp_ota_ops.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "metar_json.h"
#include "metar_view.h"
#include "greeting.h"
#include "quotes.h"
#include "sun.h"
#include "taf.h"
#include "ui.h"

static const char *TAG = "app";

#define FETCH_EVERY_S     (5 * 60)
#define RETRY_EVERY_S     60
#define NO_WIFI_AFTER_S   20   /* before the first report */
#define MAX_REPORTS       12
#define HTTP_BUF          (32 * 1024)
#define SETUP_FAIL_MS     15000     /* how long "couldn't open settings" stays up */
#define SETUP_IDLE_S      (15 * 60) /* close setup if the phone never shows up */
#define RESTART_AFTER_MS  8000      /* after saving, so the phone can read the result */
#define OTA_BOOT_DELAY_S  120       /* first update check after start */
#define OTA_HOUR          3         /* daily check, local time, random minute */
#define PROVE_ONLINE_S    (10 * 60) /* an update that can't show weather in this long rolls back */
#define PROVE_GIVE_UP_S   (30 * 60) /* ...unless the network was down: then keep it */
#define SPLASH_S          10        /* welcome picture at power-up; a tap skips it */

static settings_t s_cfg;
static metar_t s_reports[MAX_REPORTS];
static metar_t s_cur;
static bool s_have;
static time_t s_last_try;
static volatile bool s_dirty = true;
static volatile bool s_in_hw_test;
static volatile bool s_in_setup;
static bool s_splash;           /* welcome picture is up; Wi-Fi and weather load behind it */
static volatile bool s_req_setup, s_req_cancel, s_req_hw_test;
static volatile int s_req_next;  /* taps not yet acted on */
static TaskHandle_t s_app_task;

/* Rotating screens: main weather, forecast (if there is one), daylight, quote. */
enum { PAGE_MAIN, PAGE_TAF, PAGE_SUN, PAGE_QUOTE };
#define MAIN_SHOW_S   20
#define EXTRA_SHOW_S  10
#define TAF_EVERY_S   (30 * 60)
#define MAX_TAFS      2
static int s_page = PAGE_MAIN;
static uint32_t s_fetch_ok, s_fetch_fail;
static time_t s_fetch_ok_at;
static time_t s_page_since;
static taf_t *s_tafs;          /* PSRAM */
static int s_n_tafs;
static time_t s_taf_try;
static bool s_marked_valid;
static bool s_pending;          /* first boot after an update, not yet proven */
static uint32_t s_online_s;     /* seconds online this boot, for the rollback rule */
static bool s_boot_ota_done;
static int s_ota_yday = -1;
static int s_ota_minute;
static char *s_http;

/* ------------------------------------------------------------------ fetch */

static void build_url(char *url, size_t len)
{
    char ids[32] = "";
    for (int i = 0; i < SETTINGS_MAX_STATIONS; i++) {
        if (!s_cfg.station[i][0]) continue;
        if (ids[0]) strncat(ids, ",", sizeof ids - strlen(ids) - 1);
        strncat(ids, s_cfg.station[i], sizeof ids - strlen(ids) - 1);
    }
    snprintf(url, len, "https://aviationweather.gov/api/data/metar?ids=%s&format=json&hours=3", ids);
}

static void fetch(void)
{
    char url[160];
    build_url(url, sizeof url);
    int len = net_https_get(url, s_http, HTTP_BUF);
    if (len < 0) {
        s_fetch_fail++;
        return;
    }

    int n = metar_parse_json(s_http, s_reports, MAX_REPORTS);
    if (n < 0) {
        s_fetch_fail++;
        ESP_LOGW(TAG, "unexpected response: %.80s", s_http);
        return;
    }
    s_fetch_ok++;
    s_fetch_ok_at = time(NULL);
    const char *stations[SETTINGS_MAX_STATIONS];
    int ns = 0;
    for (int i = 0; i < SETTINGS_MAX_STATIONS; i++)
        if (s_cfg.station[i][0]) stations[ns++] = s_cfg.station[i];

    const metar_t *m = metar_pick(s_reports, n, stations, ns, time(NULL), METAR_STALE_MIN);
    if (!m) {
        ESP_LOGW(TAG, "no reports in the last 3 h for %s", url);
        return;
    }
    /* A newer report from the fallback station never replaces a fresh one from the first. */
    if (!s_have || m->obs_time != s_cur.obs_time || strcmp(m->icao, s_cur.icao) != 0) {
        s_cur = *m;
        s_have = true;
        s_dirty = true;
        ESP_LOGI(TAG, "%s %s", metar_category_code(metar_category(&s_cur)), s_cur.raw);
    }
}

static void fetch_taf(void)
{
    char url[160];
    build_url(url, sizeof url);
    char *q = strstr(url, "/metar?");
    if (!q) return;
    char ids[64];
    const char *idp = strstr(url, "ids=");
    const char *end = idp ? strchr(idp, '&') : NULL;
    if (!idp || !end) return;
    snprintf(ids, sizeof ids, "%.*s", (int)(end - idp - 4), idp + 4);
    snprintf(url, sizeof url, "https://aviationweather.gov/api/data/taf?ids=%s&format=json", ids);
    if (net_https_get(url, s_http, HTTP_BUF) < 0) return;
    int n = taf_parse_json(s_http, s_tafs, MAX_TAFS);
    if (n < 0) {
        ESP_LOGW(TAG, "unexpected TAF response: %.80s", s_http);
        return;
    }
    s_n_tafs = n;
    ESP_LOGI(TAG, "%d forecast(s)", n);
}

static const taf_t *current_taf(time_t now)
{
    const char *stations[SETTINGS_MAX_STATIONS];
    int ns = 0;
    for (int i = 0; i < SETTINGS_MAX_STATIONS; i++)
        if (s_cfg.station[i][0]) stations[ns++] = s_cfg.station[i];
    const taf_t *t = taf_pick(s_tafs, s_n_tafs, stations, ns, now);
    if (!t) return NULL;
    static taf_view_t probe;
    taf_view_build(t, now, &probe);
    return probe.n ? t : NULL;
}

/* ----------------------------------------------------------------- render */

static const char *label_for(const char *icao)
{
    for (int i = 0; i < SETTINGS_MAX_STATIONS; i++)
        if (!strcmp(s_cfg.station[i], icao)) return s_cfg.station_label[i];
    return "";
}

static ui_pager_t pager_for(int page, bool has_taf, time_t now)
{
    ui_pager_t pg = { .pages = has_taf ? 4 : 3 };
    pg.page = page == PAGE_MAIN ? 0 : page == PAGE_TAF ? 1
              : page == PAGE_SUN ? (has_taf ? 2 : 1) : (has_taf ? 3 : 2);
    return pg;
}

static void render_extra(int page, time_t now, const taf_t *taf, const char *clock)
{
    char d[24], date[48];
    metar_format_date(now, d, sizeof d);
    snprintf(date, sizeof date, "%s \xC2\xB7 %s", d, s_cfg.tz_label);
    ui_pager_t pg = pager_for(page, taf != NULL, now);
    if (page == PAGE_TAF && taf) {
        static taf_view_t tv;
        taf_view_build(taf, now, &tv);
        char src[80];
        const char *lbl = label_for(taf->icao);
        if (!strcmp(taf->icao, s_cfg.home_icao))
            snprintf(src, sizeof src, "%s (%s)", s_cfg.home_name, taf->icao);
        else
            snprintf(src, sizeof src, "%s (%s) for %s", lbl[0] ? lbl : taf->icao, taf->icao, s_cfg.home_name);
        ui_show_taf(&tv, src, clock, date, pg);
    } else if (page == PAGE_QUOTE) {
        ui_show_quote(quote_for(now), clock, date, pg);
    } else {
        sun_view_t sv;
        sun_view_build(s_cfg.home_lat, s_cfg.home_lon, now, &sv);
        char place[80];
        snprintf(place, sizeof place, "%s (%s)", s_cfg.home_name, s_cfg.home_icao);
        ui_show_sun(&sv, place, clock, date, pg);
    }
}

static void render(time_t now)
{
    char clock[16];
    metar_format_clock(now, clock, sizeof clock);
    bool online = net_connected();

    if (!settings_has_wifi(&s_cfg)) {
        ui_show_no_wifi(s_cfg.home_icao, net_time_synced() ? clock : "",
                        "(no network set up yet)", "");
        return;
    }

    if (s_have) {
        metar_view_t v;
        metar_view_build(&s_cur, now, s_cfg.tz_label, &v);
        metar_view_set_home(&v, s_cfg.home_icao, s_cfg.home_name, label_for(s_cur.icao));
        greeting_build(&s_cur, v.cat, v.stale, s_cfg.pilot, now, v.greeting, sizeof v.greeting);
        if (!online && v.stale) {
            char last[64];
            char obs[16];
            metar_format_clock(s_cur.obs_time, obs, sizeof obs);
            snprintf(last, sizeof last, "Last report was %s at %s.", v.cat_code, obs);
            ui_show_no_wifi(s_cfg.home_icao, clock, s_cfg.wifi_ssid, last);
            return;
        }
        const taf_t *taf = current_taf(now);
        if (s_page != PAGE_MAIN) {
            render_extra(s_page, now, taf, clock);
            return;
        }
        ui_main_set_pager(pager_for(PAGE_MAIN, taf != NULL, now));
        ui_show_main(&v, online);
        if (!s_marked_valid) {
            esp_ota_mark_app_valid_cancel_rollback();
            s_marked_valid = true;
        }
        return;
    }

    char title[48], body[96];
    snprintf(title, sizeof title, "Getting weather for %s", s_cfg.home_icao);
    if (online) {
        snprintf(body, sizeof body, "Connected to %s. This takes a few seconds.", s_cfg.wifi_ssid);
        ui_show_message(title, body);
    } else if (net_down_seconds() > NO_WIFI_AFTER_S) {
        ui_show_no_wifi(s_cfg.home_icao, net_time_synced() ? clock : "", s_cfg.wifi_ssid, "");
    } else {
        snprintf(body, sizeof body, "Connecting to %s" "\xE2\x80\xA6", s_cfg.wifi_ssid);
        ui_show_message(title, body);
    }
}

/* ------------------------------------------------------------------- ui */
/* These run in the LVGL task; the work happens in app_task. */

static void exit_hw_test(void)
{
    s_in_hw_test = false;
    s_dirty = true;
}

static void open_setup(void) { s_req_setup = true; }
static void cancel_setup(void) { s_req_cancel = true; }
static void open_hw_test(void) { s_req_hw_test = true; }
/* Wake the app task so a tap takes effect at once, not on the next tick. */
static void tapped(void)
{
    s_req_next++;
    if (s_app_task) xTaskNotifyGive(s_app_task);
}

static int next_page(int page, time_t now)
{
    int next = page == PAGE_MAIN ? PAGE_TAF : page == PAGE_TAF ? PAGE_SUN
             : page == PAGE_SUN ? PAGE_QUOTE : PAGE_MAIN;
    if (next == PAGE_TAF && !current_taf(now)) next = PAGE_SUN;
    return next;
}

/* Moves to the next screen when its time is up, or at once on a tap; either way the
 * new screen gets its full time. Only while the weather is showing normally: other
 * states stay on their own screen. */
static void rotate(time_t now)
{
    bool normal = s_have && !s_in_setup && !s_in_hw_test &&
                  (net_connected() || now - s_cur.obs_time <= METAR_STALE_MIN * 60);
    int taps = s_req_next;
    s_req_next = 0;
    if (!normal) {
        /* Restart the clock too, so main gets its full time once weather shows. */
        s_page_since = now;
        if (s_page != PAGE_MAIN) {
            s_page = PAGE_MAIN;
            s_dirty = true;
        }
        return;
    }
    if (taps) {
        while (taps--) s_page = next_page(s_page, now);
        s_page_since = now;
        s_dirty = true;
        return;
    }
    int show = s_page == PAGE_MAIN ? MAIN_SHOW_S : EXTRA_SHOW_S;
    if (now - s_page_since < show) return;
    s_page = next_page(s_page, now);
    s_page_since = now;
    s_dirty = true;
}

static void show_locked(void (*fn)(void *), void *arg)
{
    if (lvgl_port_lock(1000)) {
        fn(arg);
        lvgl_port_unlock();
    }
}

static const char *reset_name(esp_reset_reason_t r)
{
    switch (r) {
    case ESP_RST_POWERON: return "power on";
    case ESP_RST_SW: return "restart";
    case ESP_RST_PANIC: return "crash";
    case ESP_RST_INT_WDT: case ESP_RST_TASK_WDT: case ESP_RST_WDT: return "watchdog";
    case ESP_RST_BROWNOUT: return "brownout";
    default: return "other";
    }
}

/* "v0.0.7 · up 2d 03:14 (power on)\nheap 123 low 98 big 60 KB\nweather 3 min ago\n412 ok, 2 failed\n0 fails in a row: none"
 * Memory is internal RAM: free now, lowest since boot, largest block. TLS needs a
 * block of about 40 KB, so a falling "big" means web requests are about to fail. */
static void build_info(char *out, size_t len)
{
    int64_t up = esp_timer_get_time() / 1000000;
    char ago[24] = "never";
    if (s_fetch_ok_at) snprintf(ago, sizeof ago, "%ld min ago", (long)((time(NULL) - s_fetch_ok_at) / 60));
    uint32_t streak;
    const char *err;
    net_https_health(&streak, &err);
    snprintf(out, len, "v%s \xC2\xB7 up %dd %02d:%02d (%s)\nheap %u low %u big %u KB\nweather %s\n"
             "%u ok, %u failed\n%u fails in a row: %s",
             esp_app_get_description()->version, (int)(up / 86400), (int)(up / 3600 % 24),
             (int)(up / 60 % 60), reset_name(esp_reset_reason()),
             (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
             (unsigned)(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL) / 1024),
             (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024), ago,
             (unsigned)s_fetch_ok, (unsigned)s_fetch_fail, (unsigned)streak, err);
}

static void show_setup_cb(void *arg)
{
    const portal_info_t *p = arg;
    ui_show_setup(p->qr, p->ssid, p->pass, p->url);
    ui_setup_status("");
    char info[256];
    build_info(info, sizeof info);
    ui_setup_info(info);
}

static void show_status_cb(void *arg) { ui_setup_status(arg); }
static void show_hw_test_cb(void *arg) { (void)arg; bringup_ui_show(exit_hw_test); }

static void show_saved_cb(void *arg)
{
    ui_show_message("All set", arg);
}

static void show_wait_cb(void *arg)
{
    (void)arg;
    char body[96];
    snprintf(body, sizeof body, "Looking for Wi-Fi networks nearby.\nv%s", esp_app_get_description()->version);
    ui_show_message("Starting setup\xE2\x80\xA6", body);
}

/* The version and memory are normally on the setup screen, so show them here too. */
static void show_setup_failed_cb(void *arg)
{
    const portal_info_t *p = arg;
    char body[256];
    snprintf(body, sizeof body,
             "Unplug the display, plug it back in, and try again.\n"
             "v%s \xC2\xB7 %s \xC2\xB7 heap %u big %u",
             esp_app_get_description()->version, p->err,
             (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
             (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024));
    ui_show_message("Settings couldn\xE2\x80\x99t open", body);
}

/* Setup requests from the screen, and progress from the phone. */
static void handle_setup(void)
{
    static uint32_t seen_seq;
    static portal_info_t info;

    if (s_req_setup) {
        s_req_setup = false;
        if (!s_in_setup) {
            s_in_setup = true;
            show_locked(show_wait_cb, NULL);
            if (portal_start(&info)) {
                show_locked(show_setup_cb, &info);
            } else {
                show_locked(show_setup_failed_cb, &info);
                vTaskDelay(pdMS_TO_TICKS(SETUP_FAIL_MS));
                s_in_setup = false;
                s_dirty = true;
            }
        }
    }
    if (!s_in_setup) {
        s_req_cancel = s_req_hw_test = false;
        return;
    }

    char msg[160];
    uint32_t seq;
    portal_state_t st = portal_status(msg, sizeof msg, &seq);
    bool busy = st == PORTAL_CHECKING || st == PORTAL_SAVED;

    if ((s_req_cancel || s_req_hw_test) && !busy) {
        bool hw = s_req_hw_test;
        s_req_cancel = s_req_hw_test = false;
        portal_stop();
        s_in_setup = false;
        if (hw) {
            s_in_hw_test = true;
            show_locked(show_hw_test_cb, NULL);
        } else {
            s_dirty = true;
        }
        return;
    }
    s_req_cancel = s_req_hw_test = false;

    if (seq != seen_seq) {
        seen_seq = seq;
        if (st == PORTAL_SAVED) {
            show_locked(show_saved_cb, msg);
            vTaskDelay(pdMS_TO_TICKS(RESTART_AFTER_MS));
            portal_stop();
            esp_restart();
        }
        show_locked(show_status_cb, msg);
    }

    if (!busy && portal_idle_seconds() > SETUP_IDLE_S) {
        ESP_LOGI(TAG, "setup idle, closing");
        portal_stop();
        s_in_setup = false;
        s_dirty = true;
    }
}

/* ------------------------------------------------------------------- OTA */

/* A new build proves itself by showing weather (render marks it valid). If it was
 * online for 10 min and still couldn't, go back to the previous build. If the
 * network was down, there's no way to judge it, so keep it after 30 min. */
static void check_valid(void)
{
    if (s_marked_valid) return;
    int64_t up_s = esp_timer_get_time() / 1000000;
    if (s_pending && s_online_s >= PROVE_ONLINE_S) {
        ESP_LOGE(TAG, "update never showed weather; rolling back");
        esp_ota_mark_app_invalid_rollback_and_reboot();
    }
    if (!s_pending || up_s >= PROVE_GIVE_UP_S) {
        esp_ota_mark_app_valid_cancel_rollback();
        s_marked_valid = true;
    }
}

static void show_progress_cb(void *arg) { ui_show_message("Updating software", arg); }

static void ota_progress(const char *tag, int pct)
{
    char body[96];
    snprintf(body, sizeof body, "Installing %s: %d%%. Please don\xE2\x80\x99t unplug the display.", tag, pct);
    show_locked(show_progress_cb, body);
}

/* At most once after start (2 min in) and once a day around 3 AM. Only from a build
 * that has proven itself, and never during setup or the hardware test. */
static void maybe_update(const struct tm *tm, bool can)
{
    if (!can || !s_marked_valid || s_in_setup || s_in_hw_test) return;
    bool boot = !s_boot_ota_done && esp_timer_get_time() > OTA_BOOT_DELAY_S * 1000000LL;
    bool daily = tm->tm_hour == OTA_HOUR && tm->tm_min >= s_ota_minute && tm->tm_yday != s_ota_yday;
    if (!boot && !daily) return;
    s_boot_ota_done = true;
    s_ota_yday = tm->tm_yday;

    ota_result_t r = ota_check(s_http, HTTP_BUF, ota_progress);
    if (r == OTA_INSTALLED) {
        show_locked(show_progress_cb, (void *)"Installed. Restarting\xE2\x80\xA6");
        vTaskDelay(pdMS_TO_TICKS(1500));
        esp_restart();
    }
    s_dirty = true; /* redraw over the progress screen if it failed */
}

/* ------------------------------------------------------------------ loop */

static void app_task(void *arg)
{
    (void)arg;
    int last_minute = -1;
    bool last_online = false;
    int64_t last_tick_s = esp_timer_get_time() / 1000000;
    for (;;) {
        handle_setup();
        time_t now = time(NULL);
        bool synced = net_time_synced();
        bool online = net_connected();

        if (online && synced && !s_in_setup) {
            long wait = s_have ? FETCH_EVERY_S : RETRY_EVERY_S;
            /* After a failure retry sooner than the normal 5 min. */
            if (s_have && now - s_cur.obs_time > 60 * 60) wait = RETRY_EVERY_S;
            if (!s_last_try || now - s_last_try >= wait) {
                s_last_try = now;
                fetch();
            }
            if (s_have && (!s_taf_try || now - s_taf_try >= TAF_EVERY_S)) {
                s_taf_try = now;
                fetch_taf();
            }
        }

        struct tm tm;
        localtime_r(&now, &tm);
        if (tm.tm_min != last_minute || online != last_online) {
            last_minute = tm.tm_min;
            last_online = online;
            s_dirty = true;
        }
        /* The welcome picture stays up for its time or until a tap, then the weather
         * (already fetched behind it, usually) takes over on the main screen. */
        if (s_splash && (s_req_next || esp_timer_get_time() >= SPLASH_S * 1000000LL)) {
            s_splash = false;
            s_req_next = 0;
            s_page = PAGE_MAIN;
            s_page_since = now;
            s_dirty = true;
        }
        if (!s_splash) rotate(now);
        /* Before the first report, refresh every second so connection status moves. */
        if (!s_have) s_dirty = true;

        if (s_dirty && !s_splash && !s_in_hw_test && !s_in_setup && lvgl_port_lock(100)) {
            s_dirty = false;
            render(now);
            lvgl_port_unlock();
        }

        /* Count real seconds: a tap wakes the loop early, and a fetch makes it late. */
        int64_t up_s = esp_timer_get_time() / 1000000;
        if (online && !s_in_setup) s_online_s += (uint32_t)(up_s - last_tick_s);
        last_tick_s = up_s;
        check_valid();
        maybe_update(&tm, online && synced);

        /* Sleep until the next second, or until a tap wakes us. */
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(s_in_setup ? 250 : 1000));
    }
}

void app_start(void)
{
    settings_load(&s_cfg);
    ota_boot();
    s_pending = ota_pending_verify();
    s_ota_minute = (int)(esp_random() % 60);
    if (s_pending) ESP_LOGW(TAG, "first boot of %s; it must show weather to stay", esp_app_get_description()->version);
    setenv("TZ", s_cfg.tz, 1);
    tzset();

    s_http = heap_caps_malloc(HTTP_BUF, MALLOC_CAP_SPIRAM);
    s_tafs = heap_caps_calloc(MAX_TAFS, sizeof(taf_t), MALLOC_CAP_SPIRAM);
    ui_callbacks_t cb = { .on_open_setup = open_setup, .on_cancel_setup = cancel_setup,
                          .on_hw_test = open_hw_test, .on_tap = tapped };
    ui_init(&cb);

    /* Rollback test: a release whose version contains "-broken" crashes on purpose, so the
     * bootloader should go back to the previous build (and never install this one again). */
    if (strstr(esp_app_get_description()->version, "-broken")) {
        if (lvgl_port_lock(1000)) {
            ui_show_message("Rollback test build",
                            "This version crashes on purpose. The display should go back to the "
                            "previous version by itself.");
            lvgl_port_unlock();
        }
        vTaskDelay(pdMS_TO_TICKS(15000));
        ESP_LOGE(TAG, "rollback test: crashing on purpose");
        abort();
    }

    /* Welcome picture for the pilot. A blank pilot name in setup turns it off. */
    if (s_cfg.pilot[0] && lvgl_port_lock(1000)) {
        ui_show_splash(s_cfg.pilot);
        s_splash = true;
        lvgl_port_unlock();
    }

    if (settings_has_wifi(&s_cfg)) net_connect(s_cfg.wifi_ssid, s_cfg.wifi_pass);
    /* Core 0, with Wi-Fi; the panel and LVGL are on core 1. */
    xTaskCreatePinnedToCore(app_task, "app", 8192, NULL, 4, &s_app_task, 0);
}
