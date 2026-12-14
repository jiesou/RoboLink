#pragma once
#include "firmware_config.h"

void ws2812_init(void);
void ws2812_set(uint8_t group, uint8_t index, uint8_t rgb[3]);

static inline void ws2812_set_warn(uint8_t group, uint8_t index)
{
    uint8_t rgb[3] = {255, 0, 0};
    ws2812_set(group, index, rgb);
}

static inline void ws2812_set_powering(uint8_t group, uint8_t index)
{
    uint8_t rgb[3] = {0, 255, 0};
    ws2812_set(group, index, rgb);
}

static inline void ws2812_set_shutting(uint8_t group, uint8_t index)
{
    uint8_t rgb[3] = {0, 0, 255};
    ws2812_set(group, index, rgb);
}

