08:23 22 июня 2025
doc\250622hotelka.jpg:

Позывной UA3AHM
QTH LOC K097
Power 23
START 0, 2, 4, 6, 8, 10 с какой минуты начинать передачу.
Цикл 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, ... период времени между передачами в минутах.

За исходник взял https://github.com/danak6jq/ESP32-WSPR (git clone https://github.com/danak6jq/ESP32-WSPR.git).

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
--- 0x4201933f: check_i2c_driver_conflict at ~/esp/v5.4.1/esp-idf/components/driver/i2c/i2c.c:1723

13:30 26 июня 2025
Убрал зависание register_i2cconfig, взяв инициализацию i2c из rterm. Пока не проверял Si5351.

Добавил консоль (cmd_console.c), работает. Проверил получение времени через wifi, добавил команду получения времени tget. Работает, но без переподключения к Wi-Fi, это пока не отладил. Разнес код по модулям i2capp.c, wifiapp.c, добавил модуль sleep.c (уход в сон пока не проверил). Что дальше: проверить работу Si5351 (WSPR). Добавить работу с RTC DS3231M.

Нашел компонент https://components.espressif.com/components/jschwefel/esp-idf-ds3231/versions/1.0.3.

Спаял схему для подключения DS3231M. Что дальше: протестировать совместную работу синтезатора Si5351 и RTC DS3231M через I2C.

08:46 27 июня 2025
Исправил ошибку адреса I2C при чтении Si5351. Добавил ножку включения питания SI5351_EN. Проверил с помощью i2cdetect, что одновременно видятся Si5351 и DS3231M. Разбираюсь с отсчетом текущего времени.

Подключение к WiFi происходит неустойчиво. Нужен отдельный поток, где будет обрабатываться станция WiFi, потому что сейчас команда tget выполняется в консоли, и блокирует её работу.

Сейчас есть команда времени tget, она получает время через интернет. Какие должны быть команды (* сделано):

*tshow: показать текущее время
*tsm: time set manual, установка времени вручную строкой hh:mm:ss.
*dsm: date set manual, установка даты вручную строкой YYMMDD.
*tsntp: установка даты и времени через интернет с помощью SNTP.
tsgps: установка даты и времени через GPS.
wifion: подключиться к WiFi.
wifioff: отключиться от WiFi.
wifi: показать статус WiFi.

Разборку с WiFi решил оставить на потом. Что дальше: добавить работу с RTC DS3231M.

 idf.py add-dependency "jschwefel/esp-idf-ds3231^1.0.0"
Executing action: add-dependency
NOTICE: Created "~/asm/ESP32-WSPR/main/idf_component.yml"
NOTICE: Successfully added dependency "jschwefel/esp-idf-ds3231": "^1.0.0" to component "main"
NOTICE: If you want to make additional changes to the manifest file at path ~/asm/ESP32-WSPR/main/idf_component.yml manually, please refer to the documentation: https://docs.espressif.com/projects/idf-component-manager/en/latest/reference/manifest_file.html

Функции esp-idf-ds3231.h заработали сразу "из коробки".

Поток WSPR (wsprTransmitter) работает исправно, но проблема в фукциях Si5351, синтезатор не программируется.

Также есть падения:

E (150208) i2c.master: s_i2c_synchronous_transaction(924): I2C transaction failed
E (150208) i2c.master: i2c_master_receive(1240): I2C transaction failed
E (150208) i2capp: i2c_master_receive fail, code 0103

Надо отлаживать функции, которые программируют синтезатор Si5351.

5:37 28 июня 2025 г.
Забил на разборки с библиотекой Si5351, которая была в оригинальном ESP32-WSPR, взял проверенную библиотеку из rterm (она же была в радиопейджере). Все заработало. Убрал сброс PLL в si5351aSetFrequency (комментированием строчки i2cSendRegister(SI_PLL_RESET, 0xA0)). Это надо сделать во всех проектах.

Что дальше: добавить в настройках позывной, сброс времени по кнопке.

Частоты WSPR (из Википедии):

0.136 МГц
0.4742 МГц
1.8366 МГц
3.5686 МГц
5.2872 МГц
5.3647 МГц
7.0386 МГц
10.1387 МГц
13.5539 МГц
14.0956 МГц
18.1046 МГц
21.0946 МГц
24.9246 МГц
28.1246 МГц
50.293 МГц
70.091 МГц
144.489 МГц
432.300 МГц
1296.500 МГц