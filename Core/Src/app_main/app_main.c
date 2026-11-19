#include "app_main.h"
#include "main.h"
#include "hal/ws2812.h"
#include "hal/ina226.h"
#include "usbd_cdc_if.h"
#include <stdio.h>
#include <string.h>

extern I2C_HandleTypeDef *ina226_i2c_bus;

static void rainbow_color(uint8_t hue, uint8_t color[3])
{
    uint8_t step;

    if (hue < 85) {
        step = (uint16_t)hue * 16 / 85;
        color[0] = 16 - step;
        color[1] = step;
        color[2] = 0;
    } else if (hue < 170) {
        step = (uint16_t)(hue - 85) * 16 / 85;
        color[0] = 0;
        color[1] = 16 - step;
        color[2] = step;
    } else {
        step = (uint16_t)(hue - 170) * 16 / 85;
        color[0] = step;
        color[1] = 0;
        color[2] = 16 - step;
    }
}

static void report(const char *text)
{
    uint16_t length = (uint16_t)strlen(text);
    for (uint8_t retry = 0; retry < 50; ++retry) {
        uint8_t status = CDC_Transmit_FS((uint8_t *)text, length);
        if (status == USBD_OK) {
            return;
        }
        if (status != USBD_BUSY) {
            return;
        }
        HAL_Delay(2);
    }
}

static void print_sample(const ina226_sample_t *sample)
{
    char line[128];
    int length = snprintf(line, sizeof(line),
                          "INA226 0x%02X cfg=0x%04X shunt=%d(%lduV) bus=%lu.%02luV current=%ldmA power=%lumW status=%d\r\n",
                          sample->address, sample->configuration, sample->shunt_raw,
                          (long)sample->shunt_uv, (unsigned long)(sample->bus_mv / 1000),
                          (unsigned long)(sample->bus_mv % 1000 / 10), (long)sample->current_ma,
                          (unsigned long)sample->power_mw, sample->status);
    if (length > 0 && length < sizeof(line)) {
        report(line);
    }
}

static void save_sample(uint8_t index, const ina226_sample_t *sample)
{
    volatile ina226_sample_t *saved = &ina226_report.sample[index];
    saved->address = sample->address;
    saved->configuration = sample->configuration;
    saved->shunt_raw = sample->shunt_raw;
    saved->bus_raw = sample->bus_raw;
    saved->current_raw = sample->current_raw;
    saved->power_raw = sample->power_raw;
    saved->shunt_uv = sample->shunt_uv;
    saved->bus_mv = sample->bus_mv;
    saved->current_ma = sample->current_ma;
    saved->power_mw = sample->power_mw;
    saved->status = sample->status;
}

void app_main(void)
{
    ws2812_init();
    uint32_t in_start = HAL_GetTick();
    uint32_t out_start = in_start;
    uint32_t last_measurement = in_start;
    uint8_t last_in_phase = 255;
    uint8_t last_out_phase = 255;
    uint8_t addresses[INA226_MAX_DEVICES];
    ina226_report.address_probed_mask = 0;
    memset((void *)ina226_report.address_status, 0, sizeof(ina226_report.address_status));
    ina226_report.gpio_scl = HAL_GPIO_ReadPin(I2C_SCL_GPIO_Port, I2C_SCL_Pin) == GPIO_PIN_SET;
    ina226_report.gpio_sda = HAL_GPIO_ReadPin(I2C_SDA_GPIO_Port, I2C_SDA_Pin) == GPIO_PIN_SET;
    GPIO_InitTypeDef software_i2c_gpio = {0};
    software_i2c_gpio.Pin = I2C_SCL_Pin | I2C_SDA_Pin;
    software_i2c_gpio.Mode = GPIO_MODE_OUTPUT_OD;
    software_i2c_gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOB, &software_i2c_gpio);
    HAL_GPIO_WritePin(GPIOB, I2C_SCL_Pin | I2C_SDA_Pin, GPIO_PIN_SET);
    uint8_t count = ina226_scan(ina226_i2c_bus, addresses, sizeof(addresses));
    char line[64];
    int length = snprintf(line, sizeof(line), "INA226 scan count=%u addr_0x23=%d\r\n", count,
                          HAL_I2C_IsDeviceReady(ina226_i2c_bus, 0x23 << 1, 1, 20) == HAL_OK);
    if (length > 0 && length < sizeof(line)) {
        report(line);
    }
    ina226_report.address_mask = 0;
    for (uint8_t index = 0; index < count; ++index) {
        ina226_report.address_mask |= (uint16_t)1 << (addresses[index] - 0x40);
    }
    ina226_report.address_23_ready = HAL_I2C_IsDeviceReady(ina226_i2c_bus, 0x23 << 1, 1, 20) == HAL_OK;
    ina226_report.count = count;
    for (uint8_t index = 0; index < count; ++index) {
        ina226_sample_t sample = {.address = addresses[index]};
        sample.status = ina226_configure(ina226_i2c_bus, addresses[index]);
        save_sample(index, &sample);
    }

    while (1) {
        uint32_t now = HAL_GetTick();
        uint8_t in_phase = (uint8_t)((now - in_start) / 10000);
        uint8_t out_phase = (uint8_t)((now - out_start) / 10000);

        if (in_phase != last_in_phase) {
            uint8_t color[3];
            uint8_t index = in_phase % WS2812_IN_COUNT;
            uint8_t hue = in_phase + (uint16_t)index * 256 / WS2812_IN_COUNT;
            rainbow_color(hue, color);
            ws2812_set(WS2812_GROUP_IN, index, color);
            last_in_phase = in_phase;
        }

        if (out_phase != last_out_phase) {
            uint8_t color[3];
            uint8_t index = out_phase % WS2812_OUT_COUNT;
            uint8_t hue = out_phase + (uint16_t)index * 256 / WS2812_OUT_COUNT;
            rainbow_color(hue, color);
            ws2812_set(WS2812_GROUP_OUT, index, color);
            last_out_phase = out_phase;
        }

        if (now - last_measurement >= 1000) {
            last_measurement = now;
            for (uint8_t index = 0; index < count; ++index) {
                ina226_sample_t sample = {0};
                ina226_read(ina226_i2c_bus, addresses[index], &sample);
                save_sample(index, &sample);
                print_sample(&sample);
            }
        }
    }
}
