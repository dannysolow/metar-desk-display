idf_component_register(
    SRCS "main.c" "app.c" "net.c" "settings.c" "bringup_ui.c" "stress_test.c" "screen_preview.c" "portal.c" "ota.c"
    INCLUDE_DIRS "."
    REQUIRES board ui metar update lvgl esp_lvgl_port nvs_flash esp_wifi esp_netif esp_event app_update esp_partition spi_flash esp_psram esp_timer esp_http_client esp-tls mbedtls esp_http_server json
    EMBED_TXTFILES "portal.html")
