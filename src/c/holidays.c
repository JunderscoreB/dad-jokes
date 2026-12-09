#define HOLIDAY_JOKES_IMPL
#include <string.h>
#include "holidays.h"

static bool is_leap_year(int year) {
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

static int day_of_year(int year, int month, int day) {
    static const int days_before_month[12] = {
        0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334
    };
    if (month < 1 || month > 12) return 0;
    int doy = days_before_month[month - 1] + day;
    if (month > 2 && is_leap_year(year)) {
        doy += 1;
    }
    return doy;
}

// Sakamoto's algorithm: returns 0 = Sunday .. 6 = Saturday
static int day_of_week(int year, int month, int day) {
    static const int t[12] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 };
    if (month < 3) {
        year -= 1;
    }
    return (year + year / 4 - year / 100 + year / 400 + t[month - 1] + day) % 7;
}

// Anonymous Gregorian (Meeus/Jones/Butcher) algorithm
void holiday_compute_easter(int year, int *out_month, int *out_day) {
    int a = year % 19;
    int b = year / 100;
    int c = year % 100;
    int d = b / 4;
    int e = b % 4;
    int f = (b + 8) / 25;
    int g = (b - f + 1) / 3;
    int h = (19 * a + b - d - g + 15) % 30;
    int i = c / 4;
    int k = c % 4;
    int l = (32 + 2 * e + 2 * i - h - k) % 7;
    int m = (a + 11 * h + 22 * l) / 451;
    int month = (h + l - 7 * m + 114) / 31;
    int day = ((h + l - 7 * m + 114) % 31) + 1;

    if (out_month) *out_month = month;
    if (out_day) *out_day = day;
}

// Returns the day of June (15..21) for the 3rd Sunday of June
int holiday_compute_fathers_day(int year) {
    int june1_dow = day_of_week(year, 6, 1);
    int first_sunday = 1 + ((7 - june1_dow) % 7);
    return first_sunday + 14;
}

HolidayId holiday_get_active_for_date(int year, int month, int day) {
    if (month < 1 || month > 12 || day < 1 || day > 31) {
        return HOLIDAY_NONE;
    }

    // 1. Single-day holidays take highest precedence (Pi Day wins over St. Patrick's on Mar 14)
    if (month == 3 && day == 14) {
        return HOLIDAY_PI_DAY;
    }
    if (month == 5 && day == 4) {
        return HOLIDAY_STAR_WARS_DAY;
    }

    // 2. Fixed & movable lead-up windows
    if (month == 3 && day >= 11 && day <= 17) {
        return HOLIDAY_ST_PATRICKS;
    }
    if (month == 2 && day >= 8 && day <= 14) {
        return HOLIDAY_VALENTINES;
    }

    // Easter: 6 days prior through Easter Sunday (handles March->April transitions)
    if (month == 3 || month == 4) {
        int easter_month = 0;
        int easter_day = 0;
        holiday_compute_easter(year, &easter_month, &easter_day);
        int today_doy = day_of_year(year, month, day);
        int easter_doy = day_of_year(year, easter_month, easter_day);
        int diff = easter_doy - today_doy;
        if (diff >= 0 && diff <= 6) {
            return HOLIDAY_EASTER;
        }
    }

    // Father's Day: 6 days prior through 3rd Sunday of June (Jun 9..21)
    if (month == 6) {
        int fathers_day = holiday_compute_fathers_day(year);
        if (day >= fathers_day - 6 && day <= fathers_day) {
            return HOLIDAY_FATHERS_DAY;
        }
    }

    // New Year's: Dec 26 (prior year) through Jan 3
    if ((month == 12 && day >= 26) || (month == 1 && day <= 3)) {
        return HOLIDAY_NEW_YEARS;
    }

    // 3. Month-long holidays
    if (month == 10) {
        return HOLIDAY_HALLOWEEN;
    }
    if (month == 11) {
        return HOLIDAY_THANKSGIVING;
    }
    if (month == 12 && day <= 25) {
        return HOLIDAY_CHRISTMAS;
    }

    return HOLIDAY_NONE;
}

static inline bool holiday_bit_is_set(const uint32_t bits[4], uint16_t idx) {
    return (bits[idx >> 5] & ((uint32_t)1 << (idx & 31))) != 0;
}

static inline void holiday_bit_set(uint32_t bits[4], uint16_t idx) {
    bits[idx >> 5] |= ((uint32_t)1 << (idx & 31));
}

void holiday_bank_state_init(HolidayBankState *state) {
    if (!state) return;
    memset(state, 0, sizeof(*state));
    state->version = HOLIDAY_BANK_STATE_VERSION;
    state->current_idx = HOLIDAY_IDX_NONE;
}

uint16_t holiday_bank_unseen_count(const HolidayBankState *state, uint16_t total_count) {
    if (!state || total_count == 0) return 0;
    uint16_t tracked = total_count > HOLIDAY_MAX_TRACKED_JOKES ? HOLIDAY_MAX_TRACKED_JOKES : total_count;
    uint16_t unseen = 0;
    for (uint16_t i = 0; i < tracked; i++) {
        if (!holiday_bit_is_set(state->seen_bits, i)) {
            unseen++;
        }
    }
    return unseen;
}

uint16_t holiday_bank_draw_next(HolidayBankState *state, uint16_t total_count, uint32_t rand_val) {
    if (!state || total_count == 0) return 0;
    if (state->version != HOLIDAY_BANK_STATE_VERSION) {
        holiday_bank_state_init(state);
    }

    if (total_count > HOLIDAY_MAX_TRACKED_JOKES) {
        uint16_t next = (uint16_t)(((rand_val >> 16) ^ (rand_val & 0xFFFFU)) % total_count);
        if (state->current_idx != HOLIDAY_IDX_NONE && next == state->current_idx && total_count > 1) {
            next = (uint16_t)((next + 1) % total_count);
        }
        state->current_idx = (next < HOLIDAY_IDX_NONE) ? (uint8_t)next : HOLIDAY_IDX_NONE;
        return next;
    }

    uint16_t unseen = holiday_bank_unseen_count(state, total_count);
    uint16_t exclude_idx = HOLIDAY_IDX_NONE;

    if (unseen == 0) {
        memset(state->seen_bits, 0, sizeof(state->seen_bits));
        unseen = total_count;
        if (total_count > 1 && state->current_idx < total_count) {
            exclude_idx = state->current_idx;
            unseen--;
        }
    }

    uint16_t pick = (uint16_t)(((rand_val >> 16) ^ (rand_val & 0xFFFFU)) % unseen);
    uint16_t chosen = 0;
    uint16_t seen_candidates = 0;
    for (uint16_t i = 0; i < total_count; i++) {
        if (i == exclude_idx || holiday_bit_is_set(state->seen_bits, i)) {
            continue;
        }
        if (seen_candidates == pick) {
            chosen = i;
            break;
        }
        seen_candidates++;
    }

    holiday_bit_set(state->seen_bits, chosen);
    state->current_idx = (uint8_t)chosen;
    state->version = HOLIDAY_BANK_STATE_VERSION;
    return chosen;
}

uint16_t holiday_bank_ensure_current(HolidayBankState *state, uint16_t total_count, uint32_t rand_val, bool *out_changed) {
    if (out_changed) *out_changed = false;
    if (!state || total_count == 0) return 0;

    if (state->version == HOLIDAY_BANK_STATE_VERSION && state->current_idx < total_count) {
        if (total_count <= HOLIDAY_MAX_TRACKED_JOKES && !holiday_bit_is_set(state->seen_bits, state->current_idx)) {
            holiday_bit_set(state->seen_bits, state->current_idx);
            if (out_changed) *out_changed = true;
        }
        return state->current_idx;
    }

    if (state->version != HOLIDAY_BANK_STATE_VERSION) {
        holiday_bank_state_init(state);
    }
    if (out_changed) *out_changed = true;
    return holiday_bank_draw_next(state, total_count, rand_val);
}

int32_t holiday_get_fav_bit_index(HolidayId id, uint16_t joke_idx, uint16_t builtin_count) {
    if (id <= HOLIDAY_NONE || id >= HOLIDAY_COUNT) return -1;
    if (joke_idx >= s_holiday_fav_counts[id]) return -1;
    return (int32_t)builtin_count + (int32_t)s_holiday_fav_bit_offsets[id] + (int32_t)joke_idx;
}

#ifndef HOLIDAYS_HOST_TEST
#include <pebble.h>

HolidayId holiday_get_active_today(void) {
#if defined(DEBUG_HOLIDAY_YEAR) && defined(DEBUG_HOLIDAY_MONTH) && defined(DEBUG_HOLIDAY_DAY)
    return holiday_get_active_for_date(DEBUG_HOLIDAY_YEAR, DEBUG_HOLIDAY_MONTH, DEBUG_HOLIDAY_DAY);
#else
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    if (!t) return HOLIDAY_NONE;
    return holiday_get_active_for_date(t->tm_year + 1900, t->tm_mon + 1, t->tm_mday);
#endif
}

uint16_t holiday_get_joke_count(HolidayId id) {
    if (id <= HOLIDAY_NONE || id >= HOLIDAY_COUNT) {
        return 0;
    }
    return s_holiday_joke_banks[id].count;
}

bool holiday_load_joke(HolidayId id, uint16_t joke_idx, char *out_buf, size_t max_len) {
    if (!out_buf || max_len == 0) return false;
    if (id <= HOLIDAY_NONE || id >= HOLIDAY_COUNT) return false;

    const HolidayJokeBank *bank = &s_holiday_joke_banks[id];
    if (bank->count == 0 || !bank->offsets || joke_idx >= bank->count) {
        return false;
    }

    ResHandle handle = resource_get_handle(bank->resource_id);
    uint32_t offset = bank->offsets[joke_idx];
    uint32_t res_size = resource_size(handle);
    if (offset >= res_size) return false;

    uint32_t length = (joke_idx + 1 < bank->count)
        ? (uint32_t)(bank->offsets[joke_idx + 1] - offset)
        : (res_size - offset);

    if (length > max_len) {
        length = max_len;
    }

    size_t bytes_read = resource_load_byte_range(handle, offset, (uint8_t *)out_buf, length);
    if (bytes_read > max_len) {
        bytes_read = max_len;
    }
    out_buf[bytes_read] = '\0';

    for (size_t i = 0; i < bytes_read; i++) {
        if (out_buf[i] == '\r' || out_buf[i] == '\n') {
            out_buf[i] = '\0';
            break;
        }
    }

    return out_buf[0] != '\0';
}
#endif
