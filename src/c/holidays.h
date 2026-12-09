#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "holiday_jokes.h"

// Pure Gregorian date helpers (testable on host with -DHOLIDAYS_HOST_TEST)
void holiday_compute_easter(int year, int *out_month, int *out_day);
int holiday_compute_fathers_day(int year);
HolidayId holiday_get_active_for_date(int year, int month, int day);

// Per-holiday non-repeating cycle state (testable on host with -DHOLIDAYS_HOST_TEST)
#define HOLIDAY_BANK_STATE_VERSION 1
#define HOLIDAY_MAX_TRACKED_JOKES  128
#define HOLIDAY_IDX_NONE           0xFF

typedef struct {
    uint8_t version;
    uint8_t current_idx;
    uint16_t reserved;
    uint32_t seen_bits[4];
} HolidayBankState;

void holiday_bank_state_init(HolidayBankState *state);
uint16_t holiday_bank_unseen_count(const HolidayBankState *state, uint16_t total_count);
uint16_t holiday_bank_ensure_current(HolidayBankState *state, uint16_t total_count, uint32_t rand_val, bool *out_changed);
uint16_t holiday_bank_draw_next(HolidayBankState *state, uint16_t total_count, uint32_t rand_val);
int32_t holiday_get_fav_bit_index(HolidayId id, uint16_t joke_idx, uint16_t builtin_count);

#ifndef HOLIDAYS_HOST_TEST
HolidayId holiday_get_active_today(void);
uint16_t holiday_get_joke_count(HolidayId id);
bool holiday_load_joke(HolidayId id, uint16_t joke_idx, char *out_buf, size_t max_len);
#endif
