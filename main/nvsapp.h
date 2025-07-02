#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"
#include "radiochannels.h"
#include "settings.h"

#define CRC_SEED 0xDEADBEEF

#define CW_MODE  0
#define SSB_MODE 1

typedef int   (*nv_param_func_set_t)(char *val);
typedef char* (*nv_param_func_get_t)(void);

typedef struct
{
    char *name;
    nv_param_func_set_t funcset;
    nv_param_func_get_t funcget;
}TNVparam;

typedef struct
{
    uint32_t crc_seed;
    uint32_t save_counter;
    bool debug;
    uint8_t channel;
    bool GPSused;
    uint32_t xtalfreq;
    double fK;                  // factor for freq quartz correction
    float vref;
    uint8_t timezone;
    uint32_t sleepsec;
    int16_t BFOtx[CHANNEL_MAX]; // offset TX in Hz
    bool ssbmode;               // 1: SSB, 0: CW
    char wifissid[WIFI_MAXLENGTH_SSID];
    char wifipass[WIFI_MAXLENGTH_PASS];
    uint8_t wspr_sta;           // minute of WSPR start time
    uint8_t wspr_int;           // WSPR interval in minutes
    uint32_t CRC32;
}TNVsettings;

extern const TNVsettings nvdefault;
extern TNVsettings nvdata;

esp_err_t LoadNV (TNVsettings *pnvs);
bool CheckNV (TNVsettings *pnvs);
void SetDefalutsNV (TNVsettings *pnvs);
void SaveNV (TNVsettings *pnvs);
void ShowNV (TNVsettings *pnvs);
void nvstorageinit (void);
TNVparam *nv_find_param(char *pname);
void nv_show_param_names(void);
