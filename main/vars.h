#pragma once
#include <stdbool.h>
#include "freertos/FreeRTOS.h"

typedef enum
{
   EVT_NONE,
   EVT_BUTTON_PRESS,
   EVT_BUTTON_RELEASE,
   EVT_BUTTON_CLICK,
   EVT_BUTTON_DOUBLE_CLICK,
   EVT_BUTTON_LONG_PRESS,
}TEventID;

typedef struct
{
  TEventID id;
  uint32_t val;
}TEvent;

extern bool ledval;
