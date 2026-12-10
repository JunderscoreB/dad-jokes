#include "schedule.h"

static int32_t sched_clamp(int32_t val, int32_t min_val, int32_t max_val) {
    if (val < min_val) return min_val;
    if (val > max_val) return max_val;
    return val;
}

static time_t make_day_hour_ts(const struct tm *day_tm, int hour) {
    struct tm t = *day_tm;
    t.tm_sec = 0;
    t.tm_min = 0;
    t.tm_isdst = -1;
    t.tm_hour = hour;
    return mktime(&t);
}

static uint32_t hour_span_mask(int start_hr, int end_hr) {
    uint32_t mask = 0;
    if (start_hr < end_hr) {
        for (int h = start_hr; h < end_hr; h++) mask |= (1U << h);
    } else if (start_hr > end_hr) {
        for (int h = 0; h < end_hr; h++) mask |= (1U << h);
        for (int h = start_hr; h < 24; h++) mask |= (1U << h);
    }
    return mask;
}

// Single pass over active hour runs on day_tm:
// - If out_target == NULL: returns total active seconds (and sets *out_inside if now is inside an active run).
// - If out_target != NULL: maps offset_sec starting from from_ts; returns 1 on hit (setting *out_target), 0 on miss.
static int32_t scan_day_runs(const struct tm *day_tm, uint32_t mask,
                             time_t from_ts, int32_t offset_sec,
                             bool *out_inside, time_t *out_target) {
    int32_t total = 0;
    if (out_inside) *out_inside = false;
    if (offset_sec < 0) offset_sec = 0;

    for (int h = 0; h < 24; h++) {
        if (!(mask & (1U << h))) continue;
        int h_end = h + 1;
        while (h_end < 24 && (mask & (1U << h_end))) h_end++;

        time_t seg_s = make_day_hour_ts(day_tm, h);
        time_t seg_e = make_day_hour_ts(day_tm, h_end);
        h = h_end - 1;

        if (seg_e <= seg_s) continue;

        if (!out_target) {
            total += (int32_t)(seg_e - seg_s);
            if (out_inside && from_ts >= seg_s && from_ts < seg_e) {
                *out_inside = true;
            }
        } else {
            if (seg_e <= from_ts) continue;
            time_t s = seg_s < from_ts ? from_ts : seg_s;
            int32_t rem = (int32_t)(seg_e - s);
            if (offset_sec < rem) {
                *out_target = s + offset_sec;
                return 1;
            }
            offset_sec -= rem;
        }
    }
    return out_target ? 0 : total;
}

uint8_t schedule_count_specific_times(const ScheduleParams *p) {
    if (!p) return 1;
    uint8_t count = 1;
    if (p->spec_hour_2 >= 0 && p->spec_hour_2 <= 23) count++;
    if (p->spec_hour_3 >= 0 && p->spec_hour_3 <= 23) count++;
    return count;
}

time_t schedule_compute_next_wakeup(time_t now, const ScheduleParams *p, uint32_t rand_val) {
    if (!p || p->mode == SCHEDULE_MODE_MANUAL) return 0;

    struct tm *lt = localtime(&now);
    if (!lt) return 0;
    struct tm base_tm = *lt;

    if (p->mode == SCHEDULE_MODE_SPECIFIC) {
        const int32_t hours[3] = {
            sched_clamp(p->spec_hour, 0, 23),
            (p->spec_hour_2 >= 0 && p->spec_hour_2 <= 23) ? p->spec_hour_2 : SCHEDULE_TIME_OFF,
            (p->spec_hour_3 >= 0 && p->spec_hour_3 <= 23) ? p->spec_hour_3 : SCHEDULE_TIME_OFF
        };
        const int32_t mins[3] = {
            sched_clamp(p->spec_minute, 0, 59),
            sched_clamp(p->spec_minute_2, 0, 59),
            sched_clamp(p->spec_minute_3, 0, 59)
        };

        time_t best = 0;
        for (int i = 0; i < 3; i++) {
            if (hours[i] == SCHEDULE_TIME_OFF) continue;
            for (int d = 0; d < 2; d++) {
                struct tm t = base_tm;
                t.tm_mday += d;
                t.tm_hour = hours[i];
                t.tm_min = mins[i];
                t.tm_sec = 0;
                t.tm_isdst = -1;
                time_t cand = mktime(&t);
                if (cand > now) {
                    if (best == 0 || cand < best) best = cand;
                    break;
                }
            }
        }
        return best;
    }

    int ws = (int)sched_clamp(p->win_start, 0, 23);
    int we = (int)sched_clamp(p->win_end, 0, 23) + 1;
    uint32_t base_mask = (ws < we) ? hour_span_mask(ws, we)
                                   : (hour_span_mask(0, we) | hour_span_mask(ws, 24));
    uint32_t pause_mask = 0;
    if (p->pause_enabled) {
        int ps = (int)sched_clamp(p->pause_start, 0, 23);
        int pe = (int)sched_clamp(p->pause_end, 0, 23);
        pause_mask = hour_span_mask(ps, pe);
    }

    uint32_t rmix = (rand_val >> 16) ^ (rand_val & 0xFFFFU);

    for (int day_offset = 0; day_offset <= 7; day_offset++) {
        struct tm day_tm = base_tm;
        day_tm.tm_mday += day_offset;
        day_tm.tm_hour = 12;
        day_tm.tm_min = 0;
        day_tm.tm_sec = 0;
        day_tm.tm_isdst = -1;
        mktime(&day_tm);

        uint32_t mask = base_mask;
        if (pause_mask && day_tm.tm_wday >= 0 && day_tm.tm_wday <= 6 &&
            ((p->pause_days_mask & SCHEDULE_DAYS_ALL) & (1 << day_tm.tm_wday))) {
            mask &= ~pause_mask;
        }
        if (!mask) continue;

        bool inside = false;
        int32_t active_sec = scan_day_runs(&day_tm, mask, now, 0, day_offset == 0 ? &inside : NULL, NULL);
        if (active_sec <= 0) continue;

        int32_t interval;
        if (p->jokes_per_hour < 0) {
            interval = active_sec / (-p->jokes_per_hour);
        } else {
            int32_t jph = p->jokes_per_hour > 0 ? p->jokes_per_hour : 1;
            interval = 3600 / jph;
        }
        if (interval < 65) interval = 65;

        int32_t rand_off = (int32_t)(rmix % (uint32_t)interval);
        int32_t offset = (day_offset == 0 && inside) ? ((interval / 2) + rand_off) : rand_off;
        if (day_offset > 0 && offset >= active_sec) {
            offset %= active_sec;
        }

        time_t from_ts = (day_offset == 0) ? now : make_day_hour_ts(&day_tm, 0);
        time_t target = 0;
        if (scan_day_runs(&day_tm, mask, from_ts, offset, NULL, &target)) {
            return target > now ? target : (now + 65);
        }
    }

    return 0;
}
