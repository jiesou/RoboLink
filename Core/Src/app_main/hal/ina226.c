#include "hal/ina226.h"
#include "main.h"

extern I2C_HandleTypeDef hi2c2;

ina226_sample_t ina226_samples[4];

static uint8_t read16(uint8_t address, uint8_t reg, uint16_t *value)
{
    uint8_t data[2];
    if (HAL_I2C_Mem_Read(&hi2c2, (uint16_t)address << 1, reg, I2C_MEMADD_SIZE_8BIT, data, sizeof(data), 10) != HAL_OK) {
        return 0;
    }
    *value = (uint16_t)(data[0] << 8 | data[1]);
    return 1;
}

static uint8_t write16(uint8_t address, uint8_t reg, uint16_t value)
{
    uint8_t data[2] = {(uint8_t)(value >> 8), (uint8_t)value};
    return HAL_I2C_Mem_Write(&hi2c2, (uint16_t)address << 1, reg, I2C_MEMADD_SIZE_8BIT, data, sizeof(data), 10) == HAL_OK;
}

void ina226_init(void)
{
    for (uint8_t channel = 0; channel < 4; ++channel) {
        uint8_t address = 0x40 + channel;
        ina226_samples[channel].address = 0;
        ina226_samples[channel].ok = 0;
        if (HAL_I2C_IsDeviceReady(&hi2c2, (uint16_t)address << 1, 2, 10) != HAL_OK) continue;
        if (!write16(address, 0x00, 0x4527)) continue;  // 连续转换，4 次平均
        if (!write16(address, 0x05, 2048)) continue;    // 0.1mA/LSB，25mΩ 采样
        ina226_samples[channel].address = address;
    }
}

void ina226_read(ina226_sample_t *sample)
{
    uint16_t bus, current, power;

    if (sample->address == 0) {
        sample->ok = 0;
        return;
    }
    sample->ok = read16(sample->address, 0x02, &bus)          // 总线电压
                 && read16(sample->address, 0x04, &current)   // 电流
                 && read16(sample->address, 0x03, &power);    // 功率
    if (sample->ok) {
        sample->bus_mv = (uint32_t)(bus * 1.25f);
        sample->current_ma = (int32_t)((int16_t)current * 0.1f);
        sample->power_mw = (uint32_t)(power * 2.5f);
    }
}
void ina226_set_protect(ina226_sample_t *sample, int32_t limit_ma)
{
    if (sample->address == 0) return;
    /* 25mΩ 下 0.1mA/LSB 与分流 2.5uV/LSB 同为 x10 换算；SOL 比的是分流电压 */
    uint16_t raw = limit_ma > 0 ? (uint16_t)(limit_ma > 6553 ? 65535 : limit_ma * 10) : 0;
    write16(sample->address, 0x07, raw);
    write16(sample->address, 0x06, limit_ma > 0 ? 0x8000 : 0x0000);
}

uint8_t ina226_alert_triggered(ina226_sample_t *sample)
{
    uint16_t mask;
    if (sample->address == 0 || !read16(sample->address, 0x06, &mask)) return 0;
    return (mask & 0x0010) != 0;
}
