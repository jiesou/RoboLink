#include "ledfx.h"
#include "channels.h"
#include "hal/ws2812.h"
#include "main.h"

static uint8_t pixels[WS2812_COUNT][3];
// 灯带从板左到右是 X0~X4 再到 Y0~Y3，这里是每个通道对应的 PB8 链下标
static const uint8_t pixel_for[REF_COUNT] = {5, 6, 7, 8, 4, 3, 2, 1, 0};
static uint32_t indicate_start[REF_COUNT];
static uint32_t indicate_until[REF_COUNT];
static uint32_t startup_started;
static uint8_t starting;

static void set_pixel(uint8_t ref, uint8_t red, uint8_t green, uint8_t blue)
{
    uint8_t pixel = pixel_for[ref];
    pixels[pixel][0] = red;
    pixels[pixel][1] = green;
    pixels[pixel][2] = blue;
}

// Material Blue 500 scaled to the blue channel brightness.
static void set_blue(uint8_t ref, uint8_t brightness)
{
    set_pixel(ref, (brightness * 33 + 121) / 243,
              (brightness * 150 + 121) / 243, brightness);
}

enum { BLUE_DIM = 3, BLUE_MAX = 18 };
enum { RAINBOW_MS = 4320, SPACING_MS = RAINBOW_MS / 8, FADE_STEPS = 16 };

// 输出通道通电时的暗色流光彩虹，断开时只剩暗蓝
static void output(uint8_t ref, uint8_t level, uint32_t now)
{
    // Each LED repeats the previous LED's color after one spacing interval.
    uint32_t delay = ref * SPACING_MS;
    uint32_t phase = (now % RAINBOW_MS + RAINBOW_MS - delay) % RAINBOW_MS;
    uint32_t span = RAINBOW_MS / 3;
    uint8_t from = phase / span;
    uint8_t to = (from + 1) % 3;
    uint8_t rgb[3] = {0};
    uint8_t total = 24 * level / FADE_STEPS;
    rgb[to] = ((phase % span) * total + span / 2) / span;
    rgb[from] = total - rgb[to];
    uint8_t blue = BLUE_DIM * (FADE_STEPS - level) / FADE_STEPS;
    set_pixel(ref, rgb[0] + (blue * 33 + 121) / 243,
              rgb[1] + (blue * 150 + 121) / 243, rgb[2] + blue);
}

void ledfx_init(void)
{
    ws2812_init();
    ws2812_write(pixels);
    starting = 1;
    startup_started = HAL_GetTick();
}

void ledfx_indicate(const uint8_t *refs, uint8_t count, uint32_t duration_ms)
{
    uint32_t now = HAL_GetTick();
    for (uint8_t index = 0; index < count; ++index) {
        if (refs[index] >= REF_COUNT) continue;
        indicate_start[refs[index]] = now;
        indicate_until[refs[index]] = now + duration_ms;
    }
}

static void render_live(uint32_t now)
{
    static uint8_t initialized;
    static uint8_t levels[REF_COUNT];

    for (uint8_t ref = 0; ref < REF_COUNT; ++ref) {
        uint8_t active = ref <= REF_Y3 ? channels_on(ref)
                       : ref < REF_X4 ? channels_input_high(ref) : 0;
        uint8_t target = active ? FADE_STEPS : 0;
        if (!initialized) levels[ref] = target;
        if (levels[ref] < target) levels[ref]++;
        if (levels[ref] > target) levels[ref]--;

        if (channels_overcurrent(ref)) {
            set_pixel(ref, now % 200 < 100 ? 48 : 0, 0, 0);
        } else if (now < indicate_until[ref]) {
            set_blue(ref, (now - indicate_start[ref]) % 500 < 250 ? BLUE_MAX : 0);
        } else if (ref == REF_X4) {
            uint16_t adc = channels_adc_value();
            set_blue(ref, BLUE_DIM + (adc * (BLUE_MAX - BLUE_DIM) + 2047) / 4095);
        } else if (ref <= REF_Y3) {
            output(ref, levels[ref], now);
        } else {
            set_blue(ref, BLUE_DIM + levels[ref] * (BLUE_MAX - BLUE_DIM) / FADE_STEPS);
        }
    }
    initialized = 1;
}

static void blend(uint8_t *rgb, const uint8_t *from, const uint8_t *to, uint32_t t, uint32_t duration)
{
    for (uint8_t i = 0; i < 3; ++i)
        rgb[i] = (from[i] * (duration - t) + to[i] * t + duration / 2) / duration;
}

static void render_startup(uint32_t now)
{
    static const uint8_t colors[][3] = {
        {0, 0, 0}, {5, 0, 9}, {23, 0, 12}, {40, 2, 0},
        {24, 18, 0}, {0, 32, 0}, {0, 14, 22}
    };
    static const uint8_t blue[3] = {
        (BLUE_DIM * 33 + 121) / 243, (BLUE_DIM * 150 + 121) / 243, BLUE_DIM
    };
    enum { STEP_MS = 180, COLOR_MS = 225, BLUE_FADE_MS = 900, BLEND_MS = 600,
           COLOR_END = (sizeof(colors) / sizeof(colors[0]) - 1) * COLOR_MS,
           SWEEP_MS = COLOR_END + BLUE_FADE_MS,
           HOLD_END = REF_Y3 * STEP_MS + SWEEP_MS + 300 };
    uint32_t elapsed = now - startup_started;
    if (elapsed >= HOLD_END + BLEND_MS) {
        starting = 0;
        return;
    }

    // The live frame is already in pixels. Reveal it gradually after the blue hold.
    for (uint8_t ref = 0; ref < REF_COUNT; ++ref) {
        uint32_t delay = ref * STEP_MS;
        uint32_t age = elapsed > delay ? elapsed - delay : 0;
        uint8_t *rgb = pixels[pixel_for[ref]];
        if (elapsed >= HOLD_END) {
            blend(rgb, blue, rgb, elapsed - HOLD_END, BLEND_MS);
        } else if (age < COLOR_END) {
            uint32_t k = age / COLOR_MS;
            blend(rgb, colors[k], colors[k + 1], age % COLOR_MS, COLOR_MS);
        } else if (age < SWEEP_MS) {
            blend(rgb, colors[COLOR_END / COLOR_MS], blue, age - COLOR_END, BLUE_FADE_MS);
        } else {
            set_pixel(ref, blue[0], blue[1], blue[2]);
        }
    }
}

void ledfx_tick(void)
{
    static uint32_t last_update;
    uint32_t now = HAL_GetTick();
    if (now - last_update < 15) return;
    last_update = now;
    render_live(now);
    if (starting) render_startup(now);
    ws2812_write(pixels);
}
