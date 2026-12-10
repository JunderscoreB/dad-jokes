#pragma once
#include <stdbool.h>
#include <stdint.h>
#ifdef SCHEDULE_HOST_TEST
#include <time.h>
#else
#include <pebble.h>
#endif

#define SCHEDULE_MODE_SPECIFIC 0
#define SCHEDULE_MODE_RANDOM   1
#define SCHEDULE_MODE_MANUAL   2

#define SCHEDULE_TIME_OFF      (-1)
#define SCHEDULE_DAYS_WEEKDAYS 0x3E  // Mon..Fri (bits 1..5 matching tm_wday: 0=Sun..6=Sat)
#define SCHEDULE_DAYS_ALL      0x7F

typedef struct {
    int32_t mode;            // 0=Specific Times, 1=Random Window, 2=Manual Only
    int32_t spec_hour;       // 0..23
    int32_t spec_minute;     // 0..59
    int32_t spec_hour_2;     // -1=Off, 0..23
    int32_t spec_minute_2;   // 0..59
    int32_t spec_hour_3;     // -1=Off, 0..23
    int32_t spec_minute_3;   // 0..59
    int32_t win_start;       // 0..23
    int32_t win_end;         // 0..23 (inclusive hour, ends at (win_end + 1):00)
    int32_t jokes_per_hour;  // >0 = per hour, <0 = per day
    int32_t pause_enabled;   // 0 or 1
    int32_t pause_start;     // 0..23 (pause begins at pause_start:00)
    int32_t pause_end;       // 0..23 (resumes at pause_end:00; == pause_start means no pause)
    int32_t pause_days_mask; // 7-bit mask (bit 0=Sun .. bit 6=Sat)
} ScheduleParams;

uint8_t schedule_count_specific_times(const ScheduleParams *p);
time_t schedule_compute_next_wakeup(time_t now, const ScheduleParams *p, uint32_t rand_val);
