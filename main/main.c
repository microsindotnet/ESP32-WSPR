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
#include "esp_timer.h"
#include "esp_err.h"
#include "esp_wifi.h"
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
#include "lwip/apps/sntp.h"
#include "lwip/sockets.h"
#include "lwip/netdb.h"
#include "lwip/dns.h"

#include "driver/i2c.h"

#include "si5351.h"
#include "wspr.h"
#include "sdkconfig.h"

#include "nvsapp.h"
#include "pins.h"
#include "vars.h"
#include "OneButton.h"
#include "debug.h"

static void periodic_timer_callback(void *arg);

static const char *TAG = "main";
static QueueHandle_t evtq = NULL; // очередь событий приложения

/**
 * Pin assignment:
 *
 * Connect Si5351A:
 *      SCL to ESP32 GPIO19
 *      SDA to ESP32 GPIO18
 */
#define I2C_MASTER_SCL_IO CONFIG_GPIO_SCL_PIN
#define I2C_MASTER_SDA_IO CONFIG_GPIO_SDA_PIN

/*
 * SNTP server
 */
#define SNTP_SERVER CONFIG_SNTP_SERVER

/* The event group allows multiple bits for each event, but we only care about two events:
 * - we are connected to the AP with an IP
 * - we failed to connect after the maximum amount of retries */
#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT      BIT1

#define EXAMPLE_ESP_MAXIMUM_RETRY 100

#define TIME_RETRY_COUNT 10

#define CONFIG_ESP_WPA3_SAE_PWE_BOTH 1
#define CONFIG_ESP_WIFI_PW_ID ""
#if CONFIG_ESP_WPA3_SAE_PWE_HUNT_AND_PECK
#define ESP_WIFI_SAE_MODE WPA3_SAE_PWE_HUNT_AND_PECK
#define EXAMPLE_H2E_IDENTIFIER ""
#elif CONFIG_ESP_WPA3_SAE_PWE_HASH_TO_ELEMENT
#define ESP_WIFI_SAE_MODE WPA3_SAE_PWE_HASH_TO_ELEMENT
#define EXAMPLE_H2E_IDENTIFIER CONFIG_ESP_WIFI_PW_ID
#elif CONFIG_ESP_WPA3_SAE_PWE_BOTH
#define ESP_WIFI_SAE_MODE WPA3_SAE_PWE_BOTH
#define EXAMPLE_H2E_IDENTIFIER CONFIG_ESP_WIFI_PW_ID
#endif

#define CONFIG_ESP_WIFI_AUTH_WPA2_PSK 1
#if CONFIG_ESP_WIFI_AUTH_OPEN
#define ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD WIFI_AUTH_OPEN
#elif CONFIG_ESP_WIFI_AUTH_WEP
#define ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD WIFI_AUTH_WEP
#elif CONFIG_ESP_WIFI_AUTH_WPA_PSK
#define ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD WIFI_AUTH_WPA_PSK
#elif CONFIG_ESP_WIFI_AUTH_WPA2_PSK
#define ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD WIFI_AUTH_WPA2_PSK
#elif CONFIG_ESP_WIFI_AUTH_WPA_WPA2_PSK
#define ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD WIFI_AUTH_WPA_WPA2_PSK
#elif CONFIG_ESP_WIFI_AUTH_WPA3_PSK
#define ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD WIFI_AUTH_WPA3_PSK
#elif CONFIG_ESP_WIFI_AUTH_WPA2_WPA3_PSK
#define ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD WIFI_AUTH_WPA2_WPA3_PSK
#elif CONFIG_ESP_WIFI_AUTH_WAPI_PSK
#define ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD WIFI_AUTH_WAPI_PSK
#endif

static void obtain_time(void);
static void initialize_sntp(void);
/* FreeRTOS event group to signal when we are connected*/
static EventGroupHandle_t s_wifi_event_group;
static int s_retry_num = 0;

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
}

static void event_handler(void* arg, esp_event_base_t event_base,
                                int32_t event_id, void* event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        if (s_retry_num < EXAMPLE_ESP_MAXIMUM_RETRY) {
            esp_wifi_connect();
            s_retry_num++;
            ESP_LOGI(TAG, "retry to connect to the AP");
        } else {
            xEventGroupSetBits(s_wifi_event_group, WIFI_FAIL_BIT);
        }
        ESP_LOGI(TAG,"connect to the AP fail");
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
        ESP_LOGI(TAG, "got ip:" IPSTR, IP2STR(&event->ip_info.ip));
        s_retry_num = 0;
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
    }
}

void wifi_init_sta(void)
{
    s_wifi_event_group = xEventGroupCreate();

    ESP_ERROR_CHECK(esp_netif_init());

    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    esp_event_handler_instance_t instance_any_id;
    esp_event_handler_instance_t instance_got_ip;
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT,
                                                        ESP_EVENT_ANY_ID,
                                                        &event_handler,
                                                        NULL,
                                                        &instance_any_id));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT,
                                                        IP_EVENT_STA_GOT_IP,
                                                        &event_handler,
                                                        NULL,
                                                        &instance_got_ip));

    wifi_config_t wifi_config = {
        .sta = {
            //.ssid = (uint8_t*)nvdata.wifissid/*EXAMPLE_ESP_WIFI_SSID*/,
            //.password = (uint8_t*)nvdata.wifipass/*EXAMPLE_ESP_WIFI_PASS*/,
            /* Authmode threshold resets to WPA2 as default if password matches WPA2 standards (password len => 8).
             * If you want to connect the device to deprecated WEP/WPA networks, Please set the threshold value
             * to WIFI_AUTH_WEP/WIFI_AUTH_WPA_PSK and set the password with length and format matching to
             * WIFI_AUTH_WEP/WIFI_AUTH_WPA_PSK standards.
             */
            .threshold.authmode = ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD,
            .sae_pwe_h2e = ESP_WIFI_SAE_MODE,
            .sae_h2e_identifier = EXAMPLE_H2E_IDENTIFIER,
        },
    };
    memcpy(wifi_config.sta.ssid, nvdata.wifissid, sizeof(wifi_config.sta.ssid));
    memcpy(wifi_config.sta.password, nvdata.wifipass, sizeof(wifi_config.sta.password));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA) );
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config) );
    ESP_ERROR_CHECK(esp_wifi_start() );

    ESP_LOGI(TAG, "wifi_init_sta finished.");

    /* Waiting until either the connection is established (WIFI_CONNECTED_BIT) or connection failed for the maximum
     * number of re-tries (WIFI_FAIL_BIT). The bits are set by event_handler() (see above) */
    EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group,
            WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
            pdFALSE,
            pdFALSE,
            portMAX_DELAY);

    /* xEventGroupWaitBits() returns the bits before the call returned, hence we can test which event actually
     * happened. */
    if (bits & WIFI_CONNECTED_BIT) {
        ESP_LOGI(TAG, "connected to ap SSID:%s password:%s",
                 nvdata.wifissid, nvdata.wifipass);
    } else if (bits & WIFI_FAIL_BIT) {
        ESP_LOGI(TAG, "Failed to connect to SSID:%s, password:%s",
                 nvdata.wifissid, nvdata.wifipass);
    } else {
        ESP_LOGE(TAG, "UNEXPECTED EVENT");
    }
}

/*
 *
 */
static void obtain_time(void)
{
    int retry;
    time_t now = 0;
    struct tm timeinfo = {0};

    wifi_init_sta();

    initialize_sntp();

    // wait for time to be set
    retry = TIME_RETRY_COUNT;
    while (timeinfo.tm_year < (2016 - 1900) && (retry-- > 0))
    {
        ESP_LOGI(TAG, "Waiting for system time to be set... (%d)", retry);
        vTaskDelay(2000 / portTICK_PERIOD_MS);
        time(&now);
        localtime_r(&now, &timeinfo);
    }

    // Leave the WiFi running so SNTP can poll
}

static void initialize_sntp(void)
{

    ESP_LOGI(TAG, "Initializing SNTP");
    sntp_setoperatingmode(SNTP_OPMODE_POLL);
    sntp_setservername(0, SNTP_SERVER);
    sntp_init();
}

/**
 * @brief i2c master initialization
 */
static esp_err_t i2c_master_init()
{
    int i2c_master_port = I2C_NUM_0;
    i2c_config_t conf;

    conf.mode = I2C_MODE_MASTER;
    conf.sda_io_num = I2C_MASTER_SDA_IO;
    conf.sda_pullup_en = 0;
    conf.scl_io_num = I2C_MASTER_SCL_IO;
    conf.scl_pullup_en = 0;
    conf.clk_flags = 0;
    conf.master.clk_speed = 400000;
    conf.clk_flags = 0;

    ESP_ERROR_CHECK(i2c_driver_install(i2c_master_port, conf.mode, 0, 0, 0));
    ESP_ERROR_CHECK(i2c_param_config(i2c_master_port, &conf));

    return (ESP_OK);
}

/*
 *
 */
int si5351_write_xfer(uint8_t reg, uint8_t *data, int count)
{
    int ret;
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();

    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, SI5351_BUS_BASE_ADDR << 1, true);
    i2c_master_write_byte(cmd, reg, true);
    i2c_master_write(cmd, data, count, true);
    i2c_master_stop(cmd);

    ret = i2c_master_cmd_begin(I2C_NUM_0, cmd, 1000 / portTICK_PERIOD_MS);
    i2c_cmd_link_delete(cmd);
    return (ret);
}

int si5351_read_xfer(uint8_t reg, uint8_t *data, int count)
{
    int ret;
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();

    i2c_master_start(cmd);
    i2c_master_write_byte(cmd,
                          (SI5351_BUS_BASE_ADDR << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg, 1);
    i2c_master_stop(cmd);

    ret = i2c_master_cmd_begin(I2C_NUM_0, cmd, 1000 / portTICK_PERIOD_MS);
    i2c_cmd_link_delete(cmd);
    if (ret != ESP_OK)
    {
        return (ret);
    }

    cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd,
                          (SI5351_BUS_BASE_ADDR << 1) | I2C_MASTER_READ, true);
    i2c_master_read(cmd, data, count, 2);
    i2c_master_stop(cmd);

    ret = i2c_master_cmd_begin(I2C_NUM_0, cmd, 1000 / portTICK_PERIOD_MS);
    i2c_cmd_link_delete(cmd);
    return (ret);
}

void si5351_write_byte(uint8_t reg, uint8_t val)
{
    si5351_write_xfer(reg, &val, 1);
}

uint8_t si5351_read_byte(uint8_t reg)
{
    uint8_t data = 0;

    (void)si5351_read_xfer(reg, &data, 1);
    return (data);
}

void si5351_start(enum si5351_clock clk, int64_t freq)
{

    (void)si5351_set_freq(freq, clk);
    si5351_output_enable(clk, 0);
    si5351_drive_strength(clk, SI5351_DRIVE_8MA);
}

/*
 *
 */
static uint64_t txFreq = (14095600 + 1500 - 50) * 100;
// static uint64_t txFreq = (10138700 + 1500 - 4) * 100;
// static uint64_t txFreq = (7038600 + 1500 - 4) * 100;
static const uint64_t txStep = (uint64_t)((12000 * 100) / 8192);

static uint8_t syms[162];
static esp_timer_handle_t periodic_timer;
static TaskHandle_t wsprTaskHandle;

static void periodic_timer_callback(void *arg)
{

    /* kick the transmitter task */
    xTaskNotifyGive(wsprTaskHandle);
}

static void wsprTransmitter(void *arg)
{
    const esp_timer_create_args_t periodic_timer_args = {
        .callback = &periodic_timer_callback,
        /* name is optional, but may help identify the timer when debugging */
        .name = "baud"};
    int txIndex;
    time_t now;
    struct tm timeinfo;

    ESP_ERROR_CHECK(esp_timer_create(&periodic_timer_args, &periodic_timer));
    /* The timer has been created but is not running yet */

    /* init I2C port 0 */
    i2c_master_init();

    si5351_init(SI5351_CRYSTAL_LOAD_10PF, CONFIG_XTAL_FREQ, 175310);
    si5351_start(SI5351_CLK0, txFreq);

    (void)get_wspr_channel_symbols("<SA0LEF> JO99bn 10", syms);

    /* send frame */
    while (true)
    {
        txIndex = 0;

        /*
         * XXX: do limited duty-cycle here
         */
        do
        {
            taskYIELD();
            time(&now);
            gmtime_r(&now, &timeinfo);
        } while ((timeinfo.tm_sec != 0) || ((timeinfo.tm_min % 2) != 0));
        printf("start: %d:%d\n", timeinfo.tm_min, timeinfo.tm_sec);

        /* delay 1 second into the frame */
        vTaskDelay(1000 / portTICK_PERIOD_MS);

        /* start first baud */
        si5351_set_freq(syms[txIndex++] * txStep + txFreq, SI5351_CLK0);
        si5351_output_enable(SI5351_CLK0, 1);

        /*  start baud timer */
        ESP_ERROR_CHECK(esp_timer_start_periodic(periodic_timer,
                                                 (1000000ULL * 8192) / 12000));

        /* bang out the rest of the frame under timer control */
        while (txIndex < 162)
        {
            /* wait for a baud clock */
            ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
            si5351_set_freq(syms[txIndex++] * txStep + txFreq, SI5351_CLK0);
        }

        /* turn off the TX */
        si5351_output_enable(SI5351_CLK0, 0);

        /* stop the baud timer */
        ESP_ERROR_CHECK(esp_timer_stop(periodic_timer));
    }

    /*
     * we never get here
     */
}

static void BtnClick (void)
{
    TEvent evt;
    evt.id = EVT_BUTTON_CLICK;
    xQueueSend(evtq, &evt, 0);
}

static void BtnDblClick (void)
{
    TEvent evt;
    evt.id = EVT_BUTTON_DOUBLE_CLICK;
    xQueueSend(evtq, &evt, 0);
}

static void test_write (void)
{
    nvs_handle_t nvsh;
    static int cnt = 0;

    sprintf(nvdata.wifipass, "%d", cnt++);
    ESP_ERROR_CHECK(nvs_open("storage", NVS_READWRITE, &nvsh));
    ESP_ERROR_CHECK(nvs_set_str(nvsh, "pass", nvdata.wifipass));
    ESP_ERROR_CHECK(nvs_commit(nvsh));
    nvs_close(nvsh);
}

static void test_read (void)
{
    nvs_handle_t nvsh;
    size_t length;

    memset(nvdata.wifipass, '1', sizeof(nvdata.wifipass));
    nvdata.wifipass[63] = 0;
    ESP_ERROR_CHECK(nvs_open("storage", NVS_READWRITE, &nvsh));
    length = sizeof(nvdata.wifissid);
    ESP_ERROR_CHECK(nvs_get_str(nvsh, "ssid", nvdata.wifissid, &length));
    length = sizeof(nvdata.wifipass);
    ESP_ERROR_CHECK(nvs_get_str(nvsh, "pass", nvdata.wifipass, &length));
    nvs_close(nvsh);
    printf("nvdata.wifissid: %s\n", nvdata.wifissid);
    printf("nvdata.wifipass: %s\n", nvdata.wifipass);
}

void app_main(void)
{
    time_t now;
    struct tm timeinfo;

    evtq = xQueueCreate(16, sizeof(TEvent));
    ESP_ERROR_CHECK(evtq ? ESP_OK : ESP_ERR_NO_MEM);
    config_pins_output();
    OBInit(BOOT_PIN);
    OBAttachClick(BOOT_PIN, BtnClick);
    OBAttachDoubleClick(BOOT_PIN, BtnDblClick);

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

    /* get the current time */
    time(&now);
    gmtime_r(&now, &timeinfo);

    // Is time set? If not, tm_year will be (1970 - 1900).
    if (timeinfo.tm_year < (2016 - 1900))
    {
        //obtain_time();
    }

    // start WSPR transmitter task
    //  XXX: check priority, use proper define
    //xTaskCreate(wsprTransmitter, "WSPR", 2048, NULL, 10, &wsprTaskHandle);

    while(1)
    {
        LED_INV();
        TEvent appevt;
        if (pdFALSE == xQueueReceive(evtq, &appevt, 100 / portTICK_PERIOD_MS))
            continue;
        switch(appevt.id)
        {
        case EVT_BUTTON_CLICK:
ESP_LOGW("", "EVT_BUTT_CLICK");
            break;
        case EVT_BUTTON_DOUBLE_CLICK:
ESP_LOGW("", "EVT_BUTT_DOUBLE_CLICK");
            break;
        default:
            ESP_LOGW(__FUNCTION__, "? evt %u", appevt.id);
        }
    }
}
