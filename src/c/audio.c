#include "audio.h"
#include "common.h"

// --- Polyphonic Chiptune Definitions ---
#define REST 0
#define SNARE 1
#define NOISE_LONG 2
#define NOISE_SHORT 3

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

static const PolyNote s_mario_theme[] = {
    {E5, FS4, NOISE_LONG, MARIO_QUARTER, true},
    {E5, FS4, REST,       MARIO_QUARTER, true},
    {REST, REST, REST,    MARIO_QUARTER, false},
    {E5, FS4, NOISE_LONG, MARIO_QUARTER, true},
    {REST, REST, REST,    MARIO_QUARTER, false},
    {C5, FS4, REST,       MARIO_QUARTER, true},
    {E5, FS4, NOISE_LONG, MARIO_QUARTER, true},
    {REST, REST, REST,    MARIO_QUARTER, false},
    {G5, B4, NOISE_LONG,  MARIO_QUARTER, true},
    {REST, REST, REST,    MARIO_QUARTER, false},
    {REST, REST, REST,    MARIO_QUARTER, false},
    {REST, REST, NOISE_LONG, MARIO_QUARTER, false},
    {G4, G3, REST,        MARIO_QUARTER, true},
    {REST, REST, NOISE_SHORT, MARIO_QUARTER, false},
    {REST, REST, NOISE_SHORT, MARIO_QUARTER, false},
    {REST, REST, NOISE_SHORT, MARIO_QUARTER, false}
};

static const PolyNote s_hat_dance_theme[] = {
    {G5, E5, REST, HAT_FAST_BEAT, false}, {FS5, DS5, REST, HAT_FAST_BEAT, false}, {G5, E5, REST, HAT_FAST_BEAT, true},
    {E5, C5, REST, HAT_FAST_BEAT, false}, {DS5, B4, REST, HAT_FAST_BEAT, false},  {E5, C5, REST, HAT_FAST_BEAT, true},
    {C5, G4, REST, HAT_FAST_BEAT, false}, {B4, G4, REST, HAT_FAST_BEAT, false},   {C5, G4, REST, HAT_FAST_BEAT, true},
    {G4, E4, REST, HAT_FAST_BEAT_X2, true}
};

static const PolyNote s_circus_theme[] = {
    {C6,  C5, REST, CIRCUS_BEAT_250, true}, {B5, G4, REST, CIRCUS_BEAT_250, true},
    {AS5, F5, REST, CIRCUS_BEAT_125, false}, {B5, G4, REST, CIRCUS_BEAT_125, false},
    {AS5, F5, REST, CIRCUS_BEAT_125, false}, {A5, F5, REST, CIRCUS_BEAT_125, false},
    {GS5, C5, REST, CIRCUS_BEAT_250, true}, {G5, G4, REST, CIRCUS_BEAT_250, true},
    {FS5, A4, REST, CIRCUS_BEAT_250, true}, {G5, G4, REST, CIRCUS_BEAT_250, true}
};

static const PolyNote s_fart_theme[] = {
    {60, 55, REST, 60, true},
    {45, 40, REST, 80, true},
    {REST, REST, REST, 15, false},
    {35, 30, REST, 120, true},
    {REST, REST, REST, 20, false},
    {25, 20, REST, 200, true},
    {15, 12, REST, 400, false}
};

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

static AppTimer *s_sound_timer = NULL;
static bool s_audio_failed = false;
static int32_t s_override_tune = 0;
static int16_t s_pcm_buffer[256];

bool watch_has_speaker(void) {
    #ifdef PBL_PLATFORM_EMERY
    return true;
    #else
    return false;
    #endif
}

void audio_cancel_timers(void) {
    if (s_sound_timer) {
        app_timer_cancel(s_sound_timer);
        s_sound_timer = NULL;
    }
    s_override_tune = 0;
}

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
            if (retries > 100) {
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

    uint32_t samples_written = 0;

    while (samples_written < total_samples) {
        uint32_t chunk_samples = total_samples - samples_written;
        if (chunk_samples > ARRAY_LENGTH(s_pcm_buffer)) chunk_samples = ARRAY_LENGTH(s_pcm_buffer);

        for (uint32_t i = 0; i < chunk_samples; i++) {
            s_pcm_buffer[i] = (phase < 0x80000000) ? 8000 : -8000;
            phase += phase_increment;
        }

        if (!safe_speaker_stream_write(s_pcm_buffer, chunk_samples * sizeof(int16_t))) return false;
        samples_written += chunk_samples;
    }
    return true;
}

static bool write_mixed_cymbal_to_speaker(uint16_t freq_hz, uint16_t duration_ms) {
    uint32_t total_samples = (16000 * duration_ms) / 1000;
    uint32_t phase_increment = (freq_hz * (1ULL << 32)) / 16000;
    uint32_t phase = 0;

    uint32_t samples_written = 0;

    while (samples_written < total_samples) {
        uint32_t chunk_samples = total_samples - samples_written;
        if (chunk_samples > ARRAY_LENGTH(s_pcm_buffer)) chunk_samples = ARRAY_LENGTH(s_pcm_buffer);

        for (uint32_t i = 0; i < chunk_samples; i++) {
            int16_t tone = (phase < 0x80000000) ? 5000 : -5000;
            int16_t noise = ((runtime_rand() >> 16) % 10000) - 5000;
            s_pcm_buffer[i] = tone + noise;
            phase += phase_increment;
        }

        if (!safe_speaker_stream_write(s_pcm_buffer, chunk_samples * sizeof(int16_t))) return false;
        samples_written += chunk_samples;
    }
    return true;
}

static bool write_silence_to_speaker(uint16_t duration_ms) {
    uint32_t total_samples = (16000 * duration_ms) / 1000;
    memset(s_pcm_buffer, 0, sizeof(s_pcm_buffer));
    uint32_t samples_written = 0;

    while (samples_written < total_samples) {
        uint32_t chunk_samples = total_samples - samples_written;
        if (chunk_samples > ARRAY_LENGTH(s_pcm_buffer)) chunk_samples = ARRAY_LENGTH(s_pcm_buffer);

        if (!safe_speaker_stream_write(s_pcm_buffer, chunk_samples * sizeof(int16_t))) return false;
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

    uint32_t samples_written = 0;

    int16_t max_amplitude = is_accented ? 5000 : 2000;

    while (samples_written < total_samples) {
        uint32_t chunk_samples = total_samples - samples_written;
        if (chunk_samples > ARRAY_LENGTH(s_pcm_buffer)) {
            chunk_samples = ARRAY_LENGTH(s_pcm_buffer);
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

            s_pcm_buffer[i] = sample1 + sample2 + sample3;
        }

        if (!safe_speaker_stream_write(s_pcm_buffer, chunk_samples * sizeof(int16_t))) return false;
        samples_written += chunk_samples;
    }
    return true;
}

static void play_sound_cb(void *data) {
    s_sound_timer = NULL;
    s_audio_failed = false;

    int32_t active_tune = (s_override_tune >= 1 && s_override_tune <= 7) ? s_override_tune : s_config.sound_tune;
    s_override_tune = 0;

    uint8_t current_volume = s_config.override_volume ? s_config.alert_volume : 100;
    if (current_volume > 100) current_volume = 100;

    if (speaker_stream_open(SpeakerPcmFormat_16kHz_16bit, current_volume)) {
        write_silence_to_speaker(250);
        if (s_audio_failed) goto audio_cleanup;

        if (active_tune == 8) {
            time_t now = time(NULL);

            time_t tune_history[9][2] = {{0}};
            if (persist_exists(PERSIST_KEY_TUNE_HISTORY) &&
                persist_get_size(PERSIST_KEY_TUNE_HISTORY) == (int)sizeof(tune_history)) {
                persist_read_data(PERSIST_KEY_TUNE_HISTORY, tune_history, sizeof(tune_history));
            }

            int32_t next_tune = ((runtime_rand() >> 16) % 7) + 1;
            int attempts = 0;

            while (attempts < 7) {
                time_t second_play = tune_history[next_tune][1];
                if (second_play == 0 || now < second_play || (now - second_play) >= 3600) {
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
        if (!s_audio_failed) {
            write_silence_to_speaker(400);
        }
        speaker_stop();
        speaker_stream_close();
    }
}

void play_tune_preview(int32_t tune) {
    if (!watch_has_speaker() || quiet_time_is_active()) return;

    s_override_tune = clamp_int32(tune, 1, 7);
    if (s_sound_timer) app_timer_cancel(s_sound_timer);
    s_sound_timer = app_timer_register(50, play_sound_cb, NULL);
}

void play_alert(void) {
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
        s_override_tune = 0;
        if (s_sound_timer) app_timer_cancel(s_sound_timer);
        s_sound_timer = app_timer_register(150, play_sound_cb, NULL);
    }
}
