/**
 * @author Ivano Bilenchi
 *
 * @copyright Copyright (c) 2025 Ivano Bilenchi <https://ivanobilenchi.com>
 * @copyright SPDX-License-Identifier: ISC
 */

#include "ulib.h"
#include <stdlib.h>

#define TAG_COLOR UCOLOR_BCYN

enum {
    SEED = 31,
    SORT_COUNT_SMALL = 16,
#ifdef ULIB_TINY
    SORT_COUNT_LARGE = ULIB_UINT_MAX / 2,
#else
    SORT_COUNT_LARGE = 100000,
#endif
    INSERT_COUNT_SMALL = 128,
    INSERT_COUNT_LARGE = 10000,
    HEAP_QUEUE_COUNT = 20000,
};

static int int_compare(void const *a, void const *b) {
    ulib_int const x = *(ulib_int const *)a;
    ulib_int const y = *(ulib_int const *)b;
    return (x > y) - (x < y);
}

static void bench_uvec_sort_small(void) {
    static ulib_int array[SORT_COUNT_SMALL];
    UVec(ulib_int) v = uvec(ulib_int);
    uvec_reserve(ulib_int, &v, SORT_COUNT_SMALL);

    ulog_info("- Sort: small");

    urand_set_seed(SEED);
    ulog_elapsed("qsort") {
        for (unsigned i = 0; i < SORT_COUNT_LARGE; ++i) {
            for (unsigned j = 0; j < SORT_COUNT_SMALL; ++j) {
                array[j] = (ulib_int)urand();
            }
            qsort(array, SORT_COUNT_SMALL, sizeof(*array), int_compare);
        }
    }

    urand_set_seed(SEED);
    ulog_elapsed("uvec_sort") {
        for (unsigned i = 0; i < SORT_COUNT_LARGE; ++i) {
            for (unsigned j = 0; j < SORT_COUNT_SMALL; ++j) {
                uvec_push(ulib_int, &v, (ulib_int)urand());
            }
            uvec_sort(ulib_int, &v);
            uvec_clear(ulib_int, &v);
        }
    }

    uvec_deinit(ulib_int, &v);
}

static void bench_uvec_sort_large(void) {
    static ulib_int array[SORT_COUNT_LARGE];
    UVec(ulib_int) v = uvec(ulib_int);

    // Large array with mostly unique elements
    for (unsigned i = 0; i < SORT_COUNT_LARGE; ++i) {
        array[i] = (ulib_int)urand();
    }
    uvec_append_array(ulib_int, &v, array, SORT_COUNT_LARGE);

    ulog_info("- Sort: unique, unsorted");
    ulog_elapsed("qsort") {
        qsort(array, SORT_COUNT_LARGE, sizeof(*array), int_compare);
    }
    ulog_elapsed("uvec_sort") {
        uvec_sort(ulib_int, &v);
    }

    // Large array with mostly unique elements, already sorted
    ulog_info("- Sort: unique, sorted");
    ulog_elapsed("qsort") {
        qsort(array, SORT_COUNT_LARGE, sizeof(*array), int_compare);
    }
    ulog_elapsed("uvec_sort") {
        uvec_sort(ulib_int, &v);
    }

    uvec_deinit(ulib_int, &v);
}

static void bench_uvec_sort_large_repeated(void) {
    static ulib_int array[SORT_COUNT_LARGE];
    UVec(ulib_int) v = uvec(ulib_int);

    // Large array with repeated elements
    for (unsigned i = 0; i < SORT_COUNT_LARGE; ++i) {
        array[i] = urand_range(0, 100);
    }
    uvec_append_array(ulib_int, &v, array, SORT_COUNT_LARGE);

    ulog_info("- Sort: repeated, unsorted");
    ulog_elapsed("qsort") {
        qsort(array, SORT_COUNT_LARGE, sizeof(*array), int_compare);
    }
    ulog_elapsed("uvec_sort") {
        uvec_sort(ulib_int, &v);
    }

    // Large array with repeated elements, already sorted
    ulog_info("- Sort: repeated, sorted");
    ulog_elapsed("qsort") {
        qsort(array, SORT_COUNT_LARGE, sizeof(*array), int_compare);
    }
    ulog_elapsed("uvec_sort") {
        uvec_sort(ulib_int, &v);
    }

    uvec_deinit(ulib_int, &v);
}

// McIlroy's "A Killer Adversary for Quicksort": element values are only decided as the sort
// compares them, so that every pivot ends up as bad as possible.
typedef ulib_uint AdvItem;

static struct {
    ulib_uint val[SORT_COUNT_LARGE];
    ulib_uint solid;
    AdvItem candidate;
} adv;

static void adv_reset(AdvItem *items, ulib_uint count) {
    adv.solid = 0;
    adv.candidate = 0;
    for (AdvItem i = 0; i < count; ++i) {
        adv.val[i] = SORT_COUNT_LARGE;
        items[i] = i;
    }
}

static int adv_compare(AdvItem a, AdvItem b) {
    if (adv.val[a] == SORT_COUNT_LARGE && adv.val[b] == SORT_COUNT_LARGE) {
        adv.val[a == adv.candidate ? a : b] = adv.solid++;
    }
    if (adv.val[a] == SORT_COUNT_LARGE) {
        adv.candidate = a;
    } else if (adv.val[b] == SORT_COUNT_LARGE) {
        adv.candidate = b;
    }
    return (adv.val[a] > adv.val[b]) - (adv.val[a] < adv.val[b]);
}

static bool adv_lt(AdvItem a, AdvItem b) {
    return adv_compare(a, b) < 0;
}

static int adv_qsort_compare(void const *a, void const *b) {
    return adv_compare(*(AdvItem const *)a, *(AdvItem const *)b);
}

UVEC_INIT_COMPARABLE(AdvItem, ulib_eq, adv_lt)

static void bench_uvec_sort_large_adversary(void) {
    static AdvItem array[SORT_COUNT_LARGE];
    ulib_uint const count = SORT_COUNT_LARGE;
    UVec(AdvItem) v = uvec(AdvItem);

    ulog_info("- Sort: quicksort adversary");
    adv_reset(array, count);
    ulog_elapsed("qsort") {
        qsort(array, count, sizeof(*array), adv_qsort_compare);
    }

    adv_reset(array, count);
    uvec_append_array(AdvItem, &v, array, count);
    ulog_elapsed("uvec_sort") {
        uvec_sort(AdvItem, &v);
    }

    uvec_deinit(AdvItem, &v);
}

static void bench_uvec_sorted_insertion(void) {
    UVec(ulib_int) v = uvec(ulib_int);
    uvec_reserve(ulib_int, &v, INSERT_COUNT_SMALL);

    ulog_info("- Sorted insertion");

    ulog_elapsed("small") {
        for (unsigned i = 0; i < (INSERT_COUNT_LARGE / INSERT_COUNT_SMALL); ++i) {
            for (unsigned j = 0; j < INSERT_COUNT_SMALL; ++j) {
                uvec_sorted_insert(ulib_int, &v, (ulib_int)urand(), NULL);
            }
            uvec_clear(ulib_int, &v);
        }
    }

    uvec_clear(ulib_int, &v);
    uvec_reserve(ulib_int, &v, INSERT_COUNT_LARGE);

    ulog_elapsed("large") {
        for (unsigned i = 0; i < INSERT_COUNT_LARGE; ++i) {
            uvec_sorted_insert(ulib_int, &v, (ulib_int)urand(), NULL);
        }
    }

    uvec_deinit(ulib_int, &v);
}

static void bench_uvec_heap_queue(void) {
    UVec(ulib_int) items = uvec(ulib_int);
    UVec(ulib_int) heap = uvec(ulib_int);
    UVec(ulib_int) sorted = uvec(ulib_int);

    uvec_reserve(ulib_int, &items, HEAP_QUEUE_COUNT);
    uvec_reserve(ulib_int, &heap, HEAP_QUEUE_COUNT);
    uvec_reserve(ulib_int, &sorted, HEAP_QUEUE_COUNT);

    for (unsigned i = 0; i < HEAP_QUEUE_COUNT; ++i) {
        uvec_push(ulib_int, &items, (ulib_int)i);
    }
    uvec_shuffle(ulib_int, &items);

    ulog_info("- Heap queue");
    ulog_elapsed("push") {
        uvec_foreach (ulib_int, &items, e) {
            uvec_min_heapq_push(ulib_int, &heap, *e.item);
        }
    }
    ulog_elapsed("pop") {
        for (unsigned i = 0; i < HEAP_QUEUE_COUNT; ++i) {
            uvec_min_heapq_pop(ulib_int, &heap, NULL);
        }
    }

    ulog_info("- Sorted vector");
    ulog_elapsed("push") {
        uvec_foreach (ulib_int, &items, e) {
            uvec_sorted_insert(ulib_int, &sorted, *e.item, NULL);
        }
    }
    ulog_elapsed("pop") {
        for (unsigned i = 0; i < HEAP_QUEUE_COUNT; ++i) {
            uvec_pop(ulib_int, &sorted, NULL);
        }
    }

    uvec_deinit(ulib_int, &items);
    uvec_deinit(ulib_int, &heap);
    uvec_deinit(ulib_int, &sorted);
}

int main(void) {
    ulib_init();
    ulog_main->level = ULOG_PERF;
    ulog_info("==[ UVec ]==");
    bench_uvec_sort_small();
    bench_uvec_sort_large();
    bench_uvec_sort_large_repeated();
    bench_uvec_sort_large_adversary();
    bench_uvec_sorted_insertion();
    bench_uvec_heap_queue();
    return EXIT_SUCCESS;
}
