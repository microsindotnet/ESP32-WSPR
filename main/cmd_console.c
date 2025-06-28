/*
 * SPDX-FileCopyrightText: 2022-2024 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Unlicense OR CC0-1.0
 */
/* cmd_console.c

   This example code is in the Public Domain (or CC0 licensed, at your option.)

   Unless required by applicable law or agreed to in writing, this
   software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
   CONDITIONS OF ANY KIND, either express or implied.
*/
#include <stdio.h>
#include <string.h>
#include "argtable3/argtable3.h"
#include "driver/i2c_master.h"
#include "esp_console.h"
#include "esp_log.h"
#include "settings.h"
#include "nvsapp.h"
//#include "si5351a_synth.h"
#include "sleep.h"
#include "pins.h"
#include "i2capp.h"
#include "wifiapp.h"
#include "util.h"
#include "ds3231.h"

static const char *TAG = "cmd_console";

static uint32_t i2c_frequency = I2C_SPEED_HZ;
static double freqMHz = 26.990;

static esp_err_t i2c_get_port(int port, i2c_port_t *i2c_port)
{
    if (port >= I2C_NUM_MAX) {
        ESP_LOGE(TAG, "Wrong port number: %d", port);
        return ESP_FAIL;
    }
    *i2c_port = port;
    return ESP_OK;
}

static struct {
    struct arg_int *port;
    struct arg_int *freq;
    struct arg_int *sda;
    struct arg_int *scl;
    struct arg_end *end;
} i2cconfig_args;

static int do_i2cconfig_cmd(int argc, char **argv)
{
    int nerrors = arg_parse(argc, argv, (void **)&i2cconfig_args);
    i2c_port_t i2c_port = I2C_NUM_0;
    int i2c_gpio_sda = 0;
    int i2c_gpio_scl = 0;
    if (nerrors != 0) {
        arg_print_errors(stderr, i2cconfig_args.end, argv[0]);
        return 0;
    }

    /* Check "--port" option */
    if (i2cconfig_args.port->count) {
        if (i2c_get_port(i2cconfig_args.port->ival[0], &i2c_port) != ESP_OK) {
            return 1;
        }
    }
    /* Check "--freq" option */
    if (i2cconfig_args.freq->count) {
        i2c_frequency = i2cconfig_args.freq->ival[0];
    }
    /* Check "--sda" option */
    i2c_gpio_sda = i2cconfig_args.sda->ival[0];
    /* Check "--scl" option */
    i2c_gpio_scl = i2cconfig_args.scl->ival[0];

    // re-init the bus
    if (i2c_del_master_bus(i2c_bus_handle) != ESP_OK) {
        return 1;
    }

    i2c_master_bus_config_t i2c_bus_config = {
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .i2c_port = i2c_port,
        .scl_io_num = i2c_gpio_scl,
        .sda_io_num = i2c_gpio_sda,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };

    if (i2c_new_master_bus(&i2c_bus_config, &i2c_bus_handle) != ESP_OK) {
        return 1;
    }

    return 0;
}

static void register_i2cconfig(void)
{
    i2cconfig_args.port = arg_int0(NULL, "port", "<0|1>", "Set the I2C bus port number");
    i2cconfig_args.freq = arg_int0(NULL, "freq", "<Hz>", "Set the frequency(Hz) of I2C bus");
    i2cconfig_args.sda = arg_int1(NULL, "sda", "<gpio>", "Set the gpio for I2C SDA");
    i2cconfig_args.scl = arg_int1(NULL, "scl", "<gpio>", "Set the gpio for I2C SCL");
    i2cconfig_args.end = arg_end(2);
    const esp_console_cmd_t i2cconfig_cmd = {
        .command = "i2cconfig",
        .help = "Config I2C bus",
        .hint = NULL,
        .func = &do_i2cconfig_cmd,
        .argtable = &i2cconfig_args
    };
//while(1)
//{
//LED_INV();
//printf(".\n");
//vTaskDelay(1000 / portTICK_PERIOD_MS);
//}
    ESP_ERROR_CHECK(esp_console_cmd_register(&i2cconfig_cmd));
}

static int do_i2cdetect_cmd(int argc, char **argv)
{
    uint8_t address;
    printf("     0  1  2  3  4  5  6  7  8  9  a  b  c  d  e  f\r\n");
    for (int i = 0; i < 128; i += 16) {
        printf("%02x: ", i);
        for (int j = 0; j < 16; j++) {
            fflush(stdout);
            address = i + j;
            esp_err_t ret = i2c_master_probe(i2c_bus_handle, address, I2C_TOOL_TIMEOUT_VALUE_MS);
            if (ret == ESP_OK) {
                printf("%02x ", address);
            } else if (ret == ESP_ERR_TIMEOUT) {
                printf("UU ");
            } else {
                printf("-- ");
            }
        }
        printf("\r\n");
    }

    return 0;
}

static void register_i2cdetect(void)
{
    const esp_console_cmd_t i2cdetect_cmd = {
        .command = "i2cdetect",
        .help = "Scan I2C bus for devices",
        .hint = NULL,
        .func = &do_i2cdetect_cmd,
        .argtable = NULL
    };
    ESP_ERROR_CHECK(esp_console_cmd_register(&i2cdetect_cmd));
}

static struct {
    struct arg_int *chip_address;
    struct arg_int *register_address;
    struct arg_int *data_length;
    struct arg_end *end;
} i2cget_args;

static int do_i2cget_cmd(int argc, char **argv)
{
    int nerrors = arg_parse(argc, argv, (void **)&i2cget_args);
    if (nerrors != 0) {
        arg_print_errors(stderr, i2cget_args.end, argv[0]);
        return 0;
    }

    /* Check chip address: "-c" option */
    int chip_addr = i2cget_args.chip_address->ival[0];
    /* Check register address: "-r" option */
    int data_addr = -1;
    if (i2cget_args.register_address->count) {
        data_addr = i2cget_args.register_address->ival[0];
    }
    /* Check data length: "-l" option */
    int len = 1;
    if (i2cget_args.data_length->count) {
        len = i2cget_args.data_length->ival[0];
    }
    uint8_t *data = malloc(len);

    i2c_device_config_t i2c_dev_conf = {
        .scl_speed_hz = i2c_frequency,
        .device_address = chip_addr,
    };
    i2c_master_dev_handle_t dev_handle;
    if (i2c_master_bus_add_device(i2c_bus_handle, &i2c_dev_conf, &dev_handle) != ESP_OK) {
        return 1;
    }

    esp_err_t ret = i2c_master_transmit_receive(dev_handle, (uint8_t*)&data_addr, 1, data, len, I2C_TOOL_TIMEOUT_VALUE_MS);
    if (ret == ESP_OK) {
        for (int i = 0; i < len; i++) {
            printf("0x%02x ", data[i]);
            if ((i + 1) % 16 == 0) {
                printf("\r\n");
            }
        }
        if (len % 16) {
            printf("\r\n");
        }
    } else if (ret == ESP_ERR_TIMEOUT) {
        ESP_LOGW(TAG, "Bus is busy");
    } else {
        ESP_LOGW(TAG, "Read failed");
    }
    free(data);
    if (i2c_master_bus_rm_device(dev_handle) != ESP_OK) {
        return 1;
    }
    return 0;
}

static void register_i2cget(void)
{
    i2cget_args.chip_address = arg_int1("c", "chip", "<chip_addr>", "Specify the address of the chip on that bus");
    i2cget_args.register_address = arg_int0("r", "register", "<register_addr>", "Specify the address on that chip to read from");
    i2cget_args.data_length = arg_int0("l", "length", "<length>", "Specify the length to read from that data address");
    i2cget_args.end = arg_end(1);
    const esp_console_cmd_t i2cget_cmd = {
        .command = "i2cget",
        .help = "Read registers visible through the I2C bus",
        .hint = NULL,
        .func = &do_i2cget_cmd,
        .argtable = &i2cget_args
    };
    ESP_ERROR_CHECK(esp_console_cmd_register(&i2cget_cmd));
}

static struct {
    struct arg_int *chip_address;
    struct arg_int *register_address;
    struct arg_int *data;
    struct arg_end *end;
} i2cset_args;

static int do_i2cset_cmd(int argc, char **argv)
{
    int nerrors = arg_parse(argc, argv, (void **)&i2cset_args);
    if (nerrors != 0) {
        arg_print_errors(stderr, i2cset_args.end, argv[0]);
        return 0;
    }

    /* Check chip address: "-c" option */
    int chip_addr = i2cset_args.chip_address->ival[0];
    /* Check register address: "-r" option */
    int data_addr = 0;
    if (i2cset_args.register_address->count) {
        data_addr = i2cset_args.register_address->ival[0];
    }
    /* Check data: "-d" option */
    int len = i2cset_args.data->count;

    i2c_device_config_t i2c_dev_conf = {
        .scl_speed_hz = i2c_frequency,
        .device_address = chip_addr,
    };
    i2c_master_dev_handle_t dev_handle;
    if (i2c_master_bus_add_device(i2c_bus_handle, &i2c_dev_conf, &dev_handle) != ESP_OK) {
        return 1;
    }

    uint8_t *data = malloc(len + 1);
    data[0] = data_addr;
    for (int i = 0; i < len; i++) {
        data[i + 1] = i2cset_args.data->ival[i];
    }
    esp_err_t ret = i2c_master_transmit(dev_handle, data, len + 1, I2C_TOOL_TIMEOUT_VALUE_MS);
    if (ret == ESP_OK) {
        //ESP_LOGI(TAG, "Write OK");
    } else if (ret == ESP_ERR_TIMEOUT) {
        ESP_LOGW(TAG, "Bus is busy");
    } else {
        ESP_LOGW(TAG, "Write Failed");
    }

    free(data);
    if (i2c_master_bus_rm_device(dev_handle) != ESP_OK) {
        return 1;
    }
    return 0;
}

static void register_i2cset(void)
{
    i2cset_args.chip_address = arg_int1("c", "chip", "<chip_addr>", "Specify the address of the chip on that bus");
    i2cset_args.register_address = arg_int0("r", "register", "<register_addr>", "Specify the address on that chip to read from");
    i2cset_args.data = arg_intn(NULL, NULL, "<data>", 0, 256, "Specify the data to write to that data address");
    i2cset_args.end = arg_end(2);
    const esp_console_cmd_t i2cset_cmd = {
        .command = "i2cset",
        .help = "Set registers visible through the I2C bus",
        .hint = NULL,
        .func = &do_i2cset_cmd,
        .argtable = &i2cset_args
    };
    ESP_ERROR_CHECK(esp_console_cmd_register(&i2cset_cmd));
}

static struct {
    struct arg_int *chip_address;
    struct arg_int *size;
    struct arg_end *end;
} i2cdump_args;

static int do_i2cdump_cmd(int argc, char **argv)
{
    int nerrors = arg_parse(argc, argv, (void **)&i2cdump_args);
    if (nerrors != 0) {
        arg_print_errors(stderr, i2cdump_args.end, argv[0]);
        return 0;
    }

    /* Check chip address: "-c" option */
    int chip_addr = i2cdump_args.chip_address->ival[0];
    /* Check read size: "-s" option */
    int size = 1;
    if (i2cdump_args.size->count) {
        size = i2cdump_args.size->ival[0];
    }
    if (size != 1 && size != 2 && size != 4) {
        ESP_LOGE(TAG, "Wrong read size. Only support 1,2,4");
        return 1;
    }

    i2c_device_config_t i2c_dev_conf = {
        .scl_speed_hz = i2c_frequency,
        .device_address = chip_addr,
    };
    i2c_master_dev_handle_t dev_handle;
    if (i2c_master_bus_add_device(i2c_bus_handle, &i2c_dev_conf, &dev_handle) != ESP_OK) {
        return 1;
    }

    uint8_t data_addr;
    uint8_t data[4];
    int32_t block[16];
    printf("     0  1  2  3  4  5  6  7  8  9  a  b  c  d  e  f"
           "    0123456789abcdef\r\n");
    for (int i = 0; i < 128; i += 16) {
        printf("%02x: ", i);
        for (int j = 0; j < 16; j += size) {
            fflush(stdout);
            data_addr = i + j;
            esp_err_t ret = i2c_master_transmit_receive(dev_handle, &data_addr, 1, data, size, I2C_TOOL_TIMEOUT_VALUE_MS);
            if (ret == ESP_OK) {
                for (int k = 0; k < size; k++) {
                    printf("%02x ", data[k]);
                    block[j + k] = data[k];
                }
            } else {
                for (int k = 0; k < size; k++) {
                    printf("XX ");
                    block[j + k] = -1;
                }
            }
        }
        printf("   ");
        for (int k = 0; k < 16; k++) {
            if (block[k] < 0) {
                printf("X");
            }
            if ((block[k] & 0xff) == 0x00 || (block[k] & 0xff) == 0xff) {
                printf(".");
            } else if ((block[k] & 0xff) < 32 || (block[k] & 0xff) >= 127) {
                printf("?");
            } else {
                printf("%c", (char)(block[k] & 0xff));
            }
        }
        printf("\r\n");
    }
    if (i2c_master_bus_rm_device(dev_handle) != ESP_OK) {
        return 1;
    }
    return 0;
}

static void register_i2cdump(void)
{
    i2cdump_args.chip_address = arg_int1("c", "chip", "<chip_addr>", "Specify the address of the chip on that bus");
    i2cdump_args.size = arg_int0("s", "size", "<size>", "Specify the size of each read");
    i2cdump_args.end = arg_end(1);
    const esp_console_cmd_t i2cdump_cmd = {
        .command = "i2cdump",
        .help = "Examine registers visible through the I2C bus",
        .hint = NULL,
        .func = &do_i2cdump_cmd,
        .argtable = &i2cdump_args
    };
    ESP_ERROR_CHECK(esp_console_cmd_register(&i2cdump_cmd));
}

void register_i2ctools(void)
{
    register_i2cconfig();
    register_i2cdetect();
    register_i2cget();
    register_i2cset();
    register_i2cdump();
}

static int do_info(int argc, char **argv)
{
    printf("[nvdata]\n");
    printf("crc_seed     %08lX\n",  nvdata.crc_seed);
    printf("save_counter %lu\n",    nvdata.save_counter);
    printf("debug        %u\n",     nvdata.debug);
    printf("channel      %u\n",     nvdata.channel);
    printf("GPSused      %u\n",     nvdata.GPSused);
    printf("xtalfreq     %lu\n",    nvdata.xtalfreq);
    printf("fK           %0.9lf\n", nvdata.fK);
    printf("vref         %f\n",     nvdata.vref);
    printf("timezone     %u\n",     nvdata.timezone);
    printf("sleepsec     %lu\n",    nvdata.sleepsec);
    printf("BFOtx:");
    for(int i=0; i<CHANNEL_MAX; i++)
        printf(" %u", nvdata.BFOtx[i]);
    printf("\n");
    printf("SSB:         ");
    if (nvdata.SSBUSB == 1)
        printf("LSB");
    else
        printf("USB");
    printf("\n");
    printf("wifissid     %s\n",     nvdata.wifissid);
    printf("wifipass     %s\n",     nvdata.wifipass);
    printf("CRC32        %08lX\n",  nvdata.CRC32);
    return 0;
}

static void register_info(void)
{
    const esp_console_cmd_t cmd = {
        .command = "i",
        .help = "Настройки, текущее состояние.",
        .hint = NULL,
        .func = &do_info
    };
    ESP_ERROR_CHECK( esp_console_cmd_register(&cmd) );
}

static int do_test(int argc, char **argv)
{
    //deep_sleep(SLEEP_SECONDS);
    return 0;
}

static void register_test(void)
{
    const esp_console_cmd_t cmd = {
        .command = "test",
        .help = "Тест",
        .hint = NULL,
        .func = &do_test
    };
    ESP_ERROR_CHECK( esp_console_cmd_register(&cmd) );
}

static int do_default(int argc, char **argv)
{
    SetDefalutsNV(&nvdata);
    return 0;
}

static void register_default(void)
{
    const esp_console_cmd_t cmd = {
        .command = "default",
        .help = "Загрузка настроек по умолчанию (без сохранения).",
        .hint = NULL,
        .func = &do_default
    };
    ESP_ERROR_CHECK( esp_console_cmd_register(&cmd) );
}

static int do_load(int argc, char **argv)
{
    LoadNV(&nvdata);
    return 0;
}

static void register_load(void)
{
    const esp_console_cmd_t cmd = {
        .command = "load",
        .help = "Загрузка настроек из энергонезависимого хранилища.",
        .hint = NULL,
        .func = &do_load
    };
    ESP_ERROR_CHECK( esp_console_cmd_register(&cmd) );
}

static int do_save(int argc, char **argv)
{
    SaveNV(&nvdata);
    return 0;
}

static void register_save(void)
{
    const esp_console_cmd_t cmd = {
        .command = "save",
        .help = "Сохранение настроек в энергонезависимое хранилище.",
        .hint = NULL,
        .func = &do_save
    };
    ESP_ERROR_CHECK( esp_console_cmd_register(&cmd) );
}

static struct {
    struct arg_dbl *fk;
    struct arg_end *end;
} double_args;

static int do_freq(int argc, char **argv)
{
    int nerrors = arg_parse(argc, argv, (void **)&double_args);
    if (argc == 1)
    {
        printf("Текущая частота %0.9lf МГц\n", freqMHz);
        return 0;
    }

    if (nerrors != 0) {
        arg_print_errors(stderr, double_args.end, argv[0]);
        return 0;
    }

    freqMHz = *double_args.fk->dval;
    printf("%0.9lf\n", freqMHz);
    return 0;
}

static void register_freq(void)
{
    double_args.fk = arg_dbl1("f", "freq", "<частота>", "Частота МГц.");
    double_args.end = arg_end(1);
    const esp_console_cmd_t cmd = {
        .command = "freq",
        .help = "Установить частоту настройки передатчика, МГц.",
        .hint = NULL,
        .func = &do_freq,
        .argtable = &double_args
    };
    ESP_ERROR_CHECK(esp_console_cmd_register(&cmd));
}

typedef struct {
    struct arg_str *param;
    struct arg_str *value;
    struct arg_end *end;
} nv_args_t;
static nv_args_t nv_args;

static int do_nv(int argc, char **argv)
{
    int result = 0;
    arg_parse(argc, argv, (void **) &nv_args);
    TNVparam *pnvp;

    switch(argc)
    {
    case 1:
        printf("Для команды %s нужно указать имя параметра:\n", argv[0]);
        nv_show_param_names();
        break;
    case 2:
    case 3:
        pnvp = nv_find_param(argv[1]);
        if (pnvp)
        {
            if (2 == argc)
                printf("%s\n", pnvp->funcget());
            else
                pnvp->funcset(argv[2]);
        }
        break;
    case 4:
        pnvp = nv_find_param(argv[1]);
        if (pnvp)
        {
            char bfoarg[32];
            strcpy(bfoarg, argv[2]);
            strcat(bfoarg, " ");
            strcat(bfoarg, argv[3]);
            pnvp->funcset(bfoarg);
        }
        break;
    default:
        printf("???\n");
        result = -1;
    }

    return result;
}

static void register_nv(void)
{
    nv_args.param = arg_str0(NULL, NULL, "параметр", "параметр");
    nv_args.value = arg_str1(NULL, NULL, "[значение]", "значение");
    nv_args.end = arg_end(2);
    const esp_console_cmd_t cmd = {
        .command = "nv",
        .help = "Установить параметр nvdata.",
        .hint = NULL,
        .func = &do_nv,
        .argtable = &nv_args
    };
    ESP_ERROR_CHECK(esp_console_cmd_register(&cmd));
}

static int do_on(int argc, char **argv)
{
    //TransmitterSetup(freqMHz * 1000000, 2);
    //startTransmitting();
    return 0;
}

static void register_on(void)
{
    const esp_console_cmd_t cmd = {
        .command = "on",
        .help = "ВКЛючить частоту на выходе 2 синтезатора Si5251.",
        .hint = NULL,
        .func = &do_on
    };
    ESP_ERROR_CHECK( esp_console_cmd_register(&cmd) );
}

static int do_off(int argc, char **argv)
{
    //stopTransmitting();
    return 0;
}

static void register_off(void)
{
    const esp_console_cmd_t cmd = {
        .command = "off",
        .help = "ВЫКЛючить частоту на выходе 2 синтезатора Si5251.",
        .hint = NULL,
        .func = &do_off
    };
    ESP_ERROR_CHECK( esp_console_cmd_register(&cmd) );
}

static int do_timegetSNTP(int argc, char **argv)
{
    wifi_obtain_time();
    return 0;
}

static void register_timeget(void)
{
    const esp_console_cmd_t cmd = {
        .command = "tsntp",
        .help = "Получить точное время по протоколу NTP (WiFi).",
        .hint = NULL,
        .func = &do_timegetSNTP
    };
    ESP_ERROR_CHECK( esp_console_cmd_register(&cmd) );
}

int do_timeshow(int argc, char **argv)
{
    time_t now = 0;
    get_sys_time(&now);
    struct tm timeinfo = {0};
    localtime_r(&now, &timeinfo);
    printf("Current local time: "); show_time(&timeinfo);
    printf("unix time: %lld\n", now);

    get_ds3231_time(&now);
    localtime_r(&now, &timeinfo);
    printf("DS3231M RTC time:   "); show_time(&timeinfo);
    printf("unix time: %lld\n", now);
    //strftime(strftime_buf, sizeof(strftime_buf), "%c", &timeinfo);
    //printf("The current time from the DS3231 RTC module is: %s\n", strftime_buf);
#if 0
   struct timeval tv;
   struct timezone tz;
   struct tm *today;
   int zone;
 
   gettimeofday(&tv,&tz);
 
   /* Отображение времени в удобном формате: */
   today = localtime(&tv.tv_sec);
   printf("%d:%0d:%0d.%ld\n",
            today->tm_hour,
            today->tm_min,
            today->tm_sec,
            tv.tv_usec);
   /* Установка временной зоны на часы, не минуты: */
   zone = tz.tz_minuteswest/60;
   /* Вычисление для зон восточнее GMT: */
   if( zone > 12 )
      zone -= 24;
   printf("Зона времени: GMT %+d\n", zone);
   printf("Коррекция летнего времени: %d час\n", tz.tz_dsttime);
#endif
   return 0;
}

static void register_timeshow(void)
{
    const esp_console_cmd_t cmd = {
        .command = "tshow",
        .help = "Показать текущее системное время.",
        .hint = NULL,
        .func = &do_timeshow
    };
    ESP_ERROR_CHECK( esp_console_cmd_register(&cmd) );
}

static int do_timesetmanual(int argc, char **argv)
{
    if (argc <= 1 || argc > 2)
    {
        printf("Укажите новое время в формате hhmmss.\n");
    }
    else
    {
        set_sys_time(argv[1]);
        time_t now;
        get_sys_time(&now);
        set_ds3231_time(&now);
    }
    return 0;
}

static void register_timesetmanual(void)
{
    const esp_console_cmd_t cmd = {
        .command = "tsm",
        .help = "Установить текущее время вручную (hhmmss).",
        .hint = NULL,
        .func = &do_timesetmanual
    };
    ESP_ERROR_CHECK( esp_console_cmd_register(&cmd) );
}

static int do_datesetmanual(int argc, char **argv)
{
    if (argc <= 1 || argc > 2)
    {
        printf("Укажите новую дату в формате YYMMDD.\n");
    }
    else
    {
        set_sys_date(argv[1]);
        time_t now;
        get_sys_time(&now);
        set_ds3231_time(&now);
    }
    return 0;
}

static void register_datesetmanual(void)
{
    const esp_console_cmd_t cmd = {
        .command = "dsm",
        .help = "Установить текущую дату вручную (YYMMDD).",
        .hint = NULL,
        .func = &do_datesetmanual
    };
    ESP_ERROR_CHECK( esp_console_cmd_register(&cmd) );
}

void register_common_commands(void)
{
    register_info();
    register_test();
    register_default();
    register_load();
    register_save();
    register_freq();
    register_on();
    register_off();
    register_nv();
    register_timeget();
    register_timeshow();
    register_timesetmanual();
    register_datesetmanual();
}
