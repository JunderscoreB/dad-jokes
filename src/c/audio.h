#pragma once
#include <pebble.h>

bool watch_has_speaker(void);
void play_alert(void);
void play_tune_preview(int32_t tune);
void audio_cancel_timers(void);
