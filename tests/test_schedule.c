#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "../src/c/schedule.h"

static time_t make_local(int y, int m, int d, int hh, int mm, int ss) {
    struct tm t = {0};
    t.tm_year = y - 1900;
    t.tm_mon = m - 1;
    t.tm_mday = d;
    t.tm_hour = hh;
    t.tm_min = mm;
    t.tm_sec = ss;
    t.tm_isdst = -1;
    return mktime(&t);
}

static ScheduleParams default_params(void) {
    ScheduleParams p = {
        .mode = SCHEDULE_MODE_RANDOM,
        .spec_hour = 12,
        .spec_minute = 0,
        .spec_hour_2 = SCHEDULE_TIME_OFF,
        .spec_minute_2 = 0,
        .spec_hour_3 = SCHEDULE_TIME_OFF,
        .spec_minute_3 = 0,
        .win_start = 7,
        .win_end = 20, // 07:00 - 20:59 (ends 21:00)
        .jokes_per_hour = 1,
        .pause_enabled = 0,
        .pause_start = 9,
        .pause_end = 16,
        .pause_days_mask = SCHEDULE_DAYS_WEEKDAYS
    };
    return p;
}

int main(void) {
    // Use UTC for deterministic host testing
    setenv("TZ", "UTC", 1);
    tzset();

    // 1. Manual Only mode returns 0
    {
        ScheduleParams p = default_params();
        p.mode = SCHEDULE_MODE_MANUAL;
        time_t now = make_local(2026, 12, 9, 10, 0, 0);
        assert(schedule_compute_next_wakeup(now, &p, 12345) == 0);
    }

    // 2. Specific Times: single time before & after
    {
        ScheduleParams p = default_params();
        p.mode = SCHEDULE_MODE_SPECIFIC;
        p.spec_hour = 12;
        p.spec_minute = 30;
        assert(schedule_count_specific_times(&p) == 1);

        time_t now = make_local(2026, 12, 9, 10, 0, 0);
        assert(schedule_compute_next_wakeup(now, &p, 0) == make_local(2026, 12, 9, 12, 30, 0));

        // Exact boundary advances to tomorrow
        time_t exact = make_local(2026, 12, 9, 12, 30, 0);
        assert(schedule_compute_next_wakeup(exact, &p, 0) == make_local(2026, 12, 10, 12, 30, 0));
    }

    // 3. Specific Times: 3 unsorted times (e.g. dinner, breakfast, bedtime)
    {
        ScheduleParams p = default_params();
        p.mode = SCHEDULE_MODE_SPECIFIC;
        p.spec_hour = 18;  p.spec_minute = 0;   // 18:00
        p.spec_hour_2 = 7; p.spec_minute_2 = 30; // 07:30
        p.spec_hour_3 = 20; p.spec_minute_3 = 15; // 20:15
        assert(schedule_count_specific_times(&p) == 3);

        // At 06:00 -> 07:30 today
        assert(schedule_compute_next_wakeup(make_local(2026, 12, 9, 6, 0, 0), &p, 0)
               == make_local(2026, 12, 9, 7, 30, 0));
        // At 07:30 -> 18:00 today
        assert(schedule_compute_next_wakeup(make_local(2026, 12, 9, 7, 30, 0), &p, 0)
               == make_local(2026, 12, 9, 18, 0, 0));
        // At 18:05 -> 20:15 today
        assert(schedule_compute_next_wakeup(make_local(2026, 12, 9, 18, 5, 0), &p, 0)
               == make_local(2026, 12, 9, 20, 15, 0));
        // At 21:00 -> 07:30 tomorrow
        assert(schedule_compute_next_wakeup(make_local(2026, 12, 9, 21, 0, 0), &p, 0)
               == make_local(2026, 12, 10, 7, 30, 0));
    }

    // 4. Random Window with Work/School Pause on Weekdays (Wed Dec 9, 2026)
    // Day: 07:00-20:59 (end 21:00), Pause: 09:00-16:00 Mon-Fri
    // Active weekday segments: [07:00, 09:00) (2h) + [16:00, 21:00) (5h) = 7h
    {
        ScheduleParams p = default_params();
        p.pause_enabled = 1;
        p.jokes_per_hour = -1; // 1 per day -> interval = 7h = 25200s

        // At 06:00 Wed, rand_val -> offset = 3600s (1h) -> lands at 08:00 Wed
        time_t t1 = schedule_compute_next_wakeup(make_local(2026, 12, 9, 6, 0, 0), &p, 3600);
        assert(t1 == make_local(2026, 12, 9, 8, 0, 0));

        // At 06:00 Wed, rand_val -> offset = 10800s (3h) -> skips 09:00-16:00 pause, lands at 17:00 Wed!
        time_t t2 = schedule_compute_next_wakeup(make_local(2026, 12, 9, 6, 0, 0), &p, 10800);
        assert(t2 == make_local(2026, 12, 9, 17, 0, 0));

        // Never lands inside pause [09:00, 16:00) across thousands of rand values
        p.jokes_per_hour = 1; // 1 per hour
        for (uint32_t r = 0; r < 4000; r += 37) {
            // Inside morning segment at 08:30 -> step carries across pause into >= 16:00
            time_t tw = schedule_compute_next_wakeup(make_local(2026, 12, 9, 8, 30, 0), &p, r);
            struct tm *tmw = localtime(&tw);
            assert(tw > make_local(2026, 12, 9, 8, 30, 0));
            assert(tmw->tm_hour < 9 || tmw->tm_hour >= 16);
            assert(tmw->tm_hour >= 7 && tmw->tm_hour < 21);

            // Inside pause at 12:00 -> lands in [16:00, 21:00)
            time_t tp = schedule_compute_next_wakeup(make_local(2026, 12, 9, 12, 0, 0), &p, r);
            struct tm *tmp = localtime(&tp);
            assert(tmp->tm_mday == 9);
            assert(tmp->tm_hour >= 16 && tmp->tm_hour < 21);
        }
    }

    // 5. Weekend (Sat Dec 12, 2026) with Mon-Fri pause runs continuously all day (including 09:00-16:00)
    {
        ScheduleParams p = default_params();
        p.pause_enabled = 1;
        p.jokes_per_hour = 1; // interval 3600s, min_gap 1800s

        // Saturday 08:30 with rand=0 -> 08:30 + 30m = 09:00 (NOT paused on Saturday!)
        time_t tsat = schedule_compute_next_wakeup(make_local(2026, 12, 12, 8, 30, 0), &p, 0);
        assert(tsat == make_local(2026, 12, 12, 9, 0, 0));

        // Saturday 12:00 with rand=0 -> 12:30 (NOT paused!)
        time_t tsat2 = schedule_compute_next_wakeup(make_local(2026, 12, 12, 12, 0, 0), &p, 0);
        assert(tsat2 == make_local(2026, 12, 12, 12, 30, 0));
    }

    // 6. Weekend worker: pause on Sat & Sun only (bits 0 and 6 = 0x41), Wed runs continuously
    {
        ScheduleParams p = default_params();
        p.pause_enabled = 1;
        p.pause_days_mask = (1 << 0) | (1 << 6); // Sun + Sat
        p.jokes_per_hour = 1;

        // Saturday 08:30 with rand=0 -> step 30m hits 09:00 pause -> jumps to 16:00!
        time_t tsat = schedule_compute_next_wakeup(make_local(2026, 12, 12, 8, 30, 0), &p, 0);
        assert(tsat == make_local(2026, 12, 12, 16, 0, 0));

        // Wednesday 08:30 with rand=0 -> 09:00 (day off, no pause!)
        time_t twed = schedule_compute_next_wakeup(make_local(2026, 12, 9, 8, 30, 0), &p, 0);
        assert(twed == make_local(2026, 12, 9, 9, 0, 0));
    }

    // 7. Pause completely covers active window on weekdays -> advances to Saturday!
    {
        ScheduleParams p = default_params();
        p.win_start = 9;
        p.win_end = 16; // 09:00 - 17:00
        p.pause_enabled = 1;
        p.pause_start = 8;
        p.pause_end = 18; // covers entire weekday window!
        p.pause_days_mask = SCHEDULE_DAYS_WEEKDAYS;

        // Fri Dec 11, 2026 at 10:00 -> jumps to Sat Dec 12 at 09:00 (+0)
        time_t t = schedule_compute_next_wakeup(make_local(2026, 12, 11, 10, 0, 0), &p, 0);
        assert(t == make_local(2026, 12, 12, 9, 0, 0));
    }

    // 8. Pause completely covers ALL 7 days -> returns 0 safely (no infinite loop)
    {
        ScheduleParams p = default_params();
        p.win_start = 9;
        p.win_end = 16;
        p.pause_enabled = 1;
        p.pause_start = 8;
        p.pause_end = 18;
        p.pause_days_mask = SCHEDULE_DAYS_ALL;

        assert(schedule_compute_next_wakeup(make_local(2026, 12, 9, 10, 0, 0), &p, 0) == 0);
    }

    // 9. Overnight active window (22:00 - 02:59) without pause
    {
        ScheduleParams p = default_params();
        p.win_start = 22;
        p.win_end = 2; // ends 03:00
        p.pause_enabled = 0;
        p.jokes_per_hour = 1;

        // At 15:00 -> next active segment is 22:00 today (+0)
        assert(schedule_compute_next_wakeup(make_local(2026, 12, 9, 15, 0, 0), &p, 0)
               == make_local(2026, 12, 9, 22, 0, 0));
        // At 23:45 with rand=0 (step 30m) -> exceeds 24:00, rolls to 00:00 tomorrow (+0)
        assert(schedule_compute_next_wakeup(make_local(2026, 12, 9, 23, 45, 0), &p, 0)
               == make_local(2026, 12, 10, 0, 0, 0));
    }

    // 10. Pause start == pause end means no pause
    {
        ScheduleParams p = default_params();
        p.pause_enabled = 1;
        p.pause_start = 12;
        p.pause_end = 12;
        time_t t = schedule_compute_next_wakeup(make_local(2026, 12, 9, 11, 45, 0), &p, 0);
        assert(t == make_local(2026, 12, 9, 12, 15, 0));
    }

    printf("All schedule unit tests passed!\n");
    return 0;
}
