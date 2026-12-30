#include "mcp.h"
#include "channels.h"
#include "ledfx.h"
#include "usbd_cdc_if.h"
#include "main.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

extern USBD_HandleTypeDef hUsbDeviceFS;

enum { RX_SIZE = 512, PAYLOAD_SIZE = 512, TX_SIZE = 2048 };

typedef struct {
    const char *begin;
    const char *end;
} span_t;

typedef struct {
    char *buffer;
    uint16_t size;
    uint16_t length;
    uint8_t overflow;
} writer_t;

static char rx[RX_SIZE];
static uint16_t rx_length;
static uint8_t rx_discard;
static char payload[PAYLOAD_SIZE];
static char tx[TX_SIZE];

static const char server_meta[] =
    "\"_meta\":{\"io.modelcontextprotocol/serverInfo\":{\"name\":\"RoboLink\",\"version\":\"0.1.0\"}}";

/* ---- 串口收发 ---- */

static uint8_t tx_busy(void)
{
    USBD_CDC_HandleTypeDef *cdc = (USBD_CDC_HandleTypeDef *)hUsbDeviceFS.pClassData;
    return cdc != 0 && cdc->TxState != 0;
}

// CDC 类自己按 64 字节分包并补 ZLP，这里整行一次交给它
static void write_line(const char *text, uint16_t length)
{
    if (hUsbDeviceFS.dev_state != USBD_STATE_CONFIGURED) return;

    for (uint16_t retry = 0; retry < 500; ++retry) {
        if (CDC_Transmit_FS((uint8_t *)text, length) == USBD_OK) return;
        ledfx_tick();
        HAL_Delay(1);
    }
}

// 上一次响应还占着 tx 缓冲时，先等它发完
static void wait_tx_idle(void)
{
    for (uint16_t retry = 0; retry < 500 && tx_busy(); ++retry) {
        ledfx_tick();
        HAL_Delay(1);
    }
}

/* ---- 固定缓冲区的 JSON 读写 ---- */

static void write_text(writer_t *w, const char *text)
{
    uint16_t length = (uint16_t)strlen(text);
    if (w->overflow || w->length + length >= w->size) {
        w->overflow = 1;
        return;
    }
    memcpy(w->buffer + w->length, text, length);
    w->length += length;
    w->buffer[w->length] = 0;
}

static void write_char(writer_t *w, char c)
{
    if (w->overflow || w->length + 1 >= w->size) {
        w->overflow = 1;
        return;
    }
    w->buffer[w->length++] = c;
    w->buffer[w->length] = 0;
}

static void write_format(writer_t *w, const char *format, ...)
{
    if (w->overflow) return;
    va_list args;
    va_start(args, format);
    int length = vsnprintf(w->buffer + w->length, w->size - w->length, format, args);
    va_end(args);
    if (length < 0 || w->length + length >= w->size) {
        w->overflow = 1;
        return;
    }
    w->length += (uint16_t)length;
}

// 把 text 当 JSON 字符串内容写出，只转义引号、反斜杠和控制字符
static void write_escaped(writer_t *w, const char *text)
{
    for (const char *p = text; *p; ++p) {
        if (*p == '"' || *p == '\\') {
            write_char(w, '\\');
            write_char(w, *p);
        } else if ((unsigned char)*p < 0x20) {
            continue;
        } else {
            write_char(w, *p);
        }
    }
}

static const char *skip_ws(const char *p, const char *end)
{
    while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) ++p;
    return p;
}

// 跳过从 p 开始的整个 JSON 值
static const char *skip_value(const char *p, const char *end)
{
    p = skip_ws(p, end);
    if (p >= end) return end;

    if (*p == '"') {
        for (++p; p < end; ++p) {
            if (*p == '\\') {
                ++p;
            } else if (*p == '"') {
                return p + 1;
            }
        }
        return end;
    }

    if (*p == '{' || *p == '[') {
        int depth = 0;
        while (p < end) {
            if (*p == '"') {
                p = skip_value(p, end);
                continue;
            }
            if (*p == '{' || *p == '[') ++depth;
            if (*p == '}' || *p == ']') {
                if (--depth == 0) return p + 1;
            }
            ++p;
        }
        return end;
    }

    while (p < end && *p != ',' && *p != '}' && *p != ']'
           && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') {
        ++p;
    }
    return p;
}

static uint8_t span_equals(span_t span, const char *text)
{
    size_t length = strlen(text);
    return (size_t)(span.end - span.begin) == length
        && memcmp(span.begin, text, length) == 0;
}

// 在对象里找 key，返回其值的 span
static uint8_t span_member(span_t object, const char *key, span_t *value)
{
    const char *p = skip_ws(object.begin, object.end);
    if (p >= object.end || *p != '{') return 0;

    ++p;
    while (p < object.end) {
        p = skip_ws(p, object.end);
        if (p >= object.end || *p == '}') return 0;
        if (*p != '"') return 0;

        span_t name;
        name.begin = p + 1;
        name.end = skip_value(p, object.end) - 1;

        p = skip_ws(name.end + 1, object.end);
        if (p >= object.end || *p != ':') return 0;

        p = skip_ws(p + 1, object.end);
        const char *value_end = skip_value(p, object.end);
        if (span_equals(name, key)) {
            value->begin = p;
            value->end = value_end;
            return 1;
        }
        p = skip_ws(value_end, object.end);
        if (p < object.end && *p == ',') ++p;
    }
    return 0;
}

static uint8_t span_string(span_t value, char *out, size_t size)
{
    if (value.end - value.begin < 2 || *value.begin != '"') return 0;

    const char *p = value.begin + 1;
    const char *end = value.end - 1;
    size_t length = 0;
    while (p < end) {
        char c = *p++;
        if (c == '\\') {
            if (p >= end) return 0;
            c = *p++;
            if (c == 'n') c = '\n';
            else if (c == 'r') c = '\r';
            else if (c == 't') c = '\t';
            else if (c != '"' && c != '\\' && c != '/') return 0;
        }
        if (length + 1 >= size) return 0;
        out[length++] = c;
    }
    out[length] = 0;
    return 1;
}

static uint8_t span_long(span_t value, long *out)
{
    const char *p = value.begin;
    uint8_t negative = 0;
    if (p < value.end && *p == '-') {
        negative = 1;
        ++p;
    }
    if (p >= value.end || *p < '0' || *p > '9') return 0;

    long result = 0;
    while (p < value.end && *p >= '0' && *p <= '9') {
        result = result * 10 + (*p++ - '0');
    }
    if (p != value.end) return 0;
    *out = negative ? -result : result;
    return 1;
}

static uint8_t span_bool(span_t value, uint8_t *out)
{
    if (span_equals(value, "true")) {
        *out = 1;
        return 1;
    }
    if (span_equals(value, "false")) {
        *out = 0;
        return 1;
    }
    return 0;
}

typedef struct {
    const char *p;
    const char *end;
} iter_t;

static uint8_t iter_init(span_t array, iter_t *it)
{
    if (array.end - array.begin < 2 || *array.begin != '[') return 0;
    it->p = array.begin + 1;
    it->end = array.end - 1;
    return 1;
}

static uint8_t iter_next(iter_t *it, span_t *item)
{
    it->p = skip_ws(it->p, it->end);
    if (it->p >= it->end || *it->p == ']') return 0;

    item->begin = it->p;
    item->end = skip_value(it->p, it->end);
    it->p = skip_ws(item->end, it->end);
    if (it->p < it->end && *it->p == ',') ++it->p;
    return 1;
}

/* ---- 通道数据 ---- */

static int8_t parse_ref(span_t value, uint8_t *ref)
{
    char name[8];
    if (!span_string(value, name, sizeof(name))) return -1;
    for (uint8_t index = 0; index < REF_COUNT; ++index) {
        if (strcmp(name, channels_ref_name(index)) == 0) {
            *ref = index;
            return 1;
        }
    }
    return 0;
}

static void payload_output(writer_t *w, uint8_t ref)
{
    write_format(w, "{\"ref\":\"%s\",\"on\":%s,\"mv\":%lu,\"ma\":%ld",
                 channels_ref_name(ref),
                 channels_on(ref) ? "true" : "false",
                 (unsigned long)channels_bus_mv(ref),
                 (long)channels_current_ma(ref));
    if (channels_overcurrent(ref)) write_text(w, ",\"overcurrent_warn\":true");
    write_char(w, '}');
}

static void payload_input(writer_t *w, uint8_t ref)
{
    if (ref == REF_X4) {
        write_format(w, "{\"ref\":\"X4\",\"adc_value\":%u,\"mv_reference_only\":%lu}",
                     channels_adc_value(), (unsigned long)channels_adc_mv());
    } else {
        write_format(w, "{\"ref\":\"%s\",\"is_high\":%s}",
                     channels_ref_name(ref), channels_input_high(ref) ? "true" : "false");
    }
}

/* ---- 响应 ---- */

static void write_head(writer_t *w, span_t id)
{
    write_text(w, "{\"jsonrpc\":\"2.0\",\"id\":");
    if (w->length + (id.end - id.begin) < w->size) {
        memcpy(w->buffer + w->length, id.begin, (size_t)(id.end - id.begin));
        w->length += (uint16_t)(id.end - id.begin);
        w->buffer[w->length] = 0;
    }
    write_text(w, ",\"result\":");
}

static void send_error(span_t id, int code, const char *message)
{
    writer_t w = {tx, TX_SIZE, 0, 0};
    write_text(&w, "{\"jsonrpc\":\"2.0\",\"id\":");
    for (const char *p = id.begin; p < id.end; ++p) write_char(&w, *p);
    write_format(&w, ",\"error\":{\"code\":%d,\"message\":\"%s\"}}\n", code, message);
    if (!w.overflow) write_line(w.buffer, w.length);
}

static void send_tool_result(span_t id, const char *text, uint8_t is_error)
{
    writer_t w = {tx, TX_SIZE, 0, 0};
    write_head(&w, id);
    write_text(&w, "{\"content\":[{\"type\":\"text\",\"text\":\"");
    write_escaped(&w, text);
    write_text(&w, "\"}]");
    if (is_error) write_text(&w, ",\"isError\":true");
    write_text(&w, ",\"resultType\":\"complete\",");
    write_text(&w, server_meta);
    write_text(&w, "}}\n");
    if (!w.overflow) write_line(w.buffer, w.length);
}

static void send_payload(span_t id)
{
    send_tool_result(id, payload, 0);
}

static void send_tool_error(span_t id, const char *message)
{
    send_tool_result(id, message, 1);
}

static void send_discover(span_t id)
{
    writer_t w = {tx, TX_SIZE, 0, 0};
    write_head(&w, id);
    write_text(&w, "{\"supportedVersions\":[\"2026-07-28\"],"
                   "\"capabilities\":{\"tools\":{}},"
                   "\"instructions\":\"" ROBOLINK_SLOGAN ". Read get_channels first. "
                   "Only switch Y0-Y3 on user request. https://github.com/jiesou/RoboLink/tree/main/skills/control-device\","
                   "\"ttlMs\":0,\"cacheScope\":\"private\",\"resultType\":\"complete\",");
    write_text(&w, server_meta);
    write_text(&w, "}}\n");
    if (!w.overflow) write_line(w.buffer, w.length);
}

static const char tools_json[] =
    "{\"name\":\"get_channels\",\"description\":\"读取全部输出与输入通道的状态\","
    "\"inputSchema\":{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}},"
    "{\"name\":\"get_channel\",\"description\":\"读取单个通道，ref 取 Y0~Y3 或 X0~X4\","
    "\"inputSchema\":{\"type\":\"object\",\"properties\":{\"ref\":{\"type\":\"string\"}},"
    "\"required\":[\"ref\"],\"additionalProperties\":false}},"
    "{\"name\":\"set_channel\",\"description\":\"设置一个输出通道的通断，只接受 Y0~Y3\","
    "\"inputSchema\":{\"type\":\"object\",\"properties\":{"
    "\"ref\":{\"type\":\"string\"},\"on\":{\"type\":\"boolean\"}},"
    "\"required\":[\"ref\",\"on\"],\"additionalProperties\":false}},"
    "{\"name\":\"set_channels\",\"description\":\"批量设置输出通道的通断，只接受 Y0~Y3\","
    "\"inputSchema\":{\"type\":\"object\",\"properties\":{\"outputs\":{"
    "\"type\":\"array\",\"items\":{\"type\":\"object\",\"properties\":{"
    "\"ref\":{\"type\":\"string\"},\"on\":{\"type\":\"boolean\"}},"
    "\"required\":[\"ref\",\"on\"]}}},"
    "\"required\":[\"outputs\"],\"additionalProperties\":false}},"
    "{\"name\":\"indicate\",\"description\":\"让指定通道的指示灯亮蓝光闪烁一段时间\","
    "\"inputSchema\":{\"type\":\"object\",\"properties\":{"
    "\"refs\":{\"type\":\"array\",\"items\":{\"type\":\"string\"}},"
    "\"duration_ms\":{\"type\":\"integer\"}},"
    "\"required\":[\"refs\"],\"additionalProperties\":false}}";

static void send_tools_list(span_t id)
{
    writer_t w = {tx, TX_SIZE, 0, 0};
    write_head(&w, id);
    write_text(&w, "{\"tools\":[");
    write_text(&w, tools_json);
    write_text(&w, "],\"ttlMs\":0,\"cacheScope\":\"private\",\"resultType\":\"complete\",");
    write_text(&w, server_meta);
    write_text(&w, "}}\n");
    if (!w.overflow) write_line(w.buffer, w.length);
}

/* ---- 工具 ---- */

static const char *tool_get_channel(writer_t *w, span_t args)
{
    span_t value;
    uint8_t ref;
    if (!span_member(args, "ref", &value)) return "missing ref";
    int8_t parsed = parse_ref(value, &ref);
    if (parsed < 0) return "ref must be a string";
    if (parsed == 0) return "unknown ref";

    if (ref <= REF_Y3) payload_output(w, ref);
    else payload_input(w, ref);
    return 0;
}

static const char *tool_set_channel(writer_t *w, span_t args)
{
    span_t value;
    uint8_t ref, on;
    if (!span_member(args, "ref", &value)) return "missing ref";
    int8_t parsed = parse_ref(value, &ref);
    if (parsed < 0) return "ref must be a string";
    if (parsed == 0) return "unknown ref";
    if (ref > REF_Y3) return "set_channel only accepts Y0~Y3";
    if (!span_member(args, "on", &value) || !span_bool(value, &on)) return "on must be true or false";

    channels_set(ref, on);
    write_format(w, "{\"ref\":\"%s\",\"on\":%s}", channels_ref_name(ref), on ? "true" : "false");
    return 0;
}

static const char *tool_set_channels(writer_t *w, span_t args)
{
    span_t outputs;
    if (!span_member(args, "outputs", &outputs)) return "missing outputs";

    uint8_t refs[8];
    uint8_t ons[8];
    uint8_t count = 0;

    iter_t it;
    if (!iter_init(outputs, &it)) return "outputs must be an array";
    span_t item;
    while (iter_next(&it, &item)) {
        span_t value;
        if (count >= sizeof(refs)) return "too many outputs";
        if (!span_member(item, "ref", &value)) return "missing ref";
        int8_t parsed = parse_ref(value, &refs[count]);
        if (parsed < 0) return "ref must be a string";
        if (parsed == 0) return "unknown ref";
        if (refs[count] > REF_Y3) return "set_channels only accepts Y0~Y3";
        if (!span_member(item, "on", &value) || !span_bool(value, &ons[count])) return "on must be true or false";
        ++count;
    }

    write_char(w, '[');
    for (uint8_t index = 0; index < count; ++index) {
        channels_set(refs[index], ons[index]);
        if (index) write_char(w, ',');
        write_format(w, "{\"ref\":\"%s\",\"on\":%s}",
                     channels_ref_name(refs[index]), ons[index] ? "true" : "false");
    }
    write_char(w, ']');
    return 0;
}

static const char *tool_indicate(writer_t *w, span_t args)
{
    span_t refs;
    if (!span_member(args, "refs", &refs)) return "missing refs";

    uint8_t list[REF_COUNT];
    uint8_t count = 0;

    iter_t it;
    if (!iter_init(refs, &it)) return "refs must be an array";
    span_t item;
    while (iter_next(&it, &item)) {
        if (count >= REF_COUNT) return "too many refs";
        int8_t parsed = parse_ref(item, &list[count]);
        if (parsed < 0) return "ref must be a string";
        if (parsed == 0) return "unknown ref";
        ++count;
    }

    long duration = 3000;
    span_t value;
    if (span_member(args, "duration_ms", &value)) {
        if (!span_long(value, &duration) || duration < 0) return "duration_ms must be a non-negative integer";
    }
    if (duration > 30000) duration = 30000;

    ledfx_indicate(list, count, (uint32_t)duration);

    write_text(w, "{\"refs\":[");
    for (uint8_t index = 0; index < count; ++index) {
        if (index) write_char(w, ',');
        write_format(w, "\"%s\"", channels_ref_name(list[index]));
    }
    write_format(w, "],\"duration_ms\":%ld}", duration);
    return 0;
}

static void handle_tools_call(span_t id, span_t params)
{
    span_t value;
    char name[32];
    if (!span_member(params, "name", &value) || !span_string(value, name, sizeof(name))) {
        send_error(id, -32602, "missing tool name");
        return;
    }

    span_t args = {"", ""};
    if (span_member(params, "arguments", &value)) {
        if (value.end - value.begin < 1 || *value.begin != '{') {
            send_error(id, -32602, "arguments must be an object");
            return;
        }
        args = value;
    }

    writer_t w = {payload, PAYLOAD_SIZE, 0, 0};
    const char *error = 0;
    if (strcmp(name, "get_channels") == 0) {
        write_text(&w, "{\"outputs\":[");
        for (uint8_t ref = REF_Y0; ref <= REF_Y3; ++ref) {
            if (ref != REF_Y0) write_char(&w, ',');
            payload_output(&w, ref);
        }
        write_text(&w, "],\"inputs\":[");
        for (uint8_t ref = REF_X0; ref <= REF_X4; ++ref) {
            if (ref != REF_X0) write_char(&w, ',');
            payload_input(&w, ref);
        }
        write_text(&w, "]}");
    } else if (strcmp(name, "get_channel") == 0) {
        error = tool_get_channel(&w, args);
    } else if (strcmp(name, "set_channel") == 0) {
        error = tool_set_channel(&w, args);
    } else if (strcmp(name, "set_channels") == 0) {
        error = tool_set_channels(&w, args);
    } else if (strcmp(name, "indicate") == 0) {
        error = tool_indicate(&w, args);
    } else {
        send_error(id, -32602, "unknown tool");
        return;
    }

    if (error) send_tool_error(id, error);
    else if (w.overflow) send_error(id, -32603, "response too long");
    else send_payload(id);
}

/* ---- 入口 ---- */

static void handle_line(void)
{
    wait_tx_idle();
    span_t request = {rx, rx + rx_length};
    span_t id, method;

    // 没有 id 的是通知，不需要应答
    if (!span_member(request, "id", &id)) return;

    char name[32];
    if (!span_member(request, "method", &method) || !span_string(method, name, sizeof(name))) {
        send_error(id, -32600, "invalid request");
        return;
    }

    if (strcmp(name, "server/discover") == 0) {
        send_discover(id);
    } else if (strcmp(name, "tools/list") == 0) {
        send_tools_list(id);
    } else if (strcmp(name, "tools/call") == 0) {
        span_t params;
        if (!span_member(request, "params", &params)) {
            send_error(id, -32602, "missing params");
            return;
        }
        handle_tools_call(id, params);
    } else {
        send_error(id, -32601, "method not found");
    }
}

void mcp_init(void)
{
    rx_length = 0;
    rx_discard = 0;
}

void mcp_poll(void)
{
    int c;
    while ((c = usb_getc()) >= 0) {
        if (c == '\r') continue;
        if (c == '\n') {
            if (!rx_discard && rx_length > 0) handle_line();
            rx_length = 0;
            rx_discard = 0;
            continue;
        }
        if (rx_discard) continue;
        if (rx_length + 1 >= sizeof(rx)) {
            rx_discard = 1;
            continue;
        }
        rx[rx_length++] = (char)c;
        rx[rx_length] = 0;
    }
}
