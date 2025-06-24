// -----
// OneButton.h - библиотека для определения нажатий на кнопку,
// двойных нажатий и долгих нажатий. Это порт для проектов на
// языке C (WinAVR, AVR Studio). 
// Copyright (c) by Matthias Hertel, http://www.mathertel.de
// Код защищен лицензией стиля BSD, см.:
// http://www.mathertel.de/License.aspx
// Дополнительная информация:
// http://www.mathertel.de/Arduino
// -----
// 02.10.2010 начало создания
// 21.04.2011 оформление кода в библиотеку
// 01.12.2011 изменен заголовочный файл, чтобы он был совместим
//            со средой разработки Arduino 1.0.
// 23.03.2014 улучшена обработка долгих нажатий путем добавления
//            функций обратного вызова (callback) longPressStart
//            и longPressStop 
// 21.09.2015 Добавлено простейшее подавление дребезга контактов.
// -----
#pragma once
#include <stdint.h>
#include <stdbool.h>

typedef void (*callbackFunction)(void);

// Количество тиков для подавления дребезга:
#define DEBOUNCE_TICKS_DEFAULT   50
// Количество тиков, которое должно пройти, чтобы
// было засчитано короткое нажатие на кнопку:
#define SHORT_TICKS_DEFAULT      600
// Количество тиков, которое должно пройти, чтобы
// было засчитано длинное нажатие на кнопку.
#define LONG_TICKS_DEFAULT       1000

typedef struct _TOb
{
// Переменные ниже хранят информацию машины состояний, сохраняющуюся
// между отдельными вызовами tick(). Они инициализируются один раз
// при старте программы, и обновляются каждый раз при вызове функции
// tick().
   int clickTicks;
   int pressTicks;
   bool isLongPressed;
   uint8_t state;
   unsigned long startTime; // Эта переменная будет установлена в state 1.
// Эти переменные хранят указатели на функции обратного вызова,
// которые определит пользователь для обработки событий кнопки.
   callbackFunction _clickFunc;
   callbackFunction _doubleClickFunc;
   callbackFunction _pressFunc;
   callbackFunction _longPressStartFunc;
   callbackFunction _longPressStopFunc;
   callbackFunction _duringLongPressFunc;
}TOb;

void OBInit (uint8_t pin);

/////////////////////////////////////////////////////////////////////////  
// ----- Установка параметров времени выполнения -----

// Установка количества миллисекунд, после которых
// считается, что был одиночный клик.
void OBSetClickTicks(uint8_t pin, int ticks);

// Установка количества миллисекунд, после которых
// считается, что было длинное нажатие.
void OBSetPressTicks(uint8_t pin, int ticks);

/////////////////////////////////////////////////////////////////////////  
// ----- Подключение функций, которые будут вызваны, когда
//       кнопка будет нажиматься определенным образом. -----
void OBAttachClick(uint8_t pin, callbackFunction newFunction);
void OBAttachDoubleClick(uint8_t pin, callbackFunction newFunction);
void OBAttachLongPressStart(uint8_t pin, callbackFunction newFunction);
void OBAttachLongPressStop(uint8_t pin, callbackFunction newFunction);
void OBAttachDuringLongPress(uint8_t pin, callbackFunction newFunction);
bool OBIsLongPressed(uint8_t pin);
