#pragma once
#include <pebble.h>

void comm_init(void);
void comm_deinit(void);
void comm_request_joke(uint16_t joke_id);
void comm_send_favourite(const char *joke);
void comm_reset_fetch_retries(void);
void comm_cancel_timers(void);
void format_and_sanitize_text(char *buffer);
