#include <string.h>
#include "esp_log.h"
#include "driver/gpio.h"
#include "settings.h"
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

void i2cSendRegister(uint8_t reg, uint8_t data)
{
   i2c_device_config_t i2c_dev_conf = {
      .scl_speed_hz = I2C_SPEED_HZ,
      .device_address = SISYNTH_DEV_I2C_ADDR,
   };
   i2c_master_dev_handle_t dev_handle;
   if (i2c_master_bus_add_device(i2c_bus_handle, &i2c_dev_conf, &dev_handle) != ESP_OK) {
      return;
   }

   uint8_t tmpdata[2];
   tmpdata[0] = reg;
   tmpdata[1] = data;
   esp_err_t ret = i2c_master_transmit(dev_handle, tmpdata, sizeof(tmpdata), I2C_TOOL_TIMEOUT_VALUE_MS);
   if (ret == ESP_OK) {
      //ESP_LOGI(TAG, "Write OK");
   } else if (ret == ESP_ERR_TIMEOUT) {
      ESP_LOGW(TAG, "Bus is busy");
   } else {
      ESP_LOGW(TAG, "Write Failed");
   }

   if (i2c_master_bus_rm_device(dev_handle) != ESP_OK) {
      return;
   }
}

void i2cSendRegisterBlock(uint8_t reg, uint8_t *data, uint8_t bytes)
{
   uint8_t write_buf[33];  // Max 8 data bytes + 1 address byte
   if (bytes > 8) {
      ESP_LOGE(TAG, "Write size too large");
      return;
   }
   i2c_device_config_t i2c_dev_conf = {
      .scl_speed_hz = I2C_SPEED_HZ,
      .device_address = SISYNTH_DEV_I2C_ADDR,
   };
   i2c_master_dev_handle_t dev_handle;
   if (i2c_master_bus_add_device(i2c_bus_handle, &i2c_dev_conf, &dev_handle) != ESP_OK) {
      return;
   }

   write_buf[0] = reg;
   memcpy(write_buf + 1, data, bytes);
   esp_err_t ret = i2c_master_transmit(dev_handle, write_buf, bytes+1, I2C_TOOL_TIMEOUT_VALUE_MS);
   if (ret == ESP_OK) {
      //ESP_LOGI(TAG, "Write OK");
   } else if (ret == ESP_ERR_TIMEOUT) {
      ESP_LOGW(TAG, "Bus is busy");
   } else {
      ESP_LOGW(TAG, "Write Failed");
   }

   if (i2c_master_bus_rm_device(dev_handle) != ESP_OK) {
      return;
   }
}

uint8_t i2cRecvRegister(uint8_t reg)
{
    uint8_t data_rd[1] = {0};
    esp_err_t result;

    i2c_device_config_t i2c_dev_conf = {
        //.dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = SISYNTH_DEV_I2C_ADDR,
        .scl_speed_hz = I2C_SPEED_HZ,
    };

    i2c_master_dev_handle_t dev_handle = NULL;
    result = i2c_master_bus_add_device(i2c_bus_handle, &i2c_dev_conf, &dev_handle);
    if (ESP_OK != result) {
        ESP_LOGE(TAG, "i2c_master_bus_add_device 2 fail, code %04X", result);
        return 0;
    }

    result = i2c_master_receive(dev_handle, data_rd, 1, I2C_TOOL_TIMEOUT_VALUE_MS);
    if (ESP_OK != result) {
        ESP_LOGE(TAG, "i2c_master_receive fail, code %04X", result);
        return 0;
    }

    result = i2c_master_bus_rm_device(dev_handle);
    if (ESP_OK != result) {
        ESP_LOGE(TAG, "i2c_master_bus_rm_device fail, code %04X", result);
    }

    return data_rd[0];
}

