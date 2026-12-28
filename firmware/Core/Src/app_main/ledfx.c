#include "ledfx.h"
#include "hal/ws2812.h"
#include "main.h"

extern ADC_HandleTypeDef hadc1;

static uint8_t pixels[WS2812_COUNT][3];
// Channel order follows the board from left to right. Values are PB8 chain indices.
enum { X0, X1, X2, X3, X4, Y0, Y1, Y2, Y3 };
static const uint8_t pixel_for[] = {4, 3, 2, 1, 0, 5, 6, 7, 8};
static uint32_t test_started;
static led_mode_t test;
static uint8_t starting;
static uint32_t startup_started;

static void set_pixel(uint8_t channel, uint8_t red, uint8_t green, uint8_t blue)
{
    uint8_t pixel = pixel_for[channel];
    pixels[pixel][0] = red;
    pixels[pixel][1] = green;
    pixels[pixel][2] = blue;
}

// Material Blue 500 scaled to the blue channel brightness.
static void set_blue(uint8_t channel, uint8_t brightness)
{
    set_pixel(channel, (brightness * 33 + 121) / 243,
              (brightness * 150 + 121) / 243, brightness);
}

enum { BLUE_DIM = 3, BLUE_MAX = 18 };
enum { RAINBOW_MS = 4320, SPACING_MS = RAINBOW_MS / 8, FADE_STEPS = 16 };

static void output(uint8_t channel, uint8_t level, uint32_t now)
{
    // Each LED repeats the previous LED's color after one spacing interval.
    uint32_t delay = (channel - Y0) * SPACING_MS;
    uint32_t phase = (now % RAINBOW_MS + RAINBOW_MS - delay) % RAINBOW_MS;
    uint32_t span = RAINBOW_MS / 3;
    uint8_t from = phase / span;
    uint8_t to = (from + 1) % 3;
    uint8_t rgb[3] = {0};
    uint8_t total = 24 * level / FADE_STEPS;
    rgb[to] = ((phase % span) * total + span / 2) / span;
    rgb[from] = total - rgb[to];
    uint8_t blue = BLUE_DIM * (FADE_STEPS - level) / FADE_STEPS;
    set_pixel(channel, rgb[0] + (blue * 33 + 121) / 243,
              rgb[1] + (blue * 150 + 121) / 243, rgb[2] + blue);
}

void ledfx_init(void)
{
    ws2812_init();
    ws2812_write(pixels);
    starting = 1;
    startup_started = HAL_GetTick();
}

void ledfx_test_start(led_mode_t mode)
{
    starting = 0;
    test = mode;
    test_started = HAL_GetTick();
}

static void render_test(uint32_t ms)
{
    for (uint8_t ch = X0; ch <= Y3; ++ch)
        set_pixel(ch, 0, 0, 0);

    switch (test) {
    case LED_LIVE: return;
    case LED_ORDER:
        if (ms >= 1000 && ms < 10000 && ms % 1000 < 800)
            set_blue(ms / 1000 - 1, BLUE_MAX);
        break;
    case LED_BLUE: set_blue(X2, ms % 500 < 250 ? BLUE_MAX : 0); break;
    case LED_RED: set_pixel(Y1, ms % 360 < 180 ? 48 : 0, 0, 0); break;
    case LED_ADC:
        set_blue(X4, BLUE_DIM + (ms < 2000 ? ms : 4000 - ms) * (BLUE_MAX - BLUE_DIM) / 2000);
        break;
    case LED_RAINBOW:
        for (uint8_t ch = Y0; ch <= Y3; ++ch)
            output(ch, FADE_STEPS, ms);
        break;
    case LED_TRANSITION: {
        uint32_t age = ms % 2000;
        uint32_t ramp = age < 1000 ? age : 2000 - age;
        set_blue(X3, ramp < 240 ? BLUE_DIM + ramp * (BLUE_MAX - BLUE_DIM) / 240 : BLUE_MAX);
        break;
    }
    case LED_LEVELS:
        for (uint8_t ch = X0; ch <= Y3; ++ch)
            set_blue(ch, ms < 1000 ? 0 : ms < 2500 ? BLUE_DIM : BLUE_MAX);
        break;
    }
}

static void render_live(uint32_t now)
{
    static uint8_t initialized;
    static uint8_t levels[WS2812_COUNT];
    const uint8_t active[] = {
        // Optocoupler output is pulled high when no input is present.
        HAL_GPIO_ReadPin(X0_IN_GPIO_Port, X0_IN_Pin) == GPIO_PIN_RESET,
        HAL_GPIO_ReadPin(X1_IN_GPIO_Port, X1_IN_Pin) == GPIO_PIN_RESET,
        HAL_GPIO_ReadPin(X2_IN_GPIO_Port, X2_IN_Pin) == GPIO_PIN_RESET,
        HAL_GPIO_ReadPin(X3_IN_GPIO_Port, X3_IN_Pin) == GPIO_PIN_RESET,
        0,
        HAL_GPIO_ReadPin(CH0_EN_GPIO_Port, CH0_EN_Pin),
        HAL_GPIO_ReadPin(CH1_EN_GPIO_Port, CH1_EN_Pin),
        HAL_GPIO_ReadPin(CH2_EN_GPIO_Port, CH2_EN_Pin),
        HAL_GPIO_ReadPin(CH3_EN_GPIO_Port, CH3_EN_Pin) == GPIO_PIN_RESET,
    };
    for (uint8_t ch = X0; ch <= Y3; ++ch) {
        if (ch == X4) continue;
        uint8_t target = active[ch] ? FADE_STEPS : 0;
        if (!initialized) levels[ch] = target;
        if (levels[ch] < target) levels[ch]++;
        if (levels[ch] > target) levels[ch]--;
        if (ch < X4) set_blue(ch, BLUE_DIM + levels[ch] * (BLUE_MAX - BLUE_DIM) / FADE_STEPS);
        else output(ch, levels[ch], now);
    }
    static uint32_t filtered;
    if (HAL_ADC_Start(&hadc1) == HAL_OK) {
        if (HAL_ADC_PollForConversion(&hadc1, 1) == HAL_OK) {
            uint32_t sample = HAL_ADC_GetValue(&hadc1);
            filtered = initialized ? (filtered * 15 + sample + 8) / 16 : sample;
        }
        HAL_ADC_Stop(&hadc1);
    }
    set_blue(X4, BLUE_DIM + (filtered * (BLUE_MAX - BLUE_DIM) + 2047) / 4095);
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
           HOLD_END = Y3 * STEP_MS + SWEEP_MS + 300 };
    uint32_t elapsed = now - startup_started;
    if (elapsed >= HOLD_END + BLEND_MS) {
        starting = 0;
        return;
    }

    // The live frame is already in pixels. Reveal it gradually after the blue hold.
    for (uint8_t ch = X0; ch <= Y3; ++ch) {
        uint32_t delay = ch * STEP_MS;
        uint32_t age = elapsed > delay ? elapsed - delay : 0;
        uint8_t *rgb = pixels[pixel_for[ch]];
        if (elapsed >= HOLD_END) {
            blend(rgb, blue, rgb, elapsed - HOLD_END, BLEND_MS);
        } else if (age < COLOR_END) {
            uint32_t k = age / COLOR_MS;
            blend(rgb, colors[k], colors[k + 1], age % COLOR_MS, COLOR_MS);
        } else if (age < SWEEP_MS) {
            blend(rgb, colors[COLOR_END / COLOR_MS], blue, age - COLOR_END, BLUE_FADE_MS);
        } else {
            set_pixel(ch, blue[0], blue[1], blue[2]);
        }
    }
}

void ledfx_tick(void)
{
    static uint32_t last_update;
    uint32_t now = HAL_GetTick();
    if (now - last_update < 15) return;
    last_update = now;
    uint32_t elapsed = now - test_started;
    uint32_t duration = test == LED_ORDER ? 10500 : test == LED_RAINBOW ? 3 * RAINBOW_MS : 4000;
    if (elapsed >= duration) test = LED_LIVE;
    if (test) render_test(elapsed);
    else render_live(now);
    if (starting) render_startup(now);
    ws2812_write(pixels);
}
