#include <time.h>
#include <string.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/event_groups.h"
#include "esp_event.h"
#include "esp_wifi.h"
#include "esp_log.h"
#include "esp_err.h"
#include "lwip/apps/sntp.h"
#include "settings.h"
#include "nvsapp.h"
#include "wifiapp.h"
#include "util.h"

/* The event group allows multiple bits for each event, but we only care about two events:
 * - we are connected to the AP with an IP
 * - we failed to connect after the maximum amount of retries */
#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT      BIT1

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

static const char *TAG = "wifiapp";
static EventGroupHandle_t s_wifi_event_group = NULL;
static int s_retry_num = 0;

static bool netif_init_ok = false;
static bool event_loop_created = false;
static esp_netif_t *pesp_netif = NULL;
static bool wifi_init_ok = false;
static esp_event_handler_instance_t instance_any_id = NULL;
static esp_event_handler_instance_t instance_got_ip = NULL;
static bool wifi_sta_started = false;
static bool sntp_started = false;
static bool wifi_connected = false;

static void event_handler(void* arg, esp_event_base_t event_base,
                                int32_t event_id, void* event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        if (s_retry_num < WIFI_MAXIMUM_RETRY) {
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
        wifi_connected = true;
    }
}

static esp_err_t wifi_deinit_sta(void)
{
    esp_err_t result = ESP_OK;

    do
    {
        if (wifi_sta_started)
        {
            result = esp_wifi_stop();
            if (ESP_OK != result)
            {
                ESP_LOGE(TAG, "esp_wifi_stop failed");
            }
            wifi_sta_started = false;
        }

        if (NULL != instance_got_ip)
        {
            result = esp_event_handler_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP, event_handler);
            instance_got_ip = NULL;
        }
        if (ESP_OK != result)
        {
            ESP_LOGE(TAG, "esp_event_handler_unregister 3 failed with code=%d", result);
        }

        if (NULL != instance_any_id)
        {
            result = esp_event_handler_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, event_handler);
            instance_any_id = NULL;
        }
        if (ESP_OK != result)
        {
            ESP_LOGE(TAG, "esp_event_handler_unregister 4 failed with code=%d", result);
        }

        if (wifi_init_ok)
        {
            result = esp_wifi_deinit();
            wifi_init_ok = false;
        }
        if (ESP_OK != result)
        {
            ESP_LOGE(TAG, "esp_wifi_deinit failed with code=%d", result);
        }

        if (event_loop_created)
        {
            result = esp_event_loop_delete_default();
            event_loop_created = false;
        }
        if (ESP_OK != result)
        {
            ESP_LOGE(TAG, "esp_event_loop_delete_default failed with code=%d", result);
        }

        if (netif_init_ok)
        {
            //result = esp_netif_deinit();
            netif_init_ok = false;
        }
        //if (ESP_OK != result)
        //{
        //    ESP_LOGE(TAG, "esp_netif_deinit failed with code=%d", result);
        //}

        if (NULL != s_wifi_event_group)
        {
            vEventGroupDelete(s_wifi_event_group);
            s_wifi_event_group = NULL;
        }
    } while (false);

    return result;
}

static esp_err_t wifi_init_sta(void)
{
    esp_err_t result = ESP_FAIL;

    do
    {
        if (NULL == s_wifi_event_group)
            // vEventGroupDelete
            s_wifi_event_group = xEventGroupCreate();
        if (NULL == s_wifi_event_group)
        {
            ESP_LOGE(TAG, "xEventGroupCreate failed");
            break;
        }

        if (!netif_init_ok)
            // esp_netif_deinit
            result = esp_netif_init();
        if (ESP_OK != result)
        {
            ESP_LOGE(TAG, "esp_netif_init failed");
            break;
        }
        netif_init_ok = true;

        if (!event_loop_created)
            // esp_event_loop_delete_default
            result = esp_event_loop_create_default();
        if (ESP_OK != result)
        {
            ESP_LOGE(TAG, "esp_event_loop_create_default failed with code=%d", result);
            break;
        }
        event_loop_created = true;

        if (NULL == pesp_netif)
            // esp_netif_destroy_default_wifi
            pesp_netif = esp_netif_create_default_wifi_sta();

        if (!wifi_init_ok)
        {
            wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
            // esp_wifi_deinit
            result = esp_wifi_init(&cfg);
        }
        if (ESP_OK != result)
        {
            ESP_LOGE(TAG, "esp_wifi_init failed with code=%d", result);
            break;
        }
        wifi_init_ok = true;

        if (NULL == instance_any_id)
        {
            // esp_event_handler_unregister
            result = esp_event_handler_instance_register(WIFI_EVENT,
                                                         ESP_EVENT_ANY_ID,
                                                         &event_handler,
                                                         NULL,
                                                         instance_any_id);
        }
        if (ESP_OK != result)
        {
            ESP_LOGE(TAG, "esp_event_handler_instance_register 1 failed with code=%d", result);
            break;
        }

        if (NULL == instance_got_ip)
        {
            result = esp_event_handler_instance_register(IP_EVENT,
                                                         IP_EVENT_STA_GOT_IP,
                                                         &event_handler,
                                                         NULL,
                                                         instance_got_ip);
        }
        if (ESP_OK != result)
        {
            ESP_LOGE(TAG, "esp_event_handler_instance_register 2 failed with code=%d", result);
            break;
        }

        if (!wifi_sta_started)
        {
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
            result = esp_wifi_set_mode(WIFI_MODE_STA);
            if (ESP_OK != result)
            {
                ESP_LOGE(TAG, "esp_wifi_set_mode failed with code=%d", result);
                break;
            }

            result = esp_wifi_set_config(WIFI_IF_STA, &wifi_config);
            if (ESP_OK != result)
            {
                ESP_LOGE(TAG, "esp_wifi_set_config failed with code=%d", result);
                break;
            }
            // esp_wifi_stop
            result = esp_wifi_start();
            if (ESP_OK != result)
            {
                ESP_LOGE(TAG, "esp_wifi_start failed with code=%d", result);
                break;
            }
            wifi_sta_started = true;
            ESP_LOGI(TAG, "wifi_init_sta finished.");
        }
        if (!wifi_connected)
        {
            printf("esp_wifi_connect...\n");
            esp_wifi_connect();
        }
    } while (false);
    if (ESP_OK != result)
    {
        // fail clean-up

        if (NULL != instance_got_ip)
            result = esp_event_handler_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP, event_handler);
        if (ESP_OK != result)
        {
            ESP_LOGE(TAG, "esp_event_handler_unregister 1 failed with code=%d", result);
        }

        if (NULL != instance_any_id)
            result = esp_event_handler_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, event_handler);
        if (ESP_OK != result)
        {
            ESP_LOGE(TAG, "esp_event_handler_unregister 2 failed with code=%d", result);
        }

        if (wifi_init_ok)
        {
            result = esp_wifi_deinit();
            wifi_init_ok = false;
        }
        if (ESP_OK != result)
        {
            ESP_LOGE(TAG, "esp_wifi_deinit failed with code=%d", result);
        }

        if (NULL == pesp_netif)
        {
            esp_netif_destroy_default_wifi(pesp_netif);
            pesp_netif = NULL;
        }

        if (event_loop_created)
        {
            result = esp_event_loop_delete_default();
            event_loop_created = false;
        }
        if (ESP_OK != result)
        {
            ESP_LOGE(TAG, "esp_event_loop_delete_default failed with code=%d", result);
        }

        if (netif_init_ok)
        {
            //result = esp_netif_deinit();
            netif_init_ok = false;
        }
        //if (ESP_OK != result)
        //{
        //    ESP_LOGE(TAG, "esp_netif_deinit failed with code=%d", result);
        //}

        if (NULL != s_wifi_event_group)
        {
            vEventGroupDelete(s_wifi_event_group);
            s_wifi_event_group = NULL;
        }

        return ESP_FAIL;
    }    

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
        result = ESP_OK;
    } else if (bits & WIFI_FAIL_BIT) {
        ESP_LOGI(TAG, "Failed to connect to SSID:%s, password:%s",
                 nvdata.wifissid, nvdata.wifipass);
    } else {
        ESP_LOGE(TAG, "UNEXPECTED EVENT");
    }
    return result;
}

static void initialize_sntp(void)
{
    ESP_LOGI(TAG, "Initializing SNTP");
    sntp_setoperatingmode(SNTP_OPMODE_POLL);
    sntp_setservername(0, SNTP_SERVER);
    sntp_init();
}

void sntp_stop(void);

void wifi_obtain_time(void)
{
    int retry;
    time_t now = 0;
    struct tm timeinfo = {0};

    if (!wifi_sta_started)
    {
        if (ESP_OK != wifi_init_sta())
            return;
    }

    if (!sntp_started && wifi_connected)
    {
        initialize_sntp();
        sntp_started = true;
    }

    // wait for time to be set
    retry = NTP_MAXIMUM_RETRY;
    while (timeinfo.tm_year < (2016 - 1900) && (retry-- > 0))
    {
        ESP_LOGI(TAG, "Waiting for system time to be set... (%d)", retry);
        vTaskDelay(2000 / portTICK_PERIOD_MS);
        time(&now);
        localtime_r(&now, &timeinfo);
        printf("NTP -> system time: "); show_time(&timeinfo);
        if (!sntp_started)
        {
            ESP_LOGE(TAG, "SNTP not started, return");
            return;
        }
    }

    //sntp_stop();
    //wifi_deinit_sta();
    // Leave the WiFi running so SNTP can poll
}

