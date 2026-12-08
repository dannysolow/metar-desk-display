idf_component_register(
    SRCS "board.c" "ch422g.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_lcd esp_driver_i2c esp_driver_gpio esp_lcd_touch esp_lcd_touch_gt911 esp_lvgl_port lvgl
    PRIV_REQUIRES esp_timer)
