#include "common.h"
#include "audio.h"
#include "comm.h"
#include "holidays.h"
#include "schedule.h"

// --- Global State ---
AppConfig s_config = {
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
    .custom_joke_mode = 0,
    .holiday_mode = 1,
    .holiday_limit = 0,
    .swipe_to_zoom = 0,
    .spec_hour_2 = SCHEDULE_TIME_OFF,
    .spec_minute_2 = 0,
    .spec_hour_3 = SCHEDULE_TIME_OFF,
    .spec_minute_3 = 0,
    .pause_enabled = 0,
    .pause_start = 9,
    .pause_end = 16,
    .pause_days_mask = SCHEDULE_DAYS_WEEKDAYS
};

char s_current_joke_buffer[512];
bool s_is_phone_ready = false;

static Window *s_main_window = NULL;
static ScrollLayer *s_scroll_layer;

static Layer *s_joke_layer;
static TextLayer *s_prompt_text_layer;
static Layer *s_up_arrow_layer;
static Layer *s_down_arrow_layer;
static Layer *s_heart_layer;
static Layer *s_status_heart_layer;

static GPath *s_solid_heart_path = NULL;
static GPath *s_big_hollow_heart_path = NULL;
static GPath *s_hollow_heart_path = NULL;
static GPath *s_small_heart_tri_path = NULL;

static AppTimer *s_timeout_timer = NULL;
static AppTimer *s_flick_delay_timer = NULL;
static AppTimer *s_heart_timer = NULL;

static bool s_flick_ready = false;
static bool s_is_showing_real_joke = false;
static bool s_joke_fetch_failed = false;
static bool s_is_dismissing = false;
static bool s_timeout_paused = false;

static uint8_t s_heart_status = 0;
static int32_t s_preview_tune = 0;
static int32_t s_active_font_size = -1;

static uint16_t s_current_index = 0;
static uint16_t s_shuffled_count = 0;
static uint32_t s_shuffle_seed = 0;

#define FAV_TOTAL_BITS (NUM_BUILT_IN_JOKES + TOTAL_HOLIDAY_JOKES)
#define FAV_MASK_BYTES ((FAV_TOTAL_BITS + 7) / 8)
_Static_assert(FAV_MASK_BYTES <= PERSIST_DATA_MAX_LENGTH, "Favourite mask exceeds persist limit");

static uint8_t s_fav_mask[FAV_MASK_BYTES];

#define JOKE_HISTORY_CAPACITY 16

typedef struct {
    uint8_t holiday_id;
    uint8_t is_custom;
    uint16_t joke_id;
} JokeHistoryEntry;

static JokeHistoryEntry s_history[JOKE_HISTORY_CAPACITY];
static uint8_t s_history_start = 0;
static uint8_t s_history_count = 0;
static uint8_t s_history_pos = 0;
static JokeHistoryEntry s_displayed_entry = { HOLIDAY_NONE, 0, 0 };

#define HOLIDAY_MIX_STATE_VERSION 3
#define HOLIDAY_FLAG_MODE_MASK    0x03
#define HOLIDAY_FLAG_CUR_HOLIDAY  0x04

typedef struct {
    uint8_t version;
    uint8_t mix_step;
    uint8_t period_count;
    uint8_t flags;
    int32_t period_bucket;
} HolidayMixState;

static HolidayMixState s_holiday_mix = {0};
static bool s_holiday_mix_loaded = false;
static HolidayId s_holiday_bank_id = HOLIDAY_NONE;
static HolidayBankState s_holiday_bank_state = {0};
static HolidayId s_displayed_joke_holiday = HOLIDAY_NONE;

static WakeupId s_current_wakeup_id = -1;
uint32_t s_runtime_seed = 0;

// --- Forward Declarations ---
static GFont get_font_for_preference(int32_t font_pref);
static int32_t get_effective_font_size(void);
static bool is_current_joke_favourited(void);

// --- GPath Coordinate Data ---
static const GPathInfo s_solid_path_info = {
    .num_points = 3,
    .points = (GPoint []) {
        {-41, -14},
        {41, -14},
        {0, 36}
    }
};

static const GPathInfo s_big_hollow_path_info = {
    .num_points = 8,
    .points = (GPoint []) {
        {0, 36}, {-40, -4}, {-40, -26}, {-24, -40},
        {0, -22}, {24, -40}, {40, -26}, {40, -4}
    }
};

static const GPathInfo s_hollow_path_info = {
    .num_points = 8,
    .points = (GPoint []) {
        {15, 26}, {4, 15}, {4, 8}, {8, 4},
        {15, 9}, {22, 4}, {26, 8}, {26, 15}
    }
};

static const GPathInfo s_small_tri_path_info = {
    .num_points = 3,
    .points = (GPoint []) {
        {4, 13},
        {26, 13},
        {15, 26}
    }
};

uint32_t runtime_rand(void) {
    s_runtime_seed = s_runtime_seed * 1664525 + 1013904223;
    return s_runtime_seed;
}

// --- Theme Application ---

void update_ui_colors(void) {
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
    if (s_status_heart_layer) layer_mark_dirty(s_status_heart_layer);
}

// --- Favourites Bitmask & Session History ---

static bool fav_mask_get_bit(int32_t bit_idx) {
    if (bit_idx < 0 || bit_idx >= FAV_TOTAL_BITS) return false;
    return (s_fav_mask[bit_idx >> 3] & (uint8_t)(1U << (bit_idx & 7))) != 0;
}

static bool is_current_joke_favourited(void) {
    if (!s_is_showing_real_joke) return false;
    if (s_displayed_entry.holiday_id != HOLIDAY_NONE) {
        int32_t bit = holiday_get_fav_bit_index((HolidayId)s_displayed_entry.holiday_id,
                                                s_displayed_entry.joke_id,
                                                NUM_BUILT_IN_JOKES);
        return fav_mask_get_bit(bit);
    }
    if (s_displayed_entry.is_custom) {
        return true;
    }
    return fav_mask_get_bit((int32_t)s_displayed_entry.joke_id);
}

void ui_update_favourite_mask(const uint8_t *data, size_t len) {
    memset(s_fav_mask, 0, sizeof(s_fav_mask));
    if (data && len > 0) {
        size_t copy_len = len > sizeof(s_fav_mask) ? sizeof(s_fav_mask) : len;
        memcpy(s_fav_mask, data, copy_len);
    }
    persist_write_data(PERSIST_KEY_FAVOURITE_MASK, s_fav_mask, sizeof(s_fav_mask));
    if (s_status_heart_layer) layer_mark_dirty(s_status_heart_layer);
}

bool ui_is_viewing_custom_joke(void) {
    return s_is_showing_real_joke &&
           s_displayed_entry.holiday_id == HOLIDAY_NONE &&
           s_displayed_entry.is_custom != 0;
}

void ui_clear_history(void) {
    s_history_start = 0;
    s_history_count = 0;
    s_history_pos = 0;
}

void ui_prune_custom_history(void) {
    if (s_history_count == 0) return;

    JokeHistoryEntry kept[JOKE_HISTORY_CAPACITY];
    uint8_t new_count = 0;
    uint8_t new_pos = 0;

    for (uint8_t i = 0; i < s_history_count; i++) {
        JokeHistoryEntry e = s_history[(s_history_start + i) % JOKE_HISTORY_CAPACITY];
        if (e.holiday_id == HOLIDAY_NONE && e.is_custom) {
            continue;
        }
        if (i <= s_history_pos) {
            new_pos = new_count;
        }
        kept[new_count++] = e;
    }

    s_history_start = 0;
    s_history_count = new_count;
    s_history_pos = new_count > 0 ? new_pos : 0;
    if (new_count > 0) {
        memcpy(s_history, kept, new_count * sizeof(JokeHistoryEntry));
    }
}

static bool history_entries_equal(const JokeHistoryEntry *a, const JokeHistoryEntry *b) {
    return a->holiday_id == b->holiday_id &&
           a->is_custom == b->is_custom &&
           a->joke_id == b->joke_id;
}

static void history_push(JokeHistoryEntry entry) {
    if (s_history_count > 0) {
        JokeHistoryEntry *cur = &s_history[(s_history_start + s_history_pos) % JOKE_HISTORY_CAPACITY];
        if (history_entries_equal(cur, &entry)) {
            return;
        }
        if (s_history_pos + 1 < s_history_count) {
            s_history_count = (uint8_t)(s_history_pos + 1);
        }
    }

    if (s_history_count < JOKE_HISTORY_CAPACITY) {
        uint8_t slot = (uint8_t)((s_history_start + s_history_count) % JOKE_HISTORY_CAPACITY);
        s_history[slot] = entry;
        s_history_pos = s_history_count;
        s_history_count++;
    } else {
        s_history[s_history_start] = entry;
        s_history_start = (uint8_t)((s_history_start + 1) % JOKE_HISTORY_CAPACITY);
        s_history_pos = JOKE_HISTORY_CAPACITY - 1;
    }
}

// --- Custom Graphics Renderers ---

static void joke_layer_update_proc(Layer *layer, GContext *ctx) {
    GColor fg_color = s_config.dark_mode ? GColorWhite : GColorBlack;
    graphics_context_set_text_color(ctx, fg_color);

    GRect bounds = layer_get_bounds(layer);
    GFont font = get_font_for_preference(get_effective_font_size());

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

    bool draw_solid = (s_heart_status == FAV_STATUS_ADDED || s_heart_status == FAV_STATUS_PROTECTED);

    if (draw_solid) {
        graphics_context_set_fill_color(ctx, fg_color);
        graphics_fill_circle(ctx, GPoint(center.x - 20, center.y - 20), 22);
        graphics_fill_circle(ctx, GPoint(center.x + 20, center.y - 20), 22);

        if (s_solid_heart_path) {
            gpath_move_to(s_solid_heart_path, center);
            gpath_draw_filled(ctx, s_solid_heart_path);
        }
    } else if (s_big_hollow_heart_path) {
        graphics_context_set_stroke_color(ctx, fg_color);
        graphics_context_set_stroke_width(ctx, 4);
        gpath_move_to(s_big_hollow_heart_path, center);
        gpath_draw_outline(ctx, s_big_hollow_heart_path);
    }

    graphics_context_set_text_color(ctx, s_config.dark_mode ? GColorWhite : GColorBlack);
    const char *status_text = "Couldn't Save!";
    if (s_heart_status == FAV_STATUS_ADDED) {
        status_text = "Favorited!";
    } else if (s_heart_status == FAV_STATUS_REMOVED) {
        status_text = "Unfavorited!";
    } else if (s_heart_status == FAV_STATUS_PROTECTED) {
        status_text = "Custom Joke!";
    }
    graphics_draw_text(ctx, status_text, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD),
                       GRect(4, center.y + 42, bounds.size.w - 8, 56),
                       GTextOverflowModeWordWrap, GTextAlignmentCenter, NULL);
}

static void status_heart_layer_update_proc(Layer *layer, GContext *ctx) {
    if (!s_is_showing_real_joke) return;

    GColor heart_color = PBL_IF_COLOR_ELSE(GColorRed, (s_config.dark_mode ? GColorWhite : GColorBlack));

    if (is_current_joke_favourited()) {
        graphics_context_set_fill_color(ctx, heart_color);
        graphics_fill_circle(ctx, GPoint(10, 11), 6);
        graphics_fill_circle(ctx, GPoint(20, 11), 6);
        if (s_small_heart_tri_path) {
            gpath_draw_filled(ctx, s_small_heart_tri_path);
        }
    } else if (s_hollow_heart_path) {
        graphics_context_set_stroke_color(ctx, heart_color);
        graphics_context_set_stroke_width(ctx, 2);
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

    audio_cancel_timers();
    comm_cancel_timers();

    accel_tap_service_unsubscribe();
    window_stack_pop_all(animated);
}

static void dismiss_app_handler(void *context) {
    s_timeout_timer = NULL;
    dismiss_app(false);
}

void reset_timeout_timer(void) {
    if (s_timeout_timer) {
        app_timer_cancel(s_timeout_timer);
        s_timeout_timer = NULL;
    }
    if (!s_timeout_paused && s_config.timeout_sec > 0) {
        s_timeout_timer = app_timer_register((uint32_t)s_config.timeout_sec * 1000, dismiss_app_handler, NULL);
    }
}

void set_timeout_paused(bool paused) {
    s_timeout_paused = paused;
    reset_timeout_timer();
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

// --- Comm-to-UI Integration hooks ---

void ui_set_heart_status(uint8_t status) {
    if (s_is_dismissing || !s_heart_layer) return;
    s_heart_status = status;

    if (status == FAV_STATUS_ADDED || status == FAV_STATUS_PROTECTED) {
        vibes_short_pulse();
    } else {
        vibes_double_pulse();
    }

    layer_set_hidden(s_heart_layer, false);
    if (s_heart_timer) app_timer_cancel(s_heart_timer);
    s_heart_timer = app_timer_register(2000, heart_timer_cb, NULL);
    layer_mark_dirty(s_heart_layer);
    if (s_status_heart_layer) layer_mark_dirty(s_status_heart_layer);
}

void ui_set_joke_fetch_failed(bool failed) {
    s_joke_fetch_failed = failed;
}

static GFont get_font_for_preference(int32_t font_pref) {
    switch (font_pref) {
        case 0: return fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
        case 1: return fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD);
        case 2: return fonts_get_system_font(FONT_KEY_BITHAM_30_BLACK);
        case 3: default: return fonts_get_system_font(FONT_KEY_BITHAM_42_LIGHT);
    }
}

static int32_t get_effective_font_size(void) {
    if (s_config.swipe_to_zoom && s_active_font_size >= 0 && s_active_font_size <= 3) {
        return s_active_font_size;
    }
    return s_config.font_size;
}

void ui_reset_active_font_size(void) {
    s_active_font_size = s_config.font_size;
}

// --- Scheduling & Alert Logic ---

static ScheduleParams build_schedule_params(void) {
    ScheduleParams p = {
        .mode = s_config.mode,
        .spec_hour = s_config.spec_hour,
        .spec_minute = s_config.spec_minute,
        .spec_hour_2 = s_config.spec_hour_2,
        .spec_minute_2 = s_config.spec_minute_2,
        .spec_hour_3 = s_config.spec_hour_3,
        .spec_minute_3 = s_config.spec_minute_3,
        .win_start = s_config.win_start,
        .win_end = s_config.win_end,
        .jokes_per_hour = s_config.jokes_per_hour,
        .pause_enabled = s_config.pause_enabled,
        .pause_start = s_config.pause_start,
        .pause_end = s_config.pause_end,
        .pause_days_mask = s_config.pause_days_mask
    };
    return p;
}

void schedule_next_joke(void) {
    time_t now = time(NULL);
    ScheduleParams params = build_schedule_params();

    wakeup_cancel_all();

    time_t target = schedule_compute_next_wakeup(now, &params, runtime_rand());
    if (target == 0) {
        s_current_wakeup_id = -1;
        persist_write_int(PERSIST_KEY_WAKEUP_ID, -1);
        return;
    }

    if (target <= now) {
        target = now + 65;
    }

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
    } else {
        s_current_wakeup_id = -1;
        persist_write_int(PERSIST_KEY_WAKEUP_ID, -1);
    }
}

void ensure_wakeup_scheduled(void) {
    if (s_config.mode == SCHEDULE_MODE_MANUAL) {
        if (s_current_wakeup_id >= 0) {
            wakeup_cancel_all();
            s_current_wakeup_id = -1;
            persist_write_int(PERSIST_KEY_WAKEUP_ID, -1);
        }
        return;
    }
    if (s_current_wakeup_id >= 0) {
        time_t timestamp;
        if (wakeup_query(s_current_wakeup_id, &timestamp)) {
            return;
        }
    }
    schedule_next_joke();
}

// Zero-RAM bijective permutation of [0 .. count-1] using a 3-round cycle-walking Feistel network.
static uint16_t permuted_joke_id(uint16_t pos, uint16_t count, uint32_t seed) {
    if (count <= 1) return 0;
    if (pos >= count) pos %= count;

    uint8_t half_bits = 1;
    while ((uint32_t)(1U << (half_bits * 2)) < (uint32_t)count) {
        half_bits++;
    }
    uint32_t half_mask = (1U << half_bits) - 1U;
    uint32_t val = pos;

    do {
        uint32_t l = (val >> half_bits) & half_mask;
        uint32_t r = val & half_mask;
        for (uint8_t round = 0; round < 3; round++) {
            uint32_t h = (r * 0x9E3779B1U) ^ (seed + (uint32_t)round * 0x85EBCA6BU);
            h ^= h >> 13;
            h *= 0xC2B2AE35U;
            h ^= h >> 16;
            uint32_t next_r = l ^ (h & half_mask);
            l = r;
            r = next_r;
        }
        val = (l << half_bits) | r;
    } while (val >= count);

    return (uint16_t)val;
}

static void shuffle_jokes(void) {
    s_shuffled_count = (uint16_t)s_config.total_joke_count;
}

void main_reshuffle_jokes(void) {
    uint16_t old_joke_id = 0;
    bool had_old = (s_shuffled_count > 0 && s_current_index < s_shuffled_count);
    if (had_old) {
        old_joke_id = permuted_joke_id(s_current_index, s_shuffled_count, s_shuffle_seed);
    }

    s_current_index = 0;
    shuffle_jokes();

    if (had_old && s_shuffled_count > 0 && old_joke_id < s_shuffled_count) {
        for (uint16_t i = 0; i < s_shuffled_count; i++) {
            if (permuted_joke_id(i, s_shuffled_count, s_shuffle_seed) == old_joke_id) {
                s_current_index = i;
                break;
            }
        }
    }
    persist_write_int(PERSIST_KEY_INDEX, s_current_index);
}

void set_display_text(const char *text, bool is_real_joke) {
    s_is_showing_real_joke = is_real_joke;

    if (is_real_joke) {
        s_joke_fetch_failed = false;
    }

    if (text != s_current_joke_buffer) {
        strncpy(s_current_joke_buffer, text, sizeof(s_current_joke_buffer) - 1);
        s_current_joke_buffer[sizeof(s_current_joke_buffer) - 1] = '\0';
        format_and_sanitize_text(s_current_joke_buffer);
    }

    GFont font = get_font_for_preference(get_effective_font_size());
    GRect full_bounds = layer_get_bounds(window_get_root_layer(s_main_window));

#if defined(PBL_ROUND)
    bool is_gabbro = PBL_PLATFORM_SWITCH(PBL_PLATFORM_TYPE_CURRENT, false, false, false, false, false, false, true);
    int16_t horizontal_margin = is_gabbro ? 38 : 32;
    int16_t text_width = full_bounds.size.w - (horizontal_margin * 2);
    int16_t top_margin = is_gabbro ? 40 : 24;
    int16_t bottom_margin = is_gabbro ? 58 : 54;
#else
    int16_t horizontal_margin = 10;
    int16_t right_margin = horizontal_margin + 30;
    int16_t text_width = full_bounds.size.w - horizontal_margin - right_margin;
    int16_t top_margin = 5;
    int16_t bottom_margin = 44;
#endif

    GSize content_size = graphics_text_layout_get_content_size(
        s_current_joke_buffer, font, GRect(0, 0, text_width, 10000),
        GTextOverflowModeWordWrap, PBL_IF_ROUND_ELSE(GTextAlignmentCenter, GTextAlignmentLeft));

    int16_t text_layer_height = content_size.h + 10;
    int16_t frame_y = top_margin;
    int16_t total_scroll_height = top_margin + text_layer_height + bottom_margin;

#if defined(PBL_ROUND)
    int16_t usable_height = full_bounds.size.h - top_margin - bottom_margin;
    if (content_size.h <= usable_height) {
        frame_y = top_margin + (usable_height - content_size.h) / 2;
        total_scroll_height = full_bounds.size.h;
    }
#endif

    layer_set_frame(s_joke_layer, GRect(horizontal_margin, frame_y, text_width, text_layer_height));

    if (total_scroll_height < full_bounds.size.h) {
        total_scroll_height = full_bounds.size.h;
    }

    scroll_layer_set_content_size(s_scroll_layer, GSize(full_bounds.size.w, total_scroll_height));
    scroll_layer_set_content_offset(s_scroll_layer, GPointZero, false);

    layer_mark_dirty(s_joke_layer);
    if (s_status_heart_layer) layer_mark_dirty(s_status_heart_layer);
}

void relayout_display_text(void) {
    if (!s_main_window || !s_joke_layer || !s_scroll_layer) return;
    set_display_text(s_current_joke_buffer, s_is_showing_real_joke);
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

static void ensure_holiday_mix_loaded(void) {
    if (s_holiday_mix_loaded) return;
    s_holiday_mix_loaded = true;
    s_holiday_mix.version = HOLIDAY_MIX_STATE_VERSION;
    s_holiday_mix.mix_step = 0;
    s_holiday_mix.period_count = 0;
    s_holiday_mix.flags = HOLIDAY_FLAG_CUR_HOLIDAY;
    s_holiday_mix.period_bucket = 0;

    if (persist_exists(PERSIST_KEY_HOLIDAY_STATE) &&
        persist_get_size(PERSIST_KEY_HOLIDAY_STATE) == (int)sizeof(HolidayMixState)) {
        HolidayMixState saved = {0};
        persist_read_data(PERSIST_KEY_HOLIDAY_STATE, &saved, sizeof(HolidayMixState));
        if (saved.version == HOLIDAY_MIX_STATE_VERSION) {
            s_holiday_mix = saved;
            s_holiday_mix.mix_step %= 3;
        }
    }
}

static void save_holiday_mix(void) {
    s_holiday_mix.version = HOLIDAY_MIX_STATE_VERSION;
    persist_write_data(PERSIST_KEY_HOLIDAY_STATE, &s_holiday_mix, sizeof(HolidayMixState));
}

static void sync_holiday_limit_period(void) {
    ensure_holiday_mix_loaded();
    uint8_t mode = (s_config.holiday_limit < 0) ? 2 : (s_config.holiday_limit > 0 ? 1 : 0);
    if (mode == 0) {
        if ((s_holiday_mix.flags & HOLIDAY_FLAG_MODE_MASK) != 0 || s_holiday_mix.period_count != 0) {
            s_holiday_mix.flags &= (uint8_t)~HOLIDAY_FLAG_MODE_MASK;
            s_holiday_mix.period_count = 0;
            s_holiday_mix.period_bucket = 0;
            save_holiday_mix();
        }
        return;
    }

    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    if (!t) return;

    int32_t day_key = (t->tm_year + 1900) * 10000 + (t->tm_mon + 1) * 100 + t->tm_mday;
    int32_t bucket = (mode == 2) ? day_key : (day_key * 24 + t->tm_hour);

    if ((s_holiday_mix.flags & HOLIDAY_FLAG_MODE_MASK) != mode || s_holiday_mix.period_bucket != bucket) {
        s_holiday_mix.flags = (uint8_t)((s_holiday_mix.flags & ~HOLIDAY_FLAG_MODE_MASK) | mode);
        s_holiday_mix.period_bucket = bucket;
        s_holiday_mix.period_count = 0;
        save_holiday_mix();
    }
}

static bool is_holiday_limit_reached(void) {
    if (s_config.holiday_limit == 0) return false;
    sync_holiday_limit_period();
    uint8_t max_count = (uint8_t)(s_config.holiday_limit < 0 ? -s_config.holiday_limit : s_config.holiday_limit);
    return s_holiday_mix.period_count >= max_count;
}

static void record_holiday_joke_served(void) {
    if (s_config.holiday_limit == 0) return;
    sync_holiday_limit_period();
    if (s_holiday_mix.period_count < 255) {
        s_holiday_mix.period_count++;
    }
    save_holiday_mix();
}

static bool is_single_joke_schedule(void) {
    if (s_config.mode == SCHEDULE_MODE_SPECIFIC) {
        ScheduleParams params = build_schedule_params();
        return schedule_count_specific_times(&params) <= 1;
    }
    if (s_config.mode == SCHEDULE_MODE_MANUAL) {
        return false;
    }
    return (s_config.jokes_per_hour == -1);
}

static HolidayId get_effective_holiday(void) {
    if (!s_config.holiday_mode || s_config.custom_joke_mode == 2) {
        return HOLIDAY_NONE;
    }
    HolidayId active = holiday_get_active_today();
    if (active != HOLIDAY_NONE && holiday_get_joke_count(active) > 0) {
        return active;
    }
    return HOLIDAY_NONE;
}

static uint32_t holiday_bank_persist_key(HolidayId active) {
    return PERSIST_KEY_HOLIDAY_BANK_BASE + (uint32_t)active;
}

static bool ensure_holiday_bank_loaded(HolidayId active) {
    if (active <= HOLIDAY_NONE || active >= HOLIDAY_COUNT) return false;
    if (s_holiday_bank_id == active) return true;

    holiday_bank_state_init(&s_holiday_bank_state);
    uint32_t key = holiday_bank_persist_key(active);
    if (persist_exists(key) &&
        persist_get_size(key) == (int)sizeof(HolidayBankState)) {
        HolidayBankState saved = {0};
        persist_read_data(key, &saved, sizeof(HolidayBankState));
        if (saved.version == HOLIDAY_BANK_STATE_VERSION) {
            s_holiday_bank_state = saved;
        }
    }

    s_holiday_bank_id = active;
    return true;
}

static void save_holiday_bank(HolidayId active) {
    if (active <= HOLIDAY_NONE || active >= HOLIDAY_COUNT) return;
    persist_write_data(holiday_bank_persist_key(active), &s_holiday_bank_state, sizeof(HolidayBankState));
}

static void load_holiday_joke_to_display(HolidayId active, uint16_t holiday_idx, bool record_history) {
    bool is_gabbro = PBL_PLATFORM_SWITCH(PBL_PLATFORM_TYPE_CURRENT, false, false, false, false, false, false, true);
    uint8_t buffer_offset = is_gabbro ? 1 : 0;
    size_t max_len = sizeof(s_current_joke_buffer) - 1 - buffer_offset;

    if (!holiday_load_joke(active, holiday_idx, s_current_joke_buffer + buffer_offset, max_len)) {
        s_displayed_joke_holiday = HOLIDAY_NONE;
        s_displayed_entry = (JokeHistoryEntry){ HOLIDAY_NONE, 0, 0 };
        set_display_text("Holiday joke could not be loaded.", false);
        return;
    }

    format_and_sanitize_text(s_current_joke_buffer + buffer_offset);
    if (is_gabbro) s_current_joke_buffer[0] = '\n';

    s_displayed_joke_holiday = active;
    s_displayed_entry = (JokeHistoryEntry){ (uint8_t)active, 0, holiday_idx };
    if (record_history) {
        history_push(s_displayed_entry);
    }
    set_display_text(s_current_joke_buffer, true);
}

static void load_history_entry(const JokeHistoryEntry *entry) {
    if (!entry) return;
    if (entry->holiday_id != HOLIDAY_NONE) {
        load_holiday_joke_to_display((HolidayId)entry->holiday_id, entry->joke_id, false);
        return;
    }

    s_displayed_joke_holiday = HOLIDAY_NONE;
    s_displayed_entry = *entry;

    if (!entry->is_custom) {
        if (entry->joke_id < NUM_BUILT_IN_JOKES) {
            load_builtin_joke(entry->joke_id);
        } else {
            set_display_text("Joke ID out of bounds.", false);
        }
        return;
    }

    if (!connection_service_peek_pebble_app_connection()) {
        set_display_text("Phone disconnected.\n\nPlease reconnect to load a custom joke.", false);
        return;
    }

    comm_request_joke(entry->joke_id);
}

static void load_regular_current_joke(void) {
    s_displayed_joke_holiday = HOLIDAY_NONE;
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

    uint16_t joke_id = permuted_joke_id(s_current_index, (uint16_t)s_config.total_joke_count, s_shuffle_seed);

    bool is_built_in = false;
    if (s_config.custom_joke_mode == 0) {
        is_built_in = true;
    } else if (s_config.custom_joke_mode == 1 && joke_id < NUM_BUILT_IN_JOKES) {
        is_built_in = true;
    }

    s_displayed_entry = (JokeHistoryEntry){ HOLIDAY_NONE, is_built_in ? 0 : 1, joke_id };
    history_push(s_displayed_entry);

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

    comm_request_joke(joke_id);
}

void load_current_joke(void) {
    HolidayId active_holiday = get_effective_holiday();
    if (active_holiday != HOLIDAY_NONE && ensure_holiday_bank_loaded(active_holiday)) {
        ensure_holiday_mix_loaded();
        sync_holiday_limit_period();

        bool cur_is_holiday = (s_holiday_mix.flags & HOLIDAY_FLAG_CUR_HOLIDAY) != 0;
        if (cur_is_holiday) {
            uint16_t h_count = holiday_get_joke_count(active_holiday);
            bool changed = false;
            uint16_t joke_idx = holiday_bank_ensure_current(&s_holiday_bank_state, h_count, runtime_rand(), &changed);
            if (changed) {
                save_holiday_bank(active_holiday);
            }
            if (s_config.holiday_limit != 0 && s_holiday_mix.period_count == 0) {
                record_holiday_joke_served();
            }
            load_holiday_joke_to_display(active_holiday, joke_idx, true);
            return;
        }
    }

    load_regular_current_joke();
}

static void advance_regular_deck(void) {
    if (s_config.total_joke_count == 0) return;
    s_current_index++;
    if (s_current_index >= s_config.total_joke_count) {
        s_shuffle_seed = time(NULL);
        s_current_index = 0;
        persist_write_int(PERSIST_KEY_SEED, s_shuffle_seed);
        shuffle_jokes();
    }
    persist_write_int(PERSIST_KEY_INDEX, s_current_index);
}

static void next_joke(void) {
    HolidayId active_holiday = get_effective_holiday();
    if (active_holiday != HOLIDAY_NONE && ensure_holiday_bank_loaded(active_holiday)) {
        comm_reset_fetch_retries();
        ensure_holiday_mix_loaded();

        bool mix_allows_holiday = true;
        if (!is_single_joke_schedule()) {
            s_holiday_mix.mix_step = (uint8_t)((s_holiday_mix.mix_step + 1) % 3);
            mix_allows_holiday = (s_holiday_mix.mix_step % 3) != 2;
        }

        if (mix_allows_holiday && !is_holiday_limit_reached()) {
            uint16_t h_count = holiday_get_joke_count(active_holiday);
            uint16_t joke_idx = holiday_bank_draw_next(&s_holiday_bank_state, h_count, runtime_rand());
            save_holiday_bank(active_holiday);
            s_holiday_mix.flags |= HOLIDAY_FLAG_CUR_HOLIDAY;
            if (s_config.holiday_limit != 0) {
                record_holiday_joke_served();
            } else {
                save_holiday_mix();
            }
            load_holiday_joke_to_display(active_holiday, joke_idx, true);
            return;
        }

        s_holiday_mix.flags &= (uint8_t)~HOLIDAY_FLAG_CUR_HOLIDAY;
        save_holiday_mix();
        advance_regular_deck();
        load_regular_current_joke();
        return;
    }

    if (s_config.total_joke_count == 0) {
        load_regular_current_joke();
        return;
    }

    comm_reset_fetch_retries();
    advance_regular_deck();
    load_regular_current_joke();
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
        comm_reset_fetch_retries();
        if (s_history_count > 0) {
            load_history_entry(&s_history[(s_history_start + s_history_pos) % JOKE_HISTORY_CAPACITY]);
        } else {
            load_current_joke();
        }
    } else if (s_history_count > 0 && s_history_pos + 1 < s_history_count) {
        s_history_pos++;
        comm_reset_fetch_retries();
        load_history_entry(&s_history[(s_history_start + s_history_pos) % JOKE_HISTORY_CAPACITY]);
    } else {
        next_joke();
    }
}

static void prev_joke_handler(ClickRecognizerRef recognizer, void *context) {
    reset_timeout_timer();
    if (s_history_count == 0 || s_history_pos == 0) {
        return;
    }
    s_history_pos--;
    vibes_short_pulse();
    s_joke_fetch_failed = false;
    comm_reset_fetch_retries();
    load_history_entry(&s_history[(s_history_start + s_history_pos) % JOKE_HISTORY_CAPACITY]);
}

static void trigger_favourite(void) {
    reset_timeout_timer();
    if (!s_is_showing_real_joke) return;

    const char *send_ptr = s_current_joke_buffer;
    if (send_ptr[0] == '\n') send_ptr++;

    comm_send_favourite(send_ptr);
}

static void select_long_click_handler(ClickRecognizerRef recognizer, void *context) {
    trigger_favourite();
}

static uint8_t build_preview_tune_list(int32_t *out_list, uint8_t max_len) {
    uint8_t count = 0;
    for (int32_t t = SOUND_TUNE_MIN; t < SOUND_TUNE_RANDOM && count < max_len; t++) {
        out_list[count++] = t;
    }
    for (int32_t t = SOUND_TUNE_HOLIDAY_START; t <= SOUND_TUNE_MAX && count < max_len; t++) {
        out_list[count++] = t;
    }
    return count;
}

static void cycle_tune_preview(int8_t delta) {
    if (!watch_has_speaker()) return;
    reset_timeout_timer();

    int32_t tunes[SOUND_TUNE_MAX];
    uint8_t count = build_preview_tune_list(tunes, ARRAY_LENGTH(tunes));
    if (count == 0) return;

    int32_t current = s_preview_tune;
    if (current == 0 && s_config.sound_tune != SOUND_TUNE_RANDOM) {
        current = s_config.sound_tune;
    }

    int16_t idx = -1;
    for (uint8_t i = 0; i < count; i++) {
        if (tunes[i] == current) {
            idx = (int16_t)i;
            break;
        }
    }

    if (idx < 0) {
        idx = (delta > 0) ? 0 : (int16_t)(count - 1);
    } else {
        idx = (int16_t)((idx + delta + count) % count);
    }

    s_preview_tune = tunes[idx];
    play_tune_preview(s_preview_tune);
}

static void cycle_tune_down_handler(ClickRecognizerRef recognizer, void *context) {
    cycle_tune_preview(1);
}

static void click_config_provider(void *context) {
    window_single_click_subscribe(BUTTON_ID_BACK, button_dismiss_handler);
    window_single_click_subscribe(BUTTON_ID_UP, up_click_handler);
    window_single_click_subscribe(BUTTON_ID_SELECT, next_joke_handler);
    window_long_click_subscribe(BUTTON_ID_SELECT, 500, select_long_click_handler, NULL);
    window_single_click_subscribe(BUTTON_ID_DOWN, down_click_handler);

    window_long_click_subscribe(BUTTON_ID_UP, 500, prev_joke_handler, NULL);
    window_long_click_subscribe(BUTTON_ID_DOWN, 500, cycle_tune_down_handler, NULL);
}

static void tap_handler(AccelAxisType axis, int32_t direction) {
    if (s_config.flick_to_dismiss && s_flick_ready && !s_timeout_paused) {
        dismiss_app(false);
    }
}

static void touch_handler(const TouchEvent *event, void *context) {
    typedef enum {
        TOUCH_AXIS_NONE = 0,
        TOUCH_AXIS_VERTICAL,
        TOUCH_AXIS_HORIZONTAL,
        TOUCH_AXIS_HEART
    } TouchAxis;

    static int16_t s_touch_start_x = 0;
    static int16_t s_touch_start_y = 0;
    static int16_t s_last_touch_y = 0;
    static TouchAxis s_touch_axis = TOUCH_AXIS_NONE;
    static bool s_touch_swipe_fired = false;

    if (event->non_navigational) return;
    reset_timeout_timer();

    if (event->type == TouchEvent_Touchdown) {
        s_touch_start_x = event->x;
        s_touch_start_y = event->y;
        s_last_touch_y = event->y;
        s_touch_axis = TOUCH_AXIS_NONE;
        s_touch_swipe_fired = false;

        if (!s_is_showing_real_joke || (s_heart_layer && !layer_get_hidden(s_heart_layer))) {
            return;
        }

        GRect bounds = layer_get_bounds(window_get_root_layer(s_main_window));
        int16_t heart_x = (bounds.size.w - 30) / 2;
        int16_t heart_y = PBL_IF_ROUND_ELSE(bounds.size.h - 44, bounds.size.h - 32);
        GRect heart_hitbox = GRect(heart_x - 13, heart_y - 9, 56, 48);
        GPoint touch_point = GPoint(event->x, event->y);

        if (grect_contains_point(&heart_hitbox, &touch_point)) {
            s_touch_axis = TOUCH_AXIS_HEART;
            trigger_favourite();
            return;
        }

    } else if (event->type == TouchEvent_PositionUpdate) {
        if (s_touch_axis == TOUCH_AXIS_HEART || s_touch_swipe_fired) {
            return;
        }

        int16_t total_dx = event->x - s_touch_start_x;
        int16_t total_dy = event->y - s_touch_start_y;
        int16_t abs_dx = total_dx < 0 ? -total_dx : total_dx;
        int16_t abs_dy = total_dy < 0 ? -total_dy : total_dy;

        if (s_touch_axis == TOUCH_AXIS_NONE) {
            if (s_config.swipe_to_zoom && abs_dx >= 12 && abs_dx > abs_dy * 2) {
                s_touch_axis = TOUCH_AXIS_HORIZONTAL;
            } else if (!s_config.swipe_to_zoom || abs_dy >= 10) {
                s_touch_axis = TOUCH_AXIS_VERTICAL;
            }
        }

        if (s_touch_axis == TOUCH_AXIS_HORIZONTAL) {
            if (abs_dx >= 45) {
                int32_t cur_size = get_effective_font_size();
                int32_t new_size = clamp_int32(cur_size + (total_dx > 0 ? 1 : -1), 0, 3);
                s_touch_swipe_fired = true;
                if (new_size != cur_size) {
                    s_active_font_size = new_size;
                    relayout_display_text();
                }
            }
        } else if (s_touch_axis == TOUCH_AXIS_VERTICAL) {
            int16_t delta_y = event->y - s_last_touch_y;
            if (delta_y != 0) {
                adjust_scroll_offset(delta_y, false);
                s_last_touch_y = event->y;
            }
        }
    } else if (event->type == TouchEvent_Liftoff) {
        s_touch_axis = TOUCH_AXIS_NONE;
        s_touch_swipe_fired = false;
    }
}

static void wakeup_handler(WakeupId id, int32_t reason) {
    if (quiet_time_is_active()) {
        schedule_next_joke();
        return;
    }
    reset_timeout_timer();
    reset_flick_delay();

    comm_reset_fetch_retries();
    next_joke();
    play_alert(s_displayed_joke_holiday, get_effective_holiday());
    schedule_next_joke();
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

    s_prompt_text_layer = text_layer_create(GRect(full_bounds.size.w - PBL_IF_ROUND_ELSE(30, 30), (full_bounds.size.h / 2) - 10, PBL_IF_ROUND_ELSE(26, 28), 20));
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

    int16_t heart_x = (full_bounds.size.w - 30) / 2;
    int16_t heart_y = PBL_IF_ROUND_ELSE(full_bounds.size.h - 44, full_bounds.size.h - 32);
    s_status_heart_layer = layer_create(GRect(heart_x, heart_y, 30, 30));
    layer_set_update_proc(s_status_heart_layer, status_heart_layer_update_proc);
    layer_add_child(window_get_root_layer(window), s_status_heart_layer);

    if (touch_service_is_enabled()) {
        touch_service_subscribe(touch_handler, NULL);
    }

    s_heart_layer = layer_create(full_bounds);
    layer_set_update_proc(s_heart_layer, heart_layer_update_proc);
    layer_set_hidden(s_heart_layer, true);
    layer_add_child(window_get_root_layer(window), s_heart_layer);

    s_solid_heart_path = gpath_create(&s_solid_path_info);
    s_big_hollow_heart_path = gpath_create(&s_big_hollow_path_info);
    s_hollow_heart_path = gpath_create(&s_hollow_path_info);
    s_small_heart_tri_path = gpath_create(&s_small_tri_path_info);

    update_ui_colors();

    if (launch_reason() == APP_LAUNCH_WAKEUP) {
        WakeupId id = 0;
        int32_t reason = 0;
        wakeup_get_launch_event(&id, &reason);
        comm_reset_fetch_retries();
        next_joke();
        play_alert(s_displayed_joke_holiday, get_effective_holiday());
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
    if (s_heart_timer) {
        app_timer_cancel(s_heart_timer);
        s_heart_timer = NULL;
    }

    audio_cancel_timers();
    comm_cancel_timers();

    if (s_solid_heart_path) {
        gpath_destroy(s_solid_heart_path);
        s_solid_heart_path = NULL;
    }

    if (s_big_hollow_heart_path) {
        gpath_destroy(s_big_hollow_heart_path);
        s_big_hollow_heart_path = NULL;
    }

    if (s_hollow_heart_path) {
        gpath_destroy(s_hollow_heart_path);
        s_hollow_heart_path = NULL;
    }

    if (s_small_heart_tri_path) {
        gpath_destroy(s_small_heart_tri_path);
        s_small_heart_tri_path = NULL;
    }

    layer_destroy(s_joke_layer);
    text_layer_destroy(s_prompt_text_layer);
    layer_destroy(s_up_arrow_layer);
    layer_destroy(s_down_arrow_layer);
    if (s_status_heart_layer) {
        layer_destroy(s_status_heart_layer);
        s_status_heart_layer = NULL;
    }
    layer_destroy(s_heart_layer);
    scroll_layer_destroy(s_scroll_layer);
}

// --- App Lifecycle ---

static bool init(void) {
    if (persist_exists(PERSIST_KEY_CONFIG)) {
        int read_size = persist_get_size(PERSIST_KEY_CONFIG);
        if (read_size > 0 && (size_t)read_size <= sizeof(AppConfig)) {
            persist_read_data(PERSIST_KEY_CONFIG, &s_config, (size_t)read_size);

            s_config.jokes_per_hour = s_config.jokes_per_hour == 0 ? 1 : s_config.jokes_per_hour;
            s_config.mode = clamp_int32(s_config.mode, 0, 2);
            s_config.spec_hour = clamp_int32(s_config.spec_hour, 0, 23);
            s_config.spec_minute = clamp_int32(s_config.spec_minute, 0, 59);
            s_config.win_start = clamp_int32(s_config.win_start, 0, 23);
            s_config.win_end = clamp_int32(s_config.win_end, 0, 23);
            s_config.timeout_sec = sanitize_timeout_sec(s_config.timeout_sec);
            s_config.override_volume = s_config.override_volume != 0 ? 1 : 0;
            s_config.alert_volume = clamp_int32(s_config.alert_volume, 0, 100);
            s_config.alert_style = clamp_int32(s_config.alert_style, 0, 3);
            s_config.sound_tune = clamp_int32(s_config.sound_tune, SOUND_TUNE_MIN, SOUND_TUNE_MAX);
            s_config.font_size = clamp_int32(s_config.font_size, 0, 3);
            s_config.total_joke_count = clamp_int32(s_config.total_joke_count, 0, 4096);
            s_config.dark_mode = s_config.dark_mode != 0 ? 1 : 0;
            s_config.flick_to_dismiss = s_config.flick_to_dismiss != 0 ? 1 : 0;
            s_config.enable_timeline = s_config.enable_timeline != 0 ? 1 : 0;
            s_config.custom_joke_mode = clamp_int32(s_config.custom_joke_mode, 0, 2);
            s_config.holiday_mode = s_config.holiday_mode != 0 ? 1 : 0;
            s_config.holiday_limit = sanitize_holiday_limit(s_config.holiday_limit);
            s_config.swipe_to_zoom = s_config.swipe_to_zoom != 0 ? 1 : 0;
            s_config.spec_hour_2 = clamp_int32(s_config.spec_hour_2, SCHEDULE_TIME_OFF, 23);
            s_config.spec_minute_2 = clamp_int32(s_config.spec_minute_2, 0, 59);
            s_config.spec_hour_3 = clamp_int32(s_config.spec_hour_3, SCHEDULE_TIME_OFF, 23);
            s_config.spec_minute_3 = clamp_int32(s_config.spec_minute_3, 0, 59);
            s_config.pause_enabled = s_config.pause_enabled != 0 ? 1 : 0;
            s_config.pause_start = clamp_int32(s_config.pause_start, 0, 23);
            s_config.pause_end = clamp_int32(s_config.pause_end, 0, 23);
            s_config.pause_days_mask = s_config.pause_days_mask & SCHEDULE_DAYS_ALL;
        }
    }
    s_active_font_size = s_config.font_size;

    memset(s_fav_mask, 0, sizeof(s_fav_mask));
    if (persist_exists(PERSIST_KEY_FAVOURITE_MASK)) {
        int mask_size = persist_get_size(PERSIST_KEY_FAVOURITE_MASK);
        if (mask_size == (int)sizeof(s_fav_mask)) {
            persist_read_data(PERSIST_KEY_FAVOURITE_MASK, s_fav_mask, sizeof(s_fav_mask));
        }
    }

    time_t now_s;
    uint16_t now_ms = time_ms(&now_s, NULL);
    s_runtime_seed = ((uint32_t)now_s << 16) | now_ms;

    for (int i = 0; i < 5; i++) {
        runtime_rand();
    }

    if (persist_exists(PERSIST_KEY_WAKEUP_ID)) {
        s_current_wakeup_id = persist_read_int(PERSIST_KEY_WAKEUP_ID);
    }

    if (launch_reason() == APP_LAUNCH_WAKEUP && (quiet_time_is_active() || s_config.mode == SCHEDULE_MODE_MANUAL)) {
        WakeupId id = 0;
        int32_t reason = 0;
        wakeup_get_launch_event(&id, &reason);
        schedule_next_joke();
        return false;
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

    comm_init();

    wakeup_service_subscribe(wakeup_handler);
    accel_tap_service_subscribe(tap_handler);

    s_main_window = window_create();
    window_set_window_handlers(s_main_window, (WindowHandlers) {
        .load = main_window_load,
        .unload = main_window_unload
    });

    window_stack_push(s_main_window, true);
    return true;
}

static void deinit(void) {
    comm_deinit();
    accel_tap_service_unsubscribe();

    if (s_main_window) {
        window_destroy(s_main_window);
    }
}

int main(void) {
    if (init()) {
        app_event_loop();
        deinit();
    }
}
