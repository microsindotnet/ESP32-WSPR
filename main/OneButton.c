// -----
// OneButton.c - библиотека для определения нажатий на кнопку,
// двойных нажатий и долгих нажатий.
// Код защищен лицензией стиля BSD, см.:
// http://www.mathertel.de/License.aspx
// Дополнительная информация:
// http://www.mathertel.de/Arduino
// -----
// Историю изменения библиотеки см. в файле OneButton.h.
// -----
#include <stddef.h>
#include "esp_log.h"
#include "OneButton.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/timers.h"
#include "pins.h"

#define BUTT_CHECK_INTERVAL_MS 10
#define MAX_BUTTONS 2

typedef struct
{
   uint8_t pin;
   TimerHandle_t th;
   TOb ob;
}TButton;

static TButton b[MAX_BUTTONS] = 
{
   {
      .pin = TIME_SET_BTN,
      .th = NULL
   },
   {
      .pin = START_BTN,
      .th = NULL
   }
};

static inline uint8_t pin_to_idx (uint8_t pin)
{
   return TIME_SET_BTN == pin ? 0 : 1;
}

static inline uint8_t th_to_idx (TimerHandle_t th)
{
   return th == b[0].th ? 0 : 1;
}

// ----- Функция машины состояний -----
// Функция OBtick должна вызываться периодически, с интервалом времени
// порядка 10 мс (допустимо 1..10 мс) - чтобы библиотека могла
// обработать события кнопки.
static void OBtick(TimerHandle_t tmr)
{
   uint8_t buttonidx = th_to_idx(tmr);
   TOb *pob = &b[buttonidx].ob;
   uint8_t pin = b[buttonidx].pin;

   // Детектирование входных данных
   bool buttonLevel;                   // текущий входной сигнал кнопки.
   uint32_t now = pdTICKS_TO_MS(xTaskGetTickCount()); // текущее (относительное) время в миллисекундах.
   
   // buttonLevel: 0 кнопка нажата, 1 кнопка отпущена:
   buttonLevel = gpio_get_level(pin) ? true : false;

   // Реализация машины состояний
   if (pob->state == 0)
   { // Ожидание нажатия на кнопку.
      if (buttonLevel == false)
      {
         pob->state = 1;       // переход в состояние state 1
         pob->startTime = now; // запоминание точки отсчета времени
      }
   }
   else if (pob->state == 1)
   { // Ожидание отпускания кнопки.
      if ((buttonLevel == true) && (now < pob->startTime + DEBOUNCE_TICKS_DEFAULT))
      {
         // Кнопка была отпущена достаточно быстро, чтобы можно было
         // считать это дребезгом контактов. Поэтому происходит
         // переход в начальное состояние, без каких-либо вызовов функций.
         pob->state = 0;
      }
      else if (buttonLevel == true)
      {
         pob->state = 2; // переход в состояние state 2
      }
      else if ((buttonLevel == false) && (now > pob->startTime + pob->pressTicks))
      {
         pob->isLongPressed = true;  // зарегистрировать долгое нажатие
         if (pob->_pressFunc)
            pob->_pressFunc();
         if (pob->_longPressStartFunc)
            pob->_longPressStartFunc();
         if (pob->_duringLongPressFunc)
            pob->_duringLongPressFunc();
         pob->state = 6; // переход в состояние state 6
      }
      else
      {
         // Ожидание, пока остаемся в этом состоянии.
      }
   }
   else if (pob->state == 2)
   {
      // Ожидание вторичного нажатия на кнопку или истечения таймаута.
      if (now > pob->startTime + pob->clickTicks)
      {
         // Это было простое короткое нажатие
         if (pob->_clickFunc)
            pob->_clickFunc();
         pob->state = 0; // возврат в исходное состояние.
      }
      else if (buttonLevel == false)
      {
         pob->state = 3; // переход в состояние state 3
      }
   }
   else if (pob->state == 3)
   {  // Ожидание завершающего опускания кнопки.
      if (buttonLevel == true)
      {
         // это была последовательность двойного клика.
         if (pob->_doubleClickFunc)
            pob->_doubleClickFunc();
         pob->state = 0; // возврат в исходное состояние.
      }
   }
   else if (pob->state == 6)
   { // Ожидание опускания кнопки после долгого нажатия.
      if (buttonLevel == true)
      {
         pob->isLongPressed = false; // Отслеживание состояния долгого нажатия.
         if(pob->_longPressStopFunc)
            pob->_longPressStopFunc();
         pob->state = 0; // возврат в исходное состояние.
      }
      else
      {
         // Кнопка была нажата длительное время.
         pob->isLongPressed = true;  // Отслеживание состояния долгого нажатия.
         if (pob->_duringLongPressFunc)
            pob->_duringLongPressFunc();
      }
   }
}

void OBInit (uint8_t pin)
{
  TButton *pb = NULL;

  for (uint8_t buttonidx=0; buttonidx<MAX_BUTTONS; buttonidx++)
  {
    if (b[buttonidx].pin == pin)
    {
      pb = &b[buttonidx];
      break;
    }
  }
  ESP_ERROR_CHECK(pb ? ESP_OK : ESP_ERR_INVALID_ARG);

  //Настройка порта кнопки:
  gpio_config_t pincfg =
  {   .pin_bit_mask = BIT(pb->pin),
      .mode         = GPIO_MODE_INPUT,
      .pull_up_en   = GPIO_PULLUP_ENABLE,
      .intr_type    = GPIO_INTR_DISABLE };
   ESP_ERROR_CHECK(gpio_config(&pincfg));

   TOb *pob = &pb->ob;
   //Инициализация значений по умолчанию для кнопки:
   pob->clickTicks = SHORT_TICKS_DEFAULT;
   pob->pressTicks = LONG_TICKS_DEFAULT;
   pob->state = 0;         // Начальное состояние state 0: в нем ожидается первое нажатие
                           // на кнопку.
   pob->isLongPressed = false;  // Флаг, отслеживающий долгое нажатие.
   pob->_doubleClickFunc = NULL;
   pob->_pressFunc = NULL;
   pob->_longPressStartFunc = NULL;
   pob->_longPressStopFunc = NULL;
   pob->_duringLongPressFunc = NULL;
   pb->th = xTimerCreate("", pdMS_TO_TICKS(BUTT_CHECK_INTERVAL_MS), pdTRUE, NULL, OBtick);
   ESP_ERROR_CHECK(pb->th ? ESP_OK : ESP_ERR_NO_MEM);
   ESP_ERROR_CHECK(pdPASS == xTimerStart(pb->th, 0) ? ESP_OK : ESP_FAIL);
}

// Установка количества тиков (или миллисекунд, если вызовы tick происходят
// раз в миллисекунду), которое должно пройти, чтобы было детектировано
// короткое нажатие на кнопку.
inline void OBSetClickTicks(uint8_t pin, int ticks)
{ 
  b[pin_to_idx(pin)].ob.clickTicks = ticks;
}

// Установка количества тиков (или миллисекунд, если вызовы tick происходят
// раз в миллисекунду), которое должно пройти, чтобы было детектировано
// долгое по времени нажатие на кнопку.
inline void OBSetPressTicks(uint8_t pin, int ticks)
{
  b[pin_to_idx(pin)].ob.pressTicks = ticks;
}

// Сохранение указателя на функцию для обработки события клика.
inline void OBAttachClick(uint8_t pin, callbackFunction newFunction)
{
  b[pin_to_idx(pin)].ob._clickFunc = newFunction;
}

// Сохранение указателя на функцию для обработки события двойного клика.
inline void OBAttachDoubleClick(uint8_t pin, callbackFunction newFunction)
{
  b[pin_to_idx(pin)].ob._doubleClickFunc = newFunction;
}

// Сохранение указателя на функцию для обработки события начала
// длинного нажатия.
inline void OBAttachLongPressStart(uint8_t pin, callbackFunction newFunction)
{
  b[pin_to_idx(pin)].ob._longPressStartFunc = newFunction;
}

// Сохранение указателя на функцию для обработки события завершения
// длинного нажатия.
inline void OBAttachLongPressStop(uint8_t pin, callbackFunction newFunction)
{
  b[pin_to_idx(pin)].ob._longPressStopFunc = newFunction;
}

// Сохранение указателя на функцию для обработки события
// длинного нажатия.
inline void OBAttachDuringLongPress(uint8_t pin, callbackFunction newFunction)
{
  b[pin_to_idx(pin)].ob._duringLongPressFunc = newFunction;
}

// Функция для получения состояния длинного нажатия:
inline bool OBIsLongPressed(uint8_t pin)
{
  return b[pin_to_idx(pin)].ob.isLongPressed;
}
