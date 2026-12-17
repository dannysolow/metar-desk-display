#include "net.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "esp_app_desc.h"
#include "esp_crt_bundle.h"
#include "esp_event.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/timers.h"

static const char *TAG = "net";

#define RETRY_MS 30000

static volatile bool s_connected;
static volatile int64_t s_down_since_us;
static volatile bool s_want;
static volatile bool s_paused;
static volatile int s_last_reason;
static volatile uint32_t s_disconnects;
static volatile uint32_t s_https_streak;     /* failures in a row */
static char s_https_err[48];                 /* "HTTP_CONNECT", "HTTP 503" */
static TimerHandle_t s_retry;

static void retry_cb(TimerHandle_t t)
{
    (void)t;
    if (s_want && !s_paused && !s_connected) esp_wifi_connect();
}

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        if (s_want && !s_paused) esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        if (s_connected) s_down_since_us = esp_timer_get_time();
        s_connected = false;
        wifi_event_sta_disconnected_t *d = data;
        s_last_reason = d->reason;
        s_disconnects++;
        ESP_LOGW(TAG, "disconnected, reason %d; retrying in %d s", d->reason, RETRY_MS / 1000);
        xTimerStart(s_retry, 0);
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        s_connected = true;
        ESP_LOGI(TAG, "connected");
    }
}

void net_init(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();
    esp_netif_create_default_wifi_ap();
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());
    s_retry = xTimerCreate("wifi_retry", pdMS_TO_TICKS(RETRY_MS), pdFALSE, NULL, retry_cb);
    s_down_since_us = esp_timer_get_time();

    esp_sntp_config_t sntp = ESP_NETIF_SNTP_DEFAULT_CONFIG_MULTIPLE(2,
        ESP_SNTP_SERVER_LIST("time.google.com", "pool.ntp.org"));
    esp_netif_sntp_init(&sntp);
}

void net_connect(const char *ssid, const char *pass)
{
    wifi_config_t wc = { 0 };
    /* Both fields may be completely full with no terminator, so copy by length. */
    memcpy(wc.sta.ssid, ssid, strnlen(ssid, sizeof wc.sta.ssid));
    memcpy(wc.sta.password, pass, strnlen(pass, sizeof wc.sta.password));
    wc.sta.threshold.authmode = pass[0] ? WIFI_AUTH_WPA_PSK : WIFI_AUTH_OPEN;
    wc.sta.pmf_cfg.capable = true;
    s_want = true;
    esp_wifi_disconnect();
    esp_wifi_set_config(WIFI_IF_STA, &wc);
    esp_wifi_connect();
}

bool net_connected(void) { return s_connected; }

void net_set_paused(bool paused)
{
    s_paused = paused;
    if (!paused && s_want && !s_connected) esp_wifi_connect();
}

void net_forget(void)
{
    s_want = false;
    esp_wifi_disconnect();
}

net_join_t net_connect_wait(const char *ssid, const char *pass, int timeout_ms)
{
    uint32_t seen = s_disconnects;
    s_last_reason = 0;
    net_connect(ssid, pass);
    int64_t end = esp_timer_get_time() + (int64_t)timeout_ms * 1000;
    int attempts = 1;
    while (esp_timer_get_time() < end) {
        if (s_connected) return NET_JOIN_OK;
        if (s_disconnects != seen) {
            seen = s_disconnects;
            int r = s_last_reason;
            if (r == WIFI_REASON_NO_AP_FOUND && attempts >= 2) return NET_JOIN_NOT_FOUND;
            if ((r == WIFI_REASON_AUTH_FAIL || r == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT ||
                 r == WIFI_REASON_HANDSHAKE_TIMEOUT || r == WIFI_REASON_CONNECTION_FAIL ||
                 r == WIFI_REASON_MIC_FAILURE) && attempts >= 2)
                return NET_JOIN_BAD_PASSWORD;
            attempts++;
            esp_wifi_connect(); /* the first attempt after a mode change often fails */
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    return NET_JOIN_TIMEOUT;
}

static int cmp_rssi(const void *a, const void *b)
{
    return ((const net_ap_t *)b)->rssi - ((const net_ap_t *)a)->rssi;
}

int net_scan(net_ap_t *out, int max)
{
    wifi_scan_config_t sc = { .show_hidden = false };
    if (esp_wifi_scan_start(&sc, true) != ESP_OK) return 0;
    uint16_t n = 0;
    esp_wifi_scan_get_ap_num(&n);
    if (n > 40) n = 40;
    wifi_ap_record_t *recs = calloc(n ? n : 1, sizeof *recs);
    if (!recs) {
        esp_wifi_clear_ap_list();
        return 0;
    }
    esp_wifi_scan_get_ap_records(&n, recs);
    int found = 0;
    for (int i = 0; i < n; i++) {
        const char *ssid = (const char *)recs[i].ssid;
        if (!ssid[0]) continue;
        int j;
        for (j = 0; j < found; j++) if (!strcmp(out[j].ssid, ssid)) break;
        if (j < found) {
            if (recs[i].rssi > out[j].rssi) {
                out[j].rssi = recs[i].rssi;
                out[j].channel = recs[i].primary;
            }
            continue;
        }
        if (found == max) continue;
        memcpy(out[found].ssid, ssid, sizeof out[found].ssid);
        out[found].ssid[32] = 0;
        out[found].rssi = recs[i].rssi;
        out[found].channel = recs[i].primary;
        out[found].open = recs[i].authmode == WIFI_AUTH_OPEN;
        found++;
    }
    free(recs);
    qsort(out, found, sizeof *out, cmp_rssi);
    return found;
}

uint32_t net_down_seconds(void)
{
    if (s_connected) return 0;
    return (uint32_t)((esp_timer_get_time() - s_down_since_us) / 1000000);
}

void net_https_health(uint32_t *streak, const char **last_err)
{
    *streak = s_https_streak;
    *last_err = s_https_err[0] ? s_https_err : "none";
}

bool net_time_synced(void)
{
    time_t now = time(NULL);
    struct tm tm;
    gmtime_r(&now, &tm);
    return tm.tm_year + 1900 >= 2026;
}

typedef struct {
    char *buf;
    size_t cap, len;
    bool overflow;
} sink_t;

static esp_err_t on_http(esp_http_client_event_t *e)
{
    sink_t *s = e->user_data;
    if (e->event_id == HTTP_EVENT_ON_DATA) {
        if (s->len + e->data_len >= s->cap) {
            s->overflow = true;
        } else {
            memcpy(s->buf + s->len, e->data, e->data_len);
            s->len += e->data_len;
        }
    }
    return ESP_OK;
}

int net_https_get(const char *url, char *buf, size_t cap)
{
    char ua[64];
    snprintf(ua, sizeof ua, "metar-desk-display/%s", esp_app_get_description()->version);
    sink_t sink = { .buf = buf, .cap = cap };
    esp_http_client_config_t cfg = {
        .url = url,
        .user_agent = ua,
        .timeout_ms = 15000,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .event_handler = on_http,
        .user_data = &sink,
        .buffer_size = 2048,
    };
    esp_http_client_handle_t c = esp_http_client_init(&cfg);
    if (!c) {
        s_https_streak++;
        snprintf(s_https_err, sizeof s_https_err, "client init");
        return -1;
    }
    esp_err_t err = esp_http_client_perform(c);
    int status = esp_http_client_get_status_code(c);
    esp_http_client_cleanup(c);
    if (err != ESP_OK || (status != 200 && status != 204) || sink.overflow) {
        ESP_LOGW(TAG, "GET failed: %s, HTTP %d%s", esp_err_to_name(err), status,
                 sink.overflow ? ", response too big" : "");
        s_https_streak++;
        if (sink.overflow) snprintf(s_https_err, sizeof s_https_err, "too big");
        else if (err != ESP_OK) {
            const char *n = esp_err_to_name(err);
            snprintf(s_https_err, sizeof s_https_err, "%s", strncmp(n, "ESP_ERR_", 8) ? n : n + 8);
        }
        else snprintf(s_https_err, sizeof s_https_err, "HTTP %d", status);
        return -1;
    }
    s_https_streak = 0;
    buf[sink.len] = 0;
    return (int)sink.len;
}
