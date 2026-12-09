#include "board.h"
#include "bringup_ui.h"
#include "stress_test.h"

#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "esp_ota_ops.h"
#include <stdlib.h>
#include <time.h>
#include "nvs_flash.h"

static const char *TAG = "main";

void app_main(void)
{
    ESP_LOGI(TAG, "metar-desk-display %s", esp_app_get_description()->version);

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    /* US Eastern with DST rules. Becomes a setting in M3. */
    setenv("TZ", "EST5EDT,M3.2.0,M11.1.0", 1);
    tzset();

    lv_display_t *disp = NULL;
    ESP_ERROR_CHECK(board_init(&disp));

    stress_test_init();

    if (lvgl_port_lock(0)) {
        bringup_ui_create(disp);
        lvgl_port_unlock();
    }

    /* M0: the display came up, so this image is good. From M4 this moves to
     * "screen drawn + first METAR fetched". */
    esp_ota_mark_app_valid_cancel_rollback();
}
