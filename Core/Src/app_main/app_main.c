#include "app_main.h"
#include "main.h"
#include "hal/ws2812.h"
#include "hal/ina226.h"
#include "hal/buzzer.h"
#include "hal/buzzer_player.h"
#include "usbd_cdc_if.h"
#include "jsmn.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>

#define FW_VERSION "0.1.0"

extern USBD_HandleTypeDef hUsbDeviceFS;
extern ADC_HandleTypeDef hadc1;
extern IWDG_HandleTypeDef hiwdg;

/* RPC 参数 channel 用 1-4，内部下标 0-3；0 只在 status/measure 表示全部 */
typedef struct {
    uint8_t on;
    uint8_t fault;
    uint8_t pulse_active;
    uint32_t pulse_end;
    int32_t protect_ma;
} channel_state_t;

static channel_state_t channels[4];
static uint8_t input_level[4];
static uint32_t x4_mv;
static uint8_t led_manual[10];
static uint8_t led_manual_rgb[10][3];
static uint8_t led_brightness = 64;

typedef enum {
    LED_EFFECT_NONE,
    LED_EFFECT_SOLID,
    LED_EFFECT_BREATHE,
    LED_EFFECT_BLINK,
    LED_EFFECT_CHASE,
    LED_EFFECT_RAINBOW,
} led_effect_t;

static uint8_t led_effect[10];
static uint8_t led_effect_rgb[10][3];
static uint32_t led_effect_end[10];

static char resp[768];
static char id_buf[32];
static int resp_len;
static char *req_text;
static jsmntok_t tokens[32];

static void send_text(const char *text)
{
    if (hUsbDeviceFS.dev_state != USBD_STATE_CONFIGURED) return;
    uint16_t length = (uint16_t)strlen(text);
    for (uint8_t retry = 0; retry < 50; ++retry) {
        uint8_t status = CDC_Transmit_FS((uint8_t *)text, length);
        if (status == USBD_OK) return;
        if (status != USBD_BUSY) return;
        HAL_Delay(2);
    }
}

static void channel_drive(uint8_t channel, uint8_t on)
{
    static const uint16_t pins[3] = {CH0_EN_Pin, CH1_EN_Pin, CH2_EN_Pin};
    if (channel < 3) {
        HAL_GPIO_WritePin(GPIOA, pins[channel], on ? GPIO_PIN_SET : GPIO_PIN_RESET);
    } else {
        /* CH3 低边开关，低电平上电 */
        HAL_GPIO_WritePin(CH3_EN_GPIO_Port, CH3_EN_Pin, on ? GPIO_PIN_RESET : GPIO_PIN_SET);
    }
}

static void channel_set(uint8_t channel, uint8_t on)
{
    channels[channel].on = on;
    channel_drive(channel, on);
}

static void read_inputs(void)
{
    static const uint16_t pins[4] = {X0_IN_Pin, X1_IN_Pin, X2_IN_Pin, X3_IN_Pin};
    for (uint8_t i = 0; i < 4; ++i) {
        input_level[i] = HAL_GPIO_ReadPin(GPIOB, pins[i]) == GPIO_PIN_SET;
    }
    uint32_t sum = 0;
    for (uint8_t i = 0; i < 16; ++i) {
        HAL_ADC_Start(&hadc1);
        if (HAL_ADC_PollForConversion(&hadc1, 10) == HAL_OK) {
            sum += HAL_ADC_GetValue(&hadc1);
        }
        HAL_ADC_Stop(&hadc1);
    }
    x4_mv = (sum / 16) * 3300U * 21U / 4095U;
}

static void read_measurements(void)
{
    for (uint8_t channel = 0; channel < 4; ++channel) {
        ina226_read(&ina226_samples[channel]);
        if (channels[channel].on && channels[channel].protect_ma > 0
                && ina226_samples[channel].ok
                && ina226_samples[channel].current_ma > channels[channel].protect_ma) {
            channel_set(channel, 0);
            channels[channel].pulse_active = 0;
            channels[channel].fault = 1;
            buzzer_player_warn();
        }
    }
}

static void led_show(uint8_t number, uint8_t red, uint8_t green, uint8_t blue)
{
    uint8_t rgb[3] = {(uint8_t)(red * led_brightness / 255),
                      (uint8_t)(green * led_brightness / 255),
                      (uint8_t)(blue * led_brightness / 255)};
    ws2812_set(number, rgb);
}

/* 空闲流光：绿色光点沿语义编号 1-9 循环旅行，三角衰减，峰值低于常亮语义 */
static uint8_t idle_green(uint8_t number, uint32_t now)
{
    uint32_t head = (now % 1800U) * 144U / 1800U;
    int32_t dist = (int32_t)((number - 1) * 16) - (int32_t)head;
    if (dist < 0) dist = -dist;
    if (dist > 72) dist = 144 - dist;
    if (dist >= 48) return 0;
    return (uint8_t)(96 - 2 * dist);
}

static void hue_to_rgb(uint8_t hue, uint8_t rgb[3])
{
    uint8_t sector = hue / 43;
    uint8_t frac = (uint8_t)((hue - sector * 43) * 6);
    switch (sector) {
        case 0: rgb[0]=255; rgb[1]=frac; rgb[2]=0; break;
        case 1: rgb[0]=(uint8_t)(255-frac); rgb[1]=255; rgb[2]=0; break;
        case 2: rgb[0]=0; rgb[1]=255; rgb[2]=frac; break;
        case 3: rgb[0]=0; rgb[1]=(uint8_t)(255-frac); rgb[2]=255; break;
        case 4: rgb[0]=frac; rgb[1]=0; rgb[2]=255; break;
        default: rgb[0]=255; rgb[1]=0; rgb[2]=(uint8_t)(255-frac); break;
    }
}

/* 返回 1 表示该灯由效果接管；到期自动清除回语义 */
static int led_effect_render(uint8_t number, uint32_t now, uint8_t rgb[3])
{
    uint8_t effect = led_effect[number];
    if (effect == LED_EFFECT_NONE) return 0;
    if (led_effect_end[number] && (int32_t)(now - led_effect_end[number]) >= 0) {
        led_effect[number] = LED_EFFECT_NONE;
        return 0;
    }
    uint8_t *color = led_effect_rgb[number];
    if (effect == LED_EFFECT_SOLID) {
        memcpy(rgb, color, 3);
    } else if (effect == LED_EFFECT_BREATHE) {
        uint32_t phase = now % 2000;
        uint32_t level = phase < 1000 ? phase * 255 / 1000 : (2000 - phase) * 255 / 1000;
        for (uint8_t i = 0; i < 3; ++i) rgb[i] = (uint8_t)(color[i] * level / 255);
    } else if (effect == LED_EFFECT_BLINK) {
        if ((now / 500) % 2 == 0) memcpy(rgb, color, 3);
        else memset(rgb, 0, 3);
    } else if (effect == LED_EFFECT_CHASE) {
        uint32_t level = idle_green(number, now);
        for (uint8_t i = 0; i < 3; ++i) rgb[i] = (uint8_t)(color[i] * level / 96);
    } else {
        hue_to_rgb((uint8_t)(now / 8 + number * 28), rgb);
    }
    return 1;
}

static void led_refresh(uint32_t now)
{
    if (now < 1000) {
        uint8_t active = (uint8_t)(now * 9 / 1000) + 1;
        for (uint8_t number = 1; number <= 9; ++number) {
            if (number == active) led_show(number, 255, 255, 255);
            else led_show(number, 0, 0, 0);
        }
        return;
    }
    for (uint8_t i = 0; i < 4; ++i) {
        uint8_t rgb[3];
        if (led_effect_render(i + 1, now, rgb)) {
            led_show(i + 1, rgb[0], rgb[1], rgb[2]);
        } else if (!led_manual[i + 1]) {
            if (input_level[i]) led_show(i + 1, 0, 255, 0);
            else led_show(i + 1, 0, idle_green(i + 1, now), 0);
        }
    }
    {
        uint8_t rgb[3];
        if (led_effect_render(5, now, rgb)) {
            led_show(5, rgb[0], rgb[1], rgb[2]);
        } else if (!led_manual[5]) {
        if (x4_mv == 0) {
            led_show(5, 0, idle_green(5, now), 0);
        } else {
            uint32_t level = x4_mv * 255 / 36000;
            if (level > 255) level = 255;
            led_show(5, 0, (uint8_t)level, (uint8_t)level);
        }
        }
    }
    for (uint8_t channel = 0; channel < 4; ++channel) {
        uint8_t number = channel + 6;
        uint8_t rgb[3];
        if (!channels[channel].fault && led_effect_render(number, now, rgb)) {
            led_show(number, rgb[0], rgb[1], rgb[2]);
            continue;
        }
        if (led_manual[number]) continue;
        if (channels[channel].fault) {
            if ((now / 250) % 2 == 0) led_show(number, 255, 0, 0);
            else led_show(number, 0, 0, 0);
        } else if (channels[channel].pulse_active) {
            uint32_t phase = now % 2000;
            uint32_t level = (phase < 1000 ? phase : 2000 - phase) * 255 / 1000;
            led_show(number, 0, 0, (uint8_t)level);
        } else if (!channels[channel].on) {
            led_show(number, 0, idle_green(number, now), 0);
        } else if (ina226_samples[channel].bus_mv > 6000) {
            led_show(number, 255, 0, 255);
        } else if (ina226_samples[channel].current_ma >= 5) {
            led_show(number, 0, 255, 0);
        } else {
            led_show(number, 255, 160, 0);
        }
    }
}

static void resp_reset(void)
{
    resp_len = snprintf(resp, sizeof(resp), "{\"jsonrpc\":\"2.0\",\"id\":%s,", id_buf);
}

static void resp_add(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    int written = vsnprintf(resp + resp_len, sizeof(resp) - resp_len, format, args);
    va_end(args);
    if (written > 0) resp_len += written;
}

static void resp_finish(void)
{
    resp_add("\r\n");
    send_text(resp);
}

static int send_error(int code, const char *message)
{
    resp_reset();
    resp_add("\"error\":{\"code\":%d,\"message\":\"%s\"}}", code, message);
    resp_finish();
    return 0;
}

static int token_skip(int index)
{
    jsmntok_t *token = &tokens[index];
    int next = index + 1;
    if (token->type == JSMN_OBJECT || token->type == JSMN_ARRAY) {
        int children = token->type == JSMN_OBJECT ? token->size * 2 : token->size;
        for (int i = 0; i < children; ++i) {
            next = token_skip(next);
        }
    }
    return next;
}

static int token_is(int index, const char *text)
{
    jsmntok_t *token = &tokens[index];
    size_t length = strlen(text);
    return (size_t)(token->end - token->start) == length
           && memcmp(req_text + token->start, text, length) == 0;
}

static int find_key(int object, const char *key)
{
    if (object < 0 || tokens[object].type != JSMN_OBJECT) return -1;
    int index = object + 1;
    for (int i = 0; i < tokens[object].size; ++i) {
        if (token_is(index, key)) return index + 1;
        index = token_skip(index + 1);
    }
    return -1;
}

static int param_int(int params, const char *name, int32_t fallback, int32_t *out)
{
    int index = find_key(params, name);
    if (index < 0 || tokens[index].type != JSMN_PRIMITIVE) {
        *out = fallback;
        return 0;
    }
    char buf[16];
    int length = tokens[index].end - tokens[index].start;
    if (length <= 0 || length >= (int)sizeof(buf)) return -1;
    memcpy(buf, req_text + tokens[index].start, length);
    buf[length] = 0;
    *out = (int32_t)strtol(buf, NULL, 10);
    return 1;
}

static int param_string(int params, const char *name, char *buf, size_t size)
{
    int index = find_key(params, name);
    if (index < 0 || tokens[index].type != JSMN_STRING) return 0;
    int length = tokens[index].end - tokens[index].start;
    if (length <= 0 || (size_t)length >= size) return -1;
    memcpy(buf, req_text + tokens[index].start, length);
    buf[length] = 0;
    return 1;
}

static void add_channel_object(uint8_t channel)
{
    ina226_sample_t *sample = &ina226_samples[channel];
    resp_add("{\"channel\":%u,\"label\":\"CH%u\",\"on\":%s,\"fault\":%s,\"protect_ma\":%ld,"
             "\"bus_mv\":%lu,\"current_ma\":%ld,\"power_mw\":%lu,\"present\":%s}",
             channel + 1, channel, channels[channel].on ? "true" : "false",
             channels[channel].fault ? "true" : "false",
             (long)channels[channel].protect_ma, (unsigned long)sample->bus_mv,
             (long)sample->current_ma, (unsigned long)sample->power_mw,
             sample->address ? "true" : "false");
}

static int rpc_channel_param(int params, int32_t *out)
{
    int32_t value;
    if (param_int(params, "channel", 0, &value) < 0 || value < 1 || value > 4) {
        return send_error(-32602, "invalid params: channel");
    }
    *out = value - 1;
    return 1;
}

static void dispatch(char *line)
{
    req_text = line;
    strcpy(id_buf, "null");
    jsmn_parser parser;
    jsmn_init(&parser);
    int count = jsmn_parse(&parser, line, strlen(line), tokens, 32);
    if (count < 1) {
        send_error(-32700, "parse error");
        return;
    }
    if (tokens[0].type != JSMN_OBJECT) {
        send_error(-32600, "invalid request");
        return;
    }
    int id_index = find_key(0, "id");
    int notification = id_index < 0;
    if (!notification) {
        int length = tokens[id_index].end - tokens[id_index].start;
        if (length <= 0 || length >= (int)sizeof(id_buf)) length = 0;
        memcpy(id_buf, req_text + tokens[id_index].start, length);
        id_buf[length] = 0;
        if (length == 0) strcpy(id_buf, "null");
    }
    int rpc_index = find_key(0, "jsonrpc");
    int method_index = find_key(0, "method");
    if (rpc_index < 0 || !token_is(rpc_index, "2.0")
            || method_index < 0 || tokens[method_index].type != JSMN_STRING) {
        if (!notification) send_error(-32600, "invalid request");
        return;
    }
    int params = find_key(0, "params");

    if (token_is(method_index, "robolink_info")) {
        resp_reset();
        resp_add("\"result\":{\"fw_version\":\"%s\",\"uptime_ms\":%lu,\"led_brightness\":%u,\"channel_count\":4,\"ina226\":[64,65,66,67],\"present\":[%s,%s,%s,%s],\"channels\":[",
                 FW_VERSION, (unsigned long)HAL_GetTick(), led_brightness,
                 ina226_samples[0].address ? "true" : "false",
                 ina226_samples[1].address ? "true" : "false",
                 ina226_samples[2].address ? "true" : "false",
                 ina226_samples[3].address ? "true" : "false");
        for (uint8_t channel = 0; channel < 4; ++channel) {
            if (channel) resp_add(",");
            add_channel_object(channel);
        }
        resp_add("]}}");
        resp_finish();
    } else if (token_is(method_index, "channel_status") || token_is(method_index, "channel_measure")) {
        int measure = token_is(method_index, "channel_measure");
        int32_t channel;
        if (param_int(params, "channel", 0, &channel) < 0 || channel < 0 || channel > 4) {
            send_error(-32602, "invalid params: channel");
            return;
        }
        if (measure) read_measurements();
        resp_reset();
        if (channel == 0) {
            resp_add("\"result\":{\"channels\":[");
            for (uint8_t i = 0; i < 4; ++i) {
                if (i) resp_add(",");
                add_channel_object(i);
            }
            resp_add("]}}");
        } else {
            resp_add("\"result\":");
            add_channel_object(channel - 1);
            resp_add("}");
        }
        resp_finish();
    } else if (token_is(method_index, "channel_control")) {
        int32_t channel;
        char action[8];
        if (!rpc_channel_param(params, &channel)) return;
        if (param_string(params, "action", action, sizeof(action)) <= 0
                || (strcmp(action, "on") != 0 && strcmp(action, "off") != 0)) {
            send_error(-32602, "invalid params: action");
            return;
        }
        if (strcmp(action, "on") == 0 && channels[channel].fault) {
            send_error(-32602, "channel fault: clear_fault first");
            return;
        }
        channels[channel].pulse_active = 0;
        channel_set(channel, strcmp(action, "on") == 0);
        resp_reset();
        resp_add("\"result\":");
        add_channel_object(channel);
        resp_add("}");
        resp_finish();
    } else if (token_is(method_index, "channel_pulse")) {
        int32_t channel, duration;
        if (!rpc_channel_param(params, &channel)) return;
        if (param_int(params, "duration_ms", 500, &duration) < 0
                || duration < 50 || duration > 10000) {
            send_error(-32602, "invalid params: duration_ms");
            return;
        }
        if (channels[channel].fault) {
            send_error(-32602, "channel fault: clear_fault first");
            return;
        }
        channel_set(channel, 1);
        channels[channel].pulse_active = 1;
        channels[channel].pulse_end = HAL_GetTick() + (uint32_t)duration;
        resp_reset();
        resp_add("\"result\":");
        add_channel_object(channel);
        resp_len--; /* 去掉对象尾括号，把 duration_ms 拼进同一对象 */
        resp_add(",\"duration_ms\":%ld}}", (long)duration);
        resp_finish();
    } else if (token_is(method_index, "channel_protect")) {
        int32_t channel, limit;
        if (!rpc_channel_param(params, &channel)) return;
        if (param_int(params, "max_current_ma", 0, &limit) != 1 || limit < 0) {
            send_error(-32602, "invalid params: max_current_ma");
            return;
        }
        channels[channel].protect_ma = limit;
        resp_reset();
        resp_add("\"result\":");
        add_channel_object(channel);
        resp_add("}");
        resp_finish();
    } else if (token_is(method_index, "channel_clear_fault")) {
        int32_t channel;
        if (!rpc_channel_param(params, &channel)) return;
        channels[channel].fault = 0;
        resp_reset();
        resp_add("\"result\":");
        add_channel_object(channel);
        resp_add("}");
        resp_finish();
    } else if (token_is(method_index, "inputs_read")) {
        read_inputs();
        resp_reset();
        resp_add("\"result\":{\"x0\":%s,\"x1\":%s,\"x2\":%s,\"x3\":%s,\"x4_mv\":%lu}}",
                 input_level[0] ? "true" : "false", input_level[1] ? "true" : "false",
                 input_level[2] ? "true" : "false", input_level[3] ? "true" : "false",
                 (unsigned long)x4_mv);
        resp_finish();
    } else if (token_is(method_index, "led_set")) {
        int32_t index;
        int rgb_index = find_key(params, "rgb");
        if (param_int(params, "index", 0, &index) < 0 || index < 1 || index > 9
                || rgb_index < 0 || tokens[rgb_index].type != JSMN_ARRAY
                || tokens[rgb_index].size != 3) {
            send_error(-32602, "invalid params: index/rgb");
            return;
        }
        int component = rgb_index + 1;
        uint8_t rgb[3];
        for (uint8_t i = 0; i < 3; ++i) {
            int32_t value;
            char buf[8];
            int length = tokens[component].end - tokens[component].start;
            if (length <= 0 || length >= (int)sizeof(buf)) {
                send_error(-32602, "invalid params: rgb");
                return;
            }
            memcpy(buf, req_text + tokens[component].start, length);
            buf[length] = 0;
            value = strtol(buf, NULL, 10);
            if (value < 0 || value > 255) {
                send_error(-32602, "invalid params: rgb");
                return;
            }
            rgb[i] = (uint8_t)value;
            component = token_skip(component);
        }
        led_manual[index] = 1;
        led_effect[index] = LED_EFFECT_NONE;
        memcpy(led_manual_rgb[index], rgb, 3);
        resp_reset();
        resp_add("\"result\":{\"index\":%ld,\"rgb\":[%u,%u,%u]}}",
                 (long)index, rgb[0], rgb[1], rgb[2]);
        resp_finish();
    } else if (token_is(method_index, "led_effect")) {
        int32_t index, duration;
        char effect[16];
        if (param_int(params, "index", 0, &index) < 0 || index < 0 || index > 9) {
            send_error(-32602, "invalid params: index");
            return;
        }
        if (param_string(params, "effect", effect, sizeof(effect)) <= 0) {
            send_error(-32602, "invalid params: effect");
            return;
        }
        uint8_t effect_id;
        if (strcmp(effect, "solid") == 0) effect_id = LED_EFFECT_SOLID;
        else if (strcmp(effect, "breathe") == 0) effect_id = LED_EFFECT_BREATHE;
        else if (strcmp(effect, "blink") == 0) effect_id = LED_EFFECT_BLINK;
        else if (strcmp(effect, "chase") == 0) effect_id = LED_EFFECT_CHASE;
        else if (strcmp(effect, "rainbow") == 0) effect_id = LED_EFFECT_RAINBOW;
        else {
            send_error(-32602, "invalid params: effect");
            return;
        }
        int duration_result = param_int(params, "duration_ms", 10000, &duration);
        if (duration_result < 0 || duration < 0 || duration > 60000) {
            send_error(-32602, "invalid params: duration_ms");
            return;
        }
        uint8_t rgb[3] = {0, 255, 0};
        int rgb_index = find_key(params, "rgb");
        if (rgb_index >= 0) {
            if (tokens[rgb_index].type != JSMN_ARRAY || tokens[rgb_index].size != 3) {
                send_error(-32602, "invalid params: rgb");
                return;
            }
            int component = rgb_index + 1;
            for (uint8_t i = 0; i < 3; ++i) {
                char buf[8];
                int length = tokens[component].end - tokens[component].start;
                if (length <= 0 || length >= (int)sizeof(buf)) {
                    send_error(-32602, "invalid params: rgb");
                    return;
                }
                memcpy(buf, req_text + tokens[component].start, length);
                buf[length] = 0;
                int32_t value = (int32_t)strtol(buf, NULL, 10);
                if (value < 0 || value > 255) {
                    send_error(-32602, "invalid params: rgb");
                    return;
                }
                rgb[i] = (uint8_t)value;
                component = token_skip(component);
            }
        }
        uint32_t end = duration > 0 ? HAL_GetTick() + (uint32_t)duration : 0;
        if (index == 0) {
            for (uint8_t number = 1; number <= 9; ++number) {
                led_effect[number] = effect_id;
                memcpy(led_effect_rgb[number], rgb, 3);
                led_effect_end[number] = end;
            }
        } else {
            led_effect[index] = effect_id;
            memcpy(led_effect_rgb[index], rgb, 3);
            led_effect_end[index] = end;
        }
        resp_reset();
        resp_add("\"result\":{\"index\":%ld,\"effect\":\"%s\",\"duration_ms\":%ld}}", (long)index, effect, (long)duration);
        resp_finish();
    } else if (token_is(method_index, "led_brightness") || token_is(method_index, "led.brightness")) {
        int32_t brightness;
        if (param_int(params, "brightness", 64, &brightness) != 1
                || brightness < 0 || brightness > 255) {
            send_error(-32602, "invalid params: brightness");
            return;
        }
        led_brightness = (uint8_t)brightness;
        resp_reset();
        resp_add("\"result\":{\"brightness\":%ld}}", (long)brightness);
        resp_finish();
    } else if (token_is(method_index, "led_auto")) {
        int32_t index;
        if (param_int(params, "index", 0, &index) < 0 || index < 0 || index > 9) {
            send_error(-32602, "invalid params: index");
            return;
        }
        if (index == 0) {
            memset(led_manual, 0, sizeof(led_manual));
            memset(led_effect, 0, sizeof(led_effect));
        } else {
            led_manual[index] = 0;
            led_effect[index] = LED_EFFECT_NONE;
        }
        resp_reset();
        resp_add("\"result\":{\"index\":%ld}}", (long)index);
        resp_finish();
    } else if (token_is(method_index, "beep")) {
        int32_t duration;
        if (param_int(params, "duration_ms", 200, &duration) < 0) {
            send_error(-32602, "invalid params: duration_ms");
            return;
        }
        if (duration < 10) duration = 10;
        if (duration > 5000) duration = 5000;
        buzzer_player_off();
        buzzer_on(3000, (uint16_t)duration);
        resp_reset();
        resp_add("\"result\":{\"duration_ms\":%ld}}", (long)duration);
        resp_finish();
    } else if (token_is(method_index, "play_tune")) {
        char name[8];
        if (param_string(params, "name", name, sizeof(name)) <= 0) {
            send_error(-32602, "invalid params: name");
            return;
        }
        if (strcmp(name, "ready") == 0) buzzer_player_ready();
        else if (strcmp(name, "tada") == 0) buzzer_player_tada();
        else if (strcmp(name, "warn") == 0) buzzer_player_warn();
        else {
            send_error(-32602, "invalid params: name");
            return;
        }
        resp_reset();
        resp_add("\"result\":{\"tune\":\"%s\"}}", name);
        resp_finish();
    } else if (token_is(method_index, "device_reboot")) {
        resp_reset();
        resp_add("\"result\":{\"rebooting\":true}}");
        resp_finish();
        HAL_Delay(100);
        NVIC_SystemReset();
    } else if (!notification) {
        send_error(-32601, "method not found");
    }
}

static void handle_commands(void)
{
    static char line[256];
    static uint8_t length;
    int c;
    while ((c = usb_getc()) >= 0) {
        if (c == '\r' || c == '\n') {
            if (length > 0) {
                line[length] = 0;
                dispatch(line);
                length = 0;
            }
        } else if (length < sizeof(line) - 1) {
            line[length++] = (char)c;
        }
    }
}

void app_main(void)
{
    ws2812_init();
    buzzer_init();
    ina226_init();
    for (uint8_t channel = 0; channel < 4; ++channel) {
        channel_set(channel, 0);
    }
    read_measurements();
    read_inputs();
    buzzer_player_ready();
    uint32_t last_read = HAL_GetTick();
    uint32_t last_led_toggle = last_read;
    uint8_t led_on = 0;
    while (1) {
        HAL_IWDG_Refresh(&hiwdg);
        handle_commands();
        uint32_t now = HAL_GetTick();
        uint8_t any_on = 0;
        for (uint8_t channel = 0; channel < 4; ++channel) {
            any_on |= channels[channel].on;
            if (channels[channel].pulse_active
                    && (int32_t)(now - channels[channel].pulse_end) >= 0) {
                channels[channel].pulse_active = 0;
                channel_set(channel, 0);
            }
        }
        buzzer_update(now);
        buzzer_player_update(now);
        if (now - last_read >= (any_on ? 100U : 1000U)) {
            last_read = now;
            read_measurements();
            read_inputs();
        }
        for (uint8_t number = 1; number <= 9; ++number) {
            if (led_manual[number]) {
                led_show(number, led_manual_rgb[number][0],
                         led_manual_rgb[number][1], led_manual_rgb[number][2]);
            }
        }
        led_refresh(now);
        if (hUsbDeviceFS.dev_state == USBD_STATE_CONFIGURED) {
            if (now - last_led_toggle >= 500) {
                last_led_toggle = now;
                led_on = !led_on;
                HAL_GPIO_WritePin(LED1_GPIO_Port, LED1_Pin, led_on ? GPIO_PIN_SET : GPIO_PIN_RESET);
            }
        } else {
            HAL_GPIO_WritePin(LED1_GPIO_Port, LED1_Pin, GPIO_PIN_SET);
        }
        HAL_Delay(2);
    }
}
