/*
 * Working with vectors (UVec): builtin vector
 * types, and defining vectors of your own types.
 *
 * @author Ivano Bilenchi
 *
 * @copyright Copyright (c) 2026 Ivano Bilenchi <https://ivanobilenchi.com>
 * @copyright SPDX-License-Identifier: ISC
 */

#include "ulib.h"
#include <stddef.h>
#include <stdlib.h>

// UVec is a set of macros that generate a distinct vector type, and its functions,
// for each element type. uLib provides builtin vectors of its own types, such as
// ulib_int and UString. Vectors of other types must be generated before use,
// unless you settle for UVec(ulib_ptr), which stores untyped void pointers.

typedef struct Task {
    UString name;
    unsigned priority;
} Task;

// Vectors that support searching need an equality function, and vectors that
// support sorting need an ordering function. Both receive elements by value.
static bool task_equals(Task lhs, Task rhs) {
    return ustring_equals(lhs.name, rhs.name);
}

static bool task_precedes(Task lhs, Task rhs) {
    return lhs.priority > rhs.priority;
}

// Generates a UVec(Task) type and its functions. This variant generates
// them as static, for use in a single source file. To share a vector
// type across files, declare it in a header via UVEC_DECL_COMPARABLE,
// and implement it in exactly one source file via UVEC_IMPL_COMPARABLE.
UVEC_INIT_COMPARABLE(Task, task_equals, task_precedes)

static void numbers(void) {
    // Wrapping an array lets the vector API work on it in place,
    // without copying or allocating. The vector does not check
    // its bounds, so it must not grow past the end of the array,
    // and it must not be deinitialized.
    ulib_int values[] = { 42, 7, 19, 3, 25 };
    UVec(ulib_int) vec = uvec_wrap(ulib_int, values, ulib_array_count(values));

    // uvec_foreach exposes both the index of each element and a pointer to it.
    long long sum = 0;
    uvec_foreach (ulib_int, &vec, it) {
        sum += *it.item;
    }
    ulog_info("%" ULIB_UINT_FMT " numbers, summing to %lld",
              uvec_count(ulib_int, &vec), sum);

    // Sorting a wrapped vector sorts the array.
    // Sorted vectors support binary search.
    uvec_sort(ulib_int, &vec);
    ulog_info("Smallest: %" ULIB_INT_FMT ", largest: %" ULIB_INT_FMT,
              uvec_first(ulib_int, &vec), uvec_last(ulib_int, &vec));
    ulog_info("Contains 19: %s",
              uvec_sorted_contains(ulib_int, &vec, 19) ? "yes" : "no");
}

static bool tasks(void) {
    // Creating a vector does not allocate, so it cannot fail.
    UVec(Task) vec = uvec(Task);
    Task const items[] = {
        { ustring_literal("Write docs"), 2 },
        { ustring_literal("Fix bug"), 5 },
        { ustring_literal("Review patch"), 3 },
    };

    for (size_t i = 0; i < ulib_array_count(items); ++i) {
        if (ulib_is_err(uvec_push(Task, &vec, items[i]))) {
            uvec_deinit(Task, &vec);
            return false;
        }
    }

    // Sorting uses task_precedes, so tasks are ordered by decreasing priority.
    uvec_sort(Task, &vec);
    uvec_foreach (Task, &vec, it) {
        ulog_info("Task %" ULIB_UINT_FMT ": %s (priority %u)", it.i,
                  ustring_data(it.item->name), it.item->priority);
    }

    // Searching uses task_equals, so tasks are found by name.
    Task const needle = { ustring_literal("Write docs"), 0 };
    ulib_uint const idx = uvec_index_of(Task, &vec, needle);
    if (uvec_index_is_valid(Task, &vec, idx)) {
        ulog_info("\"%s\" is at index %" ULIB_UINT_FMT, ustring_data(needle.name),
                  idx);
    }

    uvec_deinit(Task, &vec);
    return true;
}

int main(void) {
    if (ulib_is_err(ulib_init())) return EXIT_FAILURE;
    numbers();
    bool const ok = tasks();
    if (!ok) ulog_error("Out of memory");
    ulib_deinit();
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
