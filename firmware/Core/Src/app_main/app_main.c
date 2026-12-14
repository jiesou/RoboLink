#include "app_main.h"
#include "main.h"
#include "hal/ws2812.h"
#include "hal/ina226.h"
#include "usbd_cdc_if.h"
#include <stdio.h>
#include <string.h>

extern USBD_HandleTypeDef hUsbDeviceFS;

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

static void send(const char *text)
{
    if (hUsbDeviceFS.dev_state != USBD_STATE_CONFIGURED) return;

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
    char line[96];
    int length = snprintf(line, sizeof(line),
                          "INA226 0x%02X bus=%lu.%02luV current=%ldmA power=%lumW ok=%u\r\n",
                          sample->address, (unsigned long)(sample->bus_mv / 1000),
                          (unsigned long)(sample->bus_mv % 1000 / 10), (long)sample->current_ma,
                          (unsigned long)sample->power_mw, sample->ok);
    if (length > 0 && length < sizeof(line)) {
        send(line);
    }
}

static void handle_commands(void)
{
    static char line[32];
    static uint8_t length;
    int c;

    while ((c = usb_getc()) >= 0) {
        if (c == '\r' || c == '\n') {
            line[length] = 0;
            if (strcmp(line, "hello") == 0) {
                send("Hello World\r\n");
            }
            length = 0;
        } else if (length < sizeof(line) - 1) {
            line[length++] = (char)c;
        }
    }
}

void app_main(void)
{
    ws2812_init();
    uint32_t in_start = HAL_GetTick();
    uint32_t out_start = in_start;
    uint32_t last_measurement = in_start;
    uint8_t last_in_phase = 255;
    uint8_t last_out_phase = 255;
    uint8_t hello_sent = 0;
    uint8_t count = ina226_init();
    char line[64];
    int length = snprintf(line, sizeof(line), "INA226 scan count=%u\r\n", count);
    if (length > 0 && length < sizeof(line)) {
        send(line);
    }
    while (1) {
        handle_commands();
        if (!hello_sent && hUsbDeviceFS.dev_state == USBD_STATE_CONFIGURED) {
            send("Hello World\r\n");
            hello_sent = 1;
        }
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
                ina226_read(&ina226_samples[index]);
                print_sample(&ina226_samples[index]);
            }
        }
    }
}
