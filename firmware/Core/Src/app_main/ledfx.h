#pragma once

typedef enum { LED_LIVE, LED_ORDER, LED_BLUE, LED_RED, LED_ADC, LED_RAINBOW, LED_TRANSITION, LED_LEVELS } led_mode_t;

void ledfx_init(void);
void ledfx_tick(void);
void ledfx_test_start(led_mode_t mode);
