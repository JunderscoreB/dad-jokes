#pragma once
#include <pebble.h>
#include "holidays.h"

#define SOUND_TUNE_MIN              1
#define SOUND_TUNE_RANDOM           8
#define SOUND_TUNE_HOLIDAY_START    9
#define SOUND_TUNE_MAX              16

bool watch_has_speaker(void);
void play_alert(HolidayId joke_holiday, HolidayId active_holiday);
void play_tune_preview(int32_t tune);
uint8_t audio_get_holiday_tunes(HolidayId holiday, int32_t *out_tunes, uint8_t max_tunes);
bool audio_is_tune_valid_for_holiday(int32_t tune, HolidayId active_holiday);
void audio_cancel_timers(void);
