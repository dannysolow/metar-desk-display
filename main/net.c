#include "net.h"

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
#include "freertos/timers.h"

static const char *TAG = "net";

#define RETRY_MS 30000

static volatile bool s_connected;
static volatile int64_t s_down_since_us;
static volatile bool s_want;
static TimerHandle_t s_retry;

static void retry_cb(TimerHandle_t t)
{
    (void)t;
    if (s_want && !s_connected) esp_wifi_connect();
}

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        if (s_want) esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        if (s_connected) s_down_since_us = esp_timer_get_time();
        s_connected = false;
        wifi_event_sta_disconnected_t *d = data;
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

uint32_t net_down_seconds(void)
{
    if (s_connected) return 0;
    return (uint32_t)((esp_timer_get_time() - s_down_since_us) / 1000000);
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
    if (!c) return -1;
    esp_err_t err = esp_http_client_perform(c);
    int status = esp_http_client_get_status_code(c);
    esp_http_client_cleanup(c);
    if (err != ESP_OK || status != 200 || sink.overflow) {
        ESP_LOGW(TAG, "GET failed: %s, HTTP %d%s", esp_err_to_name(err), status,
                 sink.overflow ? ", response too big" : "");
        return -1;
    }
    buf[sink.len] = 0;
    return (int)sink.len;
}
