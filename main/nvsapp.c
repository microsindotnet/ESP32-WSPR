#include <stdio.h>
#include <inttypes.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_system.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "nvsapp.h"
#include "esp_rom_crc.h"
#include "debug.h"
#include "settings.h"

typedef union
{
    double d;
    uint32_t d32[2];
}d32;

static const char *TAG = "nvsapp";
static char paramstr[16];

const TNVsettings nvdefault =
{
    CRC_SEED,
    0,                  // save_counter
    false,              // debug
    0,                  // channel 0..9 (=> 1..10)
    true,               // GPSused
    25000000,           // quartz freq (25 or 27 MHz)
    0.999828/*0.999827600*/,         // fK (factor for freq quartz correction)
    3.278,              // vref
    3,                  // time zone
    60,                 // sleep seconds
    // BFOtx:
    {
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0
    },
    SSB_MODE,
    "sv",
    "sveta1476",
    "UA3AHM",           // callsign
    "KO97",             // locator
    "23",               // rflevel
    2,                  // wspr_start_minute
    10,                 // wspr_interval
    WSPR_FREQ_HZ,       // wsprf
    0                   // CRC32
};

static int nv_set_debug (char* val)
{
    int result = 0;
    if (0 == val[0])
    {
        printf("%d\n", nvdata.debug);
    }
    else if ('0' == val[0])
    {
        nvdata.debug = false;
    }
    else if ('1' == val[0])
    {
        nvdata.debug = true;
    }
    else
    {
        ESP_LOGE(TAG, "Ошибка %s (допустимо 0 или 1)", val);
        result = -1;
    }
    return result;
}

static char* nv_get_debug (void)
{
    sprintf(paramstr, "%d", nvdata.debug);
    return paramstr;
}

static int nv_set_channel (char *val)
{
    int result = 0;
    uint8_t channel;
    if (0 == val[0])
        printf("%u\n", nvdata.channel);
    else
    {
        int scanresult = sscanf(val, "%hhu", &channel);
        if (1 != scanresult)
        {
            ESP_LOGE(TAG, "%s(%d): ошибка sscanf для %s", __FUNCTION__, __LINE__, val);
            result = -1;
        }
        else
        {
            if (channel > 0 && channel < 11)
                nvdata.channel = channel-1;
            else
            {
                ESP_LOGE(TAG, "Ошибка %s (допустимо 1 .. 10)", val);
                result = -1;
            }
        }
    }
    return result;
}

static char* nv_get_channel (void)
{
    sprintf(paramstr, "%u", nvdata.channel+1);
    return paramstr;
}

static int nv_set_GPSused (char *val)
{
    int result = 0;
    if (0 == val[0])
        printf("%u\n", nvdata.GPSused);
    else if ('0' == val[0])
        nvdata.GPSused = 0;
    else if ('1' == val[0])
        nvdata.GPSused = 1;
    else
    {
        ESP_LOGE(TAG, "Ошибка %s (допустимо 0 или 1)", val);
        result = -1;
    }
    return result;
}

static char* nv_get_GPSused (void)
{
    sprintf(paramstr, "%u", nvdata.GPSused);
    return paramstr;
}

static int nv_set_xtalfreq (char *val)
{
    int result = 0;
    uint32_t xtalfreq;
    if (0 == val[0])
        printf("%lu\n", nvdata.xtalfreq);
    else
    {
        int scanresult = sscanf(val, "%lu", &xtalfreq);
        if (1 != scanresult)
        {
            ESP_LOGE(TAG, "%s(%d): ошибка sscanf для %s", __FUNCTION__, __LINE__, val);
            result = -1;
        }
        else
        {
            nvdata.xtalfreq = xtalfreq;
        }
    }
    return result;
}

static char* nv_get_xtalfreq (void)
{
    sprintf(paramstr, "%lu", nvdata.xtalfreq);
    return paramstr;
}

static int nv_set_fK (char *val)
{
    int result = 0;
    double fK;
    if (0 == val[0])
        printf("%f\n", nvdata.fK);
    else
    {
        int scanresult = sscanf(val, "%lf", &fK);
        if (1 != scanresult)
        {
            ESP_LOGE(TAG, "%s(%d): ошибка sscanf для %s", __FUNCTION__, __LINE__, val);
            result = -1;
        }
        else
        {
            if (fK > 0.9 && fK < 1.1)
                nvdata.fK = fK;
            else
            {
                ESP_LOGE(TAG, "Ошибка %s (допустимо > 0.9 и < 1.1)", val);
                result = -1;
            }
        }
    }
    return result;
}

static char* nv_get_fK (void)
{
    sprintf(paramstr, "%.10f", nvdata.fK);
    return paramstr;
}

static int nv_set_vref (char *val)
{
    int result = 0;
    float vref;
    if (0 == val[0])
        printf("%f\n", nvdata.vref);
    else
    {
        int scanresult = sscanf(val, "%f", &vref);
        if (1 != scanresult)
        {
            ESP_LOGE(TAG, "%s(%d): ошибка sscanf для %s", __FUNCTION__, __LINE__, val);
            result = -1;
        }
        else
        {
            nvdata.vref = vref;
        }
    }
    return result;
}

static char* nv_get_vref (void)
{
    sprintf(paramstr, "%f", nvdata.vref);
    return paramstr;
}

static int nv_set_timezone (char *val)
{
    int result = 0;
    uint8_t timezone;
    if (0 == val[0])
        printf("%u\n", nvdata.timezone);
    else
    {
        int scanresult = sscanf(val, "%hhu", &timezone);
        if (1 != scanresult)
        {
            ESP_LOGE(TAG, "%s(%d): ошибка sscanf для %s", __FUNCTION__, __LINE__, val);
            result = -1;
        }
        else
        {
            nvdata.timezone = timezone;
        }
    }
    return result;
}

static char* nv_get_timezone (void)
{
    sprintf(paramstr, "%u", nvdata.timezone);
    return paramstr;
}

static int nv_set_sleepsec (char *val)
{
    int result = 0;
    uint32_t u32tmp;
    if (0 == val[0])
        printf("%lu\n", nvdata.sleepsec);
    else
    {
        int scanresult = sscanf(val, "%lu", &u32tmp);
        if (1 != scanresult)
        {
            ESP_LOGE(TAG, "%s(%d): ошибка sscanf для %s", __FUNCTION__, __LINE__, val);
            result = -1;
        }
        else
        {
            nvdata.sleepsec = u32tmp;
        }
    }
    return result;
}

static char* nv_get_sleepsec (void)
{
    sprintf(paramstr, "%lu", nvdata.sleepsec);
    return paramstr;
}

static int nv_set_wsprf (char *val)
{
    int result = 0;
    uint32_t u32tmp;
    if (0 == val[0])
        printf("%lu\n", nvdata.wsprf);
    else
    {
        int scanresult = sscanf(val, "%lu", &u32tmp);
        if (1 != scanresult)
        {
            ESP_LOGE(TAG, "%s(%d): ошибка sscanf для %s", __FUNCTION__, __LINE__, val);
            result = -1;
        }
        else
        {
            nvdata.wsprf = u32tmp;
        }
    }
    return result;
}

static char* nv_get_wsprf (void)
{
    sprintf(paramstr, "%lu", nvdata.wsprf);
    return paramstr;
}

static char* nv_get_BFOtx (void);

static int nv_set_BFOtx (char *val)
{
    uint8_t channel;
    int16_t offset;
    int result = 0;
    int scanresult = sscanf(val, "%hhu %hd", &channel, &offset);
    if (2 == scanresult)
    {
        if (channel > 0 && channel < 11)
            nvdata.BFOtx[channel-1] = offset;
        else
        {
            ESP_LOGE(TAG, "Ошибка %u (допустим канал 1..10)", channel);
            result = -1;
        }
    }
    else
    {
        nv_get_BFOtx();
    }
    return result;
}

static char* nv_get_BFOtx (void)
{
    for(int idx=0; idx<CHANNEL_MAX; idx++)
        printf("%d\n", nvdata.BFOtx[idx]);
    return "";
}

static int nv_set_SSB_or_CW (char *val)
{
    int result = 0;
    if (0 == strcmp("CW", val))
        nvdata.ssbmode = CW_MODE;
    else if (0 == strcmp("SSB", val))
        nvdata.ssbmode = SSB_MODE;
    else
    {
        ESP_LOGE(TAG, "Ошибка %s", val);
        result = -1;
    }
    return result;
}

static char* nv_get_SSB_or_CW (void)
{
    static char result[64];
    if (CW_MODE == nvdata.ssbmode)
        strcpy (result, "CW");
    else if (SSB_MODE == nvdata.ssbmode)
        strcpy (result, "SSB");
    else
        sprintf(result, "Ошибочное значение nvdata.SSB: %hhu", nvdata.ssbmode);
    return result;
}

static int nv_set_wifissid (char *val)
{
    int result = 0;
    if (NULL == val)
        return 1;
    memset(nvdata.wifissid, 0, sizeof(nvdata.wifissid));
    int len = strlen(val);
    if (len >= sizeof(nvdata.wifissid))
        len = sizeof(nvdata.wifissid)-1;
    memcpy(nvdata.wifissid, val, len);
    return result;
}

static char* nv_get_wifissid (void)
{
    return nvdata.wifissid;
}

static int nv_set_wifipass (char *val)
{
    int result = 0;
    if (NULL == val)
        return 1;
    memset(nvdata.wifipass, 0, sizeof(nvdata.wifipass));
    int len = strlen(val);
    if (len >= sizeof(nvdata.wifipass))
        len = sizeof(nvdata.wifipass)-1;
    memcpy(nvdata.wifipass, val, len);
    return result;
}

static char* nv_get_wifipass (void)
{
    return nvdata.wifipass;
}

static int nv_set_callsign (char *val)
{
    int result = 0;
    if (NULL == val)
        return 1;
    memset(nvdata.callsign, 0, sizeof(nvdata.callsign));
    int len = strlen(val);
    if (len >= sizeof(nvdata.callsign))
        len = sizeof(nvdata.callsign)-1;
    memcpy(nvdata.callsign, val, len);
    return result;
}

static char* nv_get_callsign (void)
{
    return nvdata.callsign;
}

static int nv_set_locator (char *val)
{
    int result = 0;
    if (NULL == val)
        return 1;
    memset(nvdata.locator, 0, sizeof(nvdata.locator));
    int len = strlen(val);
    if (len >= sizeof(nvdata.locator))
        len = sizeof(nvdata.locator)-1;
    memcpy(nvdata.locator, val, len);
    return result;
}

static char* nv_get_locator (void)
{
    return nvdata.locator;
}

static int nv_set_rfpower (char *val)
{
    int result = 0;
    if (NULL == val)
        return 1;
    memset(nvdata.rfpower, 0, sizeof(nvdata.rfpower));
    int len = strlen(val);
    if (len >= sizeof(nvdata.rfpower))
        len = sizeof(nvdata.rfpower)-1;
    memcpy(nvdata.rfpower, val, len);
    return result;
}

static char* nv_get_rfpower (void)
{
    return nvdata.rfpower;
}

static int nv_set_wspr_sta (char *val)
{
    int result = 0;
    uint8_t minute_start;
    if (0 == val[0])
        printf("%u\n", nvdata.wspr_sta);
    else
    {
        int scanresult = sscanf(val, "%hhu", &minute_start);
        if (1 != scanresult)
        {
            ESP_LOGE(TAG, "%s(%d): ошибка sscanf для %s", __FUNCTION__, __LINE__, val);
            result = -1;
        }
        else
        {
            if (minute_start < 60 && (minute_start % 2) == 0) 
                nvdata.wspr_sta = minute_start;
            else
            {
                ESP_LOGE(TAG, "Ошибка %s: допустимо 0..58, значение должно быть четным.", val);
                result = -1;
            }
        }
    }
    return result;
}

static char* nv_get_wspr_sta (void)
{
    sprintf(paramstr, "%u", nvdata.wspr_sta);
    return paramstr;
}

static int nv_set_wspr_int (char *val)
{
    int result = 0;
    uint8_t minute_interval;
    if (0 == val[0])
        printf("%u\n", nvdata.wspr_int);
    else
    {
        int scanresult = sscanf(val, "%hhu", &minute_interval);
        if (1 != scanresult)
        {
            ESP_LOGE(TAG, "%s(%d): ошибка sscanf для %s", __FUNCTION__, __LINE__, val);
            result = -1;
        }
        else
        {
            if ((minute_interval != 0) && (minute_interval < 34) && ((minute_interval % 2) == 0)) 
                nvdata.wspr_int = minute_interval;
            else
            {
                ESP_LOGE(TAG, "Ошибка %s: допустимо 2..32, значение должно быть четным.", val);
                result = -1;
            }
        }
    }
    return result;
}

static char* nv_get_wspr_int (void)
{
    sprintf(paramstr, "%u", nvdata.wspr_int);
    return paramstr;
}

TNVparam nvparam[] =
{
    {
        .name = "debug",
        .funcset = nv_set_debug,
        .funcget = nv_get_debug,
    },
    {
        .name = "channel",
        .funcset = nv_set_channel,
        .funcget = nv_get_channel
    },
    {
        .name = "GPSused",
        .funcset = nv_set_GPSused,
        .funcget = nv_get_GPSused
    },
    {
        .name = "xtalfreq",
        .funcset = nv_set_xtalfreq,
        .funcget = nv_get_xtalfreq
    },
    {
        .name = "fK",
        .funcset = nv_set_fK,
        .funcget = nv_get_fK
    },
    {
        .name = "vref",
        .funcset = nv_set_vref,
        .funcget = nv_get_vref
    },
    {
        .name = "timezone",
        .funcset = nv_set_timezone,
        .funcget = nv_get_timezone
    },
    {
        .name = "sleepsec",
        .funcset = nv_set_sleepsec,
        .funcget = nv_get_sleepsec
    },
    {
        .name = "BFOtx",
        .funcset = nv_set_BFOtx,
        .funcget = nv_get_BFOtx
    },
    {
        .name = "ssbmode",
        .funcset = nv_set_SSB_or_CW,
        .funcget = nv_get_SSB_or_CW
    },
    {
        .name = "wifissid",
        .funcset = nv_set_wifissid,
        .funcget = nv_get_wifissid
    },
    {
        .name = "wifipass",
        .funcset = nv_set_wifipass,
        .funcget = nv_get_wifipass
    },
    {
        .name = "callsign",
        .funcset = nv_set_callsign,
        .funcget = nv_get_callsign
    },
    {
        .name = "locator",
        .funcset = nv_set_locator,
        .funcget = nv_get_locator
    },
    {
        .name = "rfpower",
        .funcset = nv_set_rfpower,
        .funcget = nv_get_rfpower
    },
    {
        .name = "wspr_sta",
        .funcset = nv_set_wspr_sta,
        .funcget = nv_get_wspr_sta
    },
    {
        .name = "wspr_int",
        .funcset = nv_set_wspr_int,
        .funcget = nv_get_wspr_int
    },
    {
        .name = "wsprf",
        .funcset = nv_set_wsprf,
        .funcget = nv_get_wsprf
    },
    {
        .name = NULL
    }
};

TNVsettings nvdata;

TNVparam *nv_find_param(char *pname)
{
    TNVparam *result = &nvparam[0];
    
    while(result->name && strcmp(result->name, pname))
    {
        result++;
    }
    if (NULL == result->name)
    {
        ESP_LOGE(TAG, "Параметр %s не найден.", pname);
        result = NULL;
    }
    return result;
}

void nv_show_param_names(void)
{
    TNVparam *result = &nvparam[0];
    
    while(result->name)
    {
        printf("\t%s\n", result->name);
        result++;
    }
}

static char *genBFOname (int i)
{
    static char result[10];
    memset(result, 0, sizeof(result));
    sprintf(result, "BFOtx%i", i);
    return result;
}

static esp_err_t saveBFOtx (nvs_handle_t nvsh, int16_t *bfotable)
{
    esp_err_t err = ESP_OK;
    for (int i=0; i<CHANNEL_MAX; i++)
    {
        err = nvs_set_i16(nvsh, genBFOname(i), bfotable[i]);
        if (ESP_OK != err) break;
    }
    return err;
}

static esp_err_t loadBFOtx (nvs_handle_t nvsh, int16_t *bfotable)
{
    esp_err_t err = ESP_OK;
    for (int i=0; i<CHANNEL_MAX; i++)
    {
        err = nvs_get_i16(nvsh, genBFOname(i), bfotable+i);
        if (ESP_OK != err) break;
    }
    return err;
}

esp_err_t LoadNV (TNVsettings *pnvs)
{
    esp_err_t err;
    nvs_handle_t my_nvs_handle;
    memset(pnvs, 0, sizeof(TNVsettings));
    do
    {
        err = nvs_open("storage", NVS_READWRITE, &my_nvs_handle);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "Error (%s) opening NVS handle!", esp_err_to_name(err));
            break;
        }
        ESP_LOGI(TAG, "[%s] nvs_open OK", __FUNCTION__);
        err = nvs_get_u32(my_nvs_handle, "crc_seed", &pnvs->crc_seed);
        if (ESP_OK != err) break;
        err = nvs_get_u32(my_nvs_handle, "save_counter", &pnvs->save_counter);
        if (ESP_OK != err) break;
        err = nvs_get_u8(my_nvs_handle,  "debug", (uint8_t*)&pnvs->debug);
        if (ESP_OK != err) break;
        err = nvs_get_u8(my_nvs_handle,  "channel", &pnvs->channel);
        if (ESP_OK != err) break;
        err = nvs_get_u8(my_nvs_handle,  "GPSused", (uint8_t*)&pnvs->GPSused);
        if (ESP_OK != err) break;
        err = nvs_get_u32(my_nvs_handle, "xtalfreq", &pnvs->xtalfreq);
        if (ESP_OK != err) break;;
        d32 tempval;
        err = nvs_get_u32(my_nvs_handle, "fK0",      &tempval.d32[0]);
        if (ESP_OK != err) break;
        err = nvs_get_u32(my_nvs_handle, "fK1",      &tempval.d32[1]);
        if (ESP_OK != err) break;
        nvdata.fK = tempval.d;
        err = nvs_get_u32(my_nvs_handle, "vref", (uint32_t*)&pnvs->vref);
        if (ESP_OK != err) break;
        err = nvs_get_u8(my_nvs_handle, "timezone", &pnvs->timezone);
        if (ESP_OK != err) break;
        err = nvs_get_u32(my_nvs_handle, "sleepsec", &pnvs->sleepsec);
        if (ESP_OK != err) break;
        err = loadBFOtx(my_nvs_handle, pnvs->BFOtx);
        if (ESP_OK != err) break;
        err = nvs_get_u8(my_nvs_handle, "ssbmode", (uint8_t*)&pnvs->ssbmode);
        if (ESP_OK != err) break;
        size_t length = WIFI_MAXLENGTH_SSID;
        err = nvs_get_str(my_nvs_handle, "wifissid", pnvs->wifissid, &length);
        if (ESP_OK != err) break;
        length = WIFI_MAXLENGTH_PASS;
        err = nvs_get_str(my_nvs_handle, "wifipass", pnvs->wifipass, &length);
        if (ESP_OK != err) break;
        length = 7;
        err = nvs_get_str(my_nvs_handle, "callsign", pnvs->callsign, &length);
        if (ESP_OK != err) break;
        length = 5;
        err = nvs_get_str(my_nvs_handle, "locator", pnvs->locator, &length);
        if (ESP_OK != err) break;
        length = 3;
        err = nvs_get_str(my_nvs_handle, "rfpower", pnvs->rfpower, &length);
        if (ESP_OK != err) break;
        err = nvs_get_u8(my_nvs_handle, "wspr_sta", &pnvs->wspr_sta);
        if (ESP_OK != err) break;
        err = nvs_get_u8(my_nvs_handle, "wspr_int", &pnvs->wspr_int);
        if (ESP_OK != err) break;
        err = nvs_get_u32(my_nvs_handle, "wsprf", &pnvs->wsprf);
        if (ESP_OK != err) break;
        err = nvs_get_u32(my_nvs_handle, "CRC32", &pnvs->CRC32);
    }while(false);
    nvs_close(my_nvs_handle);
    return err;
}

bool CheckNV (TNVsettings *pnvs)
{
    uint32_t crc32 = esp_rom_crc32_le(CRC_SEED, (uint8_t *)pnvs, sizeof(TNVsettings)-sizeof(uint32_t));
    return crc32 == pnvs->CRC32;
}

void SetDefalutsNV (TNVsettings *pnvs)
{
    *pnvs = nvdefault;
}

void SaveNV (TNVsettings *pnvs)
{
    nvs_handle_t my_nvs_handle;
    TNVsettings tempnvs;
    LoadNV(&tempnvs);

    if (0 == memcmp(&tempnvs, pnvs, sizeof(TNVsettings)))
    {
        printf("SaveNV: no need save\n");
        return;
    }

    esp_err_t err;
    err = nvs_open("storage", NVS_READWRITE, &my_nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error (%s) opening NVS handle!", esp_err_to_name(err));
        return;
    }

    ESP_LOGI(TAG, "[%s] nvs_open OK", __FUNCTION__);
    do
    {
        err = nvs_set_u32(my_nvs_handle, "crc_seed",     pnvs->crc_seed);
        if (ESP_OK != err) break;
        pnvs->save_counter++;
        err = nvs_set_u32(my_nvs_handle, "save_counter", pnvs->save_counter);
        if (ESP_OK != err) break;
        err = nvs_set_u8(my_nvs_handle,  "debug",        pnvs->debug);
        if (ESP_OK != err) break;
        err = nvs_set_u8(my_nvs_handle,  "channel",      pnvs->channel);
        if (ESP_OK != err) break;
        err = nvs_set_u8(my_nvs_handle,  "GPSused",      pnvs->GPSused);
        if (ESP_OK != err) break;
        err = nvs_set_u32(my_nvs_handle, "xtalfreq",     pnvs->xtalfreq);
        if (ESP_OK != err) break;
        d32 tempval;
        tempval.d = pnvs->fK;
        err = nvs_set_u32(my_nvs_handle, "fK0",          tempval.d32[0]);
        if (ESP_OK != err) break;
        err = nvs_set_u32(my_nvs_handle, "fK1",          tempval.d32[1]);
        if (ESP_OK != err) break;
        uint32_t u32tmp;
        memcpy(&u32tmp, &pnvs->vref, sizeof(u32tmp));
        err = nvs_set_u32(my_nvs_handle, "vref", u32tmp);
        if (ESP_OK != err) break;
        err = nvs_set_u8(my_nvs_handle,  "timezone",     pnvs->timezone);
        if (ESP_OK != err) break;
        err = nvs_set_u32(my_nvs_handle, "sleepsec",     pnvs->sleepsec);
        if (ESP_OK != err) break;
        err = saveBFOtx(my_nvs_handle, pnvs->BFOtx);
        if (ESP_OK != err) break;
        err = nvs_set_u8(my_nvs_handle,  "ssbmode",      pnvs->ssbmode);
        if (ESP_OK != err) break;
        err = nvs_set_str(my_nvs_handle, "wifissid",     pnvs->wifissid);
        if (ESP_OK != err) break;
        err = nvs_set_str(my_nvs_handle, "wifipass",     pnvs->wifipass);
        if (ESP_OK != err) break;
        err = nvs_set_str(my_nvs_handle, "callsign",     pnvs->callsign);
        if (ESP_OK != err) break;
        err = nvs_set_str(my_nvs_handle, "locator",      pnvs->locator);
        if (ESP_OK != err) break;
        err = nvs_set_str(my_nvs_handle, "rfpower",      pnvs->rfpower);
        if (ESP_OK != err) break;
        err = nvs_set_u8(my_nvs_handle,  "wspr_sta",     pnvs->wspr_sta);
        if (ESP_OK != err) break;
        err = nvs_set_u8(my_nvs_handle,  "wspr_int",     pnvs->wspr_int);
        if (ESP_OK != err) break;
        err = nvs_set_u32(my_nvs_handle, "wsprf",     pnvs->wsprf);
        if (ESP_OK != err) break;
        pnvs->CRC32 = esp_rom_crc32_le(CRC_SEED, (uint8_t *)pnvs, sizeof(TNVsettings)-sizeof(uint32_t));
        err = nvs_set_u32(my_nvs_handle, "CRC32", pnvs->CRC32);
        if (ESP_OK != err) break;
        ESP_LOGI(TAG, "Committing updates in NVS ...");
        err = nvs_commit(my_nvs_handle);
    }while(false);
    if (ESP_OK != err)
    {
        ESP_LOGE(TAG, "Error SaveNV");
    }
    nvs_close(my_nvs_handle);
}

void nvstorageinit (void)
{
    // Initialize NVS
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        // NVS partition was truncated and needs to be erased
        // Retry nvs_flash_init
        ESP_LOGW(TAG, "nvs_flash_erase...");
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    else
    {
        ESP_LOGI(TAG, "nvs_flash_init OK");
    }
    ESP_ERROR_CHECK( err );
}
