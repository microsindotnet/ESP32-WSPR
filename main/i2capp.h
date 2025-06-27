#pragma once
#include "driver/i2c.h"
#include "driver/i2c_master.h"

extern i2c_master_bus_handle_t i2c_bus_handle;

void I2Cinit (void);
uint8_t i2cRecvRegister(uint8_t reg);
void i2cSendRegister(uint8_t reg, uint8_t data);
void i2cSendRegisterBlock(uint8_t reg, uint8_t *data, uint8_t bytes);