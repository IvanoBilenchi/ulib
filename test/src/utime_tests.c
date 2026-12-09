/**
 * @author Ivano Bilenchi
 *
 * @copyright Copyright (c) 2021 Ivano Bilenchi <https://ivanobilenchi.com>
 * @copyright SPDX-License-Identifier: ISC
 */

#include "utime_tests.h"
#include "ulib.h"
#include <math.h>
#include <time.h>

struct utime_test_s {
    utime_ns t;
    utime_unit unit;
    char const *str;
};

void utime_test_ns(void) {
    utime_ns t = utime_get_ns();
    utest_assert_uint(t, <=, utime_get_ns());

    time_t start;
    time_t end;
    t = utime_get_ns();
    time(&start);
    do {
        time(&end);
    } while (difftime(end, start) < 1.1);
    t = utime_get_ns() - t;

    utest_assert_uint(t, >, 1000000000);
    utest_assert_uint(t, <, 2000000000);
}

void utime_test_span_convert(void) {
    utime_ns const ms = utime_span(1, UTIME_MS);

    utest_assert_uint(utime_span_to_floor(ms, UTIME_MS), ==, 1);
    utest_assert_uint(utime_span_to_ceil(ms, UTIME_MS), ==, 1);
    utest_assert_uint(utime_span_to_round(ms, UTIME_MS), ==, 1);
    utest_assert_uint(utime_span_round_down(ms, UTIME_MS), ==, ms);
    utest_assert_uint(utime_span_round_up(ms, UTIME_MS), ==, ms);
    utest_assert_uint(utime_span_round(ms, UTIME_MS), ==, ms);

    utime_ns const just_over = ms + 1;
    utest_assert_uint(utime_span_to_floor(just_over, UTIME_MS), ==, 1);
    utest_assert_uint(utime_span_to_ceil(just_over, UTIME_MS), ==, 2);
    utest_assert_uint(utime_span_to_round(just_over, UTIME_MS), ==, 1);
    utest_assert_uint(utime_span_round_down(just_over, UTIME_MS), ==, ms);
    utest_assert_uint(utime_span_round_up(just_over, UTIME_MS), ==, 2 * ms);
    utest_assert_uint(utime_span_round(just_over, UTIME_MS), ==, ms);

    utime_ns const half = ms + (ms / 2);
    utest_assert_uint(utime_span_to_round(half, UTIME_MS), ==, 2);
    utest_assert_uint(utime_span_round(half, UTIME_MS), ==, 2 * ms);
    utest_assert_uint(utime_span_to_round(half - 1, UTIME_MS), ==, 1);
    utest_assert_uint(utime_span_round(half - 1, UTIME_MS), ==, ms);

    utest_assert_uint(utime_span_to_floor(1, UTIME_MS), ==, 0);
    utest_assert_uint(utime_span_to_ceil(1, UTIME_MS), ==, 1);
    utest_assert_uint(utime_span_to_round(1, UTIME_MS), ==, 0);
    utest_assert_uint(utime_span_round_down(1, UTIME_MS), ==, 0);
    utest_assert_uint(utime_span_round_up(1, UTIME_MS), ==, ms);
    utest_assert_uint(utime_span_round_up(0, UTIME_MS), ==, 0);

    utest_assert_uint(utime_span_to_ceil(7, UTIME_NS), ==, 7);
    utest_assert_uint(utime_span_to_round(7, UTIME_NS), ==, 7);
    utest_assert_uint(utime_span_round_up(7, UTIME_NS), ==, 7);
    utest_assert_uint(utime_span_to_ceil(ms, UTIME_MONTHS), ==, 0);
    utest_assert_uint(utime_span_round_up(ms, UTIME_MONTHS), ==, 0);

    for (unsigned u = UTIME_NS; u <= UTIME_DAYS; ++u) {
        utime_unit const unit = (utime_unit)u;
        unsigned long long const floor = utime_span_to_floor(UTIME_NS_MAX, unit);
        utest_assert_uint(utime_span_to_ceil(UTIME_NS_MAX, unit), >=, floor);
        utest_assert_uint(utime_span_to_round(UTIME_NS_MAX, unit), >=, floor);
        utest_assert_uint(utime_span_round_down(UTIME_NS_MAX, unit), <=, UTIME_NS_MAX);
        utest_assert_uint(utime_span_round_up(UTIME_NS_MAX, unit), >=,
                          utime_span_round_down(UTIME_NS_MAX, unit));
    }
    utest_assert_uint(utime_span_to_ceil(UTIME_NS_MAX, UTIME_US), ==,
                      (UTIME_NS_MAX / UTIME_NS_PER_US) + 1);
    utest_assert_uint(utime_span_round_up(UTIME_NS_MAX, UTIME_US), ==, UTIME_NS_MAX);
    utest_assert_uint(utime_span_round_down(UTIME_NS_MAX, UTIME_US), ==,
                      (UTIME_NS_MAX / UTIME_NS_PER_US) * UTIME_NS_PER_US);
}

void utime_test_interval(void) {
    utest_assert_uint(utime_span(999, UTIME_NANOSECONDS), ==, 999);
    utest_assert_uint(utime_span(1, UTIME_MICROSECONDS), ==, 1000);
    utest_assert_uint(utime_span(1, UTIME_MILLISECONDS), ==, 1000000);
    utest_assert_uint(utime_span(1, UTIME_SECONDS), ==, 1000000000);
    utest_assert_uint(utime_span(1, UTIME_MINUTES), ==, 60000000000);
    utest_assert_uint(utime_span(1, UTIME_HOURS), ==, 3600000000000);
    utest_assert_uint(utime_span(1, UTIME_DAYS), ==, 86400000000000);
    utest_assert_uint(utime_span(90, UTIME_MINUTES), ==, 5400000000000);
    utest_assert_uint(utime_span(UTIME_NS_MAX, UTIME_MICROSECONDS), ==, UTIME_NS_MAX);
    utest_assert_uint(utime_span(UTIME_NS_MAX, UTIME_DAYS), ==, UTIME_NS_MAX);

    utest_assert_uint(utime_span_from(1.5, UTIME_MICROSECONDS), ==, 1500);
    utest_assert_uint(utime_span_from(0.5, UTIME_SECONDS), ==, 500000000);
    utest_assert_uint(utime_span_from(2.0, UTIME_MINUTES), ==, 120000000000);
    utest_assert_uint(utime_span_from(1e30, UTIME_SECONDS), ==, UTIME_NS_MAX);
    utest_assert_float(utime_span_to(999, UTIME_NANOSECONDS), ==, 999.0);
    utest_assert_float(utime_span_to(1500, UTIME_MICROSECONDS), ==, 1.5);
    utest_assert_float(utime_span_to(500000000, UTIME_SECONDS), ==, 0.5);
    utest_assert_float(utime_span_to(86400000000000, UTIME_DAYS), ==, 1.0);
    utest_assert(isnan(utime_span_to(1, UTIME_MONTHS)));
    utest_assert(isnan(utime_span_to(1, UTIME_YEARS)));
    utest_assert_float(utime_span_to(utime_span(90, UTIME_MINUTES), UTIME_HOURS), ==, 1.5);
    utest_assert_float(utime_span_to(utime_span_from(2.5, UTIME_S), UTIME_S), ==, 2.5);

    struct utime_test_s test_data[] = {
        { 999, UTIME_NANOSECONDS, "999.00 ns" },        { 1000, UTIME_MICROSECONDS, "1.00 us" },
        { 999994, UTIME_MICROSECONDS, "999.99 us" },    { 999995, UTIME_MILLISECONDS, "1.00 ms" },
        { 999994999, UTIME_MILLISECONDS, "999.99 ms" }, { 999995000, UTIME_SECONDS, "1.00 s" },
        { 59994999999, UTIME_SECONDS, "59.99 s" },      { 59995000000, UTIME_MINUTES, "1.00 m" },
        { 3599699999999, UTIME_MINUTES, "59.99 m" },    { 3599700000000, UTIME_HOURS, "1.00 h" },
        { 86381999999999, UTIME_HOURS, "23.99 h" },     { 86382000000000, UTIME_DAYS, "1.00 d" },
    };

    for (unsigned i = 0; i < ulib_array_count(test_data); ++i) {
        struct utime_test_s data = test_data[i];
        utest_assert_uint(utime_span_unit_auto(data.t), ==, data.unit);

        UString str = utime_span_to_string(data.t, data.unit);
        utest_assert_string(str, ==, ustring_wrap_cstring(data.str));
        ustring_deinit(&str);
    }
}

void utime_test_date(void) {
    unsigned days_in_month[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    for (unsigned m = 1; m <= 12; ++m) {
        utest_assert_uint(days_in_month[m - 1], ==, utime_days_in_month(1, m));
    }

    utest_assert(utime_is_leap_year(16));
    utest_assert(utime_is_leap_year(2000));
    utest_assert_false(utime_is_leap_year(17));
    utest_assert_false(utime_is_leap_year(1000));

    UTime a = { 2021, 2, 14, 1, 30, 0 };
    UTime b = utime_from_timestamp(utime_to_timestamp(&a));
    utest_assert(utime_equals(&a, &b));

    b.day += 1;

    utest_assert_int(utime_diff(&a, &b, UTIME_SECONDS), ==, -86400);
    utest_assert_int(utime_diff(&a, &b, UTIME_MINUTES), ==, -1440);
    utest_assert_int(utime_diff(&a, &b, UTIME_HOURS), ==, -24);

    b.year -= 2;
    b.month += 5;

    utest_assert_int(utime_diff(&a, &b, UTIME_YEARS), ==, 1);
    utest_assert_int(utime_diff(&a, &b, UTIME_MONTHS), ==, 19);

    utime_add(&b, 19, UTIME_MONTHS);
    utime_add(&a, 24 * 60 * 60, UTIME_SECONDS);
    utest_assert(utime_equals(&a, &b));

    utime_to_timezone(&b, 1, 0);
    utest_assert_int(utime_diff(&a, &b, UTIME_MINUTES), ==, -60);

    utime_to_utc(&b, 2, 31);
    utest_assert_int(utime_diff(&a, &b, UTIME_MINUTES), ==, 91);

    UString str = ustring_literal("abcd");
    utest_assert_false(utime_from_string(&a, &str));

    str = ustring_literal("1990-02-14T14:30:00-1:29");
    utest_assert(utime_from_string(&a, &str));

    b.year = 1990;
    b.month = 2;
    b.day = 14;
    b.hour = 15;
    b.minute = 59;
    b.second = 0;

    utest_assert(utime_equals(&a, &b));

    str = utime_to_string(&b);
    utest_assert_string(str, ==, ustring_literal("1990/02/14-15:59:00"));
    ustring_deinit(&str);

    str = ustring_literal("2024-08-09T08:09:00Z");
    utest_assert(utime_from_string(&a, &str));
    utest_assert_uint(a.month, ==, 8);
    utest_assert_uint(a.day, ==, 9);
    utest_assert_uint(a.hour, ==, 8);
    utest_assert_uint(a.minute, ==, 9);

    str = ustring_literal("2024-00-01T00:00:00Z");
    utest_assert_false(utime_from_string(&a, &str));
    str = ustring_literal("2024-01-00T00:00:00Z");
    utest_assert_false(utime_from_string(&a, &str));

    a.year = 2024;
    a.month = 12;
    utime_add(&a, 0, UTIME_MONTHS);
    utest_assert_int(a.year, ==, 2024);
    utest_assert_uint(a.month, ==, 12);
    utime_add(&a, 1, UTIME_MONTHS);
    utest_assert_int(a.year, ==, 2025);
    utest_assert_uint(a.month, ==, 1);
    utime_add(&a, -1, UTIME_MONTHS);
    utest_assert_int(a.year, ==, 2024);
    utest_assert_uint(a.month, ==, 12);
    utime_add(&a, -14, UTIME_MONTHS);
    utest_assert_int(a.year, ==, 2023);
    utest_assert_uint(a.month, ==, 10);

    a = utime_now();
    b = utime_local();
    utest_assert_int(utime_diff(&a, &b, UTIME_HOURS), <, 48);
}
