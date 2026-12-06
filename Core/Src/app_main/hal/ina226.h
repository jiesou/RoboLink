#pragma once

#include <stdint.h>

typedef struct {
    uint8_t address;
    uint8_t ok;
    uint32_t bus_mv;
    int32_t current_ma;
    uint32_t power_mw;
} ina226_sample_t;

extern ina226_sample_t ina226_samples[4];

void ina226_init(void);
void ina226_read(ina226_sample_t *sample);