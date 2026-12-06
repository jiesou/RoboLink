#pragma once
#include "firmware_config.h"

void ws2812_init(void);
void ws2812_set(uint8_t group, uint8_t index, uint8_t rgb[3]);

