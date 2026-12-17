/*
 * Working with hash tables (UHash): counting
 * words with a map, and skipping some via a set.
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

// Like UVec, UHash generates a distinct type for each key and value
// type. uLib provides builtin tables keyed by its own types, such
// as UHash(UString), whose values are void pointers. This generates
// a static WordCount table type, mapping strings to counts.
UHASH_INIT(WordCount, UString, ulib_uint, ustring_hash, ustring_equals)

// Takes ownership of the word: the table keeps it as a key if it is new.
static ulib_ret count_word(UHash(WordCount) *counts, UString word) {
    // uhash_put adds the key if it is missing, and
    // returns the index of its entry either way.
    ulib_uint i;
    ulib_ret const ret = uhash_put(WordCount, counts, word, &i);
    if (ret != ULIB_OK) ustring_deinit(&word);
    if (ulib_is_err(ret)) return ret;

    // ULIB_NO means the key was already present, so its entry already holds a count.
    ulib_uint count = ret == ULIB_NO ? uhmap_val(WordCount, counts, i) : 0;
    uhmap_set_val(WordCount, counts, i, ++count);
    return ULIB_OK;
}

static ulib_ret add_word(UHash(WordCount) *counts, UHash(UString) const *skip,
                         char const *text, size_t len) {
    // Words are slices of the text, and wrapping requires
    // a null-terminated buffer, so they are copied.
    UString word = ustring_copy(text, len);
    if (ustring_is_null(word)) return ULIB_ERR_MEM;

    if (uhash_contains(UString, skip, word)) {
        ustring_deinit(&word);
        return ULIB_OK;
    }

    return count_word(counts, word);
}

static ulib_ret
count_words(UHash(WordCount) *counts, UHash(UString) const *skip, char const *text) {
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

static void print_counts(UHash(WordCount) const *counts) {
    // Iteration order is unspecified.
    uhash_foreach (WordCount, counts, it) {
        ulog_info("%s: %" ULIB_UINT_FMT, ustring_data(*it.key), *it.val);
    }
}

static void deinit_counts(UHash(WordCount) *counts) {
    // The table owns its keys, so they must be released before it.
    uhash_foreach (WordCount, counts, it) {
        ustring_deinit(it.key);
    }
    uhash_deinit(WordCount, counts);
}

static ulib_ret add_skipped_words(UHash(UString) *skip) {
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
    // A table created via uhset is a set: it only stores keys.
    UHash(UString) skip = uhset(UString);

    // A table created via uhmap is a map: it stores keys and values.
    UHash(WordCount) counts = uhmap(WordCount);

    ulib_ret ret = add_skipped_words(&skip);
    if (ulib_is_ok(ret)) {
        ret = count_words(&counts, &skip,
                          "the cat sat on the mat and the dog sat on the cat");
    }
    if (ulib_is_ok(ret)) print_counts(&counts);

    deinit_counts(&counts);
    uhash_deinit(UString, &skip);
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
