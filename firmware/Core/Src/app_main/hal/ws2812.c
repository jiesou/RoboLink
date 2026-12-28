#include "ws2812.h"
#include "main.h"

static void send_byte(uint8_t value, uint32_t zero, uint32_t one, uint32_t period)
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

void ws2812_init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    WS2812_DIN_GPIO_Port->BRR = WS2812_DIN_Pin;
}

void ws2812_write(const uint8_t pixels[WS2812_COUNT][3])
{
    uint32_t cycles_per_us = SystemCoreClock / 1000000U;
    uint32_t zero = cycles_per_us * 350U / 1000U;
    uint32_t one = cycles_per_us * 700U / 1000U;
    uint32_t period = cycles_per_us * 1250U / 1000U;
    uint32_t primask = __get_PRIMASK();

    __disable_irq();
    for (uint8_t pixel = 0; pixel < WS2812_COUNT; ++pixel) {
        send_byte(pixels[pixel][1], zero, one, period);
        send_byte(pixels[pixel][0], zero, one, period);
        send_byte(pixels[pixel][2], zero, one, period);
    }
    WS2812_DIN_GPIO_Port->BRR = WS2812_DIN_Pin;
    uint32_t start = DWT->CYCCNT;
    __set_PRIMASK(primask);
    while ((uint32_t)(DWT->CYCCNT - start) < cycles_per_us * 300U) {}
}
