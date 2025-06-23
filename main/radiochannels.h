#pragma once
#include <stdint.h>

#define CHANNEL_MIN  1
#define CHANNEL_MAX  10

extern uint16_t const chfreq[CHANNEL_MAX];
extern uint32_t rfSSBTX;   // Middle TX freq
extern int16_t bforxtemp;
