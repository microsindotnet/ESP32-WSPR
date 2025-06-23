#include "radiochannels.h"

uint16_t const chfreq[CHANNEL_MAX] =
{
   // 211022 new channels table (kHz):
   26990,      // "56"
   27040,      // "62"
   27090,      // "68"
   27140,      // "70"
   27190,      // "74"
   27200,      // "20"
   27220,      // "22"
   27270,      // "27"
   27455,      // "04D"
   27555       // "12D"
};

uint32_t rfSSBTX;
int16_t bforxtemp;
