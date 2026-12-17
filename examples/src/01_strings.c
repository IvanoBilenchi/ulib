/*
 * Working with immutable strings (UString) and
 * building them with string buffers (UStrBuf).
 *
 * @author Ivano Bilenchi
 *
 * @copyright Copyright (c) 2026 Ivano Bilenchi <https://ivanobilenchi.com>
 * @copyright SPDX-License-Identifier: ISC
 */

#include "ulib.h"
#include <stddef.h>
#include <stdlib.h>

static UString separator(size_t i, size_t count) {
    if (i == 0) return ustring_empty;
    if (i + 1 < count) return ustring_literal(", ");
    return ustring_literal(" and ");
}

// Returns the words in a human readable list, e.g. "a, b and c".
static UString list_words(UString const *words, size_t count) {
    // String buffers are growable, and are meant
    // for building strings piece by piece.
    UStrBuf buf = ustrbuf();

    for (size_t i = 0; i < count; ++i) {
        if (ulib_is_err(ustrbuf_append_string(&buf, separator(i, count))) ||
            ulib_is_err(ustrbuf_append_string(&buf, words[i]))) {
            ustrbuf_deinit(&buf);
            return ustring_null;
        }
    }

    // The buffer is consumed, and its contents moved to the returned string.
    return ustrbuf_to_string(&buf);
}

static bool query(UString string) {
    ulog_info("\"%s\" is %" ULIB_UINT_FMT " characters long", ustring_data(string),
              ustring_length(string));

    // Search functions return the length of the string if the needle is not found.
    UString const needle = ustring_literal("uLib");
    ulib_uint const idx = ustring_find(string, needle);

    if (idx < ustring_length(string)) {
        ulog_info("\"%s\" found at index %" ULIB_UINT_FMT, ustring_data(needle),
                  idx);
    }

    // Functions that return new strings may allocate them on the heap, returning a
    // null string on failure. Their results must be released via ustring_deinit.
    UString upper = ustring_to_upper(string);
    if (ustring_is_null(upper)) return false;
    ulog_info("Uppercase: %s", ustring_data(upper));
    ustring_deinit(&upper);

    return true;
}

static bool run(void) {
    // Wrapping a literal does not allocate: the string
    // just references it, and must not be deinitialized.
    UString const greeting = ustring_literal("Hello, uLib!");
    if (!query(greeting)) return false;

    UString copy = ustring_copy_literal("Hello, uLib!");
    if (ustring_is_null(copy)) return false;
    ulog_info("Copy equals original: %s",
              ustring_equals(copy, greeting) ? "yes" : "no");
    ustring_deinit(&copy);

    UString formatted = ustring_with_format("%d + %d = %d", 2, 2, 4);
    if (ustring_is_null(formatted)) return false;
    ulog_info("Formatted: %s", ustring_data(formatted));
    ustring_deinit(&formatted);

    UString const words[] = {
        ustring_literal("strings"),
        ustring_literal("vectors"),
        ustring_literal("hash tables"),
    };
    UString list = list_words(words, ulib_array_count(words));
    if (ustring_is_null(list)) return false;
    ulog_info("uLib has %s", ustring_data(list));
    ustring_deinit(&list);

    return true;
}

int main(void) {
    if (ulib_is_err(ulib_init())) return EXIT_FAILURE;
    bool const ok = run();
    if (!ok) ulog_error("Out of memory");
    ulib_deinit();
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
