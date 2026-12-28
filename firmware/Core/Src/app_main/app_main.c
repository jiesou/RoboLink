#include "app_main.h"
#include "main.h"
#include "ledfx.h"
#include "hal/ina226.h"
#include "usbd_cdc_if.h"
#include <stdio.h>
#include <string.h>

extern USBD_HandleTypeDef hUsbDeviceFS;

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
        ledfx_tick();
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
            } else if (strcmp(line, "ledtest") == 0) {
                ledfx_test_start(LED_ORDER);
                send("LED test: X0 X1 X2 X3 X4 Y0 Y1 Y2 Y3\r\n");
            } else if (strncmp(line, "led ", 4) == 0) {
                static const struct { const char *name; led_mode_t mode; } modes[] = {
                    {"blue", LED_BLUE}, {"red", LED_RED}, {"adc", LED_ADC},
                    {"rainbow", LED_RAINBOW}, {"transition", LED_TRANSITION},
                    {"levels", LED_LEVELS}, {"stop", LED_LIVE}
                };
                for (unsigned i = 0; i < sizeof(modes) / sizeof(modes[0]); ++i) {
                    if (strcmp(line + 4, modes[i].name) != 0) continue;
                    ledfx_test_start(modes[i].mode);
                    static char reply[32];
                    snprintf(reply, sizeof(reply), "LED mode: %s\r\n", modes[i].name);
                    send(reply);
                    break;
                }
            }
            length = 0;
        } else if (length < sizeof(line) - 1) {
            line[length++] = (char)c;
        }
    }
}

void app_main(void)
{
    ledfx_init();
    uint32_t last_measurement = HAL_GetTick();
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
        ledfx_tick();

        if (now - last_measurement >= 1000) {
            last_measurement = now;
            for (uint8_t index = 0; index < count; ++index) {
                ina226_read(&ina226_samples[index]);
                print_sample(&ina226_samples[index]);
            }
        }
    }
}
