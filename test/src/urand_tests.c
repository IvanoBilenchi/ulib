/**
 * @author Ivano Bilenchi
 *
 * @copyright Copyright (c) 2022 Ivano Bilenchi <https://ivanobilenchi.com>
 * @copyright SPDX-License-Identifier: ISC
 */

#include "urand_tests.h"
#include "ulib.h"
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

enum {
    RAND_THREAD_COUNT = 4,
    RAND_DRAW_COUNT = 8,
    SEED = 12345,
    SHUFFLE_TRIALS = 60000,
    // Larger than the chunk urand_shuffle swaps through, and not a multiple of it.
    SHUFFLE_LARGE_SIZE = 100,
    SHUFFLE_LARGE_COUNT = 16,
};

typedef struct LargeElement {
    ulib_byte bytes[SHUFFLE_LARGE_SIZE];
} LargeElement;

void urand_int_test(void) {
    urand_set_seed(SEED);

    ulib_uint val = urand();
    for (unsigned i = 0; i < 100; ++i) {
        utest_assert_int(val, !=, (val = urand()));
    }

    for (unsigned i = 0; i < 100; ++i) {
        ulib_int ival = urand_range(-10, 20);
        utest_assert_int(ival, >=, -10);
        utest_assert_int(ival, <, 10);
    }
}

void urand_float_test(void) {
    urand_set_seed(SEED);

    ulib_float val = urand_float();
    for (unsigned i = 0; i < 100; ++i) {
        utest_assert_float(val, !=, (val = urand_float()));
    }

    for (unsigned i = 0; i < 100; ++i) {
        val = urand_float_range(-10.0F, 20.0F);
        utest_assert_float(val, >=, -10.0F);
        utest_assert_float(val, <, 10.0F);
    }
}

void urand_string_test(void) {
    urand_set_seed(SEED);

    ulib_uint const len = 32;
    UString s = urand_string(len, NULL);
    utest_assert_uint(ustring_length(s), ==, len);

    UString charset = *urand_default_charset();
    char const *s_data = ustring_data(s);
    utest_assert_uint(strlen(s_data), ==, len);

    for (unsigned i = 0; i < len; ++i) {
        utest_assert_uint(ustring_index_of(charset, s_data[i]), <, ustring_length(charset));
    }

    charset = ustring_literal("0123456789");
    ustring_deinit(&s);
    s = urand_string(len, &charset);
    utest_assert_uint(ustring_length(s), ==, len);

    s_data = ustring_data(s);
    utest_assert_uint(strlen(s_data), ==, len);

    for (unsigned i = 0; i < len; ++i) {
        utest_assert_uint(ustring_index_of(charset, s_data[i]), <, ustring_length(charset));
    }

    ustring_deinit(&s);
}

void urand_misc_test(void) {
    UVec(ulib_uint) v = uvec(ulib_uint);
    ulib_uint const max = 100;

    for (ulib_uint i = 0; i < max; ++i) {
        uvec_push(ulib_uint, &v, i);
    }

    urand_shuffle(uvec_data(ulib_uint, &v), sizeof(ulib_uint), uvec_count(ulib_uint, &v));

    for (ulib_uint i = 0; i < max; ++i) {
        utest_assert(uvec_contains(ulib_uint, &v, i));
    }

    uvec_deinit(ulib_uint, &v);
}

static void shuffle_raw(ulib_uint *a) {
    urand_shuffle(a, sizeof(*a), 3);
}

static void shuffle_vec(ulib_uint *a) {
    UVec(ulib_uint) v = uvec_wrap(ulib_uint, a, 3);
    uvec_shuffle(ulib_uint, &v);
}

static void assert_shuffle_uniform(void (*shuffle)(ulib_uint *)) {
    // Each permutation of three items is identified by its first two.
    unsigned counts[9] = { 0 };

    for (unsigned i = 0; i < SHUFFLE_TRIALS; ++i) {
        ulib_uint a[] = { 0, 1, 2 };
        shuffle(a);
        counts[(a[0] * 3) + a[1]]++;
    }

    // About 5 standard deviations; a biased shuffle is off by a ninth of the expected count.
    for (unsigned i = 0; i < 9; ++i) {
        if (i / 3 == i % 3) continue;
        utest_assert_uint(ulib_diff(counts[i], SHUFFLE_TRIALS / 6), <, SHUFFLE_TRIALS / 120);
    }
}

static void assert_shuffle_large_elements(void) {
    LargeElement a[SHUFFLE_LARGE_COUNT];
    for (unsigned i = 0; i < SHUFFLE_LARGE_COUNT; ++i) {
        for (unsigned k = 0; k < SHUFFLE_LARGE_SIZE; ++k) a[i].bytes[k] = (ulib_byte)(i + k);
    }

    urand_shuffle(a, sizeof(*a), SHUFFLE_LARGE_COUNT);

    bool seen[SHUFFLE_LARGE_COUNT] = { false };
    for (unsigned i = 0; i < SHUFFLE_LARGE_COUNT; ++i) {
        unsigned id = a[i].bytes[0];
        utest_assert_uint(id, <, SHUFFLE_LARGE_COUNT);
        utest_assert_false(seen[id]);
        seen[id] = true;
        for (unsigned k = 0; k < SHUFFLE_LARGE_SIZE; ++k) {
            utest_assert_uint(a[i].bytes[k], ==, (ulib_byte)(id + k));
        }
    }
}

void urand_shuffle_test(void) {
    urand_set_seed(SEED);
    assert_shuffle_uniform(shuffle_raw);
    assert_shuffle_uniform(shuffle_vec);
    assert_shuffle_large_elements();
}

void urand_seed_test(void) {
    ulib_uint expected[RAND_DRAW_COUNT];

    urand_set_seed(SEED);
    for (unsigned i = 0; i < RAND_DRAW_COUNT; ++i) expected[i] = urand();

    urand_set_seed(SEED);
    for (unsigned i = 0; i < RAND_DRAW_COUNT; ++i) utest_assert_uint(urand(), ==, expected[i]);
}

typedef struct RandCtx {
    ulib_uint values[RAND_THREAD_COUNT][RAND_DRAW_COUNT];
    UAtomic(unsigned) next;
} RandCtx;

static void urand_worker(void *arg) {
    RandCtx *ctx = (RandCtx *)arg;
    unsigned const idx = uatomic_fetch_add_ex(&ctx->next, 1, UMO_RELAXED);
    for (unsigned i = 0; i < RAND_DRAW_COUNT; ++i) ctx->values[idx][i] = urand();
}

void urand_concurrent_test(void) {
    RandCtx ctx = ulib_zero_init;
    UThread threads[RAND_THREAD_COUNT];

    urand_set_seed(SEED);

    for (unsigned i = 0; i < RAND_THREAD_COUNT; ++i) {
        utest_assert_enum(uthread(&threads[i], urand_worker, &ctx), ==, ULIB_OK);
        utest_assert_enum(uthread_start(&threads[i]), ==, ULIB_OK);
    }

    for (unsigned i = 0; i < RAND_THREAD_COUNT; ++i) {
        utest_assert_enum(uthread_join(&threads[i]), ==, ULIB_OK);
    }

    for (unsigned i = 0; i < RAND_THREAD_COUNT; ++i) {
        for (unsigned j = i + 1; j < RAND_THREAD_COUNT; ++j) {
            utest_assert_int(memcmp(ctx.values[i], ctx.values[j], sizeof(ctx.values[i])), !=, 0);
        }
    }
}
