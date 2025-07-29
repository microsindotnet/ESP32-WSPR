#pragma once
#include "driver/gpio.h"
#include "vars.h"

#define DEBUG_PIN       0  // отладочный пин
#define BEEPER_BTN      1  // пищалка, активируется единичкой 
#define START_BTN       2  // кнопка запуска передачи WSPR 
#define SI5351_EN       3  // синтезатор si5351, включение питания
#define SENDER_ON_PIN   5  // единичка включает передатчик 
#define SDA_GPIO        6  // синтезатор si5351, данные I2C (==CONFIG_GPIO_SDA_PIN)
#define SCL_GPIO        7  // синтезатор si5351, такты I2C (==CONFIG_GPIO_SCL_PIN)
#define LED_PIN         8  // "смещение передатчик", активный уровень 0, зажигается при передаче.
#define TIME_SET_BTN    9  // кнопка для установки времени (BOOT_PIN)

#define LED(n) ledval = !n;gpio_set_level(LED_PIN, ledval)
#define LED_INV() {ledval?gpio_set_level(LED_PIN, 0):gpio_set_level(LED_PIN, 1);ledval = !ledval;}
#define DEBUG(n) {if (n) {gpio_set_level(DEBUG_PIN, 1);} else {gpio_set_level(DEBUG_PIN, 0);}}
#define SENDER(n) gpio_set_level(SENDER_ON_PIN, n?0:1) // 0 - включен, 1 - выключен
