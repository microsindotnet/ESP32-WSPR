/**
  ******************************************************************************
  * @file    si5351a_synth.h
  * @brief   Драйвер синтезатора SI5351A для передачи радиопейджера.
  ******************************************************************************
  */
#ifndef __SI5351A_SYNTH_H
#define __SI5351A_SYNTH_H

#ifdef __cplusplus
 extern "C" {
#endif

#include "si5351a.h"

void siSynth_OutEn(unsigned char enable, uint8_t CLKoutput);
void startTransmitting (void);
void stopTransmitting (void);
void si5351aSetFrequency(double frequency, uint8_t CLKx);
void TransmitterSetup (double freqHz, int16_t shift);

#ifdef __cplusplus
}
#endif

#endif /* __SI5351A_SYNTH_H */

