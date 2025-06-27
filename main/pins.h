#pragma once
#include "driver/gpio.h"
#include "vars.h"

#define SI5351_EN    3 // синтезатор si5351, включение питания
#define SDA_GPIO     6  // синтезатор si5351, данные I2C (==CONFIG_GPIO_SDA_PIN)
#define SCL_GPIO     7  // синтезатор si5351, такты I2C (==CONFIG_GPIO_SCL_PIN)
#define LED_PIN      8
#define BOOT_PIN     9  // кнопка

#define LED(n) ledval = !n;gpio_set_level(LED_PIN, ledval)
#define LED_INV() {ledval?gpio_set_level(LED_PIN, 0):gpio_set_level(LED_PIN, 1);ledval = !ledval;}
