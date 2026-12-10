#include "comm.h"
#include "common.h"

typedef enum {
    REQ_NONE,
    REQ_FETCH,
    REQ_FAVOURITE
} PendingReq;

static PendingReq s_pending_req = REQ_NONE;
static AppTimer *s_fetch_timeout_timer = NULL;
static AppTimer *s_deferred_joke_timer = NULL;
static AppTimer *s_fav_timeout_timer = NULL;
static uint8_t s_fetch_retries = 0;

void comm_reset_fetch_retries(void) {
    s_fetch_retries = 0;
}

void comm_cancel_timers(void) {
    if (s_deferred_joke_timer) { app_timer_cancel(s_deferred_joke_timer); s_deferred_joke_timer = NULL; }
    if (s_fetch_timeout_timer) { app_timer_cancel(s_fetch_timeout_timer); s_fetch_timeout_timer = NULL; }
    if (s_fav_timeout_timer) { app_timer_cancel(s_fav_timeout_timer); s_fav_timeout_timer = NULL; }
}

void format_and_sanitize_text(char *buffer) {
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

static void fetch_timeout_cb(void *context) {
    s_fetch_timeout_timer = NULL;
    s_pending_req = REQ_NONE;
    ui_set_joke_fetch_failed(true);
    set_display_text("Phone didn't respond.\n\nPress select to retry.", false);
}

static void fav_timeout_cb(void *context) {
    s_fav_timeout_timer = NULL;
    if (s_pending_req == REQ_FAVOURITE) {
        s_pending_req = REQ_NONE;
    }
    ui_set_heart_status(FAV_STATUS_FAILED);
}

static void deferred_joke_request_cb(void *context) {
    s_deferred_joke_timer = NULL;
    load_current_joke();
    ensure_wakeup_scheduled();
}

static int32_t get_int_from_tuple(Tuple *t) {
    if (!t) return 0;
    if (t->type == TUPLE_CSTRING) return atoi(t->value->cstring);
    if (t->type == TUPLE_UINT) {
        if (t->length == 1) return (int32_t)t->value->uint8;
        if (t->length == 2) return (int32_t)t->value->uint16;
        if (t->length == 4) return (int32_t)t->value->uint32;
        return 0;
    }
    if (t->type == TUPLE_INT) {
        if (t->length == 1) return (int32_t)t->value->int8;
        if (t->length == 2) return (int32_t)t->value->int16;
        if (t->length == 4) return t->value->int32;
        return 0;
    }
    return 0;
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
            ui_set_joke_fetch_failed(true);
            set_display_text("Failed to fetch joke from phone.\n\nCheck Bluetooth connection.", false);
            s_pending_req = REQ_NONE;
            if (s_fetch_timeout_timer) { app_timer_cancel(s_fetch_timeout_timer); s_fetch_timeout_timer = NULL; }
        }
    } else if (s_pending_req == REQ_FAVOURITE) {
        if (s_fav_timeout_timer) {
            app_timer_cancel(s_fav_timeout_timer);
            s_fav_timeout_timer = NULL;
        }
        ui_set_heart_status(FAV_STATUS_FAILED);
        s_pending_req = REQ_NONE;
    }
}

#define CFG_ACT_RESCHEDULE    (1 << 0)
#define CFG_ACT_RELOAD_JOKE   (1 << 1)
#define CFG_ACT_RESET_TIMEOUT (1 << 2)
#define CFG_ACT_COLORS        (1 << 3)
#define CFG_ACT_RELAYOUT      (1 << 4)
#define CFG_ACT_RESET_FONT    (1 << 5)

enum {
    CFG_NORM_CLAMP = 0,
    CFG_NORM_BOOL,
    CFG_NORM_NONZERO_JPH,
    CFG_NORM_TIMEOUT,
    CFG_NORM_MASK7
};

typedef struct {
    uint16_t field_offset;
    int16_t min_val;
    int16_t max_val;
    uint8_t norm;
    uint8_t actions;
} ConfigFieldRule;

static void apply_config_field(DictionaryIterator *iter, uint32_t key, const ConfigFieldRule *r,
                               bool *has_key, bool *changed, uint8_t *action_flags) {
    Tuple *t = dict_find(iter, key);
    if (!t) return;
    *has_key = true;

    int32_t val = get_int_from_tuple(t);
    if (r->norm == CFG_NORM_BOOL) {
        val = (val != 0) ? 1 : 0;
    } else if (r->norm == CFG_NORM_NONZERO_JPH) {
        if (val == 0) val = 1;
    } else if (r->norm == CFG_NORM_TIMEOUT) {
        val = sanitize_timeout_sec(val);
    } else if (r->norm == CFG_NORM_MASK7) {
        val &= 0x7F;
    } else {
        val = clamp_int32(val, r->min_val, r->max_val);
    }

    int32_t *field = (int32_t *)((uint8_t *)&s_config + r->field_offset);
    if (*field != val) {
        *field = val;
        *changed = true;
        *action_flags |= r->actions;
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

        strncpy(s_current_joke_buffer, deliver_t->value->cstring, sizeof(s_current_joke_buffer) - 1);
        s_current_joke_buffer[sizeof(s_current_joke_buffer) - 1] = '\0';

        format_and_sanitize_text(s_current_joke_buffer);

        set_display_text(s_current_joke_buffer, true);
        return;
    }

    bool config_changed = false;
    bool has_config_key = false;
    bool should_reshuffle = false;
    bool custom_roster_shrunk = false;
    uint8_t action_flags = 0;

    Tuple *mask_t = dict_find(iter, MESSAGE_KEY_FavouriteMask);
    if (mask_t && mask_t->type == TUPLE_BYTE_ARRAY && mask_t->length > 0) {
        ui_update_favourite_mask(mask_t->value->data, mask_t->length);
    }

    Tuple *fav_res_t = dict_find(iter, MESSAGE_KEY_FavouriteResult);
    bool has_fav_result = (fav_res_t != NULL);
    int32_t fav_result = has_fav_result ? get_int_from_tuple(fav_res_t) : 0;
    if (has_fav_result) {
        if (s_fav_timeout_timer) {
            app_timer_cancel(s_fav_timeout_timer);
            s_fav_timeout_timer = NULL;
        }
        if (s_pending_req == REQ_FAVOURITE) {
            s_pending_req = REQ_NONE;
        }
    }

    Tuple *pause_t = dict_find(iter, MESSAGE_KEY_PauseTimeout);
    bool has_pause_update = (pause_t != NULL);
    bool pause_state = has_pause_update ? (get_int_from_tuple(pause_t) != 0) : false;

    const uint32_t keys[] = {
        MESSAGE_KEY_ScheduleMode,     MESSAGE_KEY_CustomJokeMode,
        MESSAGE_KEY_SpecificHour,     MESSAGE_KEY_SpecificMinute,
        MESSAGE_KEY_SpecificHour2,    MESSAGE_KEY_SpecificMinute2,
        MESSAGE_KEY_SpecificHour3,    MESSAGE_KEY_SpecificMinute3,
        MESSAGE_KEY_WindowStartHour,  MESSAGE_KEY_WindowEndHour,
        MESSAGE_KEY_JokesPerHour,     MESSAGE_KEY_PauseEnabled,
        MESSAGE_KEY_PauseStartHour,   MESSAGE_KEY_PauseEndHour,
        MESSAGE_KEY_PauseDaysMask,    MESSAGE_KEY_TimeoutSec,
        MESSAGE_KEY_AlertStyle,       MESSAGE_KEY_OverrideVolume,
        MESSAGE_KEY_AlertVolume,      MESSAGE_KEY_SoundTune,
        MESSAGE_KEY_FontSize,         MESSAGE_KEY_DarkMode,
        MESSAGE_KEY_FlickToDismiss,   MESSAGE_KEY_EnableTimeline,
        MESSAGE_KEY_HolidayMode,      MESSAGE_KEY_HolidayJokeLimit
    };

    static const ConfigFieldRule rules[] = {
        { offsetof(AppConfig, mode),             0,   2, CFG_NORM_CLAMP,       CFG_ACT_RESCHEDULE },
        { offsetof(AppConfig, custom_joke_mode), 0,   2, CFG_NORM_CLAMP,       CFG_ACT_RELOAD_JOKE },
        { offsetof(AppConfig, spec_hour),        0,  23, CFG_NORM_CLAMP,       CFG_ACT_RESCHEDULE },
        { offsetof(AppConfig, spec_minute),      0,  59, CFG_NORM_CLAMP,       CFG_ACT_RESCHEDULE },
        { offsetof(AppConfig, spec_hour_2),     -1,  23, CFG_NORM_CLAMP,       CFG_ACT_RESCHEDULE },
        { offsetof(AppConfig, spec_minute_2),    0,  59, CFG_NORM_CLAMP,       CFG_ACT_RESCHEDULE },
        { offsetof(AppConfig, spec_hour_3),     -1,  23, CFG_NORM_CLAMP,       CFG_ACT_RESCHEDULE },
        { offsetof(AppConfig, spec_minute_3),    0,  59, CFG_NORM_CLAMP,       CFG_ACT_RESCHEDULE },
        { offsetof(AppConfig, win_start),        0,  23, CFG_NORM_CLAMP,       CFG_ACT_RESCHEDULE },
        { offsetof(AppConfig, win_end),          0,  23, CFG_NORM_CLAMP,       CFG_ACT_RESCHEDULE },
        { offsetof(AppConfig, jokes_per_hour),   0,   0, CFG_NORM_NONZERO_JPH, CFG_ACT_RESCHEDULE },
        { offsetof(AppConfig, pause_enabled),    0,   1, CFG_NORM_BOOL,        CFG_ACT_RESCHEDULE },
        { offsetof(AppConfig, pause_start),      0,  23, CFG_NORM_CLAMP,       CFG_ACT_RESCHEDULE },
        { offsetof(AppConfig, pause_end),        0,  23, CFG_NORM_CLAMP,       CFG_ACT_RESCHEDULE },
        { offsetof(AppConfig, pause_days_mask),  0, 127, CFG_NORM_MASK7,       CFG_ACT_RESCHEDULE },
        { offsetof(AppConfig, timeout_sec),      0, 120, CFG_NORM_TIMEOUT,     CFG_ACT_RESET_TIMEOUT },
        { offsetof(AppConfig, alert_style),      0,   3, CFG_NORM_CLAMP,       0 },
        { offsetof(AppConfig, override_volume),  0,   1, CFG_NORM_BOOL,        0 },
        { offsetof(AppConfig, alert_volume),     0, 100, CFG_NORM_CLAMP,       0 },
        { offsetof(AppConfig, sound_tune),       1,  16, CFG_NORM_CLAMP,       0 },
        { offsetof(AppConfig, font_size),        0,   3, CFG_NORM_CLAMP,       CFG_ACT_RESET_FONT | CFG_ACT_RELAYOUT },
        { offsetof(AppConfig, dark_mode),        0,   1, CFG_NORM_BOOL,        CFG_ACT_COLORS },
        { offsetof(AppConfig, flick_to_dismiss), 0,   1, CFG_NORM_BOOL,        0 },
        { offsetof(AppConfig, enable_timeline),  0,   1, CFG_NORM_BOOL,        0 },
        { offsetof(AppConfig, holiday_mode),     0,   1, CFG_NORM_BOOL,        CFG_ACT_RELOAD_JOKE },
        { offsetof(AppConfig, holiday_limit),   -3,   3, CFG_NORM_CLAMP,       0 }
    };

    for (size_t i = 0; i < sizeof(rules) / sizeof(rules[0]); i++) {
        apply_config_field(iter, keys[i], &rules[i], &has_config_key, &config_changed, &action_flags);
    }

    Tuple *swipe_zoom_t = dict_find(iter, MESSAGE_KEY_SwipeToZoom);
    if (swipe_zoom_t) {
        has_config_key = true;
        int32_t new_sz = get_int_from_tuple(swipe_zoom_t) != 0 ? 1 : 0;
        if (s_config.swipe_to_zoom != new_sz) {
            s_config.swipe_to_zoom = new_sz;
            config_changed = true;
            if (!new_sz) {
                action_flags |= (CFG_ACT_RESET_FONT | CFG_ACT_RELAYOUT);
            }
        }
    }

    Tuple *count_t = dict_find(iter, MESSAGE_KEY_TotalJokeCount);
    if (count_t) {
        has_config_key = true;
        s_is_phone_ready = true;
        int32_t new_count = clamp_int32(get_int_from_tuple(count_t), 0, 4096);
        if (s_config.total_joke_count != new_count) {
            if (new_count < s_config.total_joke_count) {
                custom_roster_shrunk = true;
            }
            s_config.total_joke_count = new_count;
            config_changed = true;
            should_reshuffle = true;
            action_flags |= CFG_ACT_RELOAD_JOKE;
        }
    }

    if (config_changed) {
        persist_write_data(PERSIST_KEY_CONFIG, &s_config, sizeof(AppConfig));
    }

    if (action_flags & CFG_ACT_RESET_FONT) {
        ui_reset_active_font_size();
    }

    if (has_pause_update) {
        set_timeout_paused(pause_state);
    } else if (action_flags & CFG_ACT_RESET_TIMEOUT) {
        reset_timeout_timer();
    }

    if (action_flags & CFG_ACT_COLORS) {
        update_ui_colors();
    }

    if (should_reshuffle) {
        main_reshuffle_jokes();
    }

    if (has_fav_result) {
        if (fav_result == FAV_STATUS_REMOVED) {
            if (ui_is_viewing_custom_joke()) {
                ui_clear_history();
                load_current_joke();
            } else if (custom_roster_shrunk) {
                ui_prune_custom_history();
            }
        }
        if (fav_result == FAV_STATUS_ADDED || fav_result == FAV_STATUS_REMOVED || fav_result == FAV_STATUS_PROTECTED) {
            ui_set_heart_status((uint8_t)fav_result);
        } else {
            ui_set_heart_status(FAV_STATUS_FAILED);
        }
    } else {
        if (should_reshuffle) {
            ui_clear_history();
        }
        if (action_flags & CFG_ACT_RELOAD_JOKE) {
            load_current_joke();
        } else if (action_flags & CFG_ACT_RELAYOUT) {
            relayout_display_text();
        }
    }

    if (action_flags & CFG_ACT_RESCHEDULE) {
        schedule_next_joke();
    } else if (has_config_key) {
        ensure_wakeup_scheduled();
    }
}

void comm_init(void) {
    app_message_register_inbox_received(inbox_received_handler);
    app_message_register_outbox_sent(outbox_sent_handler);
    app_message_register_outbox_failed(outbox_failed_handler);

    AppMessageResult msg_res = app_message_open(512, 512);
    if (msg_res != APP_MSG_OK) {
        APP_LOG(APP_LOG_LEVEL_ERROR, "app_message_open failed: %d", msg_res);
    }
}

void comm_deinit(void) {
    app_message_deregister_callbacks();
}

void comm_request_joke(uint16_t joke_id) {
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

    ui_set_joke_fetch_failed(true);
    set_display_text("Failed to request joke.\n\nPress select to retry.", false);
}

void comm_send_favourite(const char *joke) {
    if (s_fav_timeout_timer != NULL) return;

    if (!connection_service_peek_pebble_app_connection()) {
        ui_set_heart_status(FAV_STATUS_FAILED);
        return;
    }

    DictionaryIterator *iter;
    if (app_message_outbox_begin(&iter) == APP_MSG_OK) {
        dict_write_cstring(iter, MESSAGE_KEY_FavouriteJoke, joke);
        if (app_message_outbox_send() == APP_MSG_OK) {
            s_pending_req = REQ_FAVOURITE;
            s_fav_timeout_timer = app_timer_register(5000, fav_timeout_cb, NULL);
        } else {
            ui_set_heart_status(FAV_STATUS_FAILED);
        }
    } else {
        ui_set_heart_status(FAV_STATUS_FAILED);
    }
}
