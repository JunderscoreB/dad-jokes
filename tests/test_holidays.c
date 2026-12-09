#include <assert.h>
#include <stdio.h>
#include "../src/c/holidays.h"

static void expect_holiday(int y, int m, int d, HolidayId expected) {
    HolidayId actual = holiday_get_active_for_date(y, m, d);
    if (actual != expected) {
        fprintf(stderr, "FAIL %04d-%02d-%02d: expected %d, got %d\n", y, m, d, expected, actual);
        assert(actual == expected);
    }
}

int main(void) {
    // 1. Dynamic Easter Sunday dates (Meeus/Jones/Butcher)
    int em = 0, ed = 0;
    holiday_compute_easter(2026, &em, &ed);
    assert(em == 4 && ed == 5);
    holiday_compute_easter(2027, &em, &ed);
    assert(em == 3 && ed == 28);
    holiday_compute_easter(2028, &em, &ed);
    assert(em == 4 && ed == 16);
    holiday_compute_easter(2029, &em, &ed);
    assert(em == 4 && ed == 1);
    holiday_compute_easter(2024, &em, &ed); // Leap year
    assert(em == 3 && ed == 31);
    holiday_compute_easter(2285, &em, &ed); // Earliest possible Gregorian Easter (Mar 22)
    assert(em == 3 && ed == 22);

    // Easter 6-day lead-up windows (including March -> April boundary)
    expect_holiday(2026, 3, 29, HOLIDAY_NONE);
    expect_holiday(2026, 3, 30, HOLIDAY_EASTER);
    expect_holiday(2026, 3, 31, HOLIDAY_EASTER);
    expect_holiday(2026, 4, 1,  HOLIDAY_EASTER);
    expect_holiday(2026, 4, 5,  HOLIDAY_EASTER);
    expect_holiday(2026, 4, 6,  HOLIDAY_NONE);

    expect_holiday(2027, 3, 21, HOLIDAY_NONE);
    expect_holiday(2027, 3, 22, HOLIDAY_EASTER);
    expect_holiday(2027, 3, 28, HOLIDAY_EASTER);
    expect_holiday(2027, 3, 29, HOLIDAY_NONE);

    expect_holiday(2028, 4, 9,  HOLIDAY_NONE);
    expect_holiday(2028, 4, 10, HOLIDAY_EASTER);
    expect_holiday(2028, 4, 16, HOLIDAY_EASTER);
    expect_holiday(2028, 4, 17, HOLIDAY_NONE);

    // 2029 cross-month Easter (Apr 1 -> window starts Mar 26)
    expect_holiday(2029, 3, 25, HOLIDAY_NONE);
    expect_holiday(2029, 3, 26, HOLIDAY_EASTER);
    expect_holiday(2029, 4, 1,  HOLIDAY_EASTER);
    expect_holiday(2029, 4, 2,  HOLIDAY_NONE);

    // Rare Mar 22 Easter (2285): St. Patrick's keeps Mar 16-17, Easter runs Mar 18-22
    expect_holiday(2285, 3, 16, HOLIDAY_ST_PATRICKS);
    expect_holiday(2285, 3, 17, HOLIDAY_ST_PATRICKS);
    expect_holiday(2285, 3, 18, HOLIDAY_EASTER);
    expect_holiday(2285, 3, 22, HOLIDAY_EASTER);

    // 2. Dynamic Father's Day (3rd Sunday of June)
    assert(holiday_compute_fathers_day(2026) == 21);
    assert(holiday_compute_fathers_day(2027) == 20);
    assert(holiday_compute_fathers_day(2028) == 18); // Leap year

    expect_holiday(2026, 6, 14, HOLIDAY_NONE);
    expect_holiday(2026, 6, 15, HOLIDAY_FATHERS_DAY);
    expect_holiday(2026, 6, 21, HOLIDAY_FATHERS_DAY);
    expect_holiday(2026, 6, 22, HOLIDAY_NONE);

    expect_holiday(2027, 6, 13, HOLIDAY_NONE);
    expect_holiday(2027, 6, 14, HOLIDAY_FATHERS_DAY);
    expect_holiday(2027, 6, 20, HOLIDAY_FATHERS_DAY);
    expect_holiday(2027, 6, 21, HOLIDAY_NONE);

    // 3. Mar 11-17 St. Patrick's / Pi Day precedence
    expect_holiday(2026, 3, 10, HOLIDAY_NONE);
    expect_holiday(2026, 3, 11, HOLIDAY_ST_PATRICKS);
    expect_holiday(2026, 3, 12, HOLIDAY_ST_PATRICKS);
    expect_holiday(2026, 3, 13, HOLIDAY_ST_PATRICKS);
    expect_holiday(2026, 3, 14, HOLIDAY_PI_DAY);
    expect_holiday(2026, 3, 15, HOLIDAY_ST_PATRICKS);
    expect_holiday(2026, 3, 16, HOLIDAY_ST_PATRICKS);
    expect_holiday(2026, 3, 17, HOLIDAY_ST_PATRICKS);
    expect_holiday(2026, 3, 18, HOLIDAY_NONE);

    // 4. Valentine's Day (Feb 8-14) + Leap day
    expect_holiday(2028, 2, 7,  HOLIDAY_NONE);
    expect_holiday(2028, 2, 8,  HOLIDAY_VALENTINES);
    expect_holiday(2028, 2, 14, HOLIDAY_VALENTINES);
    expect_holiday(2028, 2, 15, HOLIDAY_NONE);
    expect_holiday(2028, 2, 29, HOLIDAY_NONE);

    // 5. Star Wars Day (May 4 only)
    expect_holiday(2026, 5, 3, HOLIDAY_NONE);
    expect_holiday(2026, 5, 4, HOLIDAY_STAR_WARS_DAY);
    expect_holiday(2026, 5, 5, HOLIDAY_NONE);

    // 6. Month-long windows: Halloween (Oct 1-31), Thanksgiving (Nov 1-30), Christmas (Dec 1-25)
    expect_holiday(2026, 9,  30, HOLIDAY_NONE);
    expect_holiday(2026, 10, 1,  HOLIDAY_HALLOWEEN);
    expect_holiday(2026, 10, 31, HOLIDAY_HALLOWEEN);
    expect_holiday(2026, 11, 1,  HOLIDAY_THANKSGIVING);
    expect_holiday(2026, 11, 30, HOLIDAY_THANKSGIVING);
    expect_holiday(2026, 12, 1,  HOLIDAY_CHRISTMAS);
    expect_holiday(2026, 12, 25, HOLIDAY_CHRISTMAS);

    // 7. New Year's crossover (Dec 26 - Jan 3)
    expect_holiday(2026, 12, 26, HOLIDAY_NEW_YEARS);
    expect_holiday(2026, 12, 31, HOLIDAY_NEW_YEARS);
    expect_holiday(2027, 1,  1,  HOLIDAY_NEW_YEARS);
    expect_holiday(2027, 1,  3,  HOLIDAY_NEW_YEARS);
    expect_holiday(2027, 1,  4,  HOLIDAY_NONE);

    // 8. Random non-holiday dates
    expect_holiday(2026, 7, 4, HOLIDAY_NONE);
    expect_holiday(2026, 8, 15, HOLIDAY_NONE);

    // 9. Per-holiday non-repeating bitmask cycle tests
    uint32_t rng = 0x12345678U;
    #define NEXT_RAND() (rng = rng * 1664525U + 1013904223U)

    // 9a. 5 full cycles of 30 jokes: zero repeats within any cycle, zero boundary repeats
    {
        HolidayBankState st;
        holiday_bank_state_init(&st);
        assert(holiday_bank_unseen_count(&st, 30) == 30);

        uint16_t prev = HOLIDAY_IDX_NONE;
        for (int cycle = 0; cycle < 5; cycle++) {
            uint8_t seen[30] = {0};
            for (int step = 0; step < 30; step++) {
                uint16_t idx = holiday_bank_draw_next(&st, 30, NEXT_RAND());
                assert(idx < 30);
                assert(seen[idx] == 0);
                if (step == 0 && prev != HOLIDAY_IDX_NONE) {
                    assert(idx != prev); // No back-to-back repeat across cycle boundary
                }
                seen[idx] = 1;
                prev = idx;
                assert(holiday_bank_unseen_count(&st, 30) == (uint16_t)(29 - step));
            }
            for (int i = 0; i < 30; i++) {
                assert(seen[i] == 1);
            }
        }
    }

    // 9b. Small banks: count == 1 and count == 2
    {
        HolidayBankState st;
        holiday_bank_state_init(&st);
        for (int i = 0; i < 5; i++) {
            assert(holiday_bank_draw_next(&st, 1, NEXT_RAND()) == 0);
        }

        holiday_bank_state_init(&st);
        uint16_t prev = holiday_bank_draw_next(&st, 2, NEXT_RAND());
        for (int i = 0; i < 10; i++) {
            uint16_t cur = holiday_bank_draw_next(&st, 2, NEXT_RAND());
            assert(cur < 2 && cur != prev);
            prev = cur;
        }
    }

    // 9c. Full 128-bit bank boundary test
    {
        HolidayBankState st;
        holiday_bank_state_init(&st);
        uint8_t seen[128] = {0};
        for (int step = 0; step < 128; step++) {
            uint16_t idx = holiday_bank_draw_next(&st, 128, NEXT_RAND());
            assert(idx < 128 && seen[idx] == 0);
            seen[idx] = 1;
        }
        assert(holiday_bank_unseen_count(&st, 128) == 0);
        uint16_t last = st.current_idx;
        uint16_t next = holiday_bank_draw_next(&st, 128, NEXT_RAND());
        assert(next < 128 && next != last);
    }

    // 9d. holiday_bank_ensure_current idempotency
    {
        HolidayBankState st;
        holiday_bank_state_init(&st);
        bool changed = false;
        uint16_t first = holiday_bank_ensure_current(&st, 30, NEXT_RAND(), &changed);
        assert(changed == true && first < 30);
        assert(holiday_bank_unseen_count(&st, 30) == 29);

        uint16_t again = holiday_bank_ensure_current(&st, 30, NEXT_RAND(), &changed);
        assert(changed == false && again == first);
        assert(holiday_bank_unseen_count(&st, 30) == 29);
    }

    // 9e. Growing bank mid-cycle preserves seen progress; shrinking bank stays in bounds
    {
        HolidayBankState st;
        holiday_bank_state_init(&st);
        uint8_t seen[35] = {0};
        for (int i = 0; i < 10; i++) {
            uint16_t idx = holiday_bank_draw_next(&st, 30, NEXT_RAND());
            assert(idx < 30 && seen[idx] == 0);
            seen[idx] = 1;
        }
        // Bank grows from 30 -> 35: remaining 25 unseen jokes must all appear before any repeat
        assert(holiday_bank_unseen_count(&st, 35) == 25);
        for (int i = 0; i < 25; i++) {
            uint16_t idx = holiday_bank_draw_next(&st, 35, NEXT_RAND());
            assert(idx < 35 && seen[idx] == 0);
            seen[idx] = 1;
        }
        for (int i = 0; i < 35; i++) {
            assert(seen[i] == 1);
        }

        // Shrinking bank: current_idx out of bounds recovers cleanly
        st.current_idx = 34;
        bool changed = false;
        uint16_t recovered = holiday_bank_ensure_current(&st, 20, NEXT_RAND(), &changed);
        assert(changed == true && recovered < 20);
    }

    #undef NEXT_RAND

    // 10. Holiday favorite bitmask index mapping
    {
        uint16_t base = 1000;
        assert(holiday_get_fav_bit_index(HOLIDAY_NONE, 0, base) == -1);
        assert(holiday_get_fav_bit_index(HOLIDAY_COUNT, 0, base) == -1);
        assert(holiday_get_fav_bit_index(HOLIDAY_CHRISTMAS, 0, base) == 1000);
        assert(holiday_get_fav_bit_index(HOLIDAY_CHRISTMAS, NUM_HOLIDAY_JOKES_CHRISTMAS - 1, base) == 1000 + NUM_HOLIDAY_JOKES_CHRISTMAS - 1);
        assert(holiday_get_fav_bit_index(HOLIDAY_CHRISTMAS, NUM_HOLIDAY_JOKES_CHRISTMAS, base) == -1);
        assert(holiday_get_fav_bit_index(HOLIDAY_THANKSGIVING, 0, base) == 1000 + NUM_HOLIDAY_JOKES_CHRISTMAS);
        assert(holiday_get_fav_bit_index(HOLIDAY_FATHERS_DAY, NUM_HOLIDAY_JOKES_FATHERS_DAY - 1, base) == 1000 + TOTAL_HOLIDAY_JOKES - 1);
    }

    printf("All holiday date and cycle tests passed!\n");
    return 0;
}
