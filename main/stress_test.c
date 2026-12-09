/* Drift stress test: exercises everything that is known to disturb an ESP32-S3
 * RGB panel (flash erase/write, NVS commits, Wi-Fi radio work, PSRAM bandwidth)
 * while the screen shows a 1 px grid. Any shift of the grid or the white border
 * is drift. */
#include "stress_test.h"
#include "board.h"

#include <string.h>
#include "esp_event.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"

static const char *TAG = "stress";

stress_stats_t g_stress = {
    .pclk_drop = false,
    .do_flash = true, .do_nvs = true, .do_scan = true, .do_hotspot = true, .do_psram = true,
    .phase = "Idle",
    .min_free_internal = UINT32_MAX,
};

/* Gap between steps, so a stutter on screen lines up with exactly one step. */
#define STEP_GAP_MS 1500

#define FLASH_CHUNK (64 * 1024)
#define PSRAM_COPY_BYTES (512 * 1024)

static TaskHandle_t s_task;

void stress_test_init(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();
    esp_netif_create_default_wifi_ap();
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());
}

static void flash_cycle(const esp_partition_t *part, uint8_t *wbuf, uint8_t *rbuf, uint32_t *offset)
{
    if (*offset + FLASH_CHUNK > part->size) {
        *offset = 0;
    }
    esp_fill_random(wbuf, FLASH_CHUNK);

    if (g_stress.pclk_drop) board_flash_write_begin();
    esp_err_t err = esp_partition_erase_range(part, *offset, FLASH_CHUNK);
    if (err == ESP_OK) err = esp_partition_write(part, *offset, wbuf, FLASH_CHUNK);
    if (g_stress.pclk_drop) board_flash_write_end();

    if (err == ESP_OK) err = esp_partition_read(part, *offset, rbuf, FLASH_CHUNK);
    if (err != ESP_OK || memcmp(wbuf, rbuf, FLASH_CHUNK) != 0) {
        g_stress.flash_errors++;
        ESP_LOGE(TAG, "flash cycle failed at 0x%lx: %s", (unsigned long)*offset, esp_err_to_name(err));
    }
    g_stress.flash_cycles++;
    *offset += FLASH_CHUNK;
}

static void nvs_cycle(void)
{
    nvs_handle_t h;
    if (nvs_open("stress", NVS_READWRITE, &h) != ESP_OK) return;
    uint8_t blob[256];
    esp_fill_random(blob, sizeof blob);
    nvs_set_u32(h, "count", g_stress.nvs_commits);
    nvs_set_blob(h, "blob", blob, sizeof blob);
    if (g_stress.pclk_drop) board_flash_write_begin();
    nvs_commit(h);
    if (g_stress.pclk_drop) board_flash_write_end();
    nvs_close(h);
    g_stress.nvs_commits++;
}

static void hotspot_cycle(uint32_t loop)
{
    /* Alternate: hotspot on for one loop, off for the next. */
    if (loop % 2 == 0) {
        wifi_config_t ap = {
            .ap = {
                .ssid = "METAR-Display-Test",
                .ssid_len = 0,
                .channel = 6,
                .authmode = WIFI_AUTH_OPEN,
                .max_connection = 2,
            },
        };
        esp_wifi_set_mode(WIFI_MODE_APSTA);
        esp_wifi_set_config(WIFI_IF_AP, &ap);
        g_stress.ap_toggles++;
    } else {
        esp_wifi_set_mode(WIFI_MODE_STA);
    }
}

static void scan_cycle(void)
{
    wifi_scan_config_t scan = { .show_hidden = true };
    if (esp_wifi_scan_start(&scan, true) == ESP_OK) {
        uint16_t n = 0;
        esp_wifi_scan_get_ap_num(&n);
        esp_wifi_clear_ap_list();
        g_stress.wifi_scans++;
    }
}

static void psram_cycle(uint8_t *a, uint8_t *b)
{
    for (int i = 0; i < 4; i++) {
        memcpy(b, a, PSRAM_COPY_BYTES);
        memcpy(a, b, PSRAM_COPY_BYTES);
    }
    g_stress.psram_copies_mb += 4;
}

/* Show the step name, then wait so the previous step's effect has settled. */
static void step(const char *name)
{
    g_stress.phase = "Pause";
    vTaskDelay(pdMS_TO_TICKS(STEP_GAP_MS));
    g_stress.phase = name;
    ESP_LOGI(TAG, "%s", name);
}

static void stress_task(void *arg)
{
    const esp_partition_t *spare = esp_ota_get_next_update_partition(NULL);
    uint8_t *wbuf = heap_caps_malloc(FLASH_CHUNK, MALLOC_CAP_SPIRAM);
    uint8_t *rbuf = heap_caps_malloc(FLASH_CHUNK, MALLOC_CAP_SPIRAM);
    uint8_t *pa = heap_caps_malloc(PSRAM_COPY_BYTES, MALLOC_CAP_SPIRAM);
    uint8_t *pb = heap_caps_malloc(PSRAM_COPY_BYTES, MALLOC_CAP_SPIRAM);
    if (!spare || !wbuf || !rbuf || !pa || !pb) {
        ESP_LOGE(TAG, "setup failed (spare partition or PSRAM alloc)");
        g_stress.flash_errors++;
        goto done;
    }
    ESP_LOGI(TAG, "using spare partition %s at 0x%lx (%lu KB)", spare->label,
             (unsigned long)spare->address, (unsigned long)(spare->size / 1024));

    int64_t start = esp_timer_get_time();
    uint32_t offset = 0;
    for (uint32_t loop = 0; g_stress.running; loop++) {
        if (g_stress.do_flash) {
            step("Flash: erase + write 64 KB");
            flash_cycle(spare, wbuf, rbuf, &offset);
        }
        if (g_stress.running && g_stress.do_nvs) {
            step("NVS: write + commit");
            nvs_cycle();
        }
        if (g_stress.running && g_stress.do_scan) {
            step("Wi-Fi: scanning networks");
            scan_cycle();
        }
        if (g_stress.running && g_stress.do_hotspot) {
            step(loop % 2 == 0 ? "Wi-Fi: hotspot ON" : "Wi-Fi: hotspot OFF");
            hotspot_cycle(loop);
        }
        if (g_stress.running && g_stress.do_psram) {
            step("PSRAM: copying 4 MB");
            psram_cycle(pa, pb);
        }
        step("Pause");

        uint32_t free_int = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
        if (free_int < g_stress.min_free_internal) g_stress.min_free_internal = free_int;
        g_stress.elapsed_s = (uint32_t)((esp_timer_get_time() - start) / 1000000);
        if (g_stress.elapsed_s >= STRESS_DURATION_S) break;
    }

done:
    g_stress.phase = "Idle";
    esp_wifi_set_mode(WIFI_MODE_STA);
    heap_caps_free(wbuf);
    heap_caps_free(rbuf);
    heap_caps_free(pa);
    heap_caps_free(pb);
    g_stress.running = false;
    g_stress.finished = true;
    ESP_LOGI(TAG, "done: %lu s, %lu flash cycles (%lu errors), %lu NVS commits, %lu scans",
             (unsigned long)g_stress.elapsed_s, (unsigned long)g_stress.flash_cycles,
             (unsigned long)g_stress.flash_errors, (unsigned long)g_stress.nvs_commits,
             (unsigned long)g_stress.wifi_scans);
    s_task = NULL;
    vTaskDelete(NULL);
}

void stress_test_start(void)
{
    if (s_task) return;
    g_stress.running = true;
    g_stress.finished = false;
    g_stress.elapsed_s = g_stress.flash_cycles = g_stress.flash_errors = 0;
    g_stress.nvs_commits = g_stress.wifi_scans = g_stress.ap_toggles = 0;
    g_stress.psram_copies_mb = 0;
    g_stress.min_free_internal = UINT32_MAX;
    /* Core 0, where Wi-Fi and flash work would run in the real firmware. */
    xTaskCreatePinnedToCore(stress_task, "stress", 6144, NULL, 3, &s_task, 0);
}

void stress_test_stop(void)
{
    g_stress.running = false;
}
