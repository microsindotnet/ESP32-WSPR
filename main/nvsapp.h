#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"
#include "radiochannels.h"
#include "settings.h"

#define CRC_SEED 0xDEADBEEF

#define LSB_MODE 1 // 01
#define USB_MODE 2 // 10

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
    double fK;              // factor for freq quartz correction
    float vref;
    uint8_t timezone;
    uint32_t sleepsec;
    int16_t BFOtx[CHANNEL_MAX];     // offset TX in Hz
    uint8_t SSBUSB;         // LSB_MODE = 1 или USB_MODE = 2
    char wifissid[WIFI_MAXLENGTH_SSID];
    char wifipass[WIFI_MAXLENGTH_PASS];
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
