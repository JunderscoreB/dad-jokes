#include "common.h"
#include "audio.h"
#include "comm.h"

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
    .custom_joke_mode = 0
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
static Layer *s_touch_heart_layer;

static GPath *s_solid_heart_path = NULL;
static GPath *s_hollow_heart_path = NULL;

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

static uint16_t *s_joke_order = NULL;
static uint16_t s_current_index = 0;
static uint32_t s_shuffle_seed = 0;
static WakeupId s_current_wakeup_id = -1;
uint32_t s_runtime_seed = 0;

// --- Forward Declarations ---
static GFont get_font_for_preference(int32_t font_pref);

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

uint32_t runtime_rand(void) {
    s_runtime_seed = s_runtime_seed * 1664525 + 1013904223;
    return s_runtime_seed;
}

static uint32_t shuffle_rand(uint32_t *state) {
    *state = *state * 1664525 + 1013904223;
    return *state;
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
    layer_set_hidden(s_heart_layer, false);
    if (s_heart_timer) app_timer_cancel(s_heart_timer);
    s_heart_timer = app_timer_register(2000, heart_timer_cb, NULL);
    layer_mark_dirty(s_heart_layer);
}

void ui_set_joke_fetch_failed(bool failed) {
    s_joke_fetch_failed = failed;
}

static GFont get_font_for_preference(int32_t font_pref) {
    switch (font_pref) {
        case 0: return fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
        case 1: return fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD);
        case 2: return fonts_get_system_font(FONT_KEY_BITHAM_30_BLACK);
        case 3: default: return fonts_get_system_font(FONT_KEY_BITHAM_42_LIGHT);
    }
}

// --- Scheduling & Alert Logic ---

void schedule_next_joke(void) {
    time_t now = time(NULL);
    time_t target = 0;

    if (s_config.mode == 0) {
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
    } else {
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

        int32_t window_duration_sec = (int32_t)(end_time - start_time);
        if (window_duration_sec < 65) window_duration_sec = 65;

        if (now > start_time) {
            start_time = now;
        }

        int32_t interval = 3600;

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

    if (target <= now) {
        target = now + 65;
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
    } else {
        s_current_wakeup_id = -1;
        persist_write_int(PERSIST_KEY_WAKEUP_ID, -1);
    }
}

void ensure_wakeup_scheduled(void) {
    if (s_current_wakeup_id >= 0) {
        time_t timestamp;
        if (wakeup_query(s_current_wakeup_id, &timestamp)) {
            return;
        }
    }
    schedule_next_joke();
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

void main_reshuffle_jokes(void) {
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

void set_display_text(const char *text, bool is_real_joke) {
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

void load_current_joke(void) {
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

    comm_request_joke(joke_id);
}

static void next_joke(void) {
    if (s_config.total_joke_count == 0) {
        load_current_joke();
        return;
    }

    comm_reset_fetch_retries();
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
        comm_reset_fetch_retries();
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

    comm_send_favourite(temp_favourite);
}

static void select_long_click_handler(ClickRecognizerRef recognizer, void *context) {
    trigger_favourite();
}

static void cycle_tune_up_handler(ClickRecognizerRef recognizer, void *context) {
    if (!watch_has_speaker()) return;
    reset_timeout_timer();
    if (s_preview_tune == 0) {
        s_preview_tune = (s_config.sound_tune >= 1 && s_config.sound_tune <= 7) ? s_config.sound_tune : 0;
    }
    s_preview_tune++;
    if (s_preview_tune > 7) s_preview_tune = 1;
    play_tune_preview(s_preview_tune);
}

static void cycle_tune_down_handler(ClickRecognizerRef recognizer, void *context) {
    if (!watch_has_speaker()) return;
    reset_timeout_timer();
    if (s_preview_tune == 0) {
        s_preview_tune = (s_config.sound_tune >= 1 && s_config.sound_tune <= 7) ? s_config.sound_tune : 1;
    }
    s_preview_tune--;
    if (s_preview_tune < 1) s_preview_tune = 7;
    play_tune_preview(s_preview_tune);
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

    comm_reset_fetch_retries();
    next_joke();
    play_alert();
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
        comm_reset_fetch_retries();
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

static bool init(void) {
    if (persist_exists(PERSIST_KEY_CONFIG)) {
        int read_size = persist_get_size(PERSIST_KEY_CONFIG);
        if (read_size > 0 && (size_t)read_size <= sizeof(AppConfig)) {
            persist_read_data(PERSIST_KEY_CONFIG, &s_config, (size_t)read_size);

            s_config.jokes_per_hour = s_config.jokes_per_hour == 0 ? 1 : s_config.jokes_per_hour;
            s_config.mode = clamp_int32(s_config.mode, 0, 1);
            s_config.spec_hour = clamp_int32(s_config.spec_hour, 0, 23);
            s_config.spec_minute = clamp_int32(s_config.spec_minute, 0, 59);
            s_config.win_start = clamp_int32(s_config.win_start, 0, 23);
            s_config.win_end = clamp_int32(s_config.win_end, 0, 23);
            s_config.timeout_sec = sanitize_timeout_sec(s_config.timeout_sec);
            s_config.override_volume = s_config.override_volume != 0 ? 1 : 0;
            s_config.alert_volume = clamp_int32(s_config.alert_volume, 0, 100);
            s_config.alert_style = clamp_int32(s_config.alert_style, 0, 3);
            s_config.sound_tune = clamp_int32(s_config.sound_tune, 1, 8);
            s_config.font_size = clamp_int32(s_config.font_size, 0, 3);
            s_config.total_joke_count = clamp_int32(s_config.total_joke_count, 0, 4096);
            s_config.dark_mode = s_config.dark_mode != 0 ? 1 : 0;
            s_config.flick_to_dismiss = s_config.flick_to_dismiss != 0 ? 1 : 0;
            s_config.enable_timeline = s_config.enable_timeline != 0 ? 1 : 0;
            s_config.custom_joke_mode = clamp_int32(s_config.custom_joke_mode, 0, 2);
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

    if (launch_reason() == APP_LAUNCH_WAKEUP && quiet_time_is_active()) {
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

    if (s_joke_order) free(s_joke_order);
}

int main(void) {
    if (init()) {
        app_event_loop();
        deinit();
    }
}
