/* SPDX-License-Identifier: MIT */
#include <pebble.h>
#include "jokes.h"

#define PERSIST_KEY_SEED           1
#define PERSIST_KEY_INDEX          2
#define PERSIST_KEY_CONFIG         3
#define PERSIST_KEY_TUNE_HISTORY   4
#define PERSIST_KEY_WAKEUP_ID      5
#define WAKEUP_REASON              1337
#define SECONDS_IN_DAY             86400
#define SCROLL_STEP_PX             40

// --- Polyphonic Chiptune Definitions ---
#define REST 0
#define SNARE 1            // Trigger for the galloping white noise percussion track
#define NOISE_LONG 2       // Standard crisp percussion hit (~75ms)
#define NOISE_SHORT 3      // Clipped/decaying percussion hit (~30ms)

#define D3   147
#define F3   175
#define G3   196
#define AS3  233
#define D4   294
#define E4   330
#define F4   349
#define FS4  370
#define G4   392
#define A4   440
#define B4   494
#define C5   523
#define D5   587
#define DS5  622
#define E5   659
#define F5   695
#define FS5  740
#define G5   784
#define GS5  831
#define A5   880
#define AS5  932
#define B5   988
#define C6   1046

// --- Theme-Specific Durations (ms) ---
#define MARIO_QUARTER    150
#define MARIO_EIGHTH     75
#define MARIO_HALF       300

#define HAT_FAST_BEAT    100
#define HAT_FAST_BEAT_X2 200

#define CIRCUS_BEAT_125  125
#define CIRCUS_BEAT_250  250

#define ZELDA_EIGHTH     75
#define ZELDA_FAST_BEAT  100
#define ZELDA_BEAT_250   250
#define ZELDA_HALF       500

typedef struct {
    uint32_t freq_melody;
    uint32_t freq_harmony;
    uint32_t freq_noise;
    uint32_t duration_ms;
    bool is_accented;
} PolyNote;

typedef struct {
    const PolyNote *notes;
    uint32_t num_notes;
} TuneDescriptor;

// Super Mario Bros Overworld Theme (Intro - Polyphonic)
static const PolyNote s_mario_theme[] = {
    // --- Measure 1 (Rhythm A - Matches Melody) ---
    // Beat 1
    {E5, FS4, NOISE_LONG, MARIO_QUARTER, true},
    {E5, FS4, REST,       MARIO_QUARTER, true},
    // Beat 2
    {REST, REST, REST,    MARIO_QUARTER, false},
    {E5, FS4, NOISE_LONG, MARIO_QUARTER, true},
    // Beat 3
    {REST, REST, REST,    MARIO_QUARTER, false},
    {C5, FS4, REST,       MARIO_QUARTER, true},
    // Beat 4
    {E5, FS4, NOISE_LONG, MARIO_QUARTER, true},
    {REST, REST, REST,    MARIO_QUARTER, false},

    // --- Measure 2 (Rhythm B) ---
    // Beat 1
    {G5, B4, NOISE_LONG,  MARIO_QUARTER, true},
    {REST, REST, REST,    MARIO_QUARTER, false},
    // Beat 2
    {REST, REST, REST,    MARIO_QUARTER, false},
    {REST, REST, NOISE_LONG, MARIO_QUARTER, false}, // 2& Snare
    // Beat 3
    {G4, G3, REST,        MARIO_QUARTER, true},     // 3 Melody (Quarter Note)
    {REST, REST, NOISE_SHORT, MARIO_QUARTER, false},// 3& Snare
    // Beat 4
    {REST, REST, NOISE_SHORT, MARIO_QUARTER, false},// 4 Snare
    {REST, REST, NOISE_SHORT, MARIO_QUARTER, false} // 4& Snare
};

// El Jarabe Tapatio / Mexican Hat Dance (B Section - Polyphonic)
static const PolyNote s_hat_dance_theme[] = {
    {G5, E5, REST, HAT_FAST_BEAT, false}, {FS5, DS5, REST, HAT_FAST_BEAT, false}, {G5, E5, REST, HAT_FAST_BEAT, true},
    {E5, C5, REST, HAT_FAST_BEAT, false}, {DS5, B4, REST, HAT_FAST_BEAT, false},  {E5, C5, REST, HAT_FAST_BEAT, true},
    {C5, G4, REST, HAT_FAST_BEAT, false}, {B4, G4, REST, HAT_FAST_BEAT, false},   {C5, G4, REST, HAT_FAST_BEAT, true},
    {G4, E4, REST, HAT_FAST_BEAT_X2, true}
};

// Entrance of the Gladiators / Circus Theme (Polyphonic - Quarter Note Ending)
static const PolyNote s_circus_theme[] = {
    {C6,  C5, REST, CIRCUS_BEAT_250, true}, {B5, G4, REST, CIRCUS_BEAT_250, true},
    {AS5, F5, REST, CIRCUS_BEAT_125, false}, {B5, G4, REST, CIRCUS_BEAT_125, false},
    {AS5, F5, REST, CIRCUS_BEAT_125, false}, {A5, F5, REST, CIRCUS_BEAT_125, false},
    {GS5, C5, REST, CIRCUS_BEAT_250, true}, {G5, G4, REST, CIRCUS_BEAT_250, true},
    {FS5, A4, REST, CIRCUS_BEAT_250, true}, {G5, G4, REST, CIRCUS_BEAT_250, true}
};

// Fart Sound Effect (Polyphonic - Percussive/Sputtering)
static const PolyNote s_fart_theme[] = {
    {60, 55, REST, 60, true},
    {45, 40, REST, 80, true},
    {REST, REST, REST, 15, false},
    {35, 30, REST, 120, true},
    {REST, REST, REST, 20, false},
    {25, 20, REST, 200, true},
    {15, 12, REST, 400, false}
};

// The Legend of Zelda: A Link to the Past - Overworld Theme
// Features independent 3rd voice marching snare brush via the SNARE flag
static const PolyNote s_zelda_theme[] = {
    {G4, G3, SNARE, ZELDA_BEAT_250, true},
    {D4, D3, SNARE, ZELDA_HALF, false},
    {G4, G3, SNARE, ZELDA_FAST_BEAT, true},
    {G4, REST, SNARE, ZELDA_EIGHTH, false},
    {A4, REST, SNARE, ZELDA_EIGHTH, false},
    {B4, REST, SNARE, ZELDA_EIGHTH, false},
    {C5, REST, SNARE, ZELDA_EIGHTH, false},
    {D5, G3, SNARE, ZELDA_HALF, true}
};

static const TuneDescriptor s_tunes[] = {
    { NULL, 0 },
    { NULL, 0 },
    { NULL, 0 },
    { s_fart_theme, ARRAY_LENGTH(s_fart_theme) },
    { s_circus_theme, ARRAY_LENGTH(s_circus_theme) },
    { s_mario_theme, ARRAY_LENGTH(s_mario_theme) },
    { s_hat_dance_theme, ARRAY_LENGTH(s_hat_dance_theme) },
    { s_zelda_theme, ARRAY_LENGTH(s_zelda_theme) }
};

// --- GPath Coordinate Data ---
static const GPathInfo s_solid_path_info = {
    .num_points = 3,
    .points = (GPoint []) {
        {-41, -14},
        {41, -14},
        {0, 36}
    }
};

static const GPathInfo s_hollow_path_info = {
    .num_points = 8,
    .points = (GPoint []) {
        {15, 26}, {4, 15}, {4, 8}, {8, 4},
        {15, 9}, {22, 4}, {26, 8}, {26, 15}
    }
};

static Window *s_main_window = NULL;
static ScrollLayer *s_scroll_layer;

static Layer *s_joke_layer;
static TextLayer *s_prompt_text_layer;
static Layer *s_up_arrow_layer;
static Layer *s_down_arrow_layer;
static Layer *s_heart_layer;
static Layer *s_touch_heart_layer;

static GPath *s_solid_heart_path = NULL;
static GPath *s_hollow_heart_path = NULL;

static AppTimer *s_timeout_timer = NULL;
static AppTimer *s_flick_delay_timer = NULL;
static AppTimer *s_deferred_joke_timer = NULL;
static AppTimer *s_heart_timer = NULL;
static AppTimer *s_sound_timer = NULL;
static AppTimer *s_fetch_timeout_timer = NULL;

static bool s_is_phone_ready = false;
static bool s_flick_ready = false;
static bool s_is_showing_real_joke = false;
static bool s_joke_fetch_failed = false;
static bool s_is_dismissing = false;
static bool s_audio_failed = false;

static uint8_t s_fetch_retries = 0;
static uint8_t s_heart_status = 0; // 0 = Hidden, 1 = Success, 2 = Failed

typedef enum {
    REQ_NONE,
    REQ_FETCH,
    REQ_FAVOURITE
} PendingReq;

static PendingReq s_pending_req = REQ_NONE;

static char s_current_joke_buffer[512];
static uint16_t *s_joke_order = NULL;
static uint16_t s_current_index = 0;
static uint32_t s_shuffle_seed = 0;
static WakeupId s_current_wakeup_id = -1;

// --- Pseudo-Random Generators ---

static uint32_t s_runtime_seed = 0;

static uint32_t runtime_rand(void) {
    s_runtime_seed = s_runtime_seed * 1664525 + 1013904223;
    return s_runtime_seed;
}

static uint32_t shuffle_rand(uint32_t *state) {
    *state = *state * 1664525 + 1013904223;
    return *state;
}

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
} AppConfig;

static AppConfig s_config = {
    .mode = 0,
    .spec_hour = 12,
    .spec_minute = 0,
    .win_start = 9,
    .win_end = 17,
    .jokes_per_hour = 1,
    .timeout_sec = 30,
    .override_volume = 0,
    .alert_volume = 100,
    .alert_style = 0,
    .sound_tune = 1,
    .font_size = 2,
    .total_joke_count = 0,
    .dark_mode = 0,
    .flick_to_dismiss = 1,
    .enable_timeline = 1,
    .custom_joke_mode = 0
};

// Forward declarations
static void load_current_joke(void);
static void next_joke(void);
static void schedule_next_joke(void);
static void ensure_wakeup_scheduled(void);
static void set_display_text(const char *text, bool is_real_joke);
static GFont get_font_for_preference(int32_t font_pref);
static void format_and_sanitize_text(char *buffer);
static int32_t clamp_int32(int32_t val, int32_t min, int32_t max);

// --- Theme Application ---

static void update_ui_colors(void) {
    GColor bg_color = s_config.dark_mode ? GColorBlack : GColorWhite;
    GColor fg_color = s_config.dark_mode ? GColorWhite : GColorBlack;

    window_set_background_color(s_main_window, bg_color);
    text_layer_set_background_color(s_prompt_text_layer, GColorClear);
    text_layer_set_text_color(s_prompt_text_layer, fg_color);
    scroll_layer_set_shadow_hidden(s_scroll_layer, true);

    ContentIndicator *indicator = scroll_layer_get_content_indicator(s_scroll_layer);
    GColor indicator_bg = s_config.dark_mode ? GColorBlack : GColorWhite;
    GColor indicator_fg = s_config.dark_mode ? GColorWhite : GColorBlack;

    ContentIndicatorConfig up_config = (ContentIndicatorConfig) {
        .layer = s_up_arrow_layer,
        .times_out = false,
        .alignment = PBL_IF_ROUND_ELSE(GAlignTop, GAlignCenter),
        .colors = { .foreground = indicator_fg, .background = indicator_bg }
    };
    content_indicator_configure_direction(indicator, ContentIndicatorDirectionUp, &up_config);

    ContentIndicatorConfig down_config = (ContentIndicatorConfig) {
        .layer = s_down_arrow_layer,
        .times_out = false,
        .alignment = PBL_IF_ROUND_ELSE(GAlignBottom, GAlignCenter),
        .colors = { .foreground = indicator_fg, .background = indicator_bg }
    };
    content_indicator_configure_direction(indicator, ContentIndicatorDirectionDown, &down_config);

    if (s_joke_layer) layer_mark_dirty(s_joke_layer);
    if (s_touch_heart_layer) layer_mark_dirty(s_touch_heart_layer);
}

// --- Custom Graphics Renderers ---

static void joke_layer_update_proc(Layer *layer, GContext *ctx) {
    GColor fg_color = s_config.dark_mode ? GColorWhite : GColorBlack;
    graphics_context_set_text_color(ctx, fg_color);

    GRect bounds = layer_get_bounds(layer);
    GFont font = get_font_for_preference(s_config.font_size);

    graphics_draw_text(ctx, s_current_joke_buffer, font, bounds,
                       GTextOverflowModeWordWrap,
                       PBL_IF_ROUND_ELSE(GTextAlignmentCenter, GTextAlignmentLeft),
                       NULL);
}

static void heart_layer_update_proc(Layer *layer, GContext *ctx) {
    GRect bounds = layer_get_bounds(layer);
    GPoint center = grect_center_point(&bounds);

    GColor bg_color = s_config.dark_mode ? GColorBlack : GColorWhite;
    GColor fg_color = PBL_IF_COLOR_ELSE(GColorRed, (s_config.dark_mode ? GColorWhite : GColorBlack));

    graphics_context_set_fill_color(ctx, bg_color);
    graphics_fill_rect(ctx, bounds, 0, GCornerNone);

    graphics_context_set_fill_color(ctx, fg_color);
    graphics_fill_circle(ctx, GPoint(center.x - 20, center.y - 20), 22);
    graphics_fill_circle(ctx, GPoint(center.x + 20, center.y - 20), 22);

    if (s_solid_heart_path) {
        gpath_move_to(s_solid_heart_path, center);
        gpath_draw_filled(ctx, s_solid_heart_path);
    }

    graphics_context_set_text_color(ctx, s_config.dark_mode ? GColorWhite : GColorBlack);
    const char *status_text = (s_heart_status == 1) ? "Favorited!" : "Couldn't Save!";
    graphics_draw_text(ctx, status_text, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD),
                       GRect(0, center.y + 45, bounds.size.w, 30),
                       GTextOverflowModeWordWrap, GTextAlignmentCenter, NULL);
}

static void touch_heart_layer_update_proc(Layer *layer, GContext *ctx) {
    GColor outline_color = PBL_IF_COLOR_ELSE(GColorRed, (s_config.dark_mode ? GColorWhite : GColorBlack));

    graphics_context_set_stroke_color(ctx, outline_color);
    graphics_context_set_stroke_width(ctx, 2);

    if (s_hollow_heart_path) {
        gpath_draw_outline(ctx, s_hollow_heart_path);
    }
}

// --- Timeouts and Delays Engine ---

static void dismiss_app(bool animated) {
    if (s_is_dismissing) return;
    s_is_dismissing = true;

    if (s_timeout_timer) { app_timer_cancel(s_timeout_timer); s_timeout_timer = NULL; }
    if (s_flick_delay_timer) { app_timer_cancel(s_flick_delay_timer); s_flick_delay_timer = NULL; }
    if (s_heart_timer) { app_timer_cancel(s_heart_timer); s_heart_timer = NULL; }
    if (s_deferred_joke_timer) { app_timer_cancel(s_deferred_joke_timer); s_deferred_joke_timer = NULL; }
    if (s_sound_timer) { app_timer_cancel(s_sound_timer); s_sound_timer = NULL; }
    if (s_fetch_timeout_timer) { app_timer_cancel(s_fetch_timeout_timer); s_fetch_timeout_timer = NULL; }

    accel_tap_service_unsubscribe();

    window_stack_pop_all(animated);
}

static void dismiss_app_handler(void *context) {
    dismiss_app(false);
}

static void reset_timeout_timer(void) {
    if (s_timeout_timer) {
        app_timer_cancel(s_timeout_timer);
        s_timeout_timer = NULL;
    }
    if (s_config.timeout_sec > 0) {
        s_timeout_timer = app_timer_register(s_config.timeout_sec * 1000, dismiss_app_handler, NULL);
    }
}

static void flick_ready_handler(void *context) {
    s_flick_ready = true;
    s_flick_delay_timer = NULL;
}

static void reset_flick_delay(void) {
    s_flick_ready = false;
    if (s_flick_delay_timer) {
        app_timer_cancel(s_flick_delay_timer);
        s_flick_delay_timer = NULL;
    }
    s_flick_delay_timer = app_timer_register(5000, flick_ready_handler, NULL);
}

static void heart_timer_cb(void *context) {
    s_heart_timer = NULL;
    layer_set_hidden(s_heart_layer, true);
}

static void fetch_timeout_cb(void *context) {
    s_fetch_timeout_timer = NULL;
    s_pending_req = REQ_NONE;
    s_joke_fetch_failed = true;
    set_display_text("Phone didn't respond.\n\nPress select to retry.", false);
}

static bool watch_has_speaker(void) {
    #ifdef PBL_PLATFORM_EMERY
    return true;
    #else
    return false;
    #endif
}

// --- PCM Synthesizer Engine (Fixed-Point Phase Accumulator) ---

static bool safe_speaker_stream_write(const void *buffer, uint32_t length_bytes) {
    uint32_t bytes_written = 0;
    uint32_t retries = 0;
    while (bytes_written < length_bytes) {
        uint32_t wrote = speaker_stream_write((const uint8_t *)buffer + bytes_written, length_bytes - bytes_written);
        if (wrote > 0) {
            bytes_written += wrote;
            retries = 0;
        } else {
            psleep(10);
            retries++;
            if (retries > 100) { // 1 second safety timeout
                s_audio_failed = true;
                return false;
            }
        }
    }
    return true;
}

static bool write_tone_to_speaker(uint16_t freq_hz, uint16_t duration_ms) {
    uint32_t total_samples = (16000 * duration_ms) / 1000;
    uint32_t phase_increment = (freq_hz * (1ULL << 32)) / 16000;
    uint32_t phase = 0;

    int16_t buffer[256];
    uint32_t samples_written = 0;

    while (samples_written < total_samples) {
        uint32_t chunk_samples = total_samples - samples_written;
        if (chunk_samples > ARRAY_LENGTH(buffer)) chunk_samples = ARRAY_LENGTH(buffer);

        for (uint32_t i = 0; i < chunk_samples; i++) {
            buffer[i] = (phase < 0x80000000) ? 8000 : -8000;
            phase += phase_increment;
        }

        if (!safe_speaker_stream_write(buffer, chunk_samples * sizeof(int16_t))) return false;
        samples_written += chunk_samples;
    }
    return true;
}

static bool write_mixed_cymbal_to_speaker(uint16_t freq_hz, uint16_t duration_ms) {
    uint32_t total_samples = (16000 * duration_ms) / 1000;
    uint32_t phase_increment = (freq_hz * (1ULL << 32)) / 16000;
    uint32_t phase = 0;

    int16_t buffer[256];
    uint32_t samples_written = 0;

    while (samples_written < total_samples) {
        uint32_t chunk_samples = total_samples - samples_written;
        if (chunk_samples > ARRAY_LENGTH(buffer)) chunk_samples = ARRAY_LENGTH(buffer);

        for (uint32_t i = 0; i < chunk_samples; i++) {
            int16_t tone = (phase < 0x80000000) ? 5000 : -5000;
            int16_t noise = ((runtime_rand() >> 16) % 10000) - 5000;
            buffer[i] = tone + noise;
            phase += phase_increment;
        }

        if (!safe_speaker_stream_write(buffer, chunk_samples * sizeof(int16_t))) return false;
        samples_written += chunk_samples;
    }
    return true;
}

static bool write_silence_to_speaker(uint16_t duration_ms) {
    uint32_t total_samples = (16000 * duration_ms) / 1000;
    int16_t buffer[256] = {0};
    uint32_t samples_written = 0;

    while (samples_written < total_samples) {
        uint32_t chunk_samples = total_samples - samples_written;
        if (chunk_samples > ARRAY_LENGTH(buffer)) chunk_samples = ARRAY_LENGTH(buffer);

        if (!safe_speaker_stream_write(buffer, chunk_samples * sizeof(int16_t))) return false;
        samples_written += chunk_samples;
    }
    return true;
}

static bool write_polyphonic_chiptune_tone(uint16_t freq_melody, uint16_t freq_harmony, uint16_t freq_noise, uint16_t duration_ms, bool is_accented) {
    if (freq_melody == REST && freq_harmony == REST && freq_noise == REST) {
        return write_silence_to_speaker(duration_ms);
    }

    uint32_t total_samples = (16000 * duration_ms) / 1000;

    uint32_t period1 = (freq_melody > 0) ? (16000 / freq_melody) : 1;
    uint32_t period2 = (freq_harmony > 0) ? (16000 / freq_harmony) : 1;

    uint32_t duty_thresh1 = period1 / 4;
    uint32_t duty_thresh2 = period2 / 2;

    int16_t buffer[256];
    uint32_t samples_written = 0;

    int16_t max_amplitude = is_accented ? 5000 : 2000;

    while (samples_written < total_samples) {
        uint32_t chunk_samples = total_samples - samples_written;
        if (chunk_samples > ARRAY_LENGTH(buffer)) {
            chunk_samples = ARRAY_LENGTH(buffer);
        }

        for (uint32_t i = 0; i < chunk_samples; i++) {
            uint32_t current_sample = samples_written + i;

            int16_t current_amp = max_amplitude - ((max_amplitude * 6 / 10) * current_sample / total_samples);

            int16_t sample1 = 0;
            if (freq_melody > 0) {
                uint32_t pos1 = current_sample % period1;
                sample1 = (pos1 < duty_thresh1) ? current_amp : -current_amp;
            }

            int16_t sample2 = 0;
            if (freq_harmony > 0) {
                uint32_t pos2 = current_sample % period2;
                sample2 = (pos2 < duty_thresh2) ? current_amp : -current_amp;
            }

            int16_t sample3 = 0;
            if (freq_noise == SNARE) {
                uint32_t beat_sample = current_sample % 4000;
                bool snare_gate = (beat_sample < 600) ||
                (beat_sample > 2000 && beat_sample < 2400) ||
                (beat_sample > 3000 && beat_sample < 3400);

                if (snare_gate) {
                    sample3 = ((runtime_rand() >> 16) % (current_amp * 2)) - current_amp;
                    sample3 = sample3 / 4;
                }
            } else if (freq_noise == NOISE_LONG) {
                if (current_sample < 1200) {
                    sample3 = ((runtime_rand() >> 16) % (current_amp * 2)) - current_amp;
                }
            } else if (freq_noise == NOISE_SHORT) {
                if (current_sample < 480) {
                    int16_t decay_amp = current_amp - (current_amp * current_sample / 480);
                    if (decay_amp > 0) {
                        sample3 = ((runtime_rand() >> 16) % (decay_amp * 2)) - decay_amp;
                    }
                }
            }

            buffer[i] = sample1 + sample2 + sample3;
        }

        if (!safe_speaker_stream_write(buffer, chunk_samples * sizeof(int16_t))) return false;
        samples_written += chunk_samples;
    }
    return true;
}

static void play_sound_cb(void *data) {
    s_sound_timer = NULL;
    s_audio_failed = false;

    uint8_t current_volume = s_config.override_volume ? s_config.alert_volume : 100;
    if (current_volume > 100) current_volume = 100;

    if (speaker_stream_open(SpeakerPcmFormat_16kHz_16bit, current_volume)) {
        write_silence_to_speaker(250);
        if (s_audio_failed) goto audio_cleanup;

        int32_t active_tune = s_config.sound_tune;

        if (active_tune == 8) {
            time_t now = time(NULL);

            time_t tune_history[9][2] = {{0}};
            if (persist_exists(PERSIST_KEY_TUNE_HISTORY)) {
                persist_read_data(PERSIST_KEY_TUNE_HISTORY, tune_history, sizeof(tune_history));
            }

            int32_t next_tune = ((runtime_rand() >> 16) % 7) + 1;
            int attempts = 0;

            while (attempts < 7) {
                if (tune_history[next_tune][1] == 0 || (now - tune_history[next_tune][1]) >= 3600) {
                    break;
                }
                next_tune = (next_tune % 7) + 1;
                attempts++;
            }

            tune_history[next_tune][1] = tune_history[next_tune][0];
            tune_history[next_tune][0] = now;
            persist_write_data(PERSIST_KEY_TUNE_HISTORY, tune_history, sizeof(tune_history));

            active_tune = next_tune;
        }

        if (active_tune >= 3 && active_tune <= 7) {
            const TuneDescriptor *tune = &s_tunes[active_tune];
            for (uint32_t i = 0; i < tune->num_notes; i++) {
                if (!write_polyphonic_chiptune_tone(tune->notes[i].freq_melody,
                    tune->notes[i].freq_harmony,
                    tune->notes[i].freq_noise,
                    tune->notes[i].duration_ms,
                    tune->notes[i].is_accented)) {
                    break;
                    }
            }
        } else if (active_tune == 2) {
            if (write_tone_to_speaker(392, 60) && write_silence_to_speaker(30) &&
                write_tone_to_speaker(440, 125) && write_silence_to_speaker(30)) {
                write_mixed_cymbal_to_speaker(523, 125);
                }
        } else if (active_tune == 1) {
            if (write_tone_to_speaker(8000, 125) && write_silence_to_speaker(125)) {
                write_tone_to_speaker(8000, 125);
            }
        }

        audio_cleanup:
        write_silence_to_speaker(400);
        speaker_stop();
        speaker_stream_close();
    }
}

// --- Text Sanitization Engine ---

static void format_and_sanitize_text(char *buffer) {
    char *read_ptr = buffer;
    char *write_ptr = buffer;

    while (*read_ptr) {
        if (*read_ptr == '\\' && *(read_ptr + 1) == 'n') {
            *write_ptr++ = '\n';
            read_ptr += 2;
        } else {
            *write_ptr++ = *read_ptr++;
        }
    }

    while (write_ptr > buffer && (*(write_ptr - 1) == '\n' || *(write_ptr - 1) == '\r' || *(write_ptr - 1) == ' ')) {
        write_ptr--;
    }
    *write_ptr = '\0';
}

// --- Font Selection Helper ---

static GFont get_font_for_preference(int32_t font_pref) {
    switch (font_pref) {
        case 0: return fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
        case 1: return fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
        case 2: return fonts_get_system_font(FONT_KEY_BITHAM_30_BLACK);
        case 3: default: return fonts_get_system_font(FONT_KEY_BITHAM_42_LIGHT);
    }
}

// --- Scheduling & Alert Logic ---

static void schedule_next_joke(void) {
    time_t now = time(NULL);
    time_t target = 0;

    if (s_config.mode == 0) { // Specific Time
        struct tm t_spec = *localtime(&now);
        t_spec.tm_sec = 0;
        t_spec.tm_min = s_config.spec_minute;
        t_spec.tm_hour = s_config.spec_hour;
        t_spec.tm_isdst = -1;
        target = mktime(&t_spec);

        if (target <= now) {
            t_spec.tm_mday += 1;
            target = mktime(&t_spec);
        }
    } else { // Random Window
        int32_t win_start = s_config.win_start;
        int32_t win_end = s_config.win_end + 1;

        struct tm t_start = *localtime(&now);
        t_start.tm_sec = 0;
        t_start.tm_min = 0;
        t_start.tm_hour = win_start;
        t_start.tm_isdst = -1;

        struct tm t_end = *localtime(&now);
        t_end.tm_sec = 0;
        t_end.tm_min = 0;
        t_end.tm_hour = win_end;
        t_end.tm_isdst = -1;

        if (win_end <= win_start) {
            struct tm t_now = *localtime(&now);
            if (t_now.tm_hour < win_end) {
                t_start.tm_mday -= 1;
            } else {
                t_end.tm_mday += 1;
            }
        }

        time_t start_time = mktime(&t_start);
        time_t end_time = mktime(&t_end);

        if (now >= end_time) {
            t_start.tm_mday += 1;
            t_start.tm_isdst = -1;
            start_time = mktime(&t_start);

            t_end.tm_mday += 1;
            t_end.tm_isdst = -1;
            end_time = mktime(&t_end);
        }

        if (now > start_time) {
            start_time = now;
        }

        int32_t interval = 3600;
        int32_t window_duration_sec = end_time - start_time;

        if (s_config.jokes_per_hour < 0) {
            int32_t jokes_per_day = -s_config.jokes_per_hour;
            interval = window_duration_sec / jokes_per_day;
        } else {
            int32_t jokes_per_hr = s_config.jokes_per_hour > 0 ? s_config.jokes_per_hour : 1;
            interval = 3600 / jokes_per_hr;
        }

        if (interval < 65) interval = 65;

        int32_t min_gap = interval / 2;
        int32_t random_offset = (runtime_rand() >> 16) % interval;

        if (now < start_time) {
            target = start_time + random_offset;
        } else {
            target = now + min_gap + random_offset;
            if (target > end_time) {
                t_start.tm_mday += 1;
                t_start.tm_isdst = -1;
                time_t tmrw_start = mktime(&t_start);
                target = tmrw_start + random_offset;
            }
        }
    }

    wakeup_cancel_all();

    WakeupId id;
    int retries = 0;
    do {
        id = wakeup_schedule(target, WAKEUP_REASON, false);
        if (id == E_RANGE) {
            target += 60;
        }
        retries++;
    } while (id == E_RANGE && retries < 15);

    if (id >= 0) {
        s_current_wakeup_id = id;
        persist_write_int(PERSIST_KEY_WAKEUP_ID, s_current_wakeup_id);
    }
}

static void ensure_wakeup_scheduled(void) {
    if (s_current_wakeup_id >= 0) {
        time_t timestamp;
        if (wakeup_query(s_current_wakeup_id, &timestamp)) {
            return;
        }
    }
    schedule_next_joke();
}

static void play_alert(void) {
    if (quiet_time_is_active()) return;

    bool do_vibe = (s_config.alert_style == 0 || s_config.alert_style == 2);
    bool do_sound = (s_config.alert_style == 1 || s_config.alert_style == 2);

    if (do_sound && !watch_has_speaker()) {
        do_vibe = true;
        do_sound = false;
    }

    if (do_vibe) {
        uint32_t segments[] = { 200, 100, 200 };
        VibePattern pat = { .durations = segments, .num_segments = ARRAY_LENGTH(segments) };
        vibes_enqueue_custom_pattern(pat);
    }

    if (do_sound) {
        if (s_sound_timer) app_timer_cancel(s_sound_timer);
        s_sound_timer = app_timer_register(150, play_sound_cb, NULL);
    }
}

static void shuffle_jokes(void) {
    if (s_config.total_joke_count == 0) return;

    if (s_joke_order) free(s_joke_order);
    s_joke_order = malloc(s_config.total_joke_count * sizeof(uint16_t));
    if (!s_joke_order) return;

    uint32_t current_shuffle_state = s_shuffle_seed;
    for (uint16_t i = 0; i < s_config.total_joke_count; i++) {
        s_joke_order[i] = i;
    }

    for (uint16_t i = s_config.total_joke_count - 1; i > 0; i--) {
        uint16_t j = (shuffle_rand(&current_shuffle_state) >> 16) % (i + 1);
        uint16_t temp = s_joke_order[i];
        s_joke_order[i] = s_joke_order[j];
        s_joke_order[j] = temp;
    }
}

static void set_display_text(const char *text, bool is_real_joke) {
    s_is_showing_real_joke = is_real_joke;

    if (is_real_joke) {
        s_joke_fetch_failed = false;
    }

    bool is_gabbro = PBL_PLATFORM_SWITCH(PBL_PLATFORM_TYPE_CURRENT, false, false, false, false, false, false, true);
    uint8_t buffer_offset = is_gabbro ? 1 : 0;

    if (text != s_current_joke_buffer) {
        strncpy(s_current_joke_buffer + buffer_offset, text, sizeof(s_current_joke_buffer) - 1 - buffer_offset);
        s_current_joke_buffer[sizeof(s_current_joke_buffer) - 1] = '\0';
        format_and_sanitize_text(s_current_joke_buffer + buffer_offset);
        if (is_gabbro) s_current_joke_buffer[0] = '\n';
    }

    GFont font = get_font_for_preference(s_config.font_size);
    GRect full_bounds = layer_get_bounds(window_get_root_layer(s_main_window));

    int16_t horizontal_margin = PBL_IF_ROUND_ELSE(16, 10);
    int16_t right_margin = horizontal_margin + PBL_IF_ROUND_ELSE(35, 30);
    int16_t text_width = full_bounds.size.w - horizontal_margin - right_margin;

    GSize content_size = graphics_text_layout_get_content_size(
        s_current_joke_buffer, font, GRect(0, 0, text_width, 10000),
                                                               GTextOverflowModeWordWrap, PBL_IF_ROUND_ELSE(GTextAlignmentCenter, GTextAlignmentLeft));

    int16_t top_margin = PBL_IF_ROUND_ELSE(20, 5);
    int16_t bottom_margin = PBL_IF_ROUND_ELSE(40, 40);
    int16_t text_layer_height = content_size.h + 10;

    layer_set_frame(s_joke_layer, GRect(horizontal_margin, top_margin, text_width, text_layer_height));

    int16_t total_scroll_height = top_margin + text_layer_height + bottom_margin;
    if (total_scroll_height < full_bounds.size.h) {
        total_scroll_height = full_bounds.size.h;
    }

    scroll_layer_set_content_size(s_scroll_layer, GSize(full_bounds.size.w, total_scroll_height));
    scroll_layer_set_content_offset(s_scroll_layer, GPointZero, false);

    layer_mark_dirty(s_joke_layer);
}

static void load_builtin_joke(uint16_t joke_id) {
    if (joke_id >= NUM_BUILT_IN_JOKES) {
        set_display_text("Joke ID out of bounds.", false);
        return;
    }

    ResHandle handle = resource_get_handle(RESOURCE_ID_BUILT_IN_JOKES);
    uint32_t offset = s_builtin_joke_offsets[joke_id];

    uint32_t length = 0;
    if (joke_id < NUM_BUILT_IN_JOKES - 1) {
        length = s_builtin_joke_offsets[joke_id + 1] - offset;
    } else {
        length = resource_size(handle) - offset;
    }

    bool is_gabbro = PBL_PLATFORM_SWITCH(PBL_PLATFORM_TYPE_CURRENT, false, false, false, false, false, false, true);
    uint8_t buffer_offset = is_gabbro ? 1 : 0;
    uint32_t max_len = sizeof(s_current_joke_buffer) - 1 - buffer_offset;

    if (length > max_len) length = max_len;

    resource_load_byte_range(handle, offset, (uint8_t*)(s_current_joke_buffer + buffer_offset), length);
    s_current_joke_buffer[buffer_offset + length] = '\0';

    if (length > 0 && s_current_joke_buffer[buffer_offset + length - 1] == '\n') {
        s_current_joke_buffer[buffer_offset + length - 1] = '\0';
    }

    format_and_sanitize_text(s_current_joke_buffer + buffer_offset);
    if (is_gabbro) s_current_joke_buffer[0] = '\n';

    set_display_text(s_current_joke_buffer, true);
}

static void deferred_joke_request_cb(void *context) {
    s_deferred_joke_timer = NULL;
    load_current_joke();
    ensure_wakeup_scheduled();
}

static void load_current_joke(void) {
    if (s_config.total_joke_count == 0) {
        if (!s_is_phone_ready && s_config.custom_joke_mode == 0) {
            s_config.total_joke_count = NUM_BUILT_IN_JOKES;
            shuffle_jokes();
        } else if (!s_is_phone_ready) {
            set_display_text("Connecting to phone...\n\nPlease wait.", false);
            return;
        } else {
            set_display_text("No jokes found.\n\nPlease add some in the Pebble app settings.", false);
            return;
        }
    }

    if (s_current_index >= s_config.total_joke_count) {
        s_current_index = 0;
    }

    if (!s_joke_order) {
        set_display_text("Initialization error:\nJoke order is missing.", false);
        return;
    }

    uint16_t joke_id = s_joke_order[s_current_index];

    bool is_built_in = false;
    if (s_config.custom_joke_mode == 0) {
        is_built_in = true;
    } else if (s_config.custom_joke_mode == 1 && joke_id < NUM_BUILT_IN_JOKES) {
        is_built_in = true;
    }

    if (is_built_in) {
        if (joke_id < NUM_BUILT_IN_JOKES) {
            load_builtin_joke(joke_id);
        } else {
            set_display_text("Joke ID out of bounds.", false);
        }
        return;
    }

    if (!connection_service_peek_pebble_app_connection()) {
        set_display_text("Phone disconnected.\n\nPlease reconnect to load a custom joke.", false);
        return;
    }

    if (s_fetch_retries == 0) {
        set_display_text("Fetching custom joke...\n\nPlease wait.", false);
    }

    DictionaryIterator *iter;
    AppMessageResult outbox_res = app_message_outbox_begin(&iter);
    if (outbox_res == APP_MSG_OK) {
        dict_write_uint32(iter, MESSAGE_KEY_RequestJokeIdx, joke_id);
        if (app_message_outbox_send() == APP_MSG_OK) {
            s_pending_req = REQ_FETCH;
            if (s_fetch_timeout_timer) app_timer_cancel(s_fetch_timeout_timer);
            s_fetch_timeout_timer = app_timer_register(8000, fetch_timeout_cb, NULL);
            return;
        }
    } else if (outbox_res == APP_MSG_BUSY) {
        if (s_deferred_joke_timer) app_timer_cancel(s_deferred_joke_timer);
        s_deferred_joke_timer = app_timer_register(150, deferred_joke_request_cb, NULL);
        return;
    }

    s_joke_fetch_failed = true;
    set_display_text("Failed to request joke.\n\nPress select to retry.", false);
}

static void next_joke(void) {
    if (s_config.total_joke_count == 0) {
        load_current_joke();
        return;
    }

    s_fetch_retries = 0;
    s_current_index++;
    if (s_current_index >= s_config.total_joke_count) {
        s_shuffle_seed = time(NULL);
        s_current_index = 0;
        persist_write_int(PERSIST_KEY_SEED, s_shuffle_seed);
        shuffle_jokes();
    }
    persist_write_int(PERSIST_KEY_INDEX, s_current_index);
    load_current_joke();
}

// --- Scrolling Helper ---

static void adjust_scroll_offset(int16_t delta_y, bool animated) {
    reset_timeout_timer();
    GPoint offset = scroll_layer_get_content_offset(s_scroll_layer);
    GRect full_bounds = layer_get_bounds(window_get_root_layer(s_main_window));
    GSize content_size = scroll_layer_get_content_size(s_scroll_layer);

    int16_t visible_height = full_bounds.size.h;
    int16_t min_y = -(content_size.h - visible_height);
    if (min_y > 0) min_y = 0;

    offset.y += delta_y;
    if (offset.y > 0) offset.y = 0;
    if (offset.y < min_y) offset.y = min_y;

    scroll_layer_set_content_offset(s_scroll_layer, offset, animated);
}

// --- Interaction Handlers ---

static void button_dismiss_handler(ClickRecognizerRef recognizer, void *context) {
    dismiss_app(true);
}

static void up_click_handler(ClickRecognizerRef recognizer, void *context) {
    adjust_scroll_offset(SCROLL_STEP_PX, true);
}

static void down_click_handler(ClickRecognizerRef recognizer, void *context) {
    adjust_scroll_offset(-SCROLL_STEP_PX, true);
}

static void next_joke_handler(ClickRecognizerRef recognizer, void *context) {
    reset_timeout_timer();
    if (s_joke_fetch_failed) {
        s_joke_fetch_failed = false;
        s_fetch_retries = 0;
        load_current_joke();
    } else {
        next_joke();
    }
}

static void trigger_favourite(void) {
    if (!s_is_showing_real_joke) return;

    vibes_short_pulse();

    char *send_ptr = s_current_joke_buffer;
    if (send_ptr[0] == '\n') send_ptr++;

    char temp_favourite[400];
    strncpy(temp_favourite, send_ptr, sizeof(temp_favourite) - 1);
    temp_favourite[sizeof(temp_favourite) - 1] = '\0';

    s_pending_req = REQ_FAVOURITE;
    DictionaryIterator *iter;
    if (app_message_outbox_begin(&iter) == APP_MSG_OK) {
        dict_write_cstring(iter, MESSAGE_KEY_FavouriteJoke, temp_favourite);
        if (app_message_outbox_send() == APP_MSG_OK) {
            s_heart_status = 1;
        } else {
            s_heart_status = 2;
        }
    } else {
        s_heart_status = 2;
    }

    layer_set_hidden(s_heart_layer, false);
    if (s_heart_timer) app_timer_cancel(s_heart_timer);
    s_heart_timer = app_timer_register(2000, heart_timer_cb, NULL);
    layer_mark_dirty(s_heart_layer);
}

static void select_long_click_handler(ClickRecognizerRef recognizer, void *context) {
    trigger_favourite();
}

static void cycle_tune_up_handler(ClickRecognizerRef recognizer, void *context) {
    if (!watch_has_speaker()) return;
    s_config.sound_tune++;
    if (s_config.sound_tune > 8) s_config.sound_tune = 1;
    persist_write_data(PERSIST_KEY_CONFIG, &s_config, sizeof(AppConfig));
    play_alert();
}

static void cycle_tune_down_handler(ClickRecognizerRef recognizer, void *context) {
    if (!watch_has_speaker()) return;
    s_config.sound_tune--;
    if (s_config.sound_tune < 1) s_config.sound_tune = 8;
    persist_write_data(PERSIST_KEY_CONFIG, &s_config, sizeof(AppConfig));
    play_alert();
}

static void click_config_provider(void *context) {
    window_single_click_subscribe(BUTTON_ID_BACK, button_dismiss_handler);
    window_single_click_subscribe(BUTTON_ID_UP, up_click_handler);
    window_single_click_subscribe(BUTTON_ID_SELECT, next_joke_handler);
    window_long_click_subscribe(BUTTON_ID_SELECT, 500, select_long_click_handler, NULL);
    window_single_click_subscribe(BUTTON_ID_DOWN, down_click_handler);

    window_long_click_subscribe(BUTTON_ID_UP, 500, cycle_tune_up_handler, NULL);
    window_long_click_subscribe(BUTTON_ID_DOWN, 500, cycle_tune_down_handler, NULL);
}

static void tap_handler(AccelAxisType axis, int32_t direction) {
    if (s_config.flick_to_dismiss && s_flick_ready) {
        dismiss_app(false);
    }
}

static void touch_handler(const TouchEvent *event, void *context) {
    static int16_t s_last_touch_y = 0;
    reset_timeout_timer();

    if (event->type == TouchEvent_Touchdown) {
        s_last_touch_y = event->y;

        GRect bounds = layer_get_bounds(window_get_root_layer(s_main_window));
        GRect heart_hitbox = GRect(0, bounds.size.h - 40, 40, 40);
        GPoint touch_point = GPoint(event->x, event->y);

        if (grect_contains_point(&heart_hitbox, &touch_point)) {
            trigger_favourite();
            return;
        }

    } else if (event->type == TouchEvent_PositionUpdate) {
        int16_t delta_y = event->y - s_last_touch_y;
        if (delta_y != 0) {
            adjust_scroll_offset(delta_y, false);
            s_last_touch_y = event->y;
        }
    }
}

static void wakeup_handler(WakeupId id, int32_t reason) {
    if (quiet_time_is_active()) {
        schedule_next_joke();
        return;
    }
    reset_timeout_timer();
    reset_flick_delay();

    s_fetch_retries = 0;
    next_joke();
    play_alert();
    schedule_next_joke();
}

// --- AppMessage Communications ---

static int32_t get_int_from_tuple(Tuple *t) {
    if (!t) return 0;
    if (t->type == TUPLE_CSTRING) return atoi(t->value->cstring);
    if (t->type == TUPLE_UINT) return t->value->uint32;
    if (t->type == TUPLE_INT) return t->value->int32;
    return 0;
}

static int32_t clamp_int32(int32_t val, int32_t min, int32_t max) {
    return val < min ? min : (val > max ? max : val);
}

static void outbox_sent_handler(DictionaryIterator *iterator, void *context) {
    if (s_pending_req == REQ_FAVOURITE) {
        s_pending_req = REQ_NONE;
    }
}

static void outbox_failed_handler(DictionaryIterator *iterator, AppMessageResult reason, void *context) {
    if (s_pending_req == REQ_FETCH) {
        if (s_fetch_retries < 3) {
            s_fetch_retries++;
            set_display_text("Failed to fetch joke.\n\nRetrying...", false);
            if (s_deferred_joke_timer) app_timer_cancel(s_deferred_joke_timer);
            s_deferred_joke_timer = app_timer_register(2000, deferred_joke_request_cb, NULL);
        } else {
            s_joke_fetch_failed = true;
            set_display_text("Failed to fetch joke from phone.\n\nCheck Bluetooth connection.", false);
            s_pending_req = REQ_NONE;
            if (s_fetch_timeout_timer) { app_timer_cancel(s_fetch_timeout_timer); s_fetch_timeout_timer = NULL; }
        }
    } else if (s_pending_req == REQ_FAVOURITE) {
        s_heart_status = 2;
        layer_set_hidden(s_heart_layer, false);
        if (s_heart_timer) app_timer_cancel(s_heart_timer);
        s_heart_timer = app_timer_register(2000, heart_timer_cb, NULL);
        layer_mark_dirty(s_heart_layer);
        s_pending_req = REQ_NONE;
    }
}

static void inbox_received_handler(DictionaryIterator *iter, void *context) {
    Tuple *deliver_t = dict_find(iter, MESSAGE_KEY_DeliverJokeText);
    if (deliver_t) {
        if (s_fetch_timeout_timer) {
            app_timer_cancel(s_fetch_timeout_timer);
            s_fetch_timeout_timer = NULL;
        }
        s_pending_req = REQ_NONE;

        bool is_gabbro = PBL_PLATFORM_SWITCH(PBL_PLATFORM_TYPE_CURRENT, false, false, false, false, false, false, true);
        uint8_t buffer_offset = is_gabbro ? 1 : 0;

        size_t max_len = sizeof(s_current_joke_buffer) - 1 - buffer_offset;

        strncpy(s_current_joke_buffer + buffer_offset, deliver_t->value->cstring, max_len);
        s_current_joke_buffer[max_len + buffer_offset] = '\0';

        format_and_sanitize_text(s_current_joke_buffer + buffer_offset);

        if (is_gabbro) {
            s_current_joke_buffer[0] = '\n';
        }

        set_display_text(s_current_joke_buffer, true);
        return;
    }

    bool should_reshuffle = false;
    bool should_update_colors = false;
    bool should_reschedule = false;
    bool should_reload_joke = false;

    Tuple *mode_t = dict_find(iter, MESSAGE_KEY_ScheduleMode);
    if (mode_t) {
        int32_t new_mode = clamp_int32(get_int_from_tuple(mode_t), 0, 1);
        if (s_config.mode != new_mode) {
            s_config.mode = new_mode;
            should_reschedule = true;
        }
    }

    Tuple *custom_mode_t = dict_find(iter, MESSAGE_KEY_CustomJokeMode);
    if (custom_mode_t) {
        int32_t new_c_mode = clamp_int32(get_int_from_tuple(custom_mode_t), 0, 2);
        if (s_config.custom_joke_mode != new_c_mode) {
            s_config.custom_joke_mode = new_c_mode;
            should_reload_joke = true;
        }
    }

    Tuple *spec_hr_t = dict_find(iter, MESSAGE_KEY_SpecificHour);
    if (spec_hr_t) {
        int32_t new_hr = clamp_int32(get_int_from_tuple(spec_hr_t), 0, 23);
        if (s_config.spec_hour != new_hr) {
            s_config.spec_hour = new_hr;
            should_reschedule = true;
        }
    }

    Tuple *spec_min_t = dict_find(iter, MESSAGE_KEY_SpecificMinute);
    if (spec_min_t) {
        int32_t new_min = clamp_int32(get_int_from_tuple(spec_min_t), 0, 59);
        if (s_config.spec_minute != new_min) {
            s_config.spec_minute = new_min;
            should_reschedule = true;
        }
    }

    Tuple *win_st_t = dict_find(iter, MESSAGE_KEY_WindowStartHour);
    if (win_st_t) {
        int32_t new_wsh = clamp_int32(get_int_from_tuple(win_st_t), 0, 23);
        if (s_config.win_start != new_wsh) {
            s_config.win_start = new_wsh;
            should_reschedule = true;
        }
    }

    Tuple *win_end_t = dict_find(iter, MESSAGE_KEY_WindowEndHour);
    if (win_end_t) {
        int32_t new_weh = clamp_int32(get_int_from_tuple(win_end_t), 0, 23);
        if (s_config.win_end != new_weh) {
            s_config.win_end = new_weh;
            should_reschedule = true;
        }
    }

    Tuple *jokes_t = dict_find(iter, MESSAGE_KEY_JokesPerHour);
    if (jokes_t) {
        int32_t new_jph = get_int_from_tuple(jokes_t);
        new_jph = new_jph == 0 ? 1 : new_jph;
        if (s_config.jokes_per_hour != new_jph) {
            s_config.jokes_per_hour = new_jph;
            should_reschedule = true;
        }
    }

    Tuple *timeout_t = dict_find(iter, MESSAGE_KEY_TimeoutSec);
    if (timeout_t) {
        int32_t to = get_int_from_tuple(timeout_t);
        s_config.timeout_sec = (to > 0 && to < 15) ? 15 : to;
        reset_timeout_timer();
    }

    Tuple *alert_t = dict_find(iter, MESSAGE_KEY_AlertStyle);
    if (alert_t) s_config.alert_style = clamp_int32(get_int_from_tuple(alert_t), 0, 3);

    Tuple *override_vol_t = dict_find(iter, MESSAGE_KEY_OverrideVolume);
    if (override_vol_t) s_config.override_volume = get_int_from_tuple(override_vol_t) != 0 ? 1 : 0;

    Tuple *vol_t = dict_find(iter, MESSAGE_KEY_AlertVolume);
    if (vol_t) s_config.alert_volume = clamp_int32(get_int_from_tuple(vol_t), 0, 100);

    Tuple *sound_t = dict_find(iter, MESSAGE_KEY_SoundTune);
    if (sound_t) s_config.sound_tune = clamp_int32(get_int_from_tuple(sound_t), 1, 8);

    Tuple *font_size_t = dict_find(iter, MESSAGE_KEY_FontSize);
    if (font_size_t) s_config.font_size = clamp_int32(get_int_from_tuple(font_size_t), 0, 3);

    Tuple *dark_mode_t = dict_find(iter, MESSAGE_KEY_DarkMode);
    if (dark_mode_t) {
        int32_t new_dark_mode = get_int_from_tuple(dark_mode_t) != 0 ? 1 : 0;
        if (s_config.dark_mode != new_dark_mode) {
            s_config.dark_mode = new_dark_mode;
            should_update_colors = true;
        }
    }

    Tuple *flick_t = dict_find(iter, MESSAGE_KEY_FlickToDismiss);
    if (flick_t) {
        s_config.flick_to_dismiss = get_int_from_tuple(flick_t) != 0 ? 1 : 0;
    }

    Tuple *timeline_t = dict_find(iter, MESSAGE_KEY_EnableTimeline);
    if (timeline_t) {
        s_config.enable_timeline = get_int_from_tuple(timeline_t) != 0 ? 1 : 0;
    }

    Tuple *count_t = dict_find(iter, MESSAGE_KEY_TotalJokeCount);
    if (count_t) {
        s_is_phone_ready = true;
        int32_t new_count = get_int_from_tuple(count_t);
        if (s_config.total_joke_count != new_count) {
            s_config.total_joke_count = new_count;
            should_reshuffle = true;
            should_reload_joke = true;
        }
    }

    persist_write_data(PERSIST_KEY_CONFIG, &s_config, sizeof(AppConfig));

    if (should_update_colors) {
        update_ui_colors();
    }

    if (should_reshuffle) {
        uint16_t old_joke_id = 0;
        if (s_joke_order != NULL && s_config.total_joke_count > 0) {
            old_joke_id = s_joke_order[s_current_index];
        }

        s_current_index = 0;
        persist_write_int(PERSIST_KEY_INDEX, s_current_index);
        shuffle_jokes();

        if (s_joke_order != NULL) {
            for (uint16_t i = 0; i < s_config.total_joke_count; i++) {
                if (s_joke_order[i] == old_joke_id) {
                    s_current_index = i;
                    break;
                }
            }
        }
        persist_write_int(PERSIST_KEY_INDEX, s_current_index);
    }

    if (should_reload_joke) {
        load_current_joke();
    }

    if (should_reschedule) {
        schedule_next_joke();
    } else {
        ensure_wakeup_scheduled();
    }
}

// --- Window Lifecycle ---

static void main_window_load(Window *window) {
    GRect full_bounds = layer_get_bounds(window_get_root_layer(window));

    s_scroll_layer = scroll_layer_create(full_bounds);
    scroll_layer_set_click_config_onto_window(s_scroll_layer, window);

    ScrollLayerCallbacks callbacks = {
        .click_config_provider = click_config_provider
    };
    scroll_layer_set_callbacks(s_scroll_layer, callbacks);

    s_joke_layer = layer_create(full_bounds);
    layer_set_update_proc(s_joke_layer, joke_layer_update_proc);

    scroll_layer_add_child(s_scroll_layer, s_joke_layer);
    layer_add_child(window_get_root_layer(window), scroll_layer_get_layer(s_scroll_layer));

    s_prompt_text_layer = text_layer_create(GRect(full_bounds.size.w - PBL_IF_ROUND_ELSE(35, 30), (full_bounds.size.h / 2) - 10, PBL_IF_ROUND_ELSE(30, 28), 20));
    text_layer_set_text(s_prompt_text_layer, "next");
    text_layer_set_text_alignment(s_prompt_text_layer, GTextAlignmentRight);
    text_layer_set_font(s_prompt_text_layer, fonts_get_system_font(FONT_KEY_GOTHIC_14));
    layer_add_child(window_get_root_layer(window), text_layer_get_layer(s_prompt_text_layer));

    s_up_arrow_layer = layer_create(PBL_IF_ROUND_ELSE(
        GRect(0, 0, full_bounds.size.w, 15),
                                                      GRect(full_bounds.size.w - 20, 0, 20, 20)
    ));
    layer_add_child(window_get_root_layer(window), s_up_arrow_layer);

    s_down_arrow_layer = layer_create(PBL_IF_ROUND_ELSE(
        GRect(0, full_bounds.size.h - 15, full_bounds.size.w, 15),
                                                        GRect(full_bounds.size.w - 20, full_bounds.size.h - 20, 20, 20)
    ));
    layer_add_child(window_get_root_layer(window), s_down_arrow_layer);

    s_heart_layer = layer_create(full_bounds);
    layer_set_update_proc(s_heart_layer, heart_layer_update_proc);
    layer_set_hidden(s_heart_layer, true);
    layer_add_child(window_get_root_layer(window), s_heart_layer);

    if (touch_service_is_enabled()) {
        s_touch_heart_layer = layer_create(GRect(5, full_bounds.size.h - 35, 30, 30));
        layer_set_update_proc(s_touch_heart_layer, touch_heart_layer_update_proc);
        layer_add_child(window_get_root_layer(window), s_touch_heart_layer);
        touch_service_subscribe(touch_handler, NULL);
    }

    s_solid_heart_path = gpath_create(&s_solid_path_info);
    s_hollow_heart_path = gpath_create(&s_hollow_path_info);

    update_ui_colors();

    if (launch_reason() == APP_LAUNCH_WAKEUP) {
        WakeupId id = 0;
        int32_t reason = 0;
        wakeup_get_launch_event(&id, &reason);
        play_alert();
        s_fetch_retries = 0;
        next_joke();
        schedule_next_joke();
    } else {
        load_current_joke();
        ensure_wakeup_scheduled();
    }

    reset_timeout_timer();
    reset_flick_delay();
}

static void main_window_unload(Window *window) {
    if (touch_service_is_enabled()) {
        touch_service_unsubscribe();
    }
    if (s_timeout_timer) {
        app_timer_cancel(s_timeout_timer);
        s_timeout_timer = NULL;
    }
    if (s_flick_delay_timer) {
        app_timer_cancel(s_flick_delay_timer);
        s_flick_delay_timer = NULL;
    }
    if (s_deferred_joke_timer) {
        app_timer_cancel(s_deferred_joke_timer);
        s_deferred_joke_timer = NULL;
    }
    if (s_heart_timer) {
        app_timer_cancel(s_heart_timer);
        s_heart_timer = NULL;
    }
    if (s_sound_timer) {
        app_timer_cancel(s_sound_timer);
        s_sound_timer = NULL;
    }
    if (s_fetch_timeout_timer) {
        app_timer_cancel(s_fetch_timeout_timer);
        s_fetch_timeout_timer = NULL;
    }

    if (s_solid_heart_path) {
        gpath_destroy(s_solid_heart_path);
        s_solid_heart_path = NULL;
    }

    if (s_hollow_heart_path) {
        gpath_destroy(s_hollow_heart_path);
        s_hollow_heart_path = NULL;
    }

    layer_destroy(s_joke_layer);
    text_layer_destroy(s_prompt_text_layer);
    layer_destroy(s_up_arrow_layer);
    layer_destroy(s_down_arrow_layer);
    layer_destroy(s_heart_layer);
    if (s_touch_heart_layer) {
        layer_destroy(s_touch_heart_layer);
    }
    scroll_layer_destroy(s_scroll_layer);
}

// --- App Lifecycle ---

static void init(void) {
    if (persist_exists(PERSIST_KEY_CONFIG)) {
        size_t read_size = persist_get_size(PERSIST_KEY_CONFIG);
        if (read_size <= sizeof(AppConfig)) {
            persist_read_data(PERSIST_KEY_CONFIG, &s_config, read_size);

            // Re-clamp all values loaded from disk to prevent memory corruption states
            s_config.jokes_per_hour = s_config.jokes_per_hour == 0 ? 1 : s_config.jokes_per_hour;
            s_config.mode = clamp_int32(s_config.mode, 0, 1);
            s_config.spec_hour = clamp_int32(s_config.spec_hour, 0, 23);
            s_config.spec_minute = clamp_int32(s_config.spec_minute, 0, 59);
            s_config.win_start = clamp_int32(s_config.win_start, 0, 23);
            s_config.win_end = clamp_int32(s_config.win_end, 0, 23);
            s_config.timeout_sec = (s_config.timeout_sec > 0 && s_config.timeout_sec < 15) ? 15 : s_config.timeout_sec;
            s_config.alert_style = clamp_int32(s_config.alert_style, 0, 3);
            s_config.sound_tune = clamp_int32(s_config.sound_tune, 1, 8);
            s_config.font_size = clamp_int32(s_config.font_size, 0, 3);
            s_config.custom_joke_mode = clamp_int32(s_config.custom_joke_mode, 0, 2);
        }
    }

    time_t now_s;
    uint16_t now_ms = time_ms(&now_s, NULL);
    s_runtime_seed = ((uint32_t)now_s << 16) | now_ms;

    // Discard the first few outputs to initialize the generator with high entropy
    for (int i = 0; i < 5; i++) {
        runtime_rand();
    }

    if (persist_exists(PERSIST_KEY_WAKEUP_ID)) {
        s_current_wakeup_id = persist_read_int(PERSIST_KEY_WAKEUP_ID);
    }

    if (launch_reason() == APP_LAUNCH_WAKEUP && quiet_time_is_active()) {
        schedule_next_joke();
        return;
    }

    if (s_config.total_joke_count == 0 && s_config.custom_joke_mode == 0) {
        s_config.total_joke_count = NUM_BUILT_IN_JOKES;
    }

    if (s_config.total_joke_count > 0) {
        if (persist_exists(PERSIST_KEY_SEED) && persist_exists(PERSIST_KEY_INDEX)) {
            s_shuffle_seed = persist_read_int(PERSIST_KEY_SEED);
            s_current_index = persist_read_int(PERSIST_KEY_INDEX);
        } else {
            s_shuffle_seed = time(NULL);
            s_current_index = 0;
            persist_write_int(PERSIST_KEY_SEED, s_shuffle_seed);
            persist_write_int(PERSIST_KEY_INDEX, s_current_index);
        }
        shuffle_jokes();
    }

    app_message_register_inbox_received(inbox_received_handler);
    app_message_register_outbox_sent(outbox_sent_handler);
    app_message_register_outbox_failed(outbox_failed_handler);

    AppMessageResult msg_res = app_message_open(512, 512);
    if (msg_res != APP_MSG_OK) {
        APP_LOG(APP_LOG_LEVEL_ERROR, "app_message_open failed: %d", msg_res);
    }

    wakeup_service_subscribe(wakeup_handler);
    accel_tap_service_subscribe(tap_handler);

    s_main_window = window_create();
    window_set_window_handlers(s_main_window, (WindowHandlers) {
        .load = main_window_load,
        .unload = main_window_unload
    });

    window_stack_push(s_main_window, true);
}

static void deinit(void) {
    app_message_deregister_callbacks();
    accel_tap_service_unsubscribe();

    if (s_main_window) {
        window_destroy(s_main_window);
    }

    if (s_joke_order) free(s_joke_order);
}

int main(void) {
    init();
    app_event_loop();
    deinit();
}
