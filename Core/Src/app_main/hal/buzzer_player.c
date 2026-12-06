#include "hal/buzzer_player.h"
#include "hal/buzzer.h"
#include "main.h"

static const buzzer_note_t *notes;
static uint8_t note_count;
static uint8_t note_index;
static uint32_t next_at;
static uint8_t active;

static void clear(void)
{
    notes = 0;
    note_count = 0;
    note_index = 0;
    active = 0;
}

void buzzer_player_update(uint32_t now)
{
    if (!active || (int32_t)(now - next_at) < 0) return;
    if (note_index >= note_count) {
        clear();
        return;
    }
    const buzzer_note_t *note = &notes[note_index++];
    buzzer_on_for(note->frequency, note->duration_ms, note->delay_ms);
    if (note->duration_ms == 0) {
        clear();
        return;
    }
    next_at = now + note->delay_ms + note->duration_ms;
}

void buzzer_player_play(const buzzer_note_t *new_notes, uint8_t count)
{
    buzzer_player_off();
    if (!new_notes || count == 0) return;
    notes = new_notes;
    note_count = count;
    note_index = 0;
    active = 1;
    next_at = HAL_GetTick();
    buzzer_player_update(next_at);
}

void buzzer_player_off(void)
{
    clear();
    buzzer_off();
}
