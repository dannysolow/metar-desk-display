#pragma once
#include "esp_err.h"
#include "esp_lcd_panel_ops.h"
#include "lvgl.h"

#define BOARD_LCD_H_RES 800
#define BOARD_LCD_V_RES 480

/* Panel pixel clock. 14 MHz gives ~34 fps on this panel and leaves PSRAM headroom
 * for Wi-Fi. Waveshare's demo uses 16 MHz. */
#define BOARD_LCD_PCLK_HZ      (14 * 1000 * 1000)
/* Pixel clock used while writing flash (OTA, NVS) to cut PSRAM bandwidth. */
#define BOARD_LCD_PCLK_SAFE_HZ (6 * 1000 * 1000)

/* Brings up I2C, the IO expander, the RGB panel, GT911 touch, LVGL and the backlight.
 * Returns the LVGL display. Call once from app_main. */
esp_err_t board_init(lv_display_t **out_disp);

esp_lcd_panel_handle_t board_panel(void);

/* Wrap flash-heavy work (OTA chunk writes, bulk NVS) to avoid panel drift. */
void board_flash_write_begin(void);
void board_flash_write_end(void);
