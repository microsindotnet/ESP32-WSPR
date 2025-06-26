08:23 22 июня 2025
За исходник взял https://github.com/danak6jq/ESP32-WSPR

09:27 23 июня 2025
Важные изменения:

1. Поменял set-target с esp32 на esp32c3.
2. Поменял номер порта I2C на I2C_NUM_0.
3. Поменял Component config → ESP System Settings → Channel for console output → (X) USB Serial/JTAG Controller.
4. Сделал подключение к Wi-Fi так, как в новом SDK v5.4.1.
5. Перенес модуль nvsapp.c из rterm, оставил там только то, что нужно, добавил настройку wifissid и wifipass.

Пока что после подключения к ntp проект виснет.

Что дальше: добавить pins.h, светодиод, кнопку, пищалку. Проработать алгоритм получения времени: либо через Интернет, либо по кнопке, индицировать это светодиодом и пищалкой. Определиться, какой модуль часов будет точным.

11:09 24 июня 2025
Разобрался с ошибкой LoadNV, добавил светодиод, кнопку. Что дальше: добавить обработку консоли, протестировать получение времени через Интернет.

Евгений: купи 5 штук DS3231MZ+TRL (https://www.chipdip.ru/product/ds3231mz-trl-maxim).

Позвонил в 495-5440008, узнал насчет микросхем, заказал на ул. Абельмановская д.3, м. Пролетарская, выход 2, 720 метров.

Дата заказа: 24 июня 2025 г.
Покупатель: Андрей
Счет по заказу: 15443346 от 24.06.2025
Сумма к оплате: 3880.00 руб.
Способ оплаты: Оплатить при получении
Способ получения: Самовывоз Москва, ул. Абельмановская, 3
Выдача заказов: Пн–Сб 9:00–20:00; Вс 10:00–18:00
Ваш менеджер: Ляпунов Дмитрий Александрович
+7 (495) 544-00-08
dmitriy.lyapunov@chipdip.ru

13:16 25 июня 2025
Зависание в register_i2cconfig, когда в main.c я добавляю si5351_write_xfer и si5351_read_xfer.

E (96) i2c: CONFLICT! driver_ng is not allowed to be used with this old driver

abort() was called at PC 0x4201933f on core 0
--- 0x4201933f: check_i2c_driver_conflict at /home/asinutkin/esp/v5.4.1/esp-idf/components/driver/i2c/i2c.c:1723

13:30 26 июня 2025
Убрал зависание register_i2cconfig, взяв инициализацию i2c из rterm. Пока не проверял Si5351.

Добавил консоль (cmd_console.c), работает. Проверил получение времени через wifi, добавил команду получения времени tget. Работает, но без переподключения к Wi-Fi, это пока не отладил. Разнес код по модулям i2capp.c, wifiapp.c, добавил модуль sleep.c (уход в сон пока не проверил). Что дальше: проверить работу Si5351 (WSPR). Добавить работу с RTC DS3231M.

--- Stack dump detected
Core  0 register dump:
MEPC    : 0x403807de  RA      : 0x403857b4  SP      : 0x3fcde220  GP      : 0x3fc8ec00  
--- 0x403807de: panic_abort at /home/asinutkin/esp/v5.4.1/esp-idf/components/esp_system/panic.c:468
--- 0x403857b4: __ubsan_include at /home/asinutkin/esp/v5.4.1/esp-idf/components/esp_system/ubsan.c:311

TP      : 0x00000000  T0      : 0x37363534  T1      : 0x7271706f  T2      : 0x33323130  
S0/FP   : 0x00000004  S1      : 0x3fcde284  A0      : 0x3fcde24c  A1      : 0x3fcde282  
A2      : 0x00000000  A3      : 0x3fcde279  A4      : 0x00000001  A5      : 0x3fc91000  
A6      : 0x7a797877  A7      : 0x76757473  S2      : 0x42000000  S3      : 0x403802dc  
--- 0x403802dc: call_start_cpu0 at /home/asinutkin/esp/v5.4.1/esp-idf/components/esp_system/port/cpu_start.c:387

S4      : 0x3fcde42c  S5      : 0x3c800000  S6      : 0x3c030000  S7      : 0xffff0000  
S8      : 0x00020020  S9      : 0x00010020  S10     : 0x00000006  S11     : 0x3fcde3c4  
T3      : 0x6e6d6c6b  T4      : 0x6a696867  T5      : 0x66656463  T6      : 0x62613938  
MSTATUS : 0x00001881  MTVEC   : 0x40380001  MCAUSE  : 0x00000002  MTVAL   : 0x00000000  
--- 0x40380001: _vector_table at /home/asinutkin/esp/v5.4.1/esp-idf/components/riscv/vectors_intc.S:54

MHARTID : 0x00000000  

.
--- Backtrace:


panic_abort (details=details@entry=0x3fcde24c "abort() was called at PC 0x4201933f on core 0") at /home/asinutkin/esp/v5.4.1/esp-idf/components/esp_system/panic.c:468
468	    asm("unimp");   // should be an invalid operation on RISC-V targets
#0  panic_abort (details=details@entry=0x3fcde24c "abort() was called at PC 0x4201933f on core 0") at /home/asinutkin/esp/v5.4.1/esp-idf/components/esp_system/panic.c:468
#1  0x403857b4 in esp_system_abort (details=details@entry=0x3fcde24c "abort() was called at PC 0x4201933f on core 0") at /home/asinutkin/esp/v5.4.1/esp-idf/components/esp_system/port/esp_system_chip.c:87
#2  0x4038cbd6 in abort () at /home/asinutkin/esp/v5.4.1/esp-idf/components/newlib/abort.c:38
#3  0x42019342 in check_i2c_driver_conflict () at /home/asinutkin/esp/v5.4.1/esp-idf/components/driver/i2c/i2c.c:1723
#4  0x4200152c in do_global_ctors () at /home/asinutkin/esp/v5.4.1/esp-idf/components/esp_system/startup.c:104
#5  0x420015e2 in start_cpu0_default () at /home/asinutkin/esp/v5.4.1/esp-idf/components/esp_system/startup.c:206
#6  0x40380454 in call_start_cpu0 () at /home/asinutkin/esp/v5.4.1/esp-idf/components/esp_system/port/cpu_start.c:849


