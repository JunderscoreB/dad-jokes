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
static uint8_t s_fetch_retries = 0;

void comm_reset_fetch_retries(void) {
    s_fetch_retries = 0;
}

void comm_cancel_timers(void) {
    if (s_deferred_joke_timer) { app_timer_cancel(s_deferred_joke_timer); s_deferred_joke_timer = NULL; }
    if (s_fetch_timeout_timer) { app_timer_cancel(s_fetch_timeout_timer); s_fetch_timeout_timer = NULL; }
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

static void deferred_joke_request_cb(void *context) {
    s_deferred_joke_timer = NULL;
    load_current_joke();
    ensure_wakeup_scheduled();
}

static int32_t get_int_from_tuple(Tuple *t) {
    if (!t) return 0;
    if (t->type == TUPLE_CSTRING) return atoi(t->value->cstring);
    if (t->type == TUPLE_UINT) return t->value->uint32;
    if (t->type == TUPLE_INT) return t->value->int32;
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
        ui_set_heart_status(2);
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
        main_reshuffle_jokes();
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
    s_pending_req = REQ_FAVOURITE;
    DictionaryIterator *iter;
    if (app_message_outbox_begin(&iter) == APP_MSG_OK) {
        dict_write_cstring(iter, MESSAGE_KEY_FavouriteJoke, joke);
        if (app_message_outbox_send() == APP_MSG_OK) {
            ui_set_heart_status(1);
        } else {
            ui_set_heart_status(2);
        }
    } else {
        ui_set_heart_status(2);
    }
}
