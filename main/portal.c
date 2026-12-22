#include "portal.h"
#include "net.h"
#include "settings.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>

#include "cJSON.h"
#include "esp_heap_caps.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "lwip/inet.h"
#include "metar_json.h"
#include "station.h"

#pragma GCC diagnostic ignored "-Wformat-truncation"

static const char *TAG = "portal";

#define AP_IP          "192.168.4.1"
#define MAX_NETS       20
#define BUF_SIZE       (96 * 1024)
#define MAX_BBOX       64
#define JOIN_TIMEOUT_MS 25000

extern const char page_start[] asm("_binary_portal_html_start");
extern const char page_end[] asm("_binary_portal_html_end");

/* US time zones offered on the phone page; index is what the page sends. */
static const struct { const char *label, *tz; } k_zones[] = {
    { "Eastern", "EST5EDT,M3.2.0,M11.1.0" },
    { "Central", "CST6CDT,M3.2.0,M11.1.0" },
    { "Mountain", "MST7MDT,M3.2.0,M11.1.0" },
    { "Arizona", "MST7" },
    { "Pacific", "PST8PDT,M3.2.0,M11.1.0" },
    { "Alaska", "AKST9AKDT,M3.2.0,M11.1.0" },
    { "Hawaii", "HST10" },
};
#define N_ZONES ((int)(sizeof k_zones / sizeof k_zones[0]))

typedef struct {
    char ssid[33], pass[65], apt[8];
    char pilot[24];
    bool has_pilot; /* false: keep the saved name (older page, or too long) */
    int tz;
} request_t;

static SemaphoreHandle_t s_lock;
static volatile bool s_running;
static portal_state_t s_state;
static char s_msg[160];
static uint32_t s_seq;
static int64_t s_last_hit_us;

static httpd_handle_t s_httpd;
static volatile bool s_dns_stop;
static TaskHandle_t s_dns_task;
static net_ap_t s_nets[MAX_NETS];
static int s_n_nets;
static request_t s_req;
static volatile bool s_worker_busy;

/* ---------------------------------------------------------------- status */

static void set_status(portal_state_t st, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void set_status(portal_state_t st, const char *fmt, ...)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_state = st;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(s_msg, sizeof s_msg, fmt, ap);
    va_end(ap);
    s_seq++;
    xSemaphoreGive(s_lock);
    ESP_LOGI(TAG, "%s", s_msg);
}

portal_state_t portal_status(char *msg, size_t len, uint32_t *seq)
{
    if (!s_lock) return PORTAL_OFF;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    portal_state_t st = s_state;
    if (msg) snprintf(msg, len, "%s", s_msg);
    if (seq) *seq = s_seq;
    xSemaphoreGive(s_lock);
    return st;
}

uint32_t portal_idle_seconds(void)
{
    return (uint32_t)((esp_timer_get_time() - s_last_hit_us) / 1000000);
}

/* ------------------------------------------------------------------- DNS */
/* Answers every A query with the hotspot address, so phones open the setup page. */

static void dns_task(void *arg)
{
    (void)arg;
    int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    struct sockaddr_in addr = { .sin_family = AF_INET, .sin_port = htons(53),
                                .sin_addr.s_addr = htonl(INADDR_ANY) };
    struct timeval tv = { .tv_sec = 1 };
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    if (sock < 0 || bind(sock, (struct sockaddr *)&addr, sizeof addr) < 0) {
        ESP_LOGE(TAG, "dns bind failed");
        if (sock >= 0) close(sock);
        s_dns_task = NULL;
        vTaskDelete(NULL);
        return;
    }
    uint8_t pkt[512];
    uint32_t ip = inet_addr(AP_IP);
    while (!s_dns_stop) {
        struct sockaddr_in from;
        socklen_t fl = sizeof from;
        int n = recvfrom(sock, pkt, sizeof pkt - 16, 0, (struct sockaddr *)&from, &fl);
        if (n < 12) continue;
        if (pkt[2] & 0x80) continue;                         /* a response, not a query */
        int qd = (pkt[4] << 8) | pkt[5];
        if (qd != 1) continue;
        int p = 12;
        while (p < n && pkt[p]) p += pkt[p] + 1;            /* skip the name */
        if (p + 5 > n) continue;
        int qtype = (pkt[p + 1] << 8) | pkt[p + 2];
        p += 5;                                              /* 0, type, class */
        pkt[2] = 0x84 | (pkt[2] & 0x01);                     /* response, authoritative, keep RD */
        pkt[3] = 0x80;                                       /* RA, no error */
        pkt[6] = 0; pkt[7] = qtype == 1 ? 1 : 0;             /* answers */
        pkt[8] = pkt[9] = pkt[10] = pkt[11] = 0;
        if (qtype == 1) {
            const uint8_t ans[] = { 0xC0, 0x0C, 0, 1, 0, 1, 0, 0, 0, 60, 0, 4 };
            memcpy(pkt + p, ans, sizeof ans);
            memcpy(pkt + p + sizeof ans, &ip, 4);
            p += sizeof ans + 4;
        }
        sendto(sock, pkt, p, 0, (struct sockaddr *)&from, fl);
    }
    close(sock);
    s_dns_task = NULL;
    vTaskDelete(NULL);
}

/* ---------------------------------------------------------- check + save */

static const char *join_error(net_join_t j)
{
    switch (j) {
    case NET_JOIN_NOT_FOUND: return "Couldn't find that network. It needs to be 2.4 GHz and in range.";
    case NET_JOIN_BAD_PASSWORD: return "The display couldn't join. Check the password.";
    default: return "The display couldn't join that network in time. Check the password and try again.";
    }
}

static void restore_wifi(const settings_t *old)
{
    if (old->wifi_ssid[0]) net_connect(old->wifi_ssid, old->wifi_pass);
    else net_forget();
}

static void pick_label(const settings_t *old, const airport_info_t *apt, const metar_t *reports, int n,
                       const char *icao, char *out, size_t len)
{
    for (int i = 0; i < SETTINGS_MAX_STATIONS; i++)
        if (!strcmp(old->station[i], icao) && old->station_label[i][0]) {
            snprintf(out, len, "%s", old->station_label[i]);
            return;
        }
    if (!strcmp(apt->icao, icao)) {
        snprintf(out, len, "%s", apt->name);
        return;
    }
    for (int i = 0; i < n; i++)
        if (!strcmp(reports[i].icao, icao)) {
            station_tidy_name(reports[i].name, out, len);
            return;
        }
    snprintf(out, len, "%s", icao);
}

static void check_and_save(const request_t *rq)
{
    settings_t old;
    settings_load(&old);

    set_status(PORTAL_CHECKING, "Joining %s\xE2\x80\xA6", rq->ssid);
    net_join_t j = net_connect_wait(rq->ssid, rq->pass, JOIN_TIMEOUT_MS);
    if (j != NET_JOIN_OK) {
        restore_wifi(&old);
        set_status(PORTAL_FAILED, "%s", join_error(j));
        return;
    }

    set_status(PORTAL_CHECKING, "Connected to %s. Looking up %s\xE2\x80\xA6", rq->ssid, rq->apt);
    char *buf = heap_caps_malloc(BUF_SIZE, MALLOC_CAP_SPIRAM);
    metar_t *reports = heap_caps_malloc(MAX_BBOX * sizeof *reports, MALLOC_CAP_SPIRAM);
    if (!buf || !reports) {
        set_status(PORTAL_FAILED, "Out of memory. Restart the display and try again.");
        goto out;
    }

    char url[192];
    snprintf(url, sizeof url, "https://aviationweather.gov/api/data/airport?ids=%s&format=json", rq->apt);
    airport_info_t apt;
    if (net_https_get(url, buf, BUF_SIZE) < 0) {
        restore_wifi(&old);
        set_status(PORTAL_FAILED, "Joined %s, but couldn't reach the weather service. "
                   "Check that the network has internet.", rq->ssid);
        goto out;
    }
    if (!airport_parse_json(buf, &apt)) {
        restore_wifi(&old);
        set_status(PORTAL_FAILED, "Couldn't find airport %s. Use its code, like KVKX.", rq->apt);
        goto out;
    }

    /* Stations reporting near the airport; the airport itself comes first if it reports. */
    char icao[SETTINGS_MAX_STATIONS][8];
    double dist[SETTINGS_MAX_STATIONS];
    int found = 0, n = 0;
    for (double box = 0.5; box <= 1.01 && found < SETTINGS_MAX_STATIONS; box += 0.5) {
        snprintf(url, sizeof url,
                 "https://aviationweather.gov/api/data/metar?bbox=%.2f,%.2f,%.2f,%.2f&format=json",
                 apt.lat - box, apt.lon - box, apt.lat + box, apt.lon + box);
        if (net_https_get(url, buf, BUF_SIZE) < 0) continue;
        n = metar_parse_json(buf, reports, MAX_BBOX);
        if (n < 0) n = 0;
        found = station_nearest(reports, n, apt.lat, apt.lon, icao, dist, SETTINGS_MAX_STATIONS);
    }
    if (found == 0) {
        restore_wifi(&old);
        set_status(PORTAL_FAILED, "No weather stations are reporting within 60 miles of %s.", apt.icao);
        goto out;
    }

    settings_t s = old;
    snprintf(s.wifi_ssid, sizeof s.wifi_ssid, "%s", rq->ssid);
    snprintf(s.wifi_pass, sizeof s.wifi_pass, "%s", rq->pass);
    snprintf(s.home_icao, sizeof s.home_icao, "%s", apt.icao);
    s.home_lat = apt.lat;
    s.home_lon = apt.lon;
    if (strcmp(apt.icao, old.home_icao) || !old.home_name[0])
        snprintf(s.home_name, sizeof s.home_name, "%s", apt.name);
    for (int i = 0; i < SETTINGS_MAX_STATIONS; i++) {
        s.station[i][0] = s.station_label[i][0] = 0;
        if (i >= found) continue;
        snprintf(s.station[i], sizeof s.station[i], "%s", icao[i]);
        pick_label(&old, &apt, reports, n, icao[i], s.station_label[i], sizeof s.station_label[i]);
    }
    int tz = rq->tz >= 0 && rq->tz < N_ZONES ? rq->tz : 0;
    snprintf(s.tz, sizeof s.tz, "%s", k_zones[tz].tz);
    snprintf(s.tz_label, sizeof s.tz_label, "%s", k_zones[tz].label);
    if (rq->has_pilot) snprintf(s.pilot, sizeof s.pilot, "%s", rq->pilot);

    if (!settings_save(&s)) {
        set_status(PORTAL_FAILED, "Couldn't save the settings. Try again.");
        goto out;
    }
    if (!strcmp(s.station[0], apt.icao))
        set_status(PORTAL_SAVED, "All set. Showing %s weather. The display is restarting.", apt.icao);
    else
        set_status(PORTAL_SAVED, "All set. %s has no weather station, so the display uses %s (%s), "
                   "%.0f nm away. It is restarting.", apt.icao, s.station_label[0], s.station[0], dist[0]);
out:
    free(buf);
    free(reports);
}

static void worker(void *arg)
{
    (void)arg;
    request_t rq = s_req;
    check_and_save(&rq);
    memset(&s_req, 0, sizeof s_req);
    memset(&rq, 0, sizeof rq);
    s_worker_busy = false;
    vTaskDelete(NULL);
}

/* ------------------------------------------------------------------ HTTP */

static void hit(void) { s_last_hit_us = esp_timer_get_time(); }

static esp_err_t send_json(httpd_req_t *req, cJSON *j)
{
    char *s = cJSON_PrintUnformatted(j);
    cJSON_Delete(j);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    esp_err_t err = httpd_resp_sendstr(req, s ? s : "{}");
    free(s);
    return err;
}

static esp_err_t h_page(httpd_req_t *req)
{
    hit();
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, page_start, page_end - page_start - 1); /* minus the NUL */
}

static esp_err_t h_info(httpd_req_t *req)
{
    hit();
    char q[32] = "";
    if (httpd_req_get_url_query_str(req, q, sizeof q) == ESP_OK && strstr(q, "rescan=1"))
        s_n_nets = net_scan(s_nets, MAX_NETS);

    settings_t cfg;
    settings_load(&cfg);
    cJSON *j = cJSON_CreateObject();
    cJSON *arr = cJSON_AddArrayToObject(j, "networks");
    for (int i = 0; i < s_n_nets; i++) {
        cJSON *o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "s", s_nets[i].ssid);
        cJSON_AddNumberToObject(o, "r", s_nets[i].rssi);
        cJSON_AddBoolToObject(o, "o", s_nets[i].open);
        cJSON_AddItemToArray(arr, o);
    }
    cJSON_AddStringToObject(j, "ssid", cfg.wifi_ssid);
    cJSON_AddStringToObject(j, "home", cfg.home_icao);
    int tz = 0;
    for (int i = 0; i < N_ZONES; i++) if (!strcmp(cfg.tz, k_zones[i].tz)) tz = i;
    cJSON_AddNumberToObject(j, "tz", tz);
    cJSON_AddStringToObject(j, "pilot", cfg.pilot);
    return send_json(req, j);
}

static esp_err_t h_status(httpd_req_t *req)
{
    hit();
    char msg[160];
    portal_state_t st = portal_status(msg, sizeof msg, NULL);
    static const char *names[] = { "off", "waiting", "checking", "failed", "saved" };
    cJSON *j = cJSON_CreateObject();
    cJSON_AddStringToObject(j, "state", names[st]);
    cJSON_AddStringToObject(j, "msg", msg);
    return send_json(req, j);
}

static int hexval(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

/* Finds key in an x-www-form-urlencoded body and decodes it into out. */
static bool form_get(const char *body, const char *key, char *out, size_t len)
{
    size_t kl = strlen(key);
    const char *p = body;
    while (p && *p) {
        if (!strncmp(p, key, kl) && p[kl] == '=') {
            p += kl + 1;
            size_t o = 0;
            while (*p && *p != '&') {
                char c = *p++;
                if (c == '+') c = ' ';
                else if (c == '%' && hexval(p[0]) >= 0 && hexval(p[1]) >= 0) {
                    c = (char)(hexval(p[0]) * 16 + hexval(p[1]));
                    p += 2;
                }
                if (o + 1 >= len) return false; /* too long */
                out[o++] = c;
            }
            out[o] = 0;
            return true;
        }
        p = strchr(p, '&');
        if (p) p++;
    }
    out[0] = 0;
    return false;
}

static esp_err_t h_save(httpd_req_t *req)
{
    hit();
    char body[640];
    if (req->content_len >= sizeof body) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Too long");
        return ESP_OK;
    }
    int got = 0;
    while (got < (int)req->content_len) {
        int r = httpd_req_recv(req, body + got, req->content_len - got);
        if (r <= 0) return ESP_FAIL;
        got += r;
    }
    body[got] = 0;

    if (s_worker_busy) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Still checking the last one");
        return ESP_OK;
    }
    request_t rq = { 0 };
    char tz[8] = "0";
    bool ok = form_get(body, "ssid", rq.ssid, sizeof rq.ssid) && rq.ssid[0];
    form_get(body, "pass", rq.pass, sizeof rq.pass);
    ok = ok && form_get(body, "apt", rq.apt, sizeof rq.apt);
    form_get(body, "tz", tz, sizeof tz);
    rq.tz = atoi(tz);
    rq.has_pilot = form_get(body, "pilot", rq.pilot, sizeof rq.pilot);
    if (rq.has_pilot) {
        /* The screen font is ASCII only; keep letters, spaces and . ' - */
        size_t o = 0;
        for (size_t i = 0; rq.pilot[i]; i++) {
            char c = rq.pilot[i];
            if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == ' ' || c == '.' ||
                c == '\'' || c == '-')
                rq.pilot[o++] = c;
        }
        while (o && rq.pilot[o - 1] == ' ') o--;
        rq.pilot[o] = 0;
        size_t lead = strspn(rq.pilot, " ");
        memmove(rq.pilot, rq.pilot + lead, o - lead + 1);
    }
    size_t al = strlen(rq.apt);
    for (size_t i = 0; i < al; i++) {
        char c = rq.apt[i];
        if (c >= 'a' && c <= 'z') rq.apt[i] = (char)(c - 32);
        else if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))) ok = false;
    }
    if (!ok || al < 3 || al > 4) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Check the network and airport");
        return ESP_OK;
    }

    s_req = rq;
    memset(&rq, 0, sizeof rq);
    memset(body, 0, sizeof body);
    s_worker_busy = true;
    set_status(PORTAL_CHECKING, "Checking\xE2\x80\xA6");
    if (xTaskCreatePinnedToCore(worker, "portal_chk", 8192, NULL, 4, NULL, 0) != pdPASS) {
        s_worker_busy = false;
        set_status(PORTAL_FAILED, "Out of memory. Restart the display and try again.");
    }
    return httpd_resp_sendstr(req, "ok");
}

/* Everything else (including the phone's captive-portal checks) goes to the page. */
static esp_err_t h_redirect(httpd_req_t *req)
{
    hit();
    httpd_resp_set_status(req, "302 Found");
    httpd_resp_set_hdr(req, "Location", "http://" AP_IP "/");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    /* iOS only treats it as a captive portal if the redirect has a body. */
    return httpd_resp_sendstr(req, "Weather display setup");
}

static esp_err_t start_http(void)
{
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.uri_match_fn = httpd_uri_match_wildcard;
    cfg.lru_purge_enable = true;
    cfg.max_open_sockets = 7;
    cfg.stack_size = 8192;
    cfg.core_id = 0;
    esp_err_t err = httpd_start(&s_httpd, &cfg);
    if (err != ESP_OK) return err;
    const httpd_uri_t uris[] = {
        { .uri = "/", .method = HTTP_GET, .handler = h_page },
        { .uri = "/info", .method = HTTP_GET, .handler = h_info },
        { .uri = "/status", .method = HTTP_GET, .handler = h_status },
        { .uri = "/save", .method = HTTP_POST, .handler = h_save },
        { .uri = "/*", .method = HTTP_GET, .handler = h_redirect },
    };
    for (size_t i = 0; i < sizeof uris / sizeof uris[0]; i++) httpd_register_uri_handler(s_httpd, &uris[i]);
    return ESP_OK;
}

/* --------------------------------------------------------------- control */

bool portal_start(portal_info_t *info)
{
    if (!s_lock) s_lock = xSemaphoreCreateMutex();
    if (s_running) return true;

    net_set_paused(true);
    s_n_nets = net_scan(s_nets, MAX_NETS);

    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP);
    snprintf(info->ssid, sizeof info->ssid, "METAR-Setup-%02X%02X", mac[4], mac[5]);
    /* Easy to read off the screen and type: no 0/O, 1/l/I. */
    static const char alpha[] = "abcdefghjkmnpqrstuvwxyz23456789";
    for (int i = 0; i < 8; i++) info->pass[i] = alpha[esp_random() % (sizeof alpha - 1)];
    info->pass[8] = 0;
    snprintf(info->url, sizeof info->url, "http://%s", AP_IP);
    snprintf(info->qr, sizeof info->qr, "WIFI:T:WPA;S:%s;P:%s;;", info->ssid, info->pass);

    /* Start on the strongest network's channel: most likely the one the owner picks,
     * so the hotspot doesn't have to hop channels (and drop the phone) when it joins. */
    wifi_config_t ap = { 0 };
    memcpy(ap.ap.ssid, info->ssid, strlen(info->ssid));
    ap.ap.ssid_len = strlen(info->ssid);
    memcpy(ap.ap.password, info->pass, strlen(info->pass));
    ap.ap.channel = s_n_nets ? s_nets[0].channel : 6;
    ap.ap.authmode = WIFI_AUTH_WPA2_PSK;
    ap.ap.max_connection = 2;
    esp_err_t err = esp_wifi_set_mode(WIFI_MODE_APSTA);
    if (err == ESP_OK) err = esp_wifi_set_config(WIFI_IF_AP, &ap);
    if (err != ESP_OK) {
        snprintf(info->err, sizeof info->err, "hotspot: %s", esp_err_to_name(err));
        ESP_LOGE(TAG, "%s", info->err);
        esp_wifi_set_mode(WIFI_MODE_STA);
        net_set_paused(false);
        return false;
    }

    /* DHCP option 114 (RFC 8910): newer phones open the page without probing. */
    esp_netif_t *apif = esp_netif_get_handle_from_ifkey("WIFI_AP_DEF");
    if (apif) {
        static char uri[] = "http://" AP_IP "/";
        esp_netif_dhcps_stop(apif);
        esp_netif_dhcps_option(apif, ESP_NETIF_OP_SET, ESP_NETIF_CAPTIVEPORTAL_URI, uri, strlen(uri));
        esp_netif_dhcps_start(apif);
    }

    s_dns_stop = false;
    xTaskCreatePinnedToCore(dns_task, "dns", 3072, NULL, 3, &s_dns_task, 0);
    err = start_http();
    if (err != ESP_OK) {
        snprintf(info->err, sizeof info->err, "web page: %s", esp_err_to_name(err));
        ESP_LOGE(TAG, "%s", info->err);
        portal_stop();
        return false;
    }
    s_last_hit_us = esp_timer_get_time();
    s_running = true;
    set_status(PORTAL_WAITING, "%s", "");
    ESP_LOGI(TAG, "hotspot %s on channel %d, %d networks seen", info->ssid, ap.ap.channel, s_n_nets);
    return true;
}

void portal_stop(void)
{
    if (s_httpd) {
        httpd_stop(s_httpd);
        s_httpd = NULL;
    }
    s_dns_stop = true;
    for (int i = 0; i < 30 && s_dns_task; i++) vTaskDelay(pdMS_TO_TICKS(100));
    esp_wifi_set_mode(WIFI_MODE_STA);
    net_set_paused(false);
    s_running = false;
    if (s_lock) set_status(PORTAL_OFF, "%s", "");
}
