#pragma once
#include <sys/time.h>

void get_ds3231_time (time_t *pst);
void set_ds3231_time (time_t *pst);
void reset_minutes_and_seconds (void);
