#pragma once
#include <stdint.h>

/* 单音原语层，抽自 AlarmESPMatrix32 的 buzzer。
 * RoboLink 是有源蜂鸣器只认电平，frequency 不发声，仅保留在音符里兼容原曲谱。 */
void buzzer_init(void);
void buzzer_update(uint32_t now);
void buzzer_on(uint16_t frequency, uint16_t duration_ms);
void buzzer_on_when(uint16_t frequency, uint16_t delay_ms);
void buzzer_on_for(uint16_t frequency, uint16_t duration_ms, uint16_t delay_ms);
void buzzer_off(void);

static inline void buzzer_tap_low(void)
{
    buzzer_on(1000, 15);
}

static inline void buzzer_tap_high(void)
{
    buzzer_on(3000, 15);
}
