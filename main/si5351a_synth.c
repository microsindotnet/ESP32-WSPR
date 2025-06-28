#include <stdint.h>
#include "driver/i2c_master.h"
#include "esp_log.h"
#include "si5351a_synth.h"
#include "si5351a.h"
#include "radiochannels.h"
#include "pins.h"
#include "nvsapp.h"
#include "settings.h"
#include "cmd_console.h"
#include "i2capp.h"

//#define SISYNTH_DEV_ADDR (0x60 << 1)
#define SISYNTH_DEV_ADDR 0x60

static const char *TAG = "si5351a_synth";

///////////////////////////////////////////////////////////////
// Настройка PLL коэффициентами mult, num и denom
// mult  = 15..90
// num   = 0..1,048,575 (0xFFFFF)
// denom = 0..1,048,575 (0xFFFFF)
static void setupPLL (uint8_t pll,
                      uint8_t mult,
                      uint32_t num,
                      uint32_t denom)
{
   // Конфигурационные регистры PLL:
   uint32_t P1;
   uint32_t P2;
   uint32_t P3;

   P1 = (uint32_t)(128 * ((float)num / (float)denom));
   P1 = (uint32_t)(128 * (uint32_t)(mult) + P1 - 512);
   P2 = (uint32_t)(128 * ((float)num / (float)denom));
   P2 = (uint32_t)(128 * num - denom * P2);
   P3 = denom;

   i2cSendRegister(pll+0, (uint8_t)( (P3 & 0x0000FF00) >> 8));
   i2cSendRegister(pll+1, (uint8_t)( (P3 & 0x000000FF)));
   i2cSendRegister(pll+2, (uint8_t)( (P1 & 0x00030000) >> 16));
   i2cSendRegister(pll+3, (uint8_t)( (P1 & 0x0000FF00) >> 8));
   i2cSendRegister(pll+4, (uint8_t)( (P1 & 0x000000FF)));
   i2cSendRegister(pll+5, (uint8_t)(((P3 & 0x000F0000) >> 12)
                                   |((P2 & 0x000F0000) >> 16)));
   i2cSendRegister(pll+6, (uint8_t)( (P2 & 0x0000FF00) >> 8));
   i2cSendRegister(pll+7, (uint8_t)( (P2 & 0x000000FF)));
}

///////////////////////////////////////////////////////////////
// Настройка MultiSynth с делителями integer и R.
// Делитель R это значение бита, которое накладывается
// операцией логического ИЛИ на соответствующий регистр,
// это определено макросами #define в файле si5351a.h.
static void setupMultisynth (uint8_t synth,
                             uint32_t divider,
                             uint8_t rDiv)
{
   // Конфигурационные регистры синтезатора:
   uint32_t P1;
   uint32_t P2;
   uint32_t P3;

   P1 = 128 * divider - 512;
   // Установка P2 = 0, P3 = 1 задает целое число для делителя:
   P2 = 0;
   P3 = 1;

   i2cSendRegister(synth+0, (uint8_t)( (P3 & 0x0000FF00) >> 8));
   i2cSendRegister(synth+1, (uint8_t)( (P3 & 0x000000FF)));
   i2cSendRegister(synth+2, (uint8_t)(((P1 & 0x00030000) >> 16)
                                    | rDiv));
   i2cSendRegister(synth+3, (uint8_t)( (P1 & 0x0000FF00) >> 8));
   i2cSendRegister(synth+4, (uint8_t)( (P1 & 0x000000FF)));
   i2cSendRegister(synth+5, (uint8_t)(((P3 & 0x000F0000) >> 12)
                                    | ((P2 & 0x000F0000) >> 16)));
   i2cSendRegister(synth+6, (uint8_t)( (P2 & 0x0000FF00) >> 8));
   i2cSendRegister(synth+7, (uint8_t)( (P2 & 0x000000FF)));
}

///////////////////////////////////////////////////////////////
// Выключает выход Si5351a. Пример выключения выхода CLK0:
// si5351aOutputOff(SI_CLK0_CONTROL);
void si5351aOutputOff (uint8_t clk)
{
   // Значения бит для аргумента см. в апноуте SiLabs AN619.
   // Здесь константа 0x80 выключает выходной каскад.
   i2cSendRegister(clk, 0x80);
}

///////////////////////////////////////////////////////////////
// Включает выход CLKx и устанавливает на нем указанную
// частоту (параметр frequency) в Гц на основе блока PLLA
// или PLLB. Частота может быть установлена в диапазоне
// от 1 МГц до 150 МГц.
// frequency: частота в Гц
// CLKx: 0 или 2
void si5351aSetFrequency(double frequency, uint8_t CLKx)
{
   uint32_t pllFreq;
   uint32_t xtalFreq = nvdata.xtalfreq;
   uint32_t l;
   float f;
   uint8_t mult;
   uint32_t num;
   uint32_t denom;
   uint32_t divider;
   uint8_t rdiv;
   
   frequency = frequency * nvdata.fK;
   if (frequency <= 1000000.0)
   {
      frequency *= 128;
      rdiv = SI_R_DIV_128;
   }
   else
      rdiv = SI_R_DIV_1;      
//printf("%f\n", frequency);
   // Вычисление коэффициента деления. Здесь константа 900,000,000
   // отражает максимальную внутреннюю частоту PLL 900 МГц.
   divider = (uint32_t) (900000000 / frequency + 0.5);

   // Это действие гарантирует четный коэффициент деления:
   if (divider % 2)
      divider--;   

   // Вычисление частоты PLL: делитель умножается на желаемую
   // выходную частоту:
   pllFreq = (uint32_t) (divider * frequency + 0.5);

   // Определение коэффициента умножения, чтобы получить
   // требуемую частоту PLL:
   mult = (uint8_t) (pllFreq / xtalFreq);

   l = pllFreq % xtalFreq; // Значение состоит из 3 частей:
   f = (float) l;          // mult это целая часть, которая должна быть
                           // в диапазоне 15..90.
   f *= 1048575;           // num и denom дробные части, каждый из 20 бит
   f /= xtalFreq;          // (диапазон 0 .. 1048575)
   num = (uint32_t) (f);   // Реальный коэффициент умножения равен
                           // mult + num / denom
   denom = 1048575;        // Для упрощения знаменатель установлен на
                           // максимум 1048575.

   // Настройка PLL A с вычисленным коэффициентом умножения:
   uint8_t PLLx = (CLKx == 0)?SI_SYNTH_PLL_A:SI_SYNTH_PLL_B;
   setupPLL(PLLx, mult, num, denom);
   // Настройка делителя 0 MultiSynth вычисленным значением.
   // Конечный каскад деления R может поделить частоту на коэффициент,
   // равный степени двойки, в диапазоне 1 .. 128. Это задается
   // константами от SI_R_DIV1 до SI_R_DIV128 (см. заголовочный файл
   // si5351a.h). Если Вы хотите получить на выходе частоты ниже 1 МГц,
   // то необходимо использовать последний каскад деления R.
   uint8_t synth = (CLKx == 0)?SI_SYNTH_MS_0:SI_SYNTH_MS_2;
   setupMultisynth(synth, divider, rdiv);
   // Сброс PLL, этот процесс приводит к небольшим помехам на выходе.
   // Если параметры меняются незначительно, то Вам не нужно сбрасывать
   // PLL, что избавит от лишних выбросов на выходе.
   //if(!pllInited)
   //{
   //   pllInited = true;
      // Важно: комментирование следующей строки дает чистую перестройку
      // по частоте, без выбросов на выходе.
      //i2cSendRegister(SI_PLL_RESET, 0xA0);
      // Последний шаг, включение выхода CLKx (0x4F), и установка
      // входа MultiSynthN на PLLx:
      uint8_t clkctrl = (CLKx == 0)?SI_CLK0_CONTROL:SI_CLK2_CONTROL;
      uint8_t clksrc  = (PLLx == SI_SYNTH_PLL_A)? SI_CLK_SRC_PLL_A:SI_CLK_SRC_PLL_B;
      i2cSendRegister(clkctrl, 0x4F | clksrc);
   //}
}

 void siSynth_OutEn(unsigned char enable, uint8_t CLKoutput)
{
   uint8_t clkctrl = (CLKoutput == 0)?SI_CLK0_CONTROL:SI_CLK2_CONTROL;
   uint8_t PLLx = (CLKoutput == 0)?SI_SYNTH_PLL_A:SI_SYNTH_PLL_B;
   uint8_t clksrc  = (PLLx == SI_SYNTH_PLL_A)? SI_CLK_SRC_PLL_A:SI_CLK_SRC_PLL_B;
   uint8_t regval = enable?0x4f|clksrc:0x80;
   i2cSendRegister(clkctrl, regval);
}

void startTransmitting (void)
{
   siSynth_OutEn(1, 2);
   //PTTSET(1);
}

void stopTransmitting (void)
{
   siSynth_OutEn(0, 2);
   //PTTSET(0);
}

void TransmitterSetup (double freqHz, int16_t shift)
{
   freqHz += shift;
   si5351aSetFrequency(freqHz, 2);
}

