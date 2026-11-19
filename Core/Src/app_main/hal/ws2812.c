#include "ws2812.h"
#include "main.h"

static uint8_t pixels[WS2812_COUNT][3];

static void ws2812_send_byte(uint8_t value, uint32_t zero, uint32_t one, uint32_t period)
{
    for (uint32_t mask = 0x80; mask != 0; mask >>= 1) {
        uint32_t high = (value & mask) ? one : zero;
        uint32_t start = DWT->CYCCNT;
        WS2812_DIN_GPIO_Port->BSRR = WS2812_DIN_Pin;
        while ((uint32_t)(DWT->CYCCNT - start) < high) {}
        WS2812_DIN_GPIO_Port->BRR = WS2812_DIN_Pin;
        while ((uint32_t)(DWT->CYCCNT - start) < period) {}
    }
}

static void ws2812_refresh(void)
{
    uint32_t cycles_per_us = SystemCoreClock / 1000000U;
    uint32_t zero = cycles_per_us * 350U / 1000U;
    uint32_t one = cycles_per_us * 700U / 1000U;
    uint32_t period = cycles_per_us * 1250U / 1000U;
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    for (uint8_t index = 0; index < WS2812_COUNT; ++index) {
        ws2812_send_byte(pixels[index][1], zero, one, period);
        ws2812_send_byte(pixels[index][0], zero, one, period);
        ws2812_send_byte(pixels[index][2], zero, one, period);
    }
    WS2812_DIN_GPIO_Port->BRR = WS2812_DIN_Pin;
    uint32_t start = DWT->CYCCNT;
    __set_PRIMASK(primask);
    while ((uint32_t)(DWT->CYCCNT - start) < cycles_per_us * 300U) {}
}

void ws2812_init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    for (uint8_t index = 0; index < WS2812_COUNT; ++index) {
        pixels[index][0] = 0;
        pixels[index][1] = 0;
        pixels[index][2] = 0;
    }
    ws2812_refresh();
}

void ws2812_set(uint8_t group, uint8_t index, uint8_t rgb[3])
{
    uint8_t pixel;

    if (group == WS2812_GROUP_IN) {
        if (index >= WS2812_IN_COUNT)
            return;
        pixel = 4 - index;
    } else if (group == WS2812_GROUP_OUT) {
        if (index >= WS2812_OUT_COUNT)
            return;
        pixel = WS2812_IN_COUNT + index;
    } else {
        return;
    }

    pixels[pixel][0] = rgb[0];
    pixels[pixel][1] = rgb[1];
    pixels[pixel][2] = rgb[2];
    ws2812_refresh();
}
