#pragma once

#include <stdint.h>

void ledfx_init(void);
void ledfx_tick(void);

// 让指定通道的指示灯亮蓝光闪烁，到期自动回到默认显示
void ledfx_indicate(const uint8_t *refs, uint8_t count, uint32_t duration_ms);
