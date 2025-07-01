#include <stdio.h>
#include "esp-idf-ds3231.h"
#include "i2capp.h"

static rtc_handle_t* rtc_handle = NULL;

void get_ds3231_time (time_t *pst)
{
    if (rtc_handle == NULL) {
        rtc_handle = ds3231_init(&i2c_bus_handle);
    }
    *pst = ds3231_time_unix_get(rtc_handle);
}

void set_ds3231_time (time_t *pst)
{
    if (rtc_handle == NULL) {
        rtc_handle = ds3231_init(&i2c_bus_handle);
    }
    ds3231_time_unix_set(rtc_handle, *pst);
}

void reset_minutes_and_seconds (void)
{
    time_t ds3231;
    get_ds3231_time(&ds3231);

    struct tm timeinfo;
    localtime_r(&ds3231, &timeinfo);
    timeinfo.tm_sec = 0;
    timeinfo.tm_min = 0;
    ds3231_time_tm_set(rtc_handle, timeinfo);
}