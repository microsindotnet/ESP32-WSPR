#include <stdio.h>
#include <string.h>
#include "esp_log.h"
#include "util.h"
#include "ds3231.h"
#include "vars.h"

static const char *TAG = "util";

void show_time (struct tm* timeinfo)
{
    char buffer[80];

    // Format and print the time
    strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", timeinfo);
    printf("%s\n", buffer);
}

// Возвратит системное время с учетом временной зоны (+3 часа).
void get_sys_time (time_t *pst)
{
    time(pst);
    // Add 3 hours (3 * 3600 seconds)
    *pst += 3 * 3600;
}

void set_sys_time(char *hhmmss) 
{
    if (strlen(hhmmss) != 6) {
        ESP_LOGE(TAG, "Invalid time format. Expected hhmmss, got %s", hhmmss);
        return;
    }

    // Extract hours, minutes, seconds from string
    char hh[3] = {hhmmss[0], hhmmss[1], '\0'};
    char mm[3] = {hhmmss[2], hhmmss[3], '\0'};
    char ss[3] = {hhmmss[4], hhmmss[5], '\0'};

    // Convert to integers
    int hours = atoi(hh);
    int minutes = atoi(mm);
    int seconds = atoi(ss);

    // Validate time components
    if (hours < 0 || hours > 23 || minutes < 0 || minutes > 59 || seconds < 0 || seconds > 59) {
        ESP_LOGE(TAG, "Invalid time values: %02d:%02d:%02d", hours, minutes, seconds);
        return;
    }

    // Get current time (we'll preserve the date)
    time_t now_temp;
    struct tm timeinfo_temp;
    get_sys_time(&now_temp);
    localtime_r(&now_temp, &timeinfo_temp);

    // Update just the time components
    timeinfo_temp.tm_hour = hours;
    timeinfo_temp.tm_min = minutes;
    timeinfo_temp.tm_sec = seconds;

    // Convert back to time_t and set system time
    time_t new_time = mktime(&timeinfo_temp);
    // Приведение системного времени обратно к UTC:
    new_time -= 3 * 3600;
    struct timeval tv = { .tv_sec = new_time, .tv_usec = 0 };
    settimeofday(&tv, NULL);
}

void set_sys_date(char *yymmdd) 
{
    if (strlen(yymmdd) != 6) {
        ESP_LOGE(TAG, "Invalid date format. Expected YYMMDD, got %s", yymmdd);
        return;
    }

    // Extract year, month, day from string
    char yy[3] = {yymmdd[0], yymmdd[1], '\0'};
    char mm[3] = {yymmdd[2], yymmdd[3], '\0'};
    char dd[3] = {yymmdd[4], yymmdd[5], '\0'};

    // Convert to integers
    int year = atoi(yy) + 2000; // Convert 2-digit year to 2000s
    int month = atoi(mm);
    int day = atoi(dd);

    // Validate date components
    if (year < 2000 || month < 1 || month > 12 || day < 1 || day > 31) {
        ESP_LOGE(TAG, "Invalid date values: %04d-%02d-%02d", year, month, day);
        return;
    }

    // Get current time (we'll preserve the time portion)
    time_t now_temp;
    struct tm timeinfo_temp;
    time(&now_temp);
    localtime_r(&now_temp, &timeinfo_temp);

    // Update just the date components
    timeinfo_temp.tm_year = year - 1900; // Years since 1900
    timeinfo_temp.tm_mon = month - 1;    // Months 0-11
    timeinfo_temp.tm_mday = day;

    // Convert back to time_t and set system time
    time_t new_time = mktime(&timeinfo_temp);
    struct timeval tv = { .tv_sec = new_time, .tv_usec = 0 };
    settimeofday(&tv, NULL);
}

//int do_timeshow(int argc, char **argv);

void check_and_sync_time (void)
{
    time_t sys;
    get_sys_time(&sys);
    if(sys != ds3231time)
    {
        //ESP_LOGW(TAG, "System time differs from RTC. Set system time to RTC.");
        //ESP_LOGW(TAG, "Before:");
        //do_timeshow(0, NULL);

        // Что можно было бы доработать: использовать функцию ds3231_set_esp_with_rtc?
        // И надо проверить, какой вариант работает былстрее.

        // Приведение системного времени обратно к UTC:
        struct timeval tv = { .tv_sec = ds3231time - (3 * 3600), .tv_usec = 0 };
        settimeofday(&tv, NULL);
        //ESP_LOGW(TAG, "After:");
    }
    else
    {
        //ESP_LOGI(TAG, "No need sync time.");
    }
    //do_timeshow(0, NULL);
}

void time_keeper(void)
{
    get_ds3231_time(&ds3231time);
    gmtime_r(&ds3231time, &ds3231timeinfo);
    check_and_sync_time();
}