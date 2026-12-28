#pragma once

#include <stdint.h>

// 一切皆 Channel：Y0~Y3 是输出，X0~X4 是输入
enum { REF_Y0, REF_Y1, REF_Y2, REF_Y3, REF_X0, REF_X1, REF_X2, REF_X3, REF_X4, REF_COUNT };

void channels_init(void);
void channels_poll(void);

// 输出通道：继电器或低边开关的通断，以及对应 INA226 的电压电流
uint8_t channels_on(uint8_t ref);
void channels_set(uint8_t ref, uint8_t on);
uint32_t channels_bus_mv(uint8_t ref);
int32_t channels_current_ma(uint8_t ref);
uint8_t channels_overcurrent(uint8_t ref);

// 输入通道：X0~X3 光耦数字量，X4 是 200k/10k 分压后的 ADC
uint8_t channels_input_high(uint8_t ref);
uint16_t channels_adc_value(void);
uint32_t channels_adc_mv(void);

const char *channels_ref_name(uint8_t ref);
