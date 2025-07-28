/*
 * WSPR transmitter
 * ESP32 + Si5351
 *
 * Highly experimental. Some bits of Espressif example code
 * are contained.
 *
 */

/*
Copyright (c) 2018 Dana H. Myers, K6JQ

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/event_groups.h"

#include "nvs_flash.h"

#include "esp_log.h"
#include "esp_system.h"
#include "esp_console.h"
#include "esp_vfs_fat.h"
//#include "cmd_system.h"
#include "cmd_console.h"
#include "esp_err.h"
// #include "esp_event_loop.h"
#include "esp_event.h"
#include "esp_system.h"
// #include "esp_spi_flash.h"
#include "spi_flash_mmap.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_attr.h"
#include "esp_task_wdt.h"

#include "lwip/err.h"
#include "lwip/sys.h"
#include "lwip/sockets.h"
#include "lwip/netdb.h"
#include "lwip/dns.h"

#include "driver/i2c.h"

#include "wspr.h"
#include "sdkconfig.h"

#include "nvsapp.h"
#include "pins.h"
#include "vars.h"
#include "OneButton.h"
#include "debug.h"
#include "i2capp.h"
#include "wspr.h"
#include "task_priorities.h"
#include "util.h"
#include "ds3231.h"
#include "si5351a_synth.h"

static const char *TAG = "main";
static QueueHandle_t evtq = NULL; // очередь событий приложения

void config_pins_output (void)
{
    //zero-initialize the config structure.
    gpio_config_t io_conf = {};
    //disable interrupt
    io_conf.intr_type = GPIO_INTR_DISABLE;
    //set as output mode
    io_conf.mode = GPIO_MODE_OUTPUT;
    //bit mask of the pins that you want to set,e.g.GPIO18/19
    io_conf.pin_bit_mask = (1ULL<<LED_PIN);
    //disable pull-down mode
    io_conf.pull_down_en = 0;
    //disable pull-up mode
    io_conf.pull_up_en = 0;
    //configure GPIO with the given settings
    gpio_config(&io_conf);
    LED(0);
    io_conf.pin_bit_mask = (1ULL<<SI5351_EN);
    gpio_hold_dis(SI5351_EN);
    gpio_config(&io_conf);
    gpio_set_level(SI5351_EN, 1);
    io_conf.pin_bit_mask = (1ULL<<BEEPER_BTN);
    gpio_config(&io_conf);
    gpio_set_level(BEEPER_BTN, 0);
    io_conf.pin_bit_mask = (1ULL<<DEBUG_PIN);
    gpio_config(&io_conf);
    gpio_set_level(DEBUG_PIN, 0);
    io_conf.pin_bit_mask = (1ULL<<SENDER_ON_PIN);
    gpio_config(&io_conf);
    gpio_set_level(SENDER_ON_PIN, 0);
}

#if CONFIG_EXAMPLE_STORE_HISTORY

#define MOUNT_PATH "/data"
#define HISTORY_PATH MOUNT_PATH "/history.txt"

static void initialize_filesystem(void)
{
    static wl_handle_t wl_handle;
    const esp_vfs_fat_mount_config_t mount_config = {
        .max_files = 4,
        .format_if_mount_failed = true
    };
    esp_err_t err = esp_vfs_fat_spiflash_mount_rw_wl(MOUNT_PATH, "storage", &mount_config, &wl_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to mount FATFS (%s)", esp_err_to_name(err));
        return;
    }
}
#endif // CONFIG_EXAMPLE_STORE_HISTORY

static void TimeSetBtnClick (void)
{
    TEvent evt;
    evt.id = EVT_TIME_SET_BTN_CLICK;
    xQueueSend(evtq, &evt, 0);
}

static void TimeSetBtnDblClick (void)
{
    TEvent evt;
    evt.id = EVT_TIME_SET_BTN_DOUBLE_CLICK;
    xQueueSend(evtq, &evt, 0);
}

static void StartBtnClick (void)
{
    TEvent evt;
    evt.id = EVT_START_BTN_CLICK;
    xQueueSend(evtq, &evt, 0);
}

static void StartBtnDblClick (void)
{
    TEvent evt;
    evt.id = EVT_START_BTN_DOUBLE_CLICK;
    xQueueSend(evtq, &evt, 0);
}

static void Beep (void)
{
    TEvent evt;
    evt.id = EVT_BEEP;
    xQueueSend(evtq, &evt, 0);
}

static void blink_mode_indicator (void)
{
    static uint8_t cnt = 0;

    switch(mode)
    {
    case MODE_IDLE:
        if (0 == cnt)
        {
            LED(1);
            cnt++;
        }
        else if (1 == cnt)
        {
            LED(0);
            cnt++;
        }
        else if (cnt < 9)
        {
            cnt++;
        }
        else
        {
            cnt = 0;
        }
        break;
    case MODE_WSPR:
        if (!wspr_active)
        {
            if ((0 == cnt) || (2 == cnt))
            {
                LED(1);
                cnt++;
            }
            else if ((1 == cnt) || (3 == cnt))
            {
                LED(0);
                cnt++;
            }
            else if (cnt < 9)
            {
                cnt++;
            }
            else
            {
                cnt = 0;
            }
        }
        else
        {
            if (cnt == 0)
            {
                LED(1);
            }
            else if (cnt == 5)
            {
                LED(0);
            }
            if (cnt < 9)
            {
                cnt++;
            }
            else
            {
                cnt = 0;
            }
        }
        break;
    case MODE_WSPR_TEST:
        if (!wspr_active)
        {
            LED_INV();
        }
        else
        {
            if (cnt == 0)
            {
                LED(1);
            }
            else if (cnt == 5)
            {
                LED(0);
            }
            if (cnt < 9)
            {
                cnt++;
            }
            else
            {
                cnt = 0;
            }
        }
        break;
    }
}

void app_main(void)
{
    esp_console_repl_t *repl = NULL;
    esp_console_repl_config_t repl_config = ESP_CONSOLE_REPL_CONFIG_DEFAULT();

    evtq = xQueueCreate(16, sizeof(TEvent));
    ESP_ERROR_CHECK(evtq ? ESP_OK : ESP_ERR_NO_MEM);

#if CONFIG_EXAMPLE_STORE_HISTORY
    initialize_filesystem();
    repl_config.history_save_path = HISTORY_PATH;
#endif
    repl_config.prompt = "wspr>";

    // install console REPL environment
#if CONFIG_ESP_CONSOLE_UART
    esp_console_dev_uart_config_t uart_config = ESP_CONSOLE_DEV_UART_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_console_new_repl_uart(&uart_config, &repl_config, &repl));
#elif CONFIG_ESP_CONSOLE_USB_CDC
    esp_console_dev_usb_cdc_config_t cdc_config = ESP_CONSOLE_DEV_CDC_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_console_new_repl_usb_cdc(&cdc_config, &repl_config, &repl));
#elif CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG
    esp_console_dev_usb_serial_jtag_config_t usbjtag_config = ESP_CONSOLE_DEV_USB_SERIAL_JTAG_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_console_new_repl_usb_serial_jtag(&usbjtag_config, &repl_config, &repl));
#endif

    config_pins_output();

    register_i2ctools();
    register_common_commands();
    I2Cinit();
    OBInit(TIME_SET_BTN);
    OBInit(START_BTN);
    OBAttachClick(TIME_SET_BTN, TimeSetBtnClick);
    OBAttachDoubleClick(TIME_SET_BTN, TimeSetBtnDblClick);
    OBAttachClick(START_BTN, StartBtnClick);
    OBAttachDoubleClick(START_BTN, StartBtnDblClick);

    nvstorageinit();
    if (ESP_OK != LoadNV(&nvdata))
    {
        ESP_LOGE(TAG, "NV not initialized? Set defaults...");
        SetDefalutsNV(&nvdata);
        SaveNV(&nvdata);
    }
    else if (!CheckNV(&nvdata))
    {
        ESP_LOGE(TAG, "NV CRC error. Set defaults...");
        SetDefalutsNV(&nvdata);
        SaveNV(&nvdata);
    }

    // Is time set? If not, tm_year will be (1970 - 1900).
    //if (timeinfo.tm_year < (2016 - 1900))
    //{
        //obtain_time();
    //}

    // start WSPR transmitter task
    //  XXX: check priority, use proper define
    xTaskCreate(wsprTransmitter, "WSPR", 4096, NULL, PRIORITY_WSPR, &wsprTaskHandle);

    // start console REPL
    ESP_ERROR_CHECK(esp_console_start_repl(repl));
    bool beeper_activated = false;
    while(1)
    {
        time_keeper();
        blink_mode_indicator();
        TEvent appevt;
        if (pdFALSE == xQueueReceive(evtq, &appevt, 100 / portTICK_PERIOD_MS))
        {
            if (beeper_activated)
            {
                gpio_set_level(BEEPER_BTN, 0);
                beeper_activated = false;
            }
            continue;
        }
        switch(appevt.id)
        {
        case EVT_TIME_SET_BTN_CLICK:
ESP_LOGW(TAG, "EVT_TIME_SET_BTN_CLICK");
            Beep();
            reset_minutes_and_seconds();
            break;
        case EVT_TIME_SET_BTN_DOUBLE_CLICK:
ESP_LOGW(TAG, "EVT_TIME_SET_BTN_DOUBLE_CLICK");
            break;
        case EVT_START_BTN_CLICK:
            Beep();
            if (MODE_IDLE == mode)
            {
                ESP_LOGW(TAG, "MODE_WSPR");
                mode = MODE_WSPR;
            }
            else if (MODE_WSPR == mode)
            {
                ESP_LOGW(TAG, "MODE_TEST");
                mode = MODE_WSPR_TEST;
            }
            else if (MODE_WSPR_TEST == mode)
            {
                ESP_LOGW(TAG, "MODE_IDLE");
                mode = MODE_IDLE;
            }
            break;
        case EVT_START_BTN_DOUBLE_CLICK:
ESP_LOGW("", "EVT_START_BTN_DOUBLE_CLICK");
            break;
        case EVT_BEEP:
            gpio_set_level(BEEPER_BTN, 1);
            beeper_activated = true;
            break;
            
        default:
            ESP_LOGW(__FUNCTION__, "? evt %u", appevt.id);
        }
    }
    printf("Restarting now.\n");
    fflush(stdout);
    esp_restart();
}
