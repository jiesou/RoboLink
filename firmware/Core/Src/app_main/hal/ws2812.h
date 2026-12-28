#pragma once
#include "firmware_config.h"

void ws2812_init(void);
void ws2812_write(const uint8_t pixels[WS2812_COUNT][3]);
