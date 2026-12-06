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
void ina226_set_protect(ina226_sample_t *sample, int32_t limit_ma);
uint8_t ina226_alert_triggered(ina226_sample_t *sample);