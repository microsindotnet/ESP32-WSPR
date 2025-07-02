#pragma once
#include <sys/time.h>

void show_time (struct tm* timeinfo);
void get_sys_time (time_t *pst);
void set_sys_time(char *hhmmss);
void set_sys_date(char *yymmdd);
void check_and_sync_time (void);
void time_keeper(void);