// У консоли команд самый низкий приоритет:
//#define PRIORITY_USER_CONSOLE    (tskIDLE_PRIORITY+1)
//#define PRIORITY_I2C             (tskIDLE_PRIORITY+2)
//#define PRIORITY_DS18B20         (tskIDLE_PRIORITY+3)
//#define PRIORITY_BEEPER (tskIDLE_PRIORITY+2)  // == 2
#define PRIORITY_WSPR   (tskIDLE_PRIORITY+3)  // == 3
