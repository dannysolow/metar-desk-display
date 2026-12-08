#pragma once
#include "driver/i2c_master.h"
#include "esp_err.h"

/* CH422G I/O expander on the Waveshare ESP32-S3-Touch-LCD-7.
 * It has no register map: each "I2C address" is a command. */
#define CH422G_EXIO_TP_RST   (1u << 1)  /* touch reset */
#define CH422G_EXIO_DISP     (1u << 2)  /* backlight enable */
#define CH422G_EXIO_LCD_RST  (1u << 3)  /* LCD reset */
#define CH422G_EXIO_SD_CS    (1u << 4)
#define CH422G_EXIO_USB_SEL  (1u << 5)  /* high = USB to ESP32 (not CAN) */

esp_err_t ch422g_init(i2c_master_bus_handle_t bus);
esp_err_t ch422g_write(uint8_t outputs);
uint8_t ch422g_outputs(void);
