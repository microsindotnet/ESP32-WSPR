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