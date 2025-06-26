#include "esp_log.h"
#include "driver/gpio.h"
#include "i2capp.h"
#include "pins.h"

static const char *TAG = "i2capp";

static gpio_num_t i2c_gpio_sda = SDA_GPIO/*CONFIG_EXAMPLE_I2C_MASTER_SDA*/;
static gpio_num_t i2c_gpio_scl = SCL_GPIO/*CONFIG_EXAMPLE_I2C_MASTER_SCL*/;

static i2c_port_t i2c_port = I2C_NUM_0;

i2c_master_bus_handle_t i2c_bus_handle;

void I2Cinit (void)
{
    i2c_master_bus_config_t i2c_bus_config = {
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .i2c_port = i2c_port,
        .scl_io_num = i2c_gpio_scl,
        .sda_io_num = i2c_gpio_sda,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };

    ESP_ERROR_CHECK(i2c_new_master_bus(&i2c_bus_config, &i2c_bus_handle));
}
