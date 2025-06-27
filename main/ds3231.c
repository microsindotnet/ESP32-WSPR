#include <stdio.h>
#include "esp-idf-ds3231.h"
#include "i2capp.h"

static rtc_handle_t* rtc_handle = NULL;

void get_ds3231_time (time_t *pst)
{
    rtc_handle = ds3231_init(&i2c_bus_handle);

    time_t now;
    char strftime_buf[64];
    struct tm timeinfo;
    now = ds3231_time_unix_get(rtc_handle);
    localtime_r(&now, &timeinfo);
    strftime(strftime_buf, sizeof(strftime_buf), "%c", &timeinfo);
    printf("The current time from the DS3231 RTC module is: %s\n", strftime_buf);
}