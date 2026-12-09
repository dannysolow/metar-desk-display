#include "ota.h"
#include "net.h"

#include <stdio.h>
#include <string.h>
#include "board.h"
#include "esp_app_desc.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "mbedtls/sha256.h"
#include "nvs.h"
#include "release.h"

static const char *TAG = "ota";

#define LATEST_URL "https://api.github.com/repos/dannysolow/metar-desk-display/releases/latest"
#define CHUNK      4096

static char s_bad[32]; /* version that was rolled back, never retried */

void ota_boot(void)
{
    nvs_handle_t h;
    if (nvs_open("ota", NVS_READWRITE, &h) != ESP_OK) return;
    size_t n = sizeof s_bad;
    if (nvs_get_str(h, "bad", s_bad, &n) != ESP_OK) s_bad[0] = 0;

    const esp_partition_t *inv = esp_ota_get_last_invalid_partition();
    esp_app_desc_t d;
    if (inv && esp_ota_get_partition_description(inv, &d) == ESP_OK &&
        strcmp(d.version, s_bad) != 0 && strcmp(d.version, esp_app_get_description()->version) != 0) {
        snprintf(s_bad, sizeof s_bad, "%s", d.version);
        ESP_LOGW(TAG, "%s was rolled back; won't install it again", s_bad);
        nvs_set_str(h, "bad", s_bad);
        board_flash_write_begin();
        nvs_commit(h);
        board_flash_write_end();
    }
    nvs_close(h);
}

bool ota_pending_verify(void)
{
    esp_ota_img_states_t st;
    return esp_ota_get_state_partition(esp_ota_get_running_partition(), &st) == ESP_OK &&
           st == ESP_OTA_IMG_PENDING_VERIFY;
}

/* Opens url, following GitHub's redirect to its download host. Returns content length or -1. */
static long open_following(esp_http_client_handle_t c)
{
    for (int hops = 0; hops < 5; hops++) {
        if (esp_http_client_open(c, 0) != ESP_OK) return -1;
        long len = esp_http_client_fetch_headers(c);
        int status = esp_http_client_get_status_code(c);
        if (status == 200) return len;
        if (status == 301 || status == 302 || status == 303 || status == 307 || status == 308) {
            esp_http_client_flush_response(c, NULL);
            if (esp_http_client_set_redirection(c) != ESP_OK) return -1;
            esp_http_client_close(c);
            continue;
        }
        ESP_LOGW(TAG, "download: HTTP %d", status);
        return -1;
    }
    return -1;
}

static bool download(const release_t *r, char *buf, ota_progress_fn progress)
{
    const esp_partition_t *part = esp_ota_get_next_update_partition(NULL);
    if (!part || r->size > (long)part->size) {
        ESP_LOGE(TAG, "no room: %ld bytes", r->size);
        return false;
    }
    char ua[64];
    snprintf(ua, sizeof ua, "metar-desk-display/%s", esp_app_get_description()->version);
    esp_http_client_config_t cfg = {
        .url = r->url,
        .user_agent = ua,
        .timeout_ms = 30000,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .buffer_size = CHUNK,
        .buffer_size_tx = 2048, /* the signed download URL is long */
    };
    esp_http_client_handle_t c = esp_http_client_init(&cfg);
    if (!c) return false;

    bool ok = false;
    esp_ota_handle_t ota = 0;
    mbedtls_sha256_context sha;
    mbedtls_sha256_init(&sha);
    mbedtls_sha256_starts(&sha, 0);

    long len = open_following(c);
    if (len >= 0 && len != r->size) ESP_LOGW(TAG, "length %ld, release says %ld", len, r->size);
    if (len < 0) goto out;
    if (esp_ota_begin(part, OTA_WITH_SEQUENTIAL_WRITES, &ota) != ESP_OK) goto out;

    long total = 0;
    int last_pct = -1;
    for (;;) {
        int n = esp_http_client_read(c, buf, CHUNK);
        if (n < 0) {
            ESP_LOGW(TAG, "read failed at %ld", total);
            goto out;
        }
        if (n == 0) {
            if (esp_http_client_is_complete_data_received(c) || total >= r->size) break;
            ESP_LOGW(TAG, "connection closed at %ld", total);
            goto out;
        }
        if (total + n > r->size) {
            ESP_LOGW(TAG, "more data than expected");
            goto out;
        }
        mbedtls_sha256_update(&sha, (const unsigned char *)buf, n);
        if (esp_ota_write(ota, buf, n) != ESP_OK) goto out;
        total += n;
        int pct = (int)(total * 100 / r->size);
        if (progress && pct / 5 != last_pct / 5) {
            last_pct = pct;
            progress(r->tag, pct);
        }
    }

    unsigned char got[32];
    mbedtls_sha256_finish(&sha, got);
    if (total != r->size || memcmp(got, r->sha256, 32) != 0) {
        ESP_LOGE(TAG, "checksum mismatch (%ld of %ld bytes)", total, r->size);
        goto out;
    }
    esp_err_t err = esp_ota_end(ota); /* also checks the image itself */
    ota = 0;
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "image invalid: %s", esp_err_to_name(err));
        goto out;
    }
    board_flash_write_begin();
    err = esp_ota_set_boot_partition(part);
    board_flash_write_end();
    ok = err == ESP_OK;
out:
    if (ota) esp_ota_abort(ota);
    mbedtls_sha256_free(&sha);
    esp_http_client_close(c);
    esp_http_client_cleanup(c);
    return ok;
}

ota_result_t ota_check(char *buf, size_t cap, ota_progress_fn progress)
{
    if (net_https_get(LATEST_URL, buf, cap) < 0) return OTA_FAILED;
    release_t r;
    if (!release_parse_json(buf, &r)) {
        ESP_LOGW(TAG, "no usable release: %.80s", buf);
        return OTA_FAILED;
    }
    const char *cur = esp_app_get_description()->version;
    if (release_compare(r.tag, cur) <= 0) {
        ESP_LOGI(TAG, "up to date (%s, latest %s)", cur, r.tag);
        return OTA_UP_TO_DATE;
    }
    if (s_bad[0] && release_compare(r.tag, s_bad) == 0) {
        ESP_LOGW(TAG, "%s was rolled back before; skipping", r.tag);
        return OTA_UP_TO_DATE;
    }
    ESP_LOGI(TAG, "updating %s -> %s (%ld bytes)", cur, r.tag, r.size);
    return download(&r, buf, progress) ? OTA_INSTALLED : OTA_FAILED;
}
