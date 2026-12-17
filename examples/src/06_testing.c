/*
 * Writing unit tests with uLib's testing utilities (utest.h).
 *
 * @author Ivano Bilenchi
 *
 * @copyright Copyright (c) 2026 Ivano Bilenchi <https://ivanobilenchi.com>
 * @copyright SPDX-License-Identifier: ISC
 */

#include "ulib.h"
#include <stddef.h>
#include <string.h>

// The functions under test read settings from "key=value" lines. They return ULIB_NO
// if the line does not set the specified key, and an error if the value is invalid.

static char const *raw_value(char const *line, char const *key) {
    size_t const key_length = strlen(key);
    if (strncmp(line, key, key_length) != 0 || line[key_length] != '=') return NULL;
    return line + key_length + 1;
}

static ulib_ret setting_int(char const *line, char const *key, ulib_int *value) {
    char const *raw = raw_value(line, key);
    if (!raw) return ULIB_NO;
    return ustring_to_int(ustring_wrap_cstring(raw), value, 10);
}

static ulib_ret setting_bool(char const *line, char const *key, bool *value) {
    char const *raw = raw_value(line, key);
    if (!raw) return ULIB_NO;

    UString const string = ustring_wrap_cstring(raw);
    bool const on = ustring_equals(string, ustring_literal("on"));
    if (!on && !ustring_equals(string, ustring_literal("off"))) return ULIB_ERR;

    *value = on;
    return ULIB_OK;
}

// Tests are functions with no parameters and no return
// value. A failed assertion logs the reason and the location
// of the failure, then returns from the test function.

static void int_found(void) {
    ulib_int value;
    utest_assert_ok(setting_int("threads=8", "threads", &value));
    utest_assert_int(value, ==, 8);
}

static void int_key_not_found(void) {
    ulib_int value;
    utest_assert_ret(setting_int("threads=8", "thread", &value), ULIB_NO);
    utest_assert_ret(setting_int("threads=8", "workers", &value), ULIB_NO);
    utest_assert_ret(setting_int("threads", "threads", &value), ULIB_NO);
}

static void int_invalid_value(void) {
    ulib_int value;
    utest_assert(ulib_is_err(setting_int("threads=many", "threads", &value)));
    utest_assert(ulib_is_err(setting_int("threads=", "threads", &value)));
}

static void bool_found(void) {
    bool value;
    utest_assert_ok(setting_bool("color=on", "color", &value));
    utest_assert(value);
    utest_assert_ok(setting_bool("color=off", "color", &value));
    utest_assert_false(value);
}

static void bool_invalid_value(void) {
    bool value;
    utest_assert_ret(setting_bool("color=yes", "color", &value), ULIB_ERR);
    utest_assert_ret(setting_bool("color=", "color", &value), ULIB_ERR);
}

// Defines main, which initializes uLib, runs the tests, and returns EXIT_FAILURE if
// any fail. Memory leaks also count as failures, if uLib is built with ULIB_LEAKS.
utest_main({
    // Tests run in named batches, each reporting how many of its tests passed.
    utest_run("setting_int", int_found, int_key_not_found, int_invalid_value);
    utest_run("setting_bool", bool_found, bool_invalid_value);
})
