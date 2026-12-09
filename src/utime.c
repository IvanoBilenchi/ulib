/**
 * @author Ivano Bilenchi
 *
 * @copyright Copyright (c) 2021 Ivano Bilenchi <https://ivanobilenchi.com>
 * @copyright SPDX-License-Identifier: ISC
 *
 * @note Parts of the algorithms are from: http://howardhinnant.github.io/date_algorithms.html
 */

#include "utime.h"
#include "uattrs.h"
#include "ulib_ret.h"
#include "unumber.h"
#include "uplatform.h"
#include "ustrbuf.h"
#include "ustream.h"
#include "ustring.h"
#include "utime_p.h"
#include "uutils.h"
#include "uwarning.h"
#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <time.h>

enum {
    MILLIS_PER_SECOND = 1000U,
    MICROS_PER_SECOND = 1000000U,
    NANOS_PER_SECOND = 1000000000U,
    SECONDS_PER_MINUTE = 60U,
    MINUTES_PER_HOUR = 60U,
    HOURS_PER_DAY = 24U,
    DAYS_PER_YEAR = 365U,
    MONTHS_PER_YEAR = 12U,
};

#define SECONDS_PER_HOUR (SECONDS_PER_MINUTE * MINUTES_PER_HOUR)
#define SECONDS_PER_DAY (SECONDS_PER_HOUR * HOURS_PER_DAY)

// Zephyr claims a POSIX environment, since its native simulator picks up the host's <unistd.h>,
// but builds in a strict ISO C mode in which its C library does not declare localtime_r, and does
// not take the feature test macros above. It uses the locked fallback below instead.
#if ULIB_OS_IS_POSIX && !ULIB_OS_IS_ZEPHYR

static bool local_time(time_t const *ts, struct tm *out) {
    return localtime_r(ts, out) != NULL;
}

ulib_ret p_utime_init(void) {
    return ULIB_OK;
}

void p_utime_deinit(void) {}

#elif ULIB_OS_IS_WIN

static bool local_time(time_t const *ts, struct tm *out) {
    return localtime_s(out, ts) == 0;
}

ulib_ret p_utime_init(void) {
    return ULIB_OK;
}

void p_utime_deinit(void) {}

#else

#include "ulock.h"

static ULock local_time_lock = ulib_zero_init;

static bool local_time(time_t const *ts, struct tm *out) {
    bool ok = false;
    ulock_with (&local_time_lock) {
        struct tm const *tm = localtime(ts);
        if (tm) {
            *out = *tm;
            ok = true;
        }
    }
    return ok;
}

ulib_ret p_utime_init(void) {
    return ulock(&local_time_lock);
}

void p_utime_deinit(void) {
    ulock_deinit(&local_time_lock);
}

#endif

bool utime_equals(UTime const *a, UTime const *b) {
    return a->year == b->year && a->month == b->month && a->day == b->day && a->hour == b->hour &&
           a->minute == b->minute && a->second == b->second;
}

ULIB_CONST
ULIB_INLINE
long long utime_ymd_to_days(long long y, unsigned m, unsigned d) {
    y -= m <= 2;
    long long const era = (y >= 0 ? y : y - 399) / 400;
    unsigned const yoe = (unsigned)(y - (era * 400));
    unsigned const doy = (((153 * (m > 2 ? m - 3 : m + 9)) + 2) / 5) + d - 1;
    unsigned const doe = (yoe * 365) + (yoe / 4) - (yoe / 100) + doy;
    return (era * 146097) + (long long)doe - 719468;
}

utime_stamp utime_to_timestamp(UTime const *time) {
    utime_stamp ts = utime_ymd_to_days(time->year, time->month, time->day) * SECONDS_PER_DAY;
    ts += (utime_stamp)time->hour * SECONDS_PER_HOUR;
    ts += (utime_stamp)time->minute * SECONDS_PER_MINUTE;
    ts += (utime_stamp)time->second;
    return ts;
}

ULIB_INLINE
void utime_days_to_ymd(long long days, long long *oy, unsigned *om, unsigned *od) {
    days += 719468;
    long long const era = (days >= 0 ? days : days - 146096) / 146097;
    unsigned const doe = (unsigned)(days - (era * 146097));
    unsigned const yoe = (doe - (doe / 1460) + (doe / 36524) - (doe / 146096)) / 365;
    long long const y = (long long)yoe + (era * 400);
    unsigned const doy = doe - ((365 * yoe) + (yoe / 4) - (yoe / 100));
    unsigned const mp = ((5 * doy) + 2) / 153;
    *od = doy - (((153 * mp) + 2) / 5) + 1;
    *om = mp < 10 ? mp + 3 : mp - 9;
    *oy = y + (*om <= 2);
}

// GCC flags every store into a bit-field narrower than the stored type, even of range checked
// values. These are the only functions that store into the fields of a UTime.
ULIB_SUPPRESS_ONE(GCC, "-Wconversion")

static UTime utime_make(long long year, unsigned month, unsigned day, unsigned hour,
                        unsigned minute, unsigned second) {
    return (UTime){ year, month, day, hour, minute, second };
}

static void utime_add_years(UTime *time, long long quantity) {
    time->year += quantity;
}

static void utime_add_months(UTime *time, long long quantity) {
    long long const months = (long long)time->month - 1 + quantity;
    long long years = months / MONTHS_PER_YEAR;
    long long month = months % MONTHS_PER_YEAR;
    if (month < 0) {
        month += MONTHS_PER_YEAR;
        --years;
    }
    utime_add_years(time, years);
    time->month = (unsigned)month + 1;
}

ULIB_SUPPRESS_END(GCC)

UTime utime_now(void) {
    return utime_from_timestamp(utime_get_timestamp());
}

UTime utime_local(void) {
    time_t timestamp = time(NULL);
    struct tm time;
    if (!local_time(&timestamp, &time)) return utime_from_timestamp((utime_stamp)timestamp);
    return utime_make((long long)time.tm_year + 1900, (unsigned)time.tm_mon + 1,
                      (unsigned)time.tm_mday, (unsigned)time.tm_hour, (unsigned)time.tm_min,
                      (unsigned)time.tm_sec);
}

UTime utime_from_timestamp(utime_stamp ts) {
    long long days = ts / SECONDS_PER_DAY;
    long long secs = ts % SECONDS_PER_DAY;

    if (secs < 0) {
        secs += SECONDS_PER_DAY;
        days -= 1;
    }

    long long year;
    unsigned month;
    unsigned day;
    utime_days_to_ymd(days, &year, &month, &day);

    unsigned const s = (unsigned)secs;
    return utime_make(year, month, day, s / SECONDS_PER_HOUR,
                      s / SECONDS_PER_MINUTE % MINUTES_PER_HOUR, s % SECONDS_PER_MINUTE);
}

void utime_add(UTime *time, long long quantity, utime_unit unit) {
    switch (unit) {
        case UTIME_YEARS: utime_add_years(time, quantity); return;
        case UTIME_MONTHS: utime_add_months(time, quantity); return;
        case UTIME_DAYS: quantity *= SECONDS_PER_DAY; break;
        case UTIME_HOURS: quantity *= SECONDS_PER_HOUR; break;
        case UTIME_MINUTES: quantity *= SECONDS_PER_MINUTE; break;
        case UTIME_SECONDS:
        default: break;
        case UTIME_MILLISECONDS: quantity /= MILLIS_PER_SECOND; break;
        case UTIME_MICROSECONDS: quantity /= MICROS_PER_SECOND; break;
        case UTIME_NANOSECONDS: quantity /= NANOS_PER_SECOND; break;
    }

    *time = utime_from_timestamp(utime_to_timestamp(time) + quantity);
}

ULIB_CONST
ULIB_INLINE
long long utime_tz_offset_minutes(int h, unsigned m) {
    return ((long long)h * MINUTES_PER_HOUR) + (h >= 0 ? m : -(long long)m);
}

void utime_to_utc(UTime *time, int tz_hour, unsigned tz_minute) {
    utime_add(time, -utime_tz_offset_minutes(tz_hour, tz_minute), UTIME_MINUTES);
}

void utime_to_timezone(UTime *time, int tz_hour, unsigned tz_minute) {
    utime_add(time, utime_tz_offset_minutes(tz_hour, tz_minute), UTIME_MINUTES);
}

long long utime_diff(UTime const *a, UTime const *b, utime_unit unit) {
    if (unit == UTIME_MONTHS || unit == UTIME_YEARS) {
        long long const m_delta = (long long)a->month - (long long)b->month;
        long long const y_delta = a->year - b->year;
        long long const months = (y_delta * MONTHS_PER_YEAR) + m_delta;
        return unit == UTIME_MONTHS ? months : months / MONTHS_PER_YEAR;
    }

    utime_stamp diff = utime_to_timestamp(a) - utime_to_timestamp(b);

    switch (unit) {
        case UTIME_DAYS: return diff / SECONDS_PER_DAY;
        case UTIME_HOURS: return diff / SECONDS_PER_HOUR;
        case UTIME_MINUTES: return diff / SECONDS_PER_MINUTE;
        case UTIME_SECONDS:
        default: return diff;
        case UTIME_MILLISECONDS: return diff * MILLIS_PER_SECOND;
        case UTIME_MICROSECONDS: return diff * MICROS_PER_SECOND;
        case UTIME_NANOSECONDS: return diff * NANOS_PER_SECOND;
    }
}

UString utime_to_string(UTime const *time) {
    UOStream stream;
    UStrBuf buf = ustrbuf();

    if (uostream_to_strbuf(&stream, &buf) || uostream_write_time(&stream, time, NULL)) {
        ustrbuf_deinit(&buf);
        return ustring_null;
    }

    return ustrbuf_to_string(&buf);
}

bool utime_from_string(UTime *time, UString const *string) {
    char *cur = (char *)ustring_data(*string);
    char *next;
    char const *const end = cur + ustring_length(*string);

    // Year
    long long y = strtoll(cur, &next, 10);
    if (next == end || next == cur) return false;

    // Month
    cur = next + 1;
    unsigned long m = strtoul(cur, &next, 10);
    if (next == end || next == cur || !m || m > MONTHS_PER_YEAR) return false;

    // Day
    cur = next + 1;
    unsigned long d = strtoul(cur, &next, 10);
    if (next == end || next == cur || !d || d > utime_days_in_month(y, (unsigned)m)) return false;

    // Hour
    cur = next + 1;
    unsigned long h = strtoul(cur, &next, 10);
    if (next == end || next == cur || h >= HOURS_PER_DAY) return false;

    // Minute
    cur = next + 1;
    unsigned long min = strtoul(cur, &next, 10);
    if (next == end || next == cur || min >= MINUTES_PER_HOUR) return false;

    // Second
    cur = next + 1;
    unsigned long s = strtoul(cur, &next, 10);
    if (next == cur || s >= SECONDS_PER_MINUTE) return false;

    *time = utime_make(y, (unsigned)m, (unsigned)d, (unsigned)h, (unsigned)min, (unsigned)s);

    cur = next;

    if (cur < end) {
        // Timezone
        if (cur == end - 1) return *cur == 'Z' || *cur == 'z';

        next = NULL;
        long tzh = strtol(cur, &next, 10);
        if (next == end || next == cur || ulib_abs(tzh) > 14) return false;

        cur = next + 1;
        min = strtoul(cur, &next, 10);
        if (next != end || next == cur || min >= MINUTES_PER_HOUR) return false;

        utime_to_utc(time, (int)tzh, (unsigned)min);
    }

    return true;
}

#define FMT_FDIGITS 2 // NOLINT(modernize-macro-to-enum)
#define UNIT_DIV (utime_ns)(ULIB_MACRO_CONCAT(2e, FMT_FDIGITS))

static utime_ns const unit_ns[] = {
    [UTIME_NS] = 1,
    [UTIME_US] = UTIME_NS_PER_US,
    [UTIME_MS] = UTIME_NS_PER_MS,
    [UTIME_S] = UTIME_NS_PER_S,
    [UTIME_MINUTES] = UTIME_NS_PER_MINUTE,
    [UTIME_HOURS] = UTIME_NS_PER_HOUR,
    [UTIME_DAYS] = UTIME_NS_PER_DAY,
    [UTIME_MONTHS] = UTIME_NS_MAX,
    [UTIME_YEARS] = UTIME_NS_MAX,
};

static utime_ns const unit_max_ns[] = {
    [UTIME_NS] = UTIME_NS_MAX,
    [UTIME_US] = UTIME_NS_MAX / UTIME_NS_PER_US,
    [UTIME_MS] = UTIME_NS_MAX / UTIME_NS_PER_MS,
    [UTIME_S] = UTIME_NS_MAX / UTIME_NS_PER_S,
    [UTIME_MINUTES] = UTIME_NS_MAX / UTIME_NS_PER_MINUTE,
    [UTIME_HOURS] = UTIME_NS_MAX / UTIME_NS_PER_HOUR,
    [UTIME_DAYS] = UTIME_NS_MAX / UTIME_NS_PER_DAY,
    [UTIME_MONTHS] = 0,
    [UTIME_YEARS] = 0,
};

utime_unit utime_span_unit_auto(utime_ns t) {
    utime_unit unit = UTIME_MICROSECONDS;
    while (t > unit_ns[unit] - (unit_ns[unit - 1] / UNIT_DIV) - 1) ++unit;
    return (utime_unit)(unit - 1);
}

utime_ns utime_span(unsigned long long quantity, utime_unit unit) {
    if (quantity > unit_max_ns[unit]) return UTIME_NS_MAX;
    return (utime_ns)quantity * unit_ns[unit];
}

utime_ns utime_span_from(double quantity, utime_unit unit) {
    if (quantity > (double)unit_max_ns[unit]) return UTIME_NS_MAX;
    return (utime_ns)(quantity * (double)unit_ns[unit]);
}

double utime_span_to(utime_ns t, utime_unit unit) {
    if (unit > UTIME_DAYS) return (double)NAN;
    if (unit <= UTIME_NANOSECONDS) return (double)t;
    return (double)t / (double)unit_ns[unit];
}

unsigned long long utime_span_to_floor(utime_ns t, utime_unit unit) {
    if (unit > UTIME_DAYS) return 0;
    return ulib_div_floor(t, unit_ns[unit]);
}

unsigned long long utime_span_to_ceil(utime_ns t, utime_unit unit) {
    if (unit > UTIME_DAYS) return 0;
    return ulib_div_ceil(t, unit_ns[unit]);
}

unsigned long long utime_span_to_round(utime_ns t, utime_unit unit) {
    if (unit > UTIME_DAYS) return 0;
    return ulib_div_round(t, unit_ns[unit]);
}

utime_ns utime_span_round(utime_ns t, utime_unit unit) {
    return utime_span(utime_span_to_round(t, unit), unit);
}

utime_ns utime_span_round_up(utime_ns t, utime_unit unit) {
    return utime_span(utime_span_to_ceil(t, unit), unit);
}

utime_ns utime_span_round_down(utime_ns t, utime_unit unit) {
    return utime_span(utime_span_to_floor(t, unit), unit);
}

UString utime_span_to_string(utime_ns t, utime_unit unit) {
    UOStream stream;
    UStrBuf buf = ustrbuf();

    if (uostream_to_strbuf(&stream, &buf) ||
        uostream_write_time_span(&stream, t, unit, FMT_FDIGITS, NULL)) {
        ustrbuf_deinit(&buf);
        return ustring_null;
    }

    return ustrbuf_to_string(&buf);
}

utime_stamp utime_get_timestamp(void) {
    return (utime_stamp)time(NULL);
}

// clang-format off

#if ULIB_OS_IS_WIN
    #include <windows.h>

    utime_ns utime_get_ns(void) {
        LARGE_INTEGER freq;
        LARGE_INTEGER count;
        if (!QueryPerformanceFrequency(&freq) || !QueryPerformanceCounter(&count)) return 0;
        utime_ns const f = (utime_ns)freq.QuadPart;
        utime_ns const c = (utime_ns)count.QuadPart;
        return ((c / f) * UTIME_NS_PER_S) + ((c % f) * UTIME_NS_PER_S / f);
    }
#elif ULIB_OS_IS_ARDUINO
    #include <Arduino.h>

    utime_ns utime_get_ns(void) {
        return (utime_ns)micros() * 1000;
    }
#elif ULIB_OS_IS_ZEPHYR
    #include <zephyr/drivers/timer/system_timer.h>
    #include <zephyr/kernel.h>
    #include <zephyr/sys/time_units.h>
    #include <zephyr/sys/util_macro.h>

    utime_ns utime_get_ns(void) {
    #if IS_ENABLED(CONFIG_TIMER_HAS_64BIT_CYCLE_COUNTER)
        utime_ns const cycles = (utime_ns)k_cycle_get_64();
        return (utime_ns)k_cyc_to_ns_floor64(cycles);
    #else
        utime_ns const ticks = (utime_ns)k_uptime_ticks();
        return (utime_ns)k_ticks_to_ns_floor64(ticks);
    #endif
    }
#elif ULIB_OS_IS_APPLE
    // The only clock os_sync_wait_on_address_with_deadline accepts, so deadlines can use it.
    utime_ns utime_get_ns(void) {
        return clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
    }
#elif defined(TIME_UTC) || defined(CLOCK_MONOTONIC)
    // Absolute futex deadlines on Linux and FreeBSD are measured against CLOCK_MONOTONIC.
    #ifdef CLOCK_MONOTONIC
        #define p_get_timespec(t) clock_gettime(CLOCK_MONOTONIC, t)
    #else
        #define p_get_timespec(t) timespec_get(t, TIME_UTC)
    #endif

    utime_ns utime_get_ns(void) {
        struct timespec ts;
        p_get_timespec(&ts);
        return ((utime_ns)ts.tv_sec * UTIME_NS_PER_S) + (utime_ns)ts.tv_nsec;
    }
#else
    #include "uwarning.h"
    utime_ns utime_get_ns(void) {
        return 0;
    }
#endif
