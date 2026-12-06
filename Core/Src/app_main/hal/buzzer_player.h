#pragma once
#include <stdint.h>

/* 序列播放层，抽自 AlarmESPMatrix32 的 buzzer_player。 */
typedef struct {
    uint16_t frequency;
    uint16_t duration_ms;
    uint16_t delay_ms;
} buzzer_note_t;

void buzzer_player_update(uint32_t now);
void buzzer_player_play(const buzzer_note_t *notes, uint8_t count);
void buzzer_player_off(void);

#define BUZZER_PLAYER_PLAY(notes) \
    buzzer_player_play((notes), (uint8_t)(sizeof(notes) / sizeof((notes)[0])))

static inline void buzzer_player_ready(void)
{
    static const buzzer_note_t notes[] = {
        {3000, 50, 0},
        {3000, 50, 50},
    };
    BUZZER_PLAYER_PLAY(notes);
}

static inline void buzzer_player_tada(void)
{
    static const buzzer_note_t notes[] = {
        {1000, 100, 0},
        {1500, 200, 0},
        {3000, 200, 0},
    };
    BUZZER_PLAYER_PLAY(notes);
}

static inline void buzzer_player_warn(void)
{
    static const buzzer_note_t notes[] = {
        {1000, 300, 0},
        {800, 200, 100},
        {600, 200, 100},
    };
    BUZZER_PLAYER_PLAY(notes);
}
