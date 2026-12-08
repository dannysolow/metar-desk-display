#include "board.h"
#include "ch422g.h"

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_check.h"
#include "esp_lcd_panel_rgb.h"
#include "esp_lcd_touch_gt911.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

static const char *TAG = "board";

/* ---- Pins (Waveshare ESP32-S3-Touch-LCD-7, 800x480 ST7262) ---- */
#define PIN_I2C_SDA   GPIO_NUM_8
#define PIN_I2C_SCL   GPIO_NUM_9
#define PIN_TP_INT    GPIO_NUM_4

#define PIN_LCD_VSYNC GPIO_NUM_3
#define PIN_LCD_HSYNC GPIO_NUM_46
#define PIN_LCD_DE    GPIO_NUM_5
#define PIN_LCD_PCLK  GPIO_NUM_7

/* data_gpio_nums[0..15] = B0..B4, G0..G5, R0..R4 */
static const int k_lcd_data_pins[16] = {
    14, 38, 18, 17, 10,         /* B0-B4 */
    39, 0, 45, 48, 47, 21,      /* G0-G5 */
    1, 2, 42, 41, 40,           /* R0-R4 */
};

/* Bounce buffer: 10 lines x 800 px x 2 B = 16 KB each (two are allocated in SRAM). */
#define LCD_BOUNCE_LINES 10

static i2c_master_bus_handle_t s_i2c;
static esp_lcd_panel_handle_t s_panel;
static esp_lcd_touch_handle_t s_touch;

esp_lcd_panel_handle_t board_panel(void) { return s_panel; }

static esp_err_t i2c_init(void)
{
    i2c_master_bus_config_t cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = PIN_I2C_SDA,
        .scl_io_num = PIN_I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    return i2c_new_master_bus(&cfg, &s_i2c);
}

/* GT911 picks its I2C address from the INT level while it leaves reset:
 * INT low -> 0x5D. Same sequence as Waveshare's demo. */
static esp_err_t expander_and_touch_reset(void)
{
    ESP_RETURN_ON_ERROR(ch422g_init(s_i2c), TAG, "ch422g init");

    uint8_t out = CH422G_EXIO_DISP | CH422G_EXIO_LCD_RST | CH422G_EXIO_USB_SEL; /* TP_RST low */
    ESP_RETURN_ON_ERROR(ch422g_write(out & ~CH422G_EXIO_DISP), TAG, "exio");    /* backlight off for now */
    vTaskDelay(pdMS_TO_TICKS(100));

    gpio_config_t int_cfg = { .pin_bit_mask = 1ULL << PIN_TP_INT, .mode = GPIO_MODE_OUTPUT };
    gpio_config(&int_cfg);
    gpio_set_level(PIN_TP_INT, 0);
    vTaskDelay(pdMS_TO_TICKS(100));

    ESP_RETURN_ON_ERROR(ch422g_write((out | CH422G_EXIO_TP_RST) & ~CH422G_EXIO_DISP), TAG, "exio");
    vTaskDelay(pdMS_TO_TICKS(200));

    gpio_reset_pin(PIN_TP_INT); /* the touch driver reconfigures it as an input */
    return ESP_OK;
}

static esp_err_t rgb_panel_init(void)
{
    esp_lcd_rgb_panel_config_t cfg = {
        .clk_src = LCD_CLK_SRC_DEFAULT,
        .timings = {
            .pclk_hz = BOARD_LCD_PCLK_HZ,
            .h_res = BOARD_LCD_H_RES,
            .v_res = BOARD_LCD_V_RES,
            .hsync_pulse_width = 4,
            .hsync_back_porch = 8,
            .hsync_front_porch = 8,
            .vsync_pulse_width = 4,
            .vsync_back_porch = 8,
            .vsync_front_porch = 8,
            .flags.pclk_active_neg = 1,
        },
        .data_width = 16,
        .bits_per_pixel = 16,
        .num_fbs = 2,
        .bounce_buffer_size_px = BOARD_LCD_H_RES * LCD_BOUNCE_LINES,
        .hsync_gpio_num = PIN_LCD_HSYNC,
        .vsync_gpio_num = PIN_LCD_VSYNC,
        .de_gpio_num = PIN_LCD_DE,
        .pclk_gpio_num = PIN_LCD_PCLK,
        .disp_gpio_num = GPIO_NUM_NC,
        .flags.fb_in_psram = 1,
    };
    for (int i = 0; i < 16; i++) {
        cfg.data_gpio_nums[i] = k_lcd_data_pins[i];
    }
    ESP_RETURN_ON_ERROR(esp_lcd_new_rgb_panel(&cfg, &s_panel), TAG, "new rgb panel");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_reset(s_panel), TAG, "reset");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_init(s_panel), TAG, "init");
    return ESP_OK;
}

/* The RGB panel's interrupts are bound to the core that creates it. Create it on
 * core 1, away from Wi-Fi (core 0), so bounce-buffer refills aren't delayed. */
typedef struct {
    SemaphoreHandle_t done;
    esp_err_t err;
} panel_task_args_t;

static void panel_task(void *arg)
{
    panel_task_args_t *a = arg;
    a->err = rgb_panel_init();
    xSemaphoreGive(a->done);
    vTaskDelete(NULL);
}

static esp_err_t touch_init(void)
{
    esp_lcd_panel_io_handle_t io;
    esp_lcd_panel_io_i2c_config_t io_cfg = ESP_LCD_TOUCH_IO_I2C_GT911_CONFIG();
    io_cfg.scl_speed_hz = 400000;
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_i2c(s_i2c, &io_cfg, &io), TAG, "touch io");

    esp_lcd_touch_config_t tp_cfg = {
        .x_max = BOARD_LCD_H_RES,
        .y_max = BOARD_LCD_V_RES,
        .rst_gpio_num = GPIO_NUM_NC, /* reset is on the expander, done above */
        .int_gpio_num = PIN_TP_INT,
    };
    return esp_lcd_touch_new_i2c_gt911(io, &tp_cfg, &s_touch);
}

esp_err_t board_init(lv_display_t **out_disp)
{
    ESP_RETURN_ON_ERROR(i2c_init(), TAG, "i2c");
    ESP_RETURN_ON_ERROR(expander_and_touch_reset(), TAG, "expander");

    panel_task_args_t args = { .done = xSemaphoreCreateBinary(), .err = ESP_FAIL };
    xTaskCreatePinnedToCore(panel_task, "panel_init", 4096, &args, 5, NULL, 1);
    xSemaphoreTake(args.done, portMAX_DELAY);
    vSemaphoreDelete(args.done);
    ESP_RETURN_ON_ERROR(args.err, TAG, "panel");

    esp_err_t terr = touch_init();
    if (terr != ESP_OK) {
        /* Keep going without touch: the display is still useful. */
        ESP_LOGE(TAG, "touch init failed: %s", esp_err_to_name(terr));
        s_touch = NULL;
    }

    lvgl_port_cfg_t port_cfg = ESP_LVGL_PORT_INIT_CONFIG();
    port_cfg.task_affinity = 1;
    port_cfg.task_stack = 8192;
    ESP_RETURN_ON_ERROR(lvgl_port_init(&port_cfg), TAG, "lvgl port");

    const lvgl_port_display_cfg_t disp_cfg = {
        .panel_handle = s_panel,
        .buffer_size = BOARD_LCD_H_RES * BOARD_LCD_V_RES,
        .double_buffer = true,
        .hres = BOARD_LCD_H_RES,
        .vres = BOARD_LCD_V_RES,
        .color_format = LV_COLOR_FORMAT_RGB565,
        .flags = {
            .buff_spiram = true,
            .direct_mode = true,
        },
    };
    const lvgl_port_display_rgb_cfg_t rgb_cfg = {
        .flags = { .bb_mode = true, .avoid_tearing = true },
    };
    lv_display_t *disp = lvgl_port_add_disp_rgb(&disp_cfg, &rgb_cfg);
    ESP_RETURN_ON_FALSE(disp, ESP_FAIL, TAG, "add disp");

    if (s_touch) {
        const lvgl_port_touch_cfg_t touch_cfg = { .disp = disp, .handle = s_touch };
        if (!lvgl_port_add_touch(&touch_cfg)) {
            ESP_LOGE(TAG, "lvgl touch add failed");
        }
    }

    /* Backlight on only after the first frame is ready, to avoid a white flash. */
    vTaskDelay(pdMS_TO_TICKS(50));
    ESP_RETURN_ON_ERROR(ch422g_write(ch422g_outputs() | CH422G_EXIO_DISP), TAG, "backlight");

    *out_disp = disp;
    return ESP_OK;
}

void board_flash_write_begin(void)
{
    esp_lcd_rgb_panel_set_pclk(s_panel, BOARD_LCD_PCLK_SAFE_HZ);
    vTaskDelay(pdMS_TO_TICKS(60)); /* takes effect at the next VSYNC */
}

void board_flash_write_end(void)
{
    esp_lcd_rgb_panel_set_pclk(s_panel, BOARD_LCD_PCLK_HZ);
}
