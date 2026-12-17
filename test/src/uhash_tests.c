/**
 * @author Ivano Bilenchi
 *
 * @copyright Copyright (c) 2019 Ivano Bilenchi <https://ivanobilenchi.com>
 * @copyright SPDX-License-Identifier: ISC
 */

#include "uhash_tests.h"
#include "ulib.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum {
    MAX_VAL = 100,
    // Just below the load bound of a 64-bucket table, which keeps probe runs long.
    CHURN_KEYS = 47,
    CHURN_OPS = 20000,
    CHURN_SEED = 7,
    // Keys sharing a hash form runs, but runs spread over the whole table.
    WEAK_HASH_RUN = 4,
    VAL_SIZE_KEYS = 300,
    VAL_SIZE_OPS = 5000,
    ITER_MAX_KEYS = 500,
};

// Sets of the same key type with different hash functions need distinct key type names.
typedef uint32_t PiKey;
typedef uint32_t WeakKey;

UHSET_INIT(uint32_t, ulib_hash_int32, ulib_eq)
UHMAP_DECL(uint32_t, uint32_t)
UHSET_INIT_PI(PiKey, NULL, NULL)
UHMAP_DECL(PiKey, uint32_t)

void uhash_test_hash_func(void) {
    // 64-bit hashes depend on the upper 32 bits.
    utest_assert_uint(ulib_hash_int64(UINT64_C(1) << 32U), !=, ulib_hash_int64(0));

    // Combining small hashes, such as those of small integers, does not collide.
    UHSet(ulib_uint) pairs = uhset(ulib_uint);
    for (ulib_uint a = 0; a < 64; ++a) {
        for (ulib_uint b = 0; b < 64; ++b) {
            utest_assert_ok(uhset_insert(ulib_uint, &pairs, ulib_hash_combine(a, b)));
        }
    }
    uhset_deinit(ulib_uint, &pairs);

    UHSet(ulib_uint) triples = uhset(ulib_uint);
    for (ulib_uint a = 0; a < 16; ++a) {
        for (ulib_uint b = 0; b < 16; ++b) {
            for (ulib_uint c = 0; c < 16; ++c) {
                ulib_uint const h = ulib_hash_combine(ulib_hash_combine(a, b), c);
                utest_assert_ok(uhset_insert(ulib_uint, &triples, h));
            }
        }
    }
    uhset_deinit(ulib_uint, &triples);
}

void uhash_test_base(void) {
    UHSet(uint32_t) set = uhset(uint32_t);

    // Lookups in an empty set.
    utest_assert(uhset_find(uint32_t, &set, 0) == UHASH_INDEX_MISSING);
    utest_assert_uint(uhset_count(uint32_t, &set), ==, 0);

    // Insertion.
    for (uint32_t i = 0; i < MAX_VAL; ++i) {
        utest_assert_ok(uhset_put(uint32_t, &set, i, NULL));
    }

    utest_assert_uint(uhset_count(uint32_t, &set), ==, MAX_VAL);

    // Lookups, and access by bucket index.
    for (uint32_t i = 0; i < MAX_VAL; ++i) {
        ulib_uint idx = uhset_find(uint32_t, &set, i);
        utest_assert(idx != UHASH_INDEX_MISSING);
        utest_assert(uhset_exists(uint32_t, &set, idx));
        utest_assert_uint(uhset_key(uint32_t, &set, idx), ==, i);
    }

    utest_assert(uhset_find(uint32_t, &set, 200) == UHASH_INDEX_MISSING);

    // Deletion by bucket index.
    for (uint32_t i = 0; i < MAX_VAL; ++i) {
        ulib_uint idx = uhset_find(uint32_t, &set, i);
        uhset_delete(uint32_t, &set, idx);
        utest_assert(uhset_find(uint32_t, &set, i) == UHASH_INDEX_MISSING);
    }

    utest_assert_uint(uhset_count(uint32_t, &set), ==, 0);

    uhset_deinit(uint32_t, &set);
}

void uhash_test_capacity(void) {
    UHSet(uint32_t) set = uhset(uint32_t);
    utest_assert_ok(uhset_put(uint32_t, &set, 0, NULL));
    utest_assert_uint(uhset_count(uint32_t, &set), ==, 1);

    // Resizing grows and shrinks the table.
    ulib_uint buckets = uhset_size(uint32_t, &set);
    utest_assert_ok(uhset_resize(uint32_t, &set, 200));
    utest_assert_uint(uhset_size(uint32_t, &set), >, buckets);

    buckets = uhset_size(uint32_t, &set);
    utest_assert_ok(uhset_resize(uint32_t, &set, 100));
    utest_assert_uint(uhset_size(uint32_t, &set), <, buckets);

    // Resizing past the maximum size fails, leaving the table unchanged.
    buckets = uhset_size(uint32_t, &set);
    utest_assert_ret(uhset_resize(uint32_t, &set, ULIB_UINT_MAX), ULIB_ERR_MEM);
    utest_assert_uint(uhset_size(uint32_t, &set), ==, buckets);

    // Shrinking.
    utest_assert_ok(uhset_shrink(uint32_t, &set));
    utest_assert_uint(uhset_size(uint32_t, &set), <, buckets);

    // Clearing removes the elements, but keeps the buckets.
    buckets = uhset_size(uint32_t, &set);
    uhset_clear(uint32_t, &set);
    utest_assert_uint(uhset_size(uint32_t, &set), ==, buckets);
    utest_assert_uint(uhset_count(uint32_t, &set), ==, 0);

    uhset_deinit(uint32_t, &set);

    // Shrinking a sparse table picks the smallest size that holds its elements:
    // 16 buckets cannot hold 13 elements at the 0.75 load factor.
    set = uhset(uint32_t);
    for (uint32_t i = 0; i < 1000; ++i) {
        utest_assert_ok(uhset_insert(uint32_t, &set, i));
    }
    for (uint32_t i = 13; i < 1000; ++i) {
        utest_assert(uhset_remove(uint32_t, &set, i));
    }

    utest_assert_ok(uhset_shrink(uint32_t, &set));
    utest_assert_uint(uhset_size(uint32_t, &set), ==, 32);
    utest_assert_uint(uhset_count(uint32_t, &set), ==, 13);
    for (uint32_t i = 0; i < 13; ++i) {
        utest_assert(uhset_contains(uint32_t, &set, i));
    }

    uhset_deinit(uint32_t, &set);
}

void uhash_test_storage(void) {
    // Moving a set transfers its storage, and empties the source.
    UHSet(uint32_t) set = uhset(uint32_t);
    utest_assert_ok(uhset_put(uint32_t, &set, 0, NULL));

    UHSet(uint32_t) oset = set;
    UHSet(uint32_t) nset = uhset_move(uint32_t, &oset);
    utest_assert(set._exp == nset._exp && set._count == nset._count && set._flags == nset._flags &&
                 set._keys == nset._keys);
    utest_assert(!oset._exp && !oset._count && !oset._flags && !oset._keys);

    uhset_deinit(uint32_t, &set);

    // Same for maps.
    UHMap(uint32_t, uint32_t) map = uhmap(uint32_t, uint32_t);
    utest_assert_ok(uhmap_set(uint32_t, uint32_t, &map, 0, 0, NULL));
    UHMap(uint32_t, uint32_t) omap = map;
    UHMap(uint32_t, uint32_t) nmap = uhmap_move(uint32_t, uint32_t, &omap);
    utest_assert_uint(uhmap_count(uint32_t, uint32_t, &nmap), ==, 1);
    utest_assert_uint(uhmap_count(uint32_t, uint32_t, &omap), ==, 0);
    uhmap_deinit(uint32_t, uint32_t, &map);
}

// Checks that iteration visits each key in [0, n) exactly once, at the index it is stored at.
static void iteration_check(UHSet(uint32_t) const *set, uint32_t n) {
    // Via foreach.
    bool seen[ITER_MAX_KEYS] = { 0 };
    ulib_uint visited = 0;
    uhset_foreach(uint32_t, set, it) {
        utest_assert_uint(*it.key, <, n);
        utest_assert_false(seen[*it.key]);
        utest_assert_uint(uhset_key(uint32_t, set, it.i), ==, *it.key);
        seen[*it.key] = true;
        ++visited;
    }
    utest_assert_uint(visited, ==, n);

    // Via UIter.
    UIter iter = uhset_iter(uint32_t, set);
    visited = 0;
    uiter_foreach (uint32_t, &iter, key) {
        utest_assert(seen[*key]);
        ++visited;
    }
    utest_assert_uint(visited, ==, n);

    // Via get_any, which returns the default only if the set is empty.
    uint32_t const any = uhset_get_any(uint32_t, set, UINT32_MAX);
    utest_assert(n ? any < n : any == UINT32_MAX);
}

void uhash_test_iteration(void) {
    // Empty, within a single flag word, and across several.
    uint32_t const counts[] = { 0, 1, 3, 20, ITER_MAX_KEYS };

    for (size_t c = 0; c < ulib_array_count(counts); ++c) {
        UHSet(uint32_t) set = uhset(uint32_t);
        for (uint32_t k = 0; k < counts[c]; ++k) utest_assert_ok(uhset_insert(uint32_t, &set, k));
        iteration_check(&set, counts[c]);
        uhset_deinit(uint32_t, &set);
    }
}

void uhash_test_set(void) {
    UHSet(uint32_t) set = uhset(uint32_t);

    // Insertion, which reports elements that are already present.
    for (uint32_t i = 0; i < MAX_VAL; ++i) {
        utest_assert_ok(uhset_insert(uint32_t, &set, i));
    }

    utest_assert_ret(uhset_insert(uint32_t, &set, 0), ULIB_NO);
    utest_assert_uint(uhset_count(uint32_t, &set), ==, MAX_VAL);

    for (uint32_t i = 0; i < MAX_VAL; ++i) {
        uint32_t existing;
        utest_assert_ret(uhset_insert_or_get(uint32_t, &set, i, &existing), ULIB_NO);
        utest_assert_uint(existing, ==, i);
    }

    // Populating a non-empty set adds the missing elements.
    uint32_t elements[MAX_VAL + 1];
    for (uint32_t i = 0; i < MAX_VAL + 1; ++i) {
        elements[i] = i;
    }

    utest_assert_ok(uhset_populate(uint32_t, &set, elements, MAX_VAL + 1));
    utest_assert(uhset_contains(uint32_t, &set, MAX_VAL));

    // Removal, optionally returning the removed element.
    utest_assert(uhset_remove(uint32_t, &set, MAX_VAL));
    utest_assert_false(uhset_contains(uint32_t, &set, MAX_VAL));

    for (uint32_t i = 0; i < MAX_VAL; ++i) {
        uint32_t existing;
        utest_assert(uhset_pop(uint32_t, &set, i, &existing));
        utest_assert_uint(existing, ==, i);
    }

    // Replacement returns the stored element.
    utest_assert_ok(uhset_populate(uint32_t, &set, elements, MAX_VAL));
    uint32_t element = uhset_get_any(uint32_t, &set, MAX_VAL);
    utest_assert_uint(element, !=, MAX_VAL);

    uint32_t replaced;
    utest_assert(uhset_replace(uint32_t, &set, element, &replaced));
    utest_assert_uint(replaced, ==, element);

    // Copying.
    UHSet(uint32_t) copy = uhset(uint32_t);
    utest_assert_ok(uhset_copy(uint32_t, &set, &copy));
    utest_assert(uhset_equals(uint32_t, &set, &copy));
    uhset_deinit(uint32_t, &copy);

    // get_any returns the default once the set is cleared.
    uhset_clear(uint32_t, &set);
    element = uhset_get_any(uint32_t, &set, MAX_VAL);
    utest_assert_uint(element, ==, MAX_VAL);

    uhset_deinit(uint32_t, &set);
}

void uhash_test_set_ops(void) {
    uint32_t elements[MAX_VAL];
    for (uint32_t i = 0; i < MAX_VAL; ++i) {
        elements[i] = i;
    }

    UHSet(uint32_t) set = uhset(uint32_t);
    UHSet(uint32_t) other = uhset(uint32_t);
    utest_assert_ok(uhset_populate(uint32_t, &set, elements, MAX_VAL));
    utest_assert_ok(uhset_populate(uint32_t, &other, elements, MAX_VAL / 2));

    // Superset and equality relations.
    utest_assert(uhset_is_superset(uint32_t, &set, &other));
    utest_assert_false(uhset_is_superset(uint32_t, &other, &set));

    utest_assert_false(uhset_equals(uint32_t, &set, &other));
    utest_assert_ok(uhset_populate(uint32_t, &other, elements, MAX_VAL));
    utest_assert(uhset_equals(uint32_t, &set, &other));

    // Equal sets hash equally, even if built differently.
    utest_assert_uint(uhset_hash(uint32_t, &set), ==, uhset_hash(uint32_t, &other));
    uhset_deinit(uint32_t, &other);

    other = uhset(uint32_t);
    UHSet(uint32_t) temp = uhset(uint32_t);

    // Union, which reports the added elements.
    utest_assert_ok(uhset_insert(uint32_t, &other, MAX_VAL));
    utest_assert_ok(uhset_union(uint32_t, &other, &set, &temp));
    utest_assert(uhset_equals(uint32_t, &temp, &set));
    utest_assert(uhset_is_superset(uint32_t, &other, &set));
    utest_assert_false(uhset_is_superset(uint32_t, &set, &other));

    // Difference, which reports the removed elements.
    uhset_clear(uint32_t, &temp);
    utest_assert_ok(uhset_diff(uint32_t, &other, &set, &temp));
    utest_assert(uhset_count(uint32_t, &other) == 1);
    utest_assert(uhset_count(uint32_t, &temp) == MAX_VAL);
    uint32_t element = uhset_get_any(uint32_t, &other, 0);
    utest_assert_uint(element, ==, MAX_VAL);

    // Intersection, which reports the removed elements.
    uhset_clear(uint32_t, &temp);
    utest_assert_ok(uhset_union(uint32_t, &other, &set, NULL));
    utest_assert_ok(uhset_intersect(uint32_t, &other, &set, &temp));
    utest_assert(uhset_equals(uint32_t, &other, &set));
    utest_assert(uhset_count(uint32_t, &temp) == 1);
    element = uhset_get_any(uint32_t, &temp, 0);
    utest_assert_uint(element, ==, MAX_VAL);

    uhset_deinit(uint32_t, &other);
    uhset_deinit(uint32_t, &temp);
    uhset_deinit(uint32_t, &set);
}

static void hash_of(uint32_t const *keys, ulib_uint count, ulib_uint *hash) {
    UHSet(uint32_t) set = uhset(uint32_t);
    utest_assert_ok(uhset_populate(uint32_t, &set, keys, count));
    *hash = uhset_hash(uint32_t, &set);
    uhset_deinit(uint32_t, &set);
}

void uhash_test_set_hash(void) {
    uint32_t const keys[] = { 1, 2, 3 };
    uint32_t const reversed[] = { 3, 2, 1 };
    uint32_t const one_four_keys[] = { 1, 4 };
    uint32_t const zero_one_keys[] = { 0, 1 };
    ulib_uint empty;
    ulib_uint one_two_three;
    ulib_uint one_two;
    ulib_uint three;
    ulib_uint one_four;
    ulib_uint two_three;
    ulib_uint three_two_one;
    ulib_uint zero;
    ulib_uint zero_one;
    ulib_uint one;
    hash_of(NULL, 0, &empty);
    hash_of(keys, 3, &one_two_three);
    hash_of(keys, 2, &one_two);
    hash_of(keys + 2, 1, &three);
    hash_of(keys + 1, 2, &two_three);
    hash_of(reversed, 3, &three_two_one);
    hash_of(one_four_keys, 2, &one_four);
    hash_of(zero_one_keys, 1, &zero);
    hash_of(zero_one_keys, 2, &zero_one);
    hash_of(zero_one_keys + 1, 1, &one);

    // The hash does not depend on the order in which elements were inserted.
    utest_assert_uint(one_two_three, ==, three_two_one);

    // Sets whose identity key hashes sum or xor to the same value, or that differ by a key hashing
    // to zero, hash differently.
    utest_assert_uint(one_two_three, !=, empty);
    utest_assert_uint(one_two, !=, three);
    utest_assert_uint(one_four, !=, two_three);
    utest_assert_uint(zero, !=, empty);
    utest_assert_uint(zero_one, !=, one);
}

void uhash_test_map(void) {
    UHMap(uint32_t, uint32_t) map = uhmap(uint32_t, uint32_t);

    // Insertion, and access by bucket index.
    for (uint32_t i = 0; i < MAX_VAL; ++i) {
        utest_assert_ok(uhmap_set(uint32_t, uint32_t, &map, i, i, NULL));
        ulib_uint idx = uhmap_find(uint32_t, uint32_t, &map, i);
        utest_assert_uint(uhmap_key(uint32_t, uint32_t, &map, idx), ==, i);
        utest_assert_uint(uhmap_val(uint32_t, uint32_t, &map, idx), ==, i);
    }

    // Key and value pointers map back to their bucket index.
    uhmap_foreach(uint32_t, uint32_t, &map, it) {
        utest_assert_uint(uhmap_key_idx(uint32_t, uint32_t, &map, it.key), ==, it.i);
        utest_assert_uint(uhmap_val_idx(uint32_t, uint32_t, &map, it.val), ==, it.i);
    }

    // The keys can be copied into an independent set.
    UHSet(uint32_t) set = uhset(uint32_t);
    utest_assert_ok(uhset_copy(uint32_t, uhmap_keys(uint32_t, uint32_t, &map), &set));
    utest_assert(uhset_equals(uint32_t, &set, uhmap_keys(uint32_t, uint32_t, &map)));
    for (uint32_t i = MAX_VAL; i < 2 * MAX_VAL; ++i) {
        utest_assert_ok(uhset_insert(uint32_t, &set, i));
    }
    utest_assert_uint(uhset_count(uint32_t, &set), ==, 2 * MAX_VAL);
    uhset_deinit(uint32_t, &set);

    // Copying.
    UHMap(uint32_t, uint32_t) copy = uhmap(uint32_t, uint32_t);
    utest_assert_ok(uhmap_copy(uint32_t, uint32_t, &map, &copy));
    for (uint32_t i = 0; i < MAX_VAL; ++i) {
        utest_assert_uint(uhmap_get(uint32_t, uint32_t, &copy, i, UINT32_MAX), ==, i);
    }
    uhmap_deinit(uint32_t, uint32_t, &copy);

    // Setting an existing key replaces its value, adding one keeps it, and both report the value
    // the key had.
    uint32_t existing_val;
    utest_assert_ret(uhmap_set(uint32_t, uint32_t, &map, 0, 1, &existing_val), ULIB_NO);
    utest_assert_uint(existing_val, ==, 0);

    utest_assert_ret(uhmap_add(uint32_t, uint32_t, &map, 0, 1, &existing_val), ULIB_NO);
    utest_assert_uint(existing_val, ==, 1);

    // Replacement.
    utest_assert(uhmap_replace(uint32_t, uint32_t, &map, 0, 0, &existing_val));
    utest_assert_uint(uhmap_get(uint32_t, uint32_t, &map, 0, UINT32_MAX), ==, 0);
    utest_assert_uint(existing_val, ==, 1);

    // Removal, optionally returning the removed key and value.
    utest_assert_ok(uhmap_add(uint32_t, uint32_t, &map, MAX_VAL, MAX_VAL, &existing_val));
    utest_assert(uhmap_remove(uint32_t, uint32_t, &map, MAX_VAL));

    for (uint32_t i = 0; i < MAX_VAL; ++i) {
        uint32_t existing_key;
        utest_assert(uhmap_pop(uint32_t, uint32_t, &map, i, &existing_key, &existing_val));
        utest_assert_uint(existing_key, ==, i);
        utest_assert_uint(existing_val, ==, i);
    }

    // Populating.
    uint32_t keys[MAX_VAL];
    uint32_t vals[MAX_VAL];
    for (uint32_t i = 0; i < MAX_VAL; ++i) {
        keys[i] = i;
        vals[i] = i * 2U;
    }
    utest_assert_ok(uhmap_populate(uint32_t, uint32_t, &map, keys, vals, MAX_VAL));
    for (uint32_t i = 0; i < MAX_VAL; ++i) {
        utest_assert_uint(uhmap_get(uint32_t, uint32_t, &map, i, UINT32_MAX), ==, i * 2U);
    }

    uhmap_deinit(uint32_t, uint32_t, &map);
}

static ulib_uint int32_hash(uint32_t num) {
    return ulib_hash_int32(num);
}

static bool int32_eq(uint32_t lhs, uint32_t rhs) {
    return lhs == rhs;
}

void uhash_test_per_instance(void) {
    // Map operations use the hash and equality functions given at initialization.
    UHMap(PiKey, uint32_t) map = uhmap_pi(PiKey, uint32_t, int32_hash, int32_eq);

    for (uint32_t i = 0; i < MAX_VAL; ++i) {
        utest_assert_ok(uhmap_set(PiKey, uint32_t, &map, i, i, NULL));
    }

    uint32_t existing_val;
    utest_assert_ret(uhmap_set(PiKey, uint32_t, &map, 0, 1, &existing_val), ULIB_NO);
    utest_assert_uint(existing_val, ==, 0);

    utest_assert_ret(uhmap_add(PiKey, uint32_t, &map, 0, 1, &existing_val), ULIB_NO);
    utest_assert_uint(existing_val, ==, 1);

    utest_assert(uhmap_replace(PiKey, uint32_t, &map, 0, 0, &existing_val));
    utest_assert_uint(uhmap_get(PiKey, uint32_t, &map, 0, UINT32_MAX), ==, 0);
    utest_assert_uint(existing_val, ==, 1);

    utest_assert_ok(uhmap_add(PiKey, uint32_t, &map, MAX_VAL, MAX_VAL, &existing_val));
    utest_assert(uhmap_remove(PiKey, uint32_t, &map, MAX_VAL));

    for (uint32_t i = 0; i < MAX_VAL; ++i) {
        uint32_t existing_key;
        utest_assert(uhmap_pop(PiKey, uint32_t, &map, i, &existing_key, &existing_val));
        utest_assert_uint(existing_key, ==, i);
        utest_assert_uint(existing_val, ==, i);
    }

    uhmap_deinit(PiKey, uint32_t, &map);

    // Same for sets.
    UHSet(PiKey) set = uhset_pi(PiKey, int32_hash, int32_eq);
    utest_assert_ok(uhset_insert(PiKey, &set, 0));
    utest_assert(uhset_contains(PiKey, &set, 0));
    uhset_deinit(PiKey, &set);
}

// Checks the map against the reference, where present keys map to three times their value.
static void churn_check(UHMap(uint32_t, uint32_t) const *map, bool const *present) {
    ulib_uint count = 0;
    for (uint32_t k = 0; k < CHURN_KEYS; ++k) {
        if (present[k]) {
            utest_assert_uint(uhmap_get(uint32_t, uint32_t, map, k, UINT32_MAX), ==, k * 3U);
            ++count;
        } else {
            utest_assert_false(uhmap_contains(uint32_t, uint32_t, map, k));
        }
    }
    utest_assert_uint(uhmap_count(uint32_t, uint32_t, map), ==, count);
}

// Checks intersecting with, or subtracting, the multiples of 3 from the set of present keys.
static void churn_check_set_op(bool const *present, bool intersect) {
    UHSet(uint32_t) set = uhset(uint32_t);
    UHSet(uint32_t) other = uhset(uint32_t);
    for (uint32_t k = 0; k < CHURN_KEYS; ++k) {
        if (present[k]) utest_assert_ok(uhset_insert(uint32_t, &set, k));
        if (k % 3 == 0) utest_assert_ok(uhset_insert(uint32_t, &other, k));
    }

    if (intersect) {
        utest_assert_ok(uhset_intersect(uint32_t, &set, &other, NULL));
    } else {
        utest_assert_ok(uhset_diff(uint32_t, &set, &other, NULL));
    }

    for (uint32_t k = 0; k < CHURN_KEYS; ++k) {
        bool const in_other = k % 3 == 0;
        utest_assert(uhset_contains(uint32_t, &set, k) == (present[k] && in_other == intersect));
    }

    uhset_deinit(uint32_t, &set);
    uhset_deinit(uint32_t, &other);
}

void uhash_test_churn(void) {
    // Random insertions and removals in a crowded table, whose deletions shift long probe runs.
    UHMap(uint32_t, uint32_t) map = uhmap(uint32_t, uint32_t);
    bool present[CHURN_KEYS] = { 0 };
    urand_set_seed(CHURN_SEED);

    for (unsigned op = 0; op < CHURN_OPS; ++op) {
        uint32_t const k = (uint32_t)urand_range(0, CHURN_KEYS);
        if (present[k]) {
            utest_assert(uhmap_remove(uint32_t, uint32_t, &map, k));
        } else {
            utest_assert_ok(uhmap_set(uint32_t, uint32_t, &map, k, k * 3U, NULL));
        }
        present[k] = !present[k];
        churn_check(&map, present);
    }

    uhmap_deinit(uint32_t, uint32_t, &map);

    // Set operations, which delete while walking the table, on the resulting keys and on all keys.
    bool all[CHURN_KEYS];
    for (unsigned k = 0; k < CHURN_KEYS; ++k) all[k] = true;

    churn_check_set_op(present, true);
    churn_check_set_op(present, false);
    churn_check_set_op(all, true);
    churn_check_set_op(all, false);
}

// Maps whose values exercise every way values are moved: odd sizes, word multiples and both.
typedef struct Val1 {
    uint8_t b[1];
} Val1;

typedef struct Val3 {
    uint8_t b[3];
} Val3;

typedef struct Val8 {
    uint8_t b[8];
} Val8;

typedef struct Val12 {
    uint8_t b[12];
} Val12;

typedef struct Val24 {
    uint8_t b[24];
} Val24;

static ulib_uint weak_hash(uint32_t key) {
    return ulib_hash_int32(key / WEAK_HASH_RUN);
}

UHSET_INIT(WeakKey, weak_hash, ulib_eq)
UHMAP_DECL(WeakKey, Val1)
UHMAP_DECL(WeakKey, Val3)
UHMAP_DECL(WeakKey, Val8)
UHMAP_DECL(WeakKey, Val12)
UHMAP_DECL(WeakKey, Val24)

static void fill_val(uint8_t *bytes, size_t size, uint32_t key, uint32_t gen) {
    for (size_t i = 0; i < size; ++i) bytes[i] = (uint8_t)((key * 31U) + (gen * 7U) + i);
}

// Checks the map against the reference, where a nonzero generation marks a present key.
#define val_size_check(V, map, gens)                                                               \
    do {                                                                                           \
        ulib_uint count = 0;                                                                       \
        for (uint32_t key = 0; key < VAL_SIZE_KEYS; ++key) {                                       \
            ulib_uint const i = uhmap_find(WeakKey, V, map, key);                                  \
            if (!(gens)[key]) {                                                                    \
                utest_assert(i == UHASH_INDEX_MISSING);                                            \
                continue;                                                                          \
            }                                                                                      \
            V expected;                                                                            \
            fill_val(expected.b, sizeof(expected.b), key, (gens)[key]);                            \
            V const actual = uhmap_val(WeakKey, V, map, i);                                        \
            utest_assert(memcmp(actual.b, expected.b, sizeof(expected.b)) == 0);                   \
            ++count;                                                                               \
        }                                                                                          \
        utest_assert_uint(uhmap_count(WeakKey, V, map), ==, count);                                \
    } while (0)

#define val_size_test(V)                                                                           \
    do {                                                                                           \
        UHMap(WeakKey, V) map = uhmap(WeakKey, V);                                                 \
        uint32_t gens[VAL_SIZE_KEYS] = { 0 };                                                      \
        urand_set_seed(CHURN_SEED);                                                                \
                                                                                                   \
        for (uint32_t op = 1; op <= VAL_SIZE_OPS; ++op) {                                          \
            uint32_t const k = (uint32_t)urand_range(0, VAL_SIZE_KEYS);                            \
            if (gens[k] && urand_range(0, 2)) {                                                    \
                utest_assert(uhmap_remove(WeakKey, V, &map, k));                                   \
                gens[k] = 0;                                                                       \
                continue;                                                                          \
            }                                                                                      \
            V val;                                                                                 \
            fill_val(val.b, sizeof(val.b), k, op);                                                 \
            ulib_uint const size = uhmap_size(WeakKey, V, &map);                                   \
            utest_assert(!ulib_is_err(uhmap_set(WeakKey, V, &map, k, val, NULL)));                 \
            gens[k] = op;                                                                          \
            if (uhmap_size(WeakKey, V, &map) != size) val_size_check(V, &map, gens);               \
        }                                                                                          \
        val_size_check(V, &map, gens);                                                             \
                                                                                                   \
        UHMap(WeakKey, V) copy = uhmap(WeakKey, V);                                                \
        utest_assert_ok(uhmap_copy(WeakKey, V, &map, &copy));                                      \
        val_size_check(V, &copy, gens);                                                            \
        uhmap_deinit(WeakKey, V, &copy);                                                           \
                                                                                                   \
        for (uint32_t k = 0; k < VAL_SIZE_KEYS; k += 2) {                                          \
            if (gens[k]) uhmap_remove(WeakKey, V, &map, k);                                        \
            gens[k] = 0;                                                                           \
        }                                                                                          \
        utest_assert_ok(uhmap_shrink(WeakKey, V, &map));                                           \
        val_size_check(V, &map, gens);                                                             \
        uhmap_deinit(WeakKey, V, &map);                                                            \
    } while (0)

void uhash_test_val_size(void) {
    // Moving values during growth, deletion, copies and shrinking, for each way values are moved.
    val_size_test(Val1);
    val_size_test(Val3);
    val_size_test(Val8);
    val_size_test(Val12);
    val_size_test(Val24);
}
