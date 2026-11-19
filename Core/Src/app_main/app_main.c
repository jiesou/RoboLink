#include "app_main.h"
#include "main.h"

void app_main(void) {
    while (1) {
        HAL_GPIO_TogglePin(LED1_GPIO_Port, LED1_Pin);
        HAL_Delay(500);
    }
}