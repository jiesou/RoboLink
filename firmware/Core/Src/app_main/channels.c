#include "channels.h"
#include "main.h"
#include "hal/ina226.h"

extern ADC_HandleTypeDef hadc1;

static const char *const ref_names[] = {
    "Y0", "Y1", "Y2", "Y3", "X0", "X1", "X2", "X3", "X4"
};

// 单路上限，超过即报过流告警（25mΩ 采样，满量程约 3.2A）
enum { OVERCURRENT_MA = 2000 };

static uint8_t outputs[4];
static uint32_t bus_mv[4];
static int32_t current_ma[4];
static uint16_t adc_value;
static uint32_t adc_mv;

const char *channels_ref_name(uint8_t ref)
{
    return ref < REF_COUNT ? ref_names[ref] : "?";
}

static void write_output(uint8_t ref, uint8_t on)
{
    switch (ref) {
    case REF_Y0: HAL_GPIO_WritePin(CH0_EN_GPIO_Port, CH0_EN_Pin, on ? GPIO_PIN_SET : GPIO_PIN_RESET); break;
    case REF_Y1: HAL_GPIO_WritePin(CH1_EN_GPIO_Port, CH1_EN_Pin, on ? GPIO_PIN_SET : GPIO_PIN_RESET); break;
    case REF_Y2: HAL_GPIO_WritePin(CH2_EN_GPIO_Port, CH2_EN_Pin, on ? GPIO_PIN_SET : GPIO_PIN_RESET); break;
    case REF_Y3: HAL_GPIO_WritePin(CH3_EN_GPIO_Port, CH3_EN_Pin, on ? GPIO_PIN_RESET : GPIO_PIN_SET); break;
    }
}

void channels_init(void)
{
    // 输出默认全部断开，由主机显式打开
    for (uint8_t ref = REF_Y0; ref <= REF_Y3; ++ref) {
        channels_set(ref, 0);
    }
}

void channels_set(uint8_t ref, uint8_t on)
{
    if (ref > REF_Y3) return;
    write_output(ref, on);
    outputs[ref] = on != 0;
}

uint8_t channels_on(uint8_t ref)
{
    return ref <= REF_Y3 ? outputs[ref] : 0;
}

uint8_t channels_input_high(uint8_t ref)
{
    switch (ref) {
    case REF_X0: return HAL_GPIO_ReadPin(X0_IN_GPIO_Port, X0_IN_Pin) == GPIO_PIN_RESET;
    case REF_X1: return HAL_GPIO_ReadPin(X1_IN_GPIO_Port, X1_IN_Pin) == GPIO_PIN_RESET;
    case REF_X2: return HAL_GPIO_ReadPin(X2_IN_GPIO_Port, X2_IN_Pin) == GPIO_PIN_RESET;
    case REF_X3: return HAL_GPIO_ReadPin(X3_IN_GPIO_Port, X3_IN_Pin) == GPIO_PIN_RESET;
    }
    return 0;
}

uint16_t channels_adc_value(void)
{
    return adc_value;
}

uint32_t channels_adc_mv(void)
{
    return adc_mv;
}

static ina226_sample_t *meter(uint8_t ref)
{
    // INA226 地址是 0x40 | A1<<2 | A0，A1/A0 依次为 00/01/10/11 对应 CH0~CH3
    uint8_t address = (uint8_t)(0x40 | ((ref >> 1) << 2) | (ref & 1));
    for (uint8_t index = 0; index < ina226_count; ++index) {
        if (ina226_samples[index].address == address) return &ina226_samples[index];
    }
    return 0;
}

void channels_poll(void)
{
    if (HAL_ADC_Start(&hadc1) == HAL_OK) {
        if (HAL_ADC_PollForConversion(&hadc1, 1) == HAL_OK) {
            static uint32_t filtered;
            uint32_t sample = HAL_ADC_GetValue(&hadc1);
            filtered = (filtered * 15 + sample + 8) / 16;
            adc_value = (uint16_t)filtered;
            adc_mv = (filtered * 3300 * 21 + 4095 / 2) / 4095;  // 200k/10k 分压，仅作参考
        }
        HAL_ADC_Stop(&hadc1);
    }

    static uint32_t last_measurement;
    uint32_t now = HAL_GetTick();
    if (now - last_measurement < 1000) return;
    last_measurement = now;

    for (uint8_t ref = REF_Y0; ref <= REF_Y3; ++ref) {
        ina226_sample_t *sample = meter(ref);
        bus_mv[ref] = 0;
        current_ma[ref] = 0;
        if (sample && ina226_read(sample)) {
            bus_mv[ref] = sample->bus_mv;
            current_ma[ref] = sample->current_ma;
        }
    }
}

uint32_t channels_bus_mv(uint8_t ref)
{
    return ref <= REF_Y3 ? bus_mv[ref] : 0;
}

int32_t channels_current_ma(uint8_t ref)
{
    return ref <= REF_Y3 ? current_ma[ref] : 0;
}

uint8_t channels_overcurrent(uint8_t ref)
{
    return ref <= REF_Y3 && current_ma[ref] > OVERCURRENT_MA;
}
