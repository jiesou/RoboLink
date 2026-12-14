#pragma once

#include <stdint.h>

typedef struct {
    uint8_t address;
    uint8_t ok;
    uint32_t bus_mv;
    int32_t current_ma;
    uint32_t power_mw;
} ina226_sample_t;

extern uint8_t ina226_count;
extern ina226_sample_t ina226_samples[4];

uint8_t ina226_init(void);
uint8_t ina226_read(ina226_sample_t *sample);