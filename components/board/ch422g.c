#include "ch422g.h"
#include "esp_check.h"

#define CH422G_CMD_SET   0x24 /* system parameter: bit0 = enable IO0-7 as outputs */
#define CH422G_CMD_WR_IO 0x38 /* write IO0-7 output levels */

static const char *TAG = "ch422g";
static i2c_master_dev_handle_t s_set, s_io;
static uint8_t s_out;

static esp_err_t add(i2c_master_bus_handle_t bus, uint8_t addr, i2c_master_dev_handle_t *out)
{
    i2c_device_config_t cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = addr,
        .scl_speed_hz = 400000,
    };
    return i2c_master_bus_add_device(bus, &cfg, out);
}

esp_err_t ch422g_init(i2c_master_bus_handle_t bus)
{
    ESP_RETURN_ON_ERROR(add(bus, CH422G_CMD_SET, &s_set), TAG, "add set");
    ESP_RETURN_ON_ERROR(add(bus, CH422G_CMD_WR_IO, &s_io), TAG, "add io");
    uint8_t v = 0x01;
    return i2c_master_transmit(s_set, &v, 1, 100);
}

esp_err_t ch422g_write(uint8_t outputs)
{
    s_out = outputs;
    return i2c_master_transmit(s_io, &outputs, 1, 100);
}

uint8_t ch422g_outputs(void) { return s_out; }
