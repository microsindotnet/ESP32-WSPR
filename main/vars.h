#pragma once
#include <stdbool.h>
#include <time.h>
#include "freertos/FreeRTOS.h"

typedef enum
{
   EVT_NONE,
   EVT_TIME_SET_BTN_PRESS,
   EVT_TIME_SET_BTN_RELEASE,
   EVT_TIME_SET_BTN_CLICK,
   EVT_TIME_SET_BTN_DOUBLE_CLICK,
   EVT_TIME_SET_BTN_LONG_PRESS,
   EVT_START_BTN_PRESS,
   EVT_START_BTN_RELEASE,
   EVT_START_BTN_CLICK,
   EVT_START_BTN_DOUBLE_CLICK,
   EVT_START_BTN_LONG_PRESS,
   EVT_BEEP
}TEventID;

typedef struct
{
  TEventID id;
  uint32_t val;
}TEvent;

extern bool ledval;
extern time_t ds3231time;
extern struct tm ds3231timeinfo;
