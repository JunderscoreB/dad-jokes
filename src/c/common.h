#pragma once
#include <pebble.h>
#include "jokes.h"

#define PERSIST_KEY_SEED           1
#define PERSIST_KEY_INDEX          2
#define PERSIST_KEY_CONFIG         3
#define PERSIST_KEY_TUNE_HISTORY   4
#define PERSIST_KEY_WAKEUP_ID        5
#define PERSIST_KEY_HOLIDAY_STATE    6
#define PERSIST_KEY_LAST_HOLIDAY_TUNE 7
#define PERSIST_KEY_FAVOURITE_MASK   8
#define PERSIST_KEY_HOLIDAY_BANK_BASE 100
#define WAKEUP_REASON                1337
#define SECONDS_IN_DAY             86400
#define SCROLL_STEP_PX             40

#define FAV_STATUS_ADDED           1
#define FAV_STATUS_REMOVED         2
#define FAV_STATUS_PROTECTED       3
#define FAV_STATUS_FAILED          4

typedef struct {
    int32_t mode;
    int32_t spec_hour;
    int32_t spec_minute;
    int32_t win_start;
    int32_t win_end;
    int32_t jokes_per_hour;
    int32_t timeout_sec;
    int32_t override_volume;
    int32_t alert_volume;
    int32_t alert_style;
    int32_t sound_tune;
    int32_t font_size;
    int32_t total_joke_count;
    int32_t dark_mode;
    int32_t flick_to_dismiss;
    int32_t enable_timeline;
    int32_t custom_joke_mode;
    int32_t holiday_mode;
    int32_t holiday_limit;
    int32_t swipe_to_zoom;
    int32_t spec_hour_2;
    int32_t spec_minute_2;
    int32_t spec_hour_3;
    int32_t spec_minute_3;
    int32_t pause_enabled;
    int32_t pause_start;
    int32_t pause_end;
    int32_t pause_days_mask;
} AppConfig;

_Static_assert(sizeof(AppConfig) <= PERSIST_DATA_MAX_LENGTH, "AppConfig exceeds persist limit");

// Global state shared across modules
extern AppConfig s_config;
extern char s_current_joke_buffer[512];
extern bool s_is_phone_ready;

// Utility functions
static inline int32_t clamp_int32(int32_t val, int32_t min, int32_t max) {
    return val < min ? min : (val > max ? max : val);
}
static inline int32_t sanitize_timeout_sec(int32_t val) {
    if (val <= 0) return 0;
    if (val < 15) return 15;
    if (val > 120) return 120;
    return val;
}
static inline int32_t sanitize_holiday_limit(int32_t val) {
    return clamp_int32(val, -3, 3);
}
uint32_t runtime_rand(void);

// UI & Logic hooks invoked from the Comm layer
void set_display_text(const char *text, bool is_real_joke);
void relayout_display_text(void);
void ui_reset_active_font_size(void);
void update_ui_colors(void);
void reset_timeout_timer(void);
void set_timeout_paused(bool paused);
void main_reshuffle_jokes(void);
void load_current_joke(void);
void schedule_next_joke(void);
void ensure_wakeup_scheduled(void);
void ui_set_heart_status(uint8_t status);
void ui_update_favourite_mask(const uint8_t *data, size_t len);
bool ui_is_viewing_custom_joke(void);
void ui_clear_history(void);
void ui_prune_custom_history(void);
void ui_set_joke_fetch_failed(bool failed);
