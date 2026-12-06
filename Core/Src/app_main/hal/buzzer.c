#include "hal/buzzer.h"
#include "main.h"

typedef enum {
    BUZZER_IDLE,
    BUZZER_DELAY,
    BUZZER_SOUNDING,
} buzzer_phase_t;

static buzzer_phase_t phase;
static uint16_t pending_duration_ms;
static uint32_t deadline;
static uint8_t has_deadline;

static void sound_start(uint32_t now)
{
    HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_SET);
    phase = BUZZER_SOUNDING;
    has_deadline = pending_duration_ms > 0;
    if (has_deadline) {
        deadline = now + pending_duration_ms;
    }
}

void buzzer_init(void)
{
    phase = BUZZER_IDLE;
    has_deadline = 0;
    HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_RESET);
}

void buzzer_on_for(uint16_t frequency, uint16_t duration_ms, uint16_t delay_ms)
{
    (void)frequency;
    buzzer_off();
    pending_duration_ms = duration_ms;
    if (delay_ms > 0) {
        phase = BUZZER_DELAY;
        deadline = HAL_GetTick() + delay_ms;
    } else {
        sound_start(HAL_GetTick());
    }
}

void buzzer_on(uint16_t frequency, uint16_t duration_ms)
{
    buzzer_on_for(frequency, duration_ms, 0);
}

void buzzer_on_when(uint16_t frequency, uint16_t delay_ms)
{
    buzzer_on_for(frequency, 0, delay_ms);
}

void buzzer_update(uint32_t now)
{
    if (phase == BUZZER_DELAY && (int32_t)(now - deadline) >= 0) {
        sound_start(now);
    } else if (phase == BUZZER_SOUNDING && has_deadline
               && (int32_t)(now - deadline) >= 0) {
        buzzer_off();
    }
}

void buzzer_off(void)
{
    phase = BUZZER_IDLE;
    has_deadline = 0;
    pending_duration_ms = 0;
    HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin, GPIO_PIN_RESET);
}
