#include "settings.h"
#include "esp_sleep.h"

void deep_sleep(int seconds)
{
    esp_sleep_enable_timer_wakeup(1000000 * seconds);
    esp_deep_sleep_start();
}