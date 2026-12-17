/*
 * Working with hash sets (UHSet) and maps (UHMap):
 * counting words with a map, and skipping some via a set.
 *
 * @author Ivano Bilenchi
 *
 * @copyright Copyright (c) 2026 Ivano Bilenchi <https://ivanobilenchi.com>
 * @copyright SPDX-License-Identifier: ISC
 */

#include "ulib.h"
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

// Like UVec, UHSet generates code for each key type: uLib provides builtin
// sets keyed by its own types, such as UHSet(UString). A map reuses all
// of its set's code, and only adds typed access to its values. This defines
// UHMap(UString, ulib_uint), mapping strings to counts.
UHMAP_DECL(UString, ulib_uint)

// Takes ownership of the word: the table keeps it as a key if it is new.
static ulib_ret count_word(UHMap(UString, ulib_uint) * counts, UString word) {
    // uhmap_put adds the key if it is missing, and
    // returns the index of its entry either way.
    ulib_uint i;
    ulib_ret const ret = uhmap_put(UString, ulib_uint, counts, word, &i);
    if (ret != ULIB_OK) ustring_deinit(&word);
    if (ulib_is_err(ret)) return ret;

    // ULIB_NO means the key was already present, so its entry already holds a count.
    ulib_uint count = ret == ULIB_NO ? uhmap_val(UString, ulib_uint, counts, i) : 0;
    uhmap_set_val(UString, ulib_uint, counts, i, ++count);
    return ULIB_OK;
}

static ulib_ret add_word(UHMap(UString, ulib_uint) * counts,
                         UHSet(UString) const *skip, char const *text, size_t len) {
    // Words are slices of the text, and wrapping requires
    // a null-terminated buffer, so they are copied.
    UString word = ustring_copy(text, len);
    if (ustring_is_null(word)) return ULIB_ERR_MEM;

    if (uhset_contains(UString, skip, word)) {
        ustring_deinit(&word);
        return ULIB_OK;
    }

    return count_word(counts, word);
}

static ulib_ret count_words(UHMap(UString, ulib_uint) * counts,
                            UHSet(UString) const *skip, char const *text) {
    while (*text) {
        size_t const len = strcspn(text, " ");

        if (len) {
            ulib_ret const ret = add_word(counts, skip, text, len);
            if (ulib_is_err(ret)) return ret;
        }

        text += len;
        if (*text) ++text;
    }
    return ULIB_OK;
}

static void print_counts(UHMap(UString, ulib_uint) const *counts) {
    // Iteration order is unspecified.
    uhmap_foreach(UString, ulib_uint, counts, it) {
        ulog_info("%s: %" ULIB_UINT_FMT, ustring_data(*it.key), *it.val);
    }
}

static void deinit_counts(UHMap(UString, ulib_uint) * counts) {
    // The map owns its keys, so they must be released before it.
    uhmap_foreach(UString, ulib_uint, counts, it) {
        ustring_deinit(it.key);
    }
    uhmap_deinit(UString, ulib_uint, counts);
}

static ulib_ret add_skipped_words(UHSet(UString) * skip) {
    UString const words[] = {
        ustring_literal("the"),
        ustring_literal("on"),
        ustring_literal("and"),
    };

    for (size_t i = 0; i < ulib_array_count(words); ++i) {
        ulib_ret const ret = uhset_insert(UString, skip, words[i]);
        if (ulib_is_err(ret)) return ret;
    }
    return ULIB_OK;
}

static ulib_ret run(void) {
    // A set only stores keys.
    UHSet(UString) skip = uhset(UString);

    // A map stores keys and values.
    UHMap(UString, ulib_uint) counts = uhmap(UString, ulib_uint);

    ulib_ret ret = add_skipped_words(&skip);
    if (ulib_is_ok(ret)) {
        ret = count_words(&counts, &skip,
                          "the cat sat on the mat and the dog sat on the cat");
    }
    if (ulib_is_ok(ret)) print_counts(&counts);

    deinit_counts(&counts);
    uhset_deinit(UString, &skip);
    return ret;
}

int main(void) {
    if (ulib_is_err(ulib_init())) return EXIT_FAILURE;
    ulib_ret const ret = run();
    if (ulib_is_err(ret)) {
        UString const reason = ulib_ret_to_string(ret);
        ulog_error("%s", ustring_data(reason));
    }
    ulib_deinit();
    return ulib_is_ok(ret) ? EXIT_SUCCESS : EXIT_FAILURE;
}
