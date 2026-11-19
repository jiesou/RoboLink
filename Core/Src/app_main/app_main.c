#include "app_main.h"
#include "main.h"
#include "hal/ws2812.h"

void app_main(void)
{
    ws2812_init();
    uint8_t red[3] = {32, 0, 0};
    uint8_t off[3] = {0, 0, 0};

    while (1) {
        for (uint8_t index = 0; index < WS2812_COUNT; ++index) {
            ws2812_set(index, red);
            HAL_Delay(120);
            ws2812_set(index, off);
        }
        HAL_GPIO_TogglePin(LED1_GPIO_Port, LED1_Pin);
    }
}
