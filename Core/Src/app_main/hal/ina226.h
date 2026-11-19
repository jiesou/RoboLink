#pragma once

#include "stm32f1xx_hal.h"
#include <stdint.h>

#define INA226_MAX_DEVICES 16

typedef struct {
    uint8_t address;
    uint16_t configuration;
    int16_t shunt_raw;
    uint16_t bus_raw;
    int16_t current_raw;
    uint16_t power_raw;
    int32_t shunt_uv;
    uint32_t bus_mv;
    int32_t current_ma;
    uint32_t power_mw;
    HAL_StatusTypeDef status;
} ina226_sample_t;

typedef struct {
    uint8_t count;
    uint16_t address_mask;
    uint8_t address_23_ready;
    uint16_t address_probed_mask;
    uint8_t address_status[16];
    uint8_t gpio_scl;
    uint8_t gpio_sda;
    uint8_t found_address[INA226_MAX_DEVICES];
    ina226_sample_t sample[INA226_MAX_DEVICES];
} ina226_report_t;

extern volatile ina226_report_t ina226_report;

uint8_t ina226_scan(I2C_HandleTypeDef *bus, uint8_t *addresses, uint8_t capacity);
HAL_StatusTypeDef ina226_configure(I2C_HandleTypeDef *bus, uint8_t address);
HAL_StatusTypeDef ina226_read(I2C_HandleTypeDef *bus, uint8_t address, ina226_sample_t *sample);
