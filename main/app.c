#include "app.h"
#include "bringup_ui.h"
#include "net.h"
#include "portal.h"
#include "settings.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "metar_json.h"
#include "metar_view.h"
#include "ui.h"

static const char *TAG = "app";

#define FETCH_EVERY_S     (5 * 60)
#define RETRY_EVERY_S     60
#define NO_WIFI_AFTER_S   20   /* before the first report */
#define MAX_REPORTS       12
#define HTTP_BUF          (32 * 1024)
#define SETUP_IDLE_S      (15 * 60) /* close setup if the phone never shows up */
#define RESTART_AFTER_MS  8000      /* after saving, so the phone can read the result */

static settings_t s_cfg;
static metar_t s_reports[MAX_REPORTS];
static metar_t s_cur;
static bool s_have;
static time_t s_last_try;
static volatile bool s_dirty = true;
static volatile bool s_in_hw_test;
static volatile bool s_in_setup;
static volatile bool s_req_setup, s_req_cancel, s_req_hw_test;
static bool s_marked_valid;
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
    if (len < 0) return;

    int n = metar_parse_json(s_http, s_reports, MAX_REPORTS);
    if (n < 0) {
        ESP_LOGW(TAG, "unexpected response: %.80s", s_http);
        return;
    }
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

/* ----------------------------------------------------------------- render */

static const char *label_for(const char *icao)
{
    for (int i = 0; i < SETTINGS_MAX_STATIONS; i++)
        if (!strcmp(s_cfg.station[i], icao)) return s_cfg.station_label[i];
    return "";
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
        if (!online && v.stale) {
            char last[64];
            char obs[16];
            metar_format_clock(s_cur.obs_time, obs, sizeof obs);
            snprintf(last, sizeof last, "Last report was %s at %s.", v.cat_code, obs);
            ui_show_no_wifi(s_cfg.home_icao, clock, s_cfg.wifi_ssid, last);
        } else {
            ui_show_main(&v, online);
            if (!s_marked_valid) {
                esp_ota_mark_app_valid_cancel_rollback();
                s_marked_valid = true;
            }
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

static void show_locked(void (*fn)(void *), void *arg)
{
    if (lvgl_port_lock(1000)) {
        fn(arg);
        lvgl_port_unlock();
    }
}

static void show_setup_cb(void *arg)
{
    const portal_info_t *p = arg;
    ui_show_setup(p->qr, p->ssid, p->pass, p->url);
    ui_setup_status("");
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
    ui_show_message("Starting setup\xE2\x80\xA6", "Looking for Wi-Fi networks nearby.");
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

/* ------------------------------------------------------------------ loop */

static void app_task(void *arg)
{
    (void)arg;
    int last_minute = -1;
    bool last_online = false;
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
        }

        struct tm tm;
        localtime_r(&now, &tm);
        if (tm.tm_min != last_minute || online != last_online) {
            last_minute = tm.tm_min;
            last_online = online;
            s_dirty = true;
        }
        /* Before the first report, refresh every second so connection status moves. */
        if (!s_have) s_dirty = true;

        if (s_dirty && !s_in_hw_test && !s_in_setup && lvgl_port_lock(100)) {
            s_dirty = false;
            render(now);
            lvgl_port_unlock();
        }

        /* Don't let a dead network or API roll back a good build: 3 min up is good enough. */
        if (!s_marked_valid && esp_timer_get_time() > 180LL * 1000000) {
            esp_ota_mark_app_valid_cancel_rollback();
            s_marked_valid = true;
        }
        vTaskDelay(pdMS_TO_TICKS(s_in_setup ? 250 : 1000));
    }
}

void app_start(void)
{
    settings_load(&s_cfg);
    setenv("TZ", s_cfg.tz, 1);
    tzset();

    s_http = heap_caps_malloc(HTTP_BUF, MALLOC_CAP_SPIRAM);
    ui_callbacks_t cb = { .on_open_setup = open_setup, .on_cancel_setup = cancel_setup,
                          .on_hw_test = open_hw_test };
    ui_init(&cb);

    if (settings_has_wifi(&s_cfg)) net_connect(s_cfg.wifi_ssid, s_cfg.wifi_pass);
    /* Core 0, with Wi-Fi; the panel and LVGL are on core 1. */
    xTaskCreatePinnedToCore(app_task, "app", 8192, NULL, 4, NULL, 0);
}
