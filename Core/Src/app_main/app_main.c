#include "app_main.h"
#include "main.h"
#include "hal/ws2812.h"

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

void app_main(void)
{
    ws2812_init();
    uint32_t in_start = HAL_GetTick();
    uint32_t out_start = in_start;
    uint8_t last_in_phase = 255;
    uint8_t last_out_phase = 255;

    while (1) {
        uint32_t now = HAL_GetTick();
        uint8_t in_phase = (uint8_t)((now - in_start) / 10);
        uint8_t out_phase = (uint8_t)((now - out_start) / 5);

        if (in_phase != last_in_phase) {
            for (uint8_t index = 0; index < WS2812_IN_COUNT; ++index) {
                uint8_t color[3];
                uint8_t hue = in_phase + (uint16_t)index * 256 / WS2812_IN_COUNT;
                rainbow_color(hue, color);
                ws2812_set(WS2812_GROUP_IN, index, color);
            }
            last_in_phase = in_phase;
        }

        if (out_phase != last_out_phase) {
            for (uint8_t index = 0; index < WS2812_OUT_COUNT; ++index) {
                uint8_t color[3];
                uint8_t hue = out_phase + (uint16_t)index * 256 / WS2812_OUT_COUNT;
                rainbow_color(hue, color);
                ws2812_set(WS2812_GROUP_OUT, index, color);
            }
            last_out_phase = out_phase;
        }
    }
}
