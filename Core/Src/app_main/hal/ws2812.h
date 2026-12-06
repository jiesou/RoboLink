#pragma once
#include <stdint.h>

#define WS2812_COUNT 9

void ws2812_init(void);
/* number 为语义编号 1-9（1-5=X0-X4，6-9=CH0-CH3），内部换算物理像素 */
void ws2812_set(uint8_t number, uint8_t rgb[3]);
