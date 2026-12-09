#include "settings.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "board.h"
#include "esp_log.h"
#include "nvs.h"

static const char *TAG = "settings";

static void defaults(settings_t *s)
{
    memset(s, 0, sizeof *s);
    strcpy(s->home_icao, "KVKX");
    strcpy(s->home_name, "Potomac Airfield");
    s->home_lat = 38.7486;
    s->home_lon = -76.9559;
    strcpy(s->station[0], "KADW");
    strcpy(s->station_label[0], "Andrews");
    strcpy(s->station[1], "KDCA");
    strcpy(s->station_label[1], "Reagan National");
    strcpy(s->tz, "EST5EDT,M3.2.0,M11.1.0");
    strcpy(s->tz_label, "Eastern");
    strcpy(s->pilot, "Matt");
}

static void get(nvs_handle_t h, const char *key, char *dst, size_t len)
{
    size_t n = len;
    if (nvs_get_str(h, key, dst, &n) != ESP_OK) {
        /* missing or too long: keep the default already in dst */
    }
}

void settings_load(settings_t *s)
{
    defaults(s);
    nvs_handle_t h;
    if (nvs_open("cfg", NVS_READONLY, &h) != ESP_OK) return; /* nothing saved yet */
    get(h, "ssid", s->wifi_ssid, sizeof s->wifi_ssid);
    get(h, "pass", s->wifi_pass, sizeof s->wifi_pass);
    get(h, "home", s->home_icao, sizeof s->home_icao);
    get(h, "home_name", s->home_name, sizeof s->home_name);
    char num[24] = "";
    get(h, "lat", num, sizeof num);
    if (num[0]) s->home_lat = atof(num);
    num[0] = 0;
    get(h, "lon", num, sizeof num);
    if (num[0]) s->home_lon = atof(num);
    get(h, "wx0", s->station[0], sizeof s->station[0]);
    get(h, "wx0_label", s->station_label[0], sizeof s->station_label[0]);
    get(h, "wx1", s->station[1], sizeof s->station[1]);
    get(h, "wx1_label", s->station_label[1], sizeof s->station_label[1]);
    get(h, "tz", s->tz, sizeof s->tz);
    get(h, "tz_label", s->tz_label, sizeof s->tz_label);
    get(h, "pilot", s->pilot, sizeof s->pilot);
    nvs_close(h);
}

static void put(nvs_handle_t h, const char *key, const char *val)
{
    char cur[128];
    size_t n = sizeof cur;
    if (nvs_get_str(h, key, cur, &n) == ESP_OK && !strcmp(cur, val)) return;
    nvs_set_str(h, key, val);
}

bool settings_save(const settings_t *s)
{
    nvs_handle_t h;
    if (nvs_open("cfg", NVS_READWRITE, &h) != ESP_OK) return false;
    put(h, "ssid", s->wifi_ssid);
    put(h, "pass", s->wifi_pass);
    put(h, "home", s->home_icao);
    put(h, "home_name", s->home_name);
    char num[24];
    snprintf(num, sizeof num, "%.4f", s->home_lat);
    put(h, "lat", num);
    snprintf(num, sizeof num, "%.4f", s->home_lon);
    put(h, "lon", num);
    put(h, "wx0", s->station[0]);
    put(h, "wx0_label", s->station_label[0]);
    put(h, "wx1", s->station[1]);
    put(h, "wx1_label", s->station_label[1]);
    put(h, "tz", s->tz);
    put(h, "tz_label", s->tz_label);
    put(h, "pilot", s->pilot);
    board_flash_write_begin();
    esp_err_t err = nvs_commit(h);
    board_flash_write_end();
    nvs_close(h);
    if (err != ESP_OK) ESP_LOGE(TAG, "commit: %s", esp_err_to_name(err));
    return err == ESP_OK;
}

bool settings_has_wifi(const settings_t *s) { return s->wifi_ssid[0] != 0; }
