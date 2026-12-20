/**
 * @author Ivano Bilenchi
 *
 * @copyright Copyright (c) 2018 Ivano Bilenchi <https://ivanobilenchi.com>
 * @copyright SPDX-License-Identifier: ISC
 */

#include "uvec_tests.h"
#include "ulib.h"
#include <math.h>
#include <stdalign.h>
#include <stdint.h>
#include <stdlib.h>

enum {
    // Past the inline storage of an int vector at every ULIB_TYPES width.
    LARGE_COUNT = 100,
    SORT_COUNT = 1000,
    // Well past UVEC_BINARY_SEARCH_THRESH, so sorted searches go through both phases.
    SEARCH_MAX_COUNT = 40,
};

#define uvec_assert_elements(T, vec, ...)                                                          \
    do {                                                                                           \
        T const result[] = { __VA_ARGS__ };                                                        \
        utest_assert_uint(uvec_count(T, vec), ==, ulib_array_count(result));                       \
        utest_assert_buf(uvec_data(T, vec), ==, result, sizeof(result));                           \
    } while (0)

#define uvec_assert_elements_array(T, vec, arr)                                                    \
    utest_assert_buf(uvec_data(T, vec), ==, arr, uvec_count(T, vec) * sizeof(T))

#define uvec_append_items(T, vec, ...)                                                             \
    do {                                                                                           \
        T const p_items[] = { __VA_ARGS__ };                                                       \
        utest_assert_ok(uvec_append_array(T, vec, p_items, ulib_array_count(p_items)));            \
    } while (0)

#if UVEC_SBO
#define uvec_assert_small(T, vec) utest_assert(p_uvec_is_small(T, vec))
#define uvec_assert_large(T, vec) utest_assert(p_uvec_is_large(T, vec))
#else
#define uvec_assert_small(T, vec) ulib_noop
#define uvec_assert_large(T, vec) ulib_noop
#endif

#define VTYPE int
UVEC_INIT_IDENTIFIABLE(VTYPE)
UVEC_INIT(uint64_t)

static void fill_sequence(UVec(VTYPE) *vec, ulib_uint count) {
    utest_assert_ok(uvec_resize(VTYPE, vec, count));
    VTYPE *const data = uvec_data(VTYPE, vec);
    for (ulib_uint i = 0; i < count; ++i) data[i] = (VTYPE)i;
}

void uvec_test_base(void) {
    UVec(VTYPE) v = uvec(VTYPE);

    // An empty vector has nothing to pop.
    utest_assert_uint(uvec_count(VTYPE, &v), ==, 0);
    utest_assert_false(uvec_pop(VTYPE, &v, NULL));

    // Element access.
    uvec_append_items(VTYPE, &v, 3, 2, 4, 1);
    utest_assert_int(uvec_get(VTYPE, &v, 2), ==, 4);
    utest_assert_int(uvec_first(VTYPE, &v), ==, 3);
    utest_assert_int(uvec_last(VTYPE, &v), ==, 1);
    uvec_set(VTYPE, &v, 2, 5);
    uvec_assert_elements(VTYPE, &v, 3, 2, 5, 1);

    // Pushing and popping at the end, optionally returning the popped element.
    utest_assert_ok(uvec_push(VTYPE, &v, 4));
    uvec_assert_elements(VTYPE, &v, 3, 2, 5, 1, 4);

    VTYPE item;
    utest_assert(uvec_pop(VTYPE, &v, &item));
    utest_assert_int(item, ==, 4);
    utest_assert(uvec_pop(VTYPE, &v, NULL));
    uvec_assert_elements(VTYPE, &v, 3, 2, 5);

    // Insertion and removal at an index, shifting the elements that follow.
    utest_assert_ok(uvec_insert_at(VTYPE, &v, 1, 4));
    uvec_assert_elements(VTYPE, &v, 3, 4, 2, 5);
    utest_assert_ok(uvec_insert_at(VTYPE, &v, 4, 6));
    uvec_assert_elements(VTYPE, &v, 3, 4, 2, 5, 6);
    uvec_remove_at(VTYPE, &v, 0);
    uvec_assert_elements(VTYPE, &v, 4, 2, 5, 6);

    // Clearing.
    uvec_clear(VTYPE, &v);
    utest_assert_uint(uvec_count(VTYPE, &v), ==, 0);

    uvec_deinit(VTYPE, &v);
}

void uvec_test_range(void) {
    VTYPE const items[] = { 6, 7 };
    ulib_uint const n = ulib_array_count(items);
    UVec(VTYPE) v = uvec(VTYPE);

    // Setting a range overwrites elements, and grows the vector if the range runs past its end.
    uvec_append_items(VTYPE, &v, 1, 2, 3, 4, 5);
    utest_assert_ok(uvec_set_range(VTYPE, &v, items, 0, n));
    uvec_assert_elements(VTYPE, &v, 6, 7, 3, 4, 5);
    utest_assert_ok(uvec_set_range(VTYPE, &v, items, 4, n));
    uvec_assert_elements(VTYPE, &v, 6, 7, 3, 4, 6, 7);
    utest_assert_ok(uvec_set_range(VTYPE, &v, items, uvec_count(VTYPE, &v), n));
    uvec_assert_elements(VTYPE, &v, 6, 7, 3, 4, 6, 7, 6, 7);

    // Inserting a range at the start, in the middle and at the end.
    uvec_clear(VTYPE, &v);
    uvec_append_items(VTYPE, &v, 1, 2, 3);
    utest_assert_ok(uvec_insert_range(VTYPE, &v, items, 0, n));
    utest_assert_ok(uvec_insert_range(VTYPE, &v, items, 3, n));
    utest_assert_ok(uvec_insert_range(VTYPE, &v, items, uvec_count(VTYPE, &v), n));
    uvec_assert_elements(VTYPE, &v, 6, 7, 1, 6, 7, 2, 3, 6, 7);

    // Removing a range at the start, in the middle and at the end.
    uvec_remove_range(VTYPE, &v, 0, n);
    uvec_remove_range(VTYPE, &v, 1, n);
    uvec_remove_range(VTYPE, &v, 3, n);
    uvec_assert_elements(VTYPE, &v, 1, 2, 3);
    uvec_remove_range(VTYPE, &v, 0, 3);
    utest_assert_uint(uvec_count(VTYPE, &v), ==, 0);

    // Appending arrays and vectors.
    UVec(VTYPE) other = uvec(VTYPE);
    uvec_append_items(VTYPE, &other, 1, 2);
    utest_assert_ok(uvec_append_array(VTYPE, &v, items, n));
    utest_assert_ok(uvec_append(VTYPE, &v, &other));
    uvec_assert_elements(VTYPE, &v, 6, 7, 1, 2);

    uvec_deinit(VTYPE, &other);
    uvec_deinit(VTYPE, &v);
}

void uvec_test_range_aliasing(void) {
    UVec(VTYPE) v = uvec(VTYPE);

    // Appending a vector to itself, which reallocates the storage being copied from.
    uvec_append_items(VTYPE, &v, 1, 2);
    for (unsigned i = 0; i < 5; ++i) utest_assert_ok(uvec_append(VTYPE, &v, &v));
    utest_assert_uint(uvec_count(VTYPE, &v), ==, 64);
    uvec_foreach (VTYPE, &v, it) utest_assert_int(*it.item, ==, (VTYPE)(it.i % 2) + 1);

    // Inserting part of a vector into itself: source elements past the insertion point
    // have already been shifted when they are copied.
    uvec_clear(VTYPE, &v);
    uvec_append_items(VTYPE, &v, 1, 2, 3, 4, 5);
    utest_assert_ok(uvec_insert_range(VTYPE, &v, uvec_data(VTYPE, &v) + 1, 3, 3));
    uvec_assert_elements(VTYPE, &v, 1, 2, 3, 2, 3, 4, 4, 5);

    // Setting a range from an overlapping part of the same vector.
    uvec_clear(VTYPE, &v);
    uvec_append_items(VTYPE, &v, 1, 2, 3, 4, 5);
    utest_assert_ok(uvec_set_range(VTYPE, &v, uvec_data(VTYPE, &v) + 1, 0, 4));
    uvec_assert_elements(VTYPE, &v, 2, 3, 4, 5, 5);

    uvec_deinit(VTYPE, &v);
}

void uvec_test_removal(void) {
    UVec(VTYPE) v = uvec(VTYPE);
    uvec_append_items(VTYPE, &v, 1, 2, 3, 4, 5, 6, 7, 8);

    // Unordered removal fills the hole with the last element.
    uvec_unordered_remove_at(VTYPE, &v, 1);
    uvec_assert_elements(VTYPE, &v, 1, 8, 3, 4, 5, 6, 7);
    uvec_unordered_remove_at(VTYPE, &v, 6);
    uvec_assert_elements(VTYPE, &v, 1, 8, 3, 4, 5, 6);

    // Unordered range removal fills the hole with as many trailing elements,
    // or shifts the tail if it is shorter than the range.
    uvec_unordered_remove_range(VTYPE, &v, 0, 2);
    uvec_assert_elements(VTYPE, &v, 5, 6, 3, 4);
    uvec_unordered_remove_range(VTYPE, &v, 1, 2);
    uvec_assert_elements(VTYPE, &v, 5, 4);
    uvec_unordered_remove_range(VTYPE, &v, 0, 2);
    utest_assert_uint(uvec_count(VTYPE, &v), ==, 0);

    // Removal by value, of the first occurrence only.
    uvec_append_items(VTYPE, &v, 1, 2, 3, 2, 1);
    utest_assert(uvec_remove(VTYPE, &v, 2));
    uvec_assert_elements(VTYPE, &v, 1, 3, 2, 1);
    utest_assert_false(uvec_remove(VTYPE, &v, 4));

    utest_assert(uvec_unordered_remove(VTYPE, &v, 1));
    uvec_assert_elements(VTYPE, &v, 1, 3, 2);
    utest_assert_false(uvec_unordered_remove(VTYPE, &v, 4));

    uvec_deinit(VTYPE, &v);
}

void uvec_test_reorder(void) {
    UVec(VTYPE) v = uvec(VTYPE);

    // Reversing vectors of odd and even length.
    uvec_append_items(VTYPE, &v, 1, 2, 3);
    uvec_reverse(VTYPE, &v);
    uvec_assert_elements(VTYPE, &v, 3, 2, 1);
    uvec_clear(VTYPE, &v);
    uvec_append_items(VTYPE, &v, 1, 2, 3, 4);
    uvec_reverse(VTYPE, &v);
    uvec_assert_elements(VTYPE, &v, 4, 3, 2, 1);

    // Shuffling permutes the elements, neither losing nor duplicating any.
    uvec_clear(VTYPE, &v);
    fill_sequence(&v, LARGE_COUNT);
    uvec_shuffle(VTYPE, &v);
    utest_assert_uint(uvec_count(VTYPE, &v), ==, LARGE_COUNT);
    uvec_sort(VTYPE, &v);
    uvec_foreach (VTYPE, &v, it) utest_assert_int(*it.item, ==, (VTYPE)it.i);

    uvec_deinit(VTYPE, &v);
}

// Checks that every form of iteration visits the elements of a vector holding [0, count) in order.
static void iteration_check(UVec(VTYPE) const *vec) {
    ulib_uint const count = uvec_count(VTYPE, vec);

    // Via foreach.
    ulib_uint visited = 0;
    uvec_foreach (VTYPE, vec, it) {
        utest_assert_uint(it.i, ==, visited);
        utest_assert_int(*it.item, ==, (VTYPE)visited);
        ++visited;
    }
    utest_assert_uint(visited, ==, count);

    // Via foreach_reverse, which stops at index 0 without stepping before the data.
    uvec_foreach_reverse (VTYPE, vec, it) {
        utest_assert_uint(it.i, ==, --visited);
        utest_assert_int(*it.item, ==, (VTYPE)visited);
    }
    utest_assert_uint(visited, ==, 0);

    // Via UIter.
    UIter iter = uvec_iter(VTYPE, vec);
    uiter_foreach (VTYPE, &iter, item) {
        utest_assert_int(*item, ==, (VTYPE)visited);
        ++visited;
    }
    utest_assert_uint(visited, ==, count);
}

void uvec_test_iteration(void) {
    // Empty, within the inline storage, and past it.
    ulib_uint const counts[] = { 0, p_uvec_small_size(VTYPE), LARGE_COUNT };

    for (size_t c = 0; c < ulib_array_count(counts); ++c) {
        UVec(VTYPE) v = uvec(VTYPE);
        fill_sequence(&v, counts[c]);
        iteration_check(&v);
        uvec_deinit(VTYPE, &v);
    }
}

void uvec_test_capacity(void) {
    UVec(VTYPE) v = uvec(VTYPE);

    // Elements are stored inline until they outgrow the vector's own footprint.
    fill_sequence(&v, p_uvec_small_size(VTYPE));
    uvec_assert_small(VTYPE, &v);
    utest_assert_ok(uvec_push(VTYPE, &v, 0));
    uvec_assert_large(VTYPE, &v);
    uvec_clear(VTYPE, &v);

    // Reserving and expanding guarantee room for at least the requested number of elements.
    ulib_uint const capacity = 10;
    utest_assert_ok(uvec_reserve(VTYPE, &v, capacity));
    utest_assert_uint(uvec_size(VTYPE, &v), >=, capacity);
    fill_sequence(&v, capacity - 1);
    utest_assert_ok(uvec_expand(VTYPE, &v, capacity));
    utest_assert_uint(uvec_size(VTYPE, &v), >=, uvec_count(VTYPE, &v) + capacity);

    // Requests past the maximum size fail, leaving the vector unchanged.
    utest_assert_ret(uvec_expand(VTYPE, &v, ULIB_UINT_MAX), ULIB_ERR_MEM);
    utest_assert_ret(uvec_reserve(VTYPE, &v, ULIB_UINT_MAX), ULIB_ERR_MEM);
    utest_assert_uint(uvec_count(VTYPE, &v), ==, capacity - 1);

    // Shrinking fits the storage to the elements, moving them back inline if they fit.
    utest_assert_ok(uvec_shrink(VTYPE, &v));
    utest_assert(p_uvec_is_compact(VTYPE, &v));
    utest_assert_uint(uvec_size(VTYPE, &v), ==, uvec_count(VTYPE, &v));

    uvec_clear(VTYPE, &v);
    utest_assert_ok(uvec_shrink(VTYPE, &v));
    uvec_assert_small(VTYPE, &v);

    uvec_deinit(VTYPE, &v);
}

void uvec_test_resize(void) {
    UVec(VTYPE) v = uvec(VTYPE);

    // Growing within the inline storage, then writing the new elements in place.
    ulib_uint const inline_count = p_uvec_small_size(VTYPE);
    utest_assert_ok(uvec_resize(VTYPE, &v, inline_count));
    uvec_assert_small(VTYPE, &v);
    VTYPE *data = uvec_data(VTYPE, &v);
    for (ulib_uint i = 0; i < inline_count; ++i) data[i] = (VTYPE)i + 1;

    // Growing past the inline storage moves the elements already there.
    utest_assert_ok(uvec_resize(VTYPE, &v, LARGE_COUNT));
    uvec_assert_large(VTYPE, &v);
    utest_assert_uint(uvec_count(VTYPE, &v), ==, LARGE_COUNT);
    data = uvec_data(VTYPE, &v);
    for (ulib_uint i = 0; i < inline_count; ++i) utest_assert_int(data[i], ==, (VTYPE)i + 1);
    for (ulib_uint i = inline_count; i < uvec_count(VTYPE, &v); ++i) data[i] = (VTYPE)i + 1;

    // Shrinking keeps the leading elements.
    utest_assert_ok(uvec_resize(VTYPE, &v, 3));
    uvec_assert_elements(VTYPE, &v, 1, 2, 3);
    utest_assert_ok(uvec_resize(VTYPE, &v, 0));
    utest_assert_uint(uvec_count(VTYPE, &v), ==, 0);

    // A failed resize leaves the vector unchanged.
    utest_assert_ret(uvec_resize(VTYPE, &v, ULIB_UINT_MAX), ULIB_ERR_MEM);
    utest_assert_uint(uvec_count(VTYPE, &v), ==, 0);

    uvec_deinit(VTYPE, &v);
}

void uvec_test_storage(void) {
    // Wrapped arrays are never reallocated, and the vector reports an unbounded size.
    VTYPE s_array[32] = { 1, 2, 3 };
    UVec(VTYPE) v = uvec_wrap(VTYPE, s_array, 3);
    utest_assert_uint(uvec_size(VTYPE, &v), ==, ULIB_UINT_MAX);
    uvec_assert_elements(VTYPE, &v, 1, 2, 3);

    utest_assert_ok(uvec_push(VTYPE, &v, 4));
    uvec_assert_elements(VTYPE, &v, 1, 2, 3, 4);
    utest_assert_ok(uvec_reserve(VTYPE, &v, 1000));
    utest_assert_ok(uvec_shrink(VTYPE, &v));
    utest_assert_ptr(uvec_data(VTYPE, &v), ==, s_array);

    // Assigned arrays are owned by the vector, which grows them like its own storage.
    VTYPE *d_array = (VTYPE *)ulib_calloc_array(d_array, 4);
    v = uvec_assign(VTYPE, d_array, 4);
    utest_assert_uint(uvec_size(VTYPE, &v), ==, 4);
    uvec_assert_elements(VTYPE, &v, 0, 0, 0, 0);

    utest_assert_ok(uvec_push(VTYPE, &v, 5));
    utest_assert_uint(uvec_count(VTYPE, &v), ==, 5);
    utest_assert_uint(uvec_size(VTYPE, &v), ==, 8);
    uvec_deinit(VTYPE, &v);

    // Moving a vector transfers its storage, and empties the source.
    fill_sequence(&v, LARGE_COUNT);
    VTYPE *const data = uvec_data(VTYPE, &v);
    UVec(VTYPE) moved = uvec_move(VTYPE, &v);
    utest_assert_ptr(uvec_data(VTYPE, &moved), ==, data);
    utest_assert_uint(uvec_count(VTYPE, &moved), ==, LARGE_COUNT);
    utest_assert_uint(uvec_count(VTYPE, &v), ==, 0);
    uvec_deinit(VTYPE, &moved);

    // Views share the storage of the vector they are taken from.
    uvec_append_items(VTYPE, &v, 1, 2, 3, 4, 5);
    UVec(VTYPE) view = uvec_view(VTYPE, &v, 1, 3);
    uvec_assert_elements(VTYPE, &view, 2, 3, 4);
    view = uvec_view_from(VTYPE, &v, 3);
    uvec_assert_elements(VTYPE, &view, 4, 5);
    view = uvec_view_to(VTYPE, &v, 2);
    uvec_assert_elements(VTYPE, &view, 1, 2);
    utest_assert_ptr(uvec_data(VTYPE, &view), ==, uvec_data(VTYPE, &v));
    uvec_deinit(VTYPE, &v);

    // Inline storage is aligned to the element type even when the vector is not, which only
    // matters where the element type is more strictly aligned than a pointer (e.g. 32-bit ARM).
    struct {
        char c;
        UVec(uint64_t) v;
    } misaligner = { 0, uvec(uint64_t) };
    utest_assert_ok(uvec_push(uint64_t, &misaligner.v, 1));
    uintptr_t const small_data = (uintptr_t)uvec_data(uint64_t, &misaligner.v);
    utest_assert_uint(small_data % alignof(uint64_t), ==, 0);
    uvec_deinit(uint64_t, &misaligner.v);
}

void uvec_test_equality(void) {
    UVec(VTYPE) v1 = uvec(VTYPE);
    UVec(VTYPE) v2 = uvec(VTYPE);
    uvec_append_items(VTYPE, &v1, 3, 2, 4, 1);

    // Copying into a vector and into an array.
    utest_assert_ok(uvec_copy(VTYPE, &v1, &v2));
    utest_assert(uvec_equals(VTYPE, &v1, &v2));

    VTYPE arr[4];
    uvec_copy_to_array(VTYPE, &v1, arr);
    uvec_assert_elements_array(VTYPE, &v1, arr);

    // Vectors differing in length, or in an element, are not equal.
    uvec_pop(VTYPE, &v2, NULL);
    utest_assert_false(uvec_equals(VTYPE, &v1, &v2));
    utest_assert_ok(uvec_push(VTYPE, &v2, 5));
    utest_assert_false(uvec_equals(VTYPE, &v1, &v2));

    uvec_deinit(VTYPE, &v1);
    uvec_deinit(VTYPE, &v2);

    // Floats compare by value: zeros of either sign are equal, and NaN equals nothing.
    UVec(ulib_float) f1 = uvec(ulib_float);
    UVec(ulib_float) f2 = uvec(ulib_float);
    utest_assert_ok(uvec_push(ulib_float, &f1, 0.0));
    utest_assert_ok(uvec_push(ulib_float, &f2, -0.0));
    utest_assert(uvec_equals(ulib_float, &f1, &f2));

    uvec_set(ulib_float, &f1, 0, (ulib_float)NAN);
    uvec_set(ulib_float, &f2, 0, (ulib_float)NAN);
    utest_assert_false(uvec_equals(ulib_float, &f1, &f2));

    uvec_deinit(ulib_float, &f1);
    uvec_deinit(ulib_float, &f2);
}

void uvec_test_search(void) {
    UVec(VTYPE) v = uvec(VTYPE);
    uvec_append_items(VTYPE, &v, 3, 2, 5, 4, 5, 1);

    // Lookups from either end, which differ on repeated elements.
    utest_assert_uint(uvec_index_of(VTYPE, &v, 3), ==, 0);
    utest_assert_uint(uvec_index_of(VTYPE, &v, 1), ==, 5);
    utest_assert_uint(uvec_index_of(VTYPE, &v, 5), ==, 2);
    utest_assert_uint(uvec_index_of_reverse(VTYPE, &v, 3), ==, 0);
    utest_assert_uint(uvec_index_of_reverse(VTYPE, &v, 1), ==, 5);
    utest_assert_uint(uvec_index_of_reverse(VTYPE, &v, 5), ==, 4);
    utest_assert(uvec_contains(VTYPE, &v, 2));
    utest_assert_false(uvec_contains(VTYPE, &v, 7));

    // Minimum and maximum, at their first occurrence.
    utest_assert_uint(uvec_index_of_min(VTYPE, &v), ==, 5);
    utest_assert_uint(uvec_index_of_max(VTYPE, &v), ==, 2);

    // Pushing unique elements, which reports those already present.
    utest_assert_ok(uvec_push_unique(VTYPE, &v, 7));
    utest_assert_ret(uvec_push_unique(VTYPE, &v, 7), ULIB_NO);
    uvec_assert_elements(VTYPE, &v, 3, 2, 5, 4, 5, 1, 7);

    uvec_deinit(VTYPE, &v);
}

void uvec_test_not_found(void) {
    UVec(VTYPE) v = uvec(VTYPE);

    // An empty vector has no minimum or maximum, rather than one at index 0.
    utest_assert_uint(uvec_index_of_min(VTYPE, &v), ==, ULIB_NOT_FOUND);
    utest_assert_uint(uvec_index_of_max(VTYPE, &v), ==, ULIB_NOT_FOUND);
    utest_assert_uint(uvec_index_of(VTYPE, &v, 1), ==, ULIB_NOT_FOUND);

    // Searches for missing elements, including sorted ones before the first and past the last.
    uvec_append_items(VTYPE, &v, 1, 3, 5);
    utest_assert_uint(uvec_index_of(VTYPE, &v, 2), ==, ULIB_NOT_FOUND);
    utest_assert_uint(uvec_index_of_reverse(VTYPE, &v, 2), ==, ULIB_NOT_FOUND);
    utest_assert_uint(uvec_sorted_index_of(VTYPE, &v, 0), ==, ULIB_NOT_FOUND);
    utest_assert_uint(uvec_sorted_index_of(VTYPE, &v, 2), ==, ULIB_NOT_FOUND);
    utest_assert_uint(uvec_sorted_index_of(VTYPE, &v, 6), ==, ULIB_NOT_FOUND);

    uvec_deinit(VTYPE, &v);
}

void uvec_test_sorted(void) {
    UVec(VTYPE) v = uvec(VTYPE);
    ulib_uint idx;

    // Insertion keeps the vector sorted, reporting where each element landed.
    utest_assert_uint(uvec_sorted_insertion_index(VTYPE, &v, 0), ==, 0);
    utest_assert_ok(uvec_sorted_insert(VTYPE, &v, 3, &idx));
    utest_assert_uint(idx, ==, 0);
    utest_assert_ok(uvec_sorted_insert(VTYPE, &v, 1, &idx));
    utest_assert_uint(idx, ==, 0);
    utest_assert_ok(uvec_sorted_insert(VTYPE, &v, 3, &idx));
    utest_assert_uint(idx, ==, 1);
    utest_assert_ok(uvec_sorted_insert(VTYPE, &v, 2, NULL));
    uvec_assert_elements(VTYPE, &v, 1, 2, 3, 3);

    // Unique insertion reports elements already present, and where they are.
    uvec_clear(VTYPE, &v);
    uvec_append_items(VTYPE, &v, 1, 2, 3, 3);
    utest_assert_ret(uvec_sorted_unique_insert(VTYPE, &v, 2, &idx), ULIB_NO);
    utest_assert_uint(idx, ==, 1);
    utest_assert_ok(uvec_sorted_unique_insert(VTYPE, &v, 5, &idx));
    utest_assert_uint(idx, ==, 4);
    uvec_assert_elements(VTYPE, &v, 1, 2, 3, 3, 5);

    // Lookups and removal.
    utest_assert(uvec_sorted_contains(VTYPE, &v, 5));
    utest_assert_false(uvec_sorted_contains(VTYPE, &v, 4));
    utest_assert_uint(uvec_sorted_index_of(VTYPE, &v, 2), ==, 1);
    utest_assert(uvec_sorted_remove(VTYPE, &v, 3));
    uvec_assert_elements(VTYPE, &v, 1, 2, 3, 5);
    utest_assert_false(uvec_sorted_remove(VTYPE, &v, 4));

    // Every insertion index, checked against a linear scan, over runs of duplicates.
    for (VTYPE n = 0; n < SEARCH_MAX_COUNT; ++n) {
        uvec_clear(VTYPE, &v);
        for (VTYPE i = 0; i < n; ++i) utest_assert_ok(uvec_push(VTYPE, &v, i / 3));
        for (VTYPE item = -1; item <= (n / 3) + 1; ++item) {
            ulib_uint expected = 0;
            while (expected < (ulib_uint)n && uvec_get(VTYPE, &v, expected) < item) ++expected;
            utest_assert_uint(uvec_sorted_insertion_index(VTYPE, &v, item), ==, expected);
        }
    }

    uvec_deinit(VTYPE, &v);
}

static int vtype_compare(void const *a, void const *b) {
    VTYPE const x = *(VTYPE const *)a;
    VTYPE const y = *(VTYPE const *)b;
    return (x > y) - (x < y);
}

void uvec_test_sort(void) {
    VTYPE array[SORT_COUNT];
    UVec(VTYPE) v = uvec(VTYPE);

    // Mostly unique elements, sorted again once already sorted.
    for (unsigned i = 0; i < SORT_COUNT; ++i) array[i] = (VTYPE)urand();
    utest_assert_ok(uvec_append_array(VTYPE, &v, array, SORT_COUNT));
    qsort(array, SORT_COUNT, sizeof(*array), vtype_compare);
    uvec_sort(VTYPE, &v);
    uvec_assert_elements_array(VTYPE, &v, array);
    uvec_sort(VTYPE, &v);
    uvec_assert_elements_array(VTYPE, &v, array);

    // Repeated elements, sorted again once already sorted.
    for (unsigned i = 0; i < SORT_COUNT; ++i) array[i] = (VTYPE)(urand() % 10U);
    uvec_clear(VTYPE, &v);
    utest_assert_ok(uvec_append_array(VTYPE, &v, array, SORT_COUNT));
    qsort(array, SORT_COUNT, sizeof(*array), vtype_compare);
    uvec_sort(VTYPE, &v);
    uvec_assert_elements_array(VTYPE, &v, array);
    uvec_sort(VTYPE, &v);
    uvec_assert_elements_array(VTYPE, &v, array);

    // Sorting a range leaves the elements around it in place.
    uvec_clear(VTYPE, &v);
    uvec_append_items(VTYPE, &v, 3, 2, 2, 2, 4, 1, 5, 6, 5);
    uvec_sort_range(VTYPE, &v, 3, 3);
    uvec_assert_elements(VTYPE, &v, 3, 2, 2, 1, 2, 4, 5, 6, 5);

    uvec_deinit(VTYPE, &v);
}

void uvec_test_max_heapq(void) {
    VTYPE const arr[] = { 5, 6, 2, 2, 3, 7, 9, 8, 9, 4, 1 };
    VTYPE const max[] = { 5, 6, 6, 6, 6, 7, 9, 9, 9, 9, 9 };
    VTYPE const sorted[] = { 9, 9, 8, 7, 6, 5, 4, 3, 2, 2, 1 };

    UVec(VTYPE) heap = uvec(VTYPE);
    VTYPE item;

    // Pushing keeps the maximum at the front.
    for (unsigned i = 0; i < ulib_array_count(arr); ++i) {
        utest_assert_ok(uvec_max_heapq_push(VTYPE, &heap, arr[i]));
        utest_assert_uint(uvec_count(VTYPE, &heap), ==, i + 1);
        utest_assert_int(uvec_first(VTYPE, &heap), ==, max[i]);
    }

    // Popping returns the elements in descending order.
    for (unsigned i = 0; i < ulib_array_count(arr); ++i) {
        utest_assert(uvec_max_heapq_pop(VTYPE, &heap, &item));
        utest_assert_int(item, ==, sorted[i]);
        utest_assert_uint(uvec_count(VTYPE, &heap), ==, ulib_array_count(arr) - i - 1);
    }

    // An empty queue has nothing to pop, replace or remove.
    utest_assert_false(uvec_max_heapq_pop(VTYPE, &heap, NULL));
    utest_assert_false(uvec_max_heapq_replace(VTYPE, &heap, 0, NULL));
    utest_assert_false(uvec_max_heapq_remove(VTYPE, &heap, 0));

    // Turning an arbitrary vector into a queue.
    uvec_append_array(VTYPE, &heap, arr, ulib_array_count(arr));
    uvec_max_heapq_make(VTYPE, &heap);

    for (unsigned i = 0; i < ulib_array_count(arr); ++i) {
        utest_assert(uvec_max_heapq_pop(VTYPE, &heap, &item));
        utest_assert_int(item, ==, sorted[i]);
    }

    // Push-pop returns the pushed element if it exceeds the maximum, and the maximum otherwise.
    uvec_append_array(VTYPE, &heap, arr, ulib_array_count(arr));
    uvec_max_heapq_make(VTYPE, &heap);

    uvec_max_heapq_push_pop(VTYPE, &heap, 10, &item);
    utest_assert_int(item, ==, 10);
    uvec_max_heapq_push_pop(VTYPE, &heap, 5, &item);
    utest_assert_int(item, ==, 9);

    // Removal of arbitrary elements.
    utest_assert(uvec_max_heapq_remove(VTYPE, &heap, 5));
    utest_assert_false(uvec_max_heapq_remove(VTYPE, &heap, 0));

    // Replacement, which returns the previous maximum.
    utest_assert(uvec_max_heapq_replace(VTYPE, &heap, 10, &item));
    utest_assert_int(item, ==, 9);
    utest_assert(uvec_max_heapq_replace(VTYPE, &heap, 9, &item));
    utest_assert_int(item, ==, 10);
    utest_assert(uvec_max_heapq_pop(VTYPE, &heap, &item));
    utest_assert_int(item, ==, 9);

    uvec_deinit(VTYPE, &heap);
}

void uvec_test_min_heapq(void) {
    VTYPE const arr[] = { 5, 6, 2, 2, 3, 7, 9, 8, 9, 4, 1 };
    VTYPE const min[] = { 5, 5, 2, 2, 2, 2, 2, 2, 2, 2, 1 };
    VTYPE const sorted[] = { 1, 2, 2, 3, 4, 5, 6, 7, 8, 9, 9 };

    UVec(VTYPE) heap = uvec(VTYPE);
    VTYPE item;

    // Pushing keeps the minimum at the front.
    for (unsigned i = 0; i < ulib_array_count(arr); ++i) {
        utest_assert_ok(uvec_min_heapq_push(VTYPE, &heap, arr[i]));
        utest_assert_uint(uvec_count(VTYPE, &heap), ==, i + 1);
        utest_assert_int(uvec_first(VTYPE, &heap), ==, min[i]);
    }

    // Popping returns the elements in ascending order.
    for (unsigned i = 0; i < ulib_array_count(arr); ++i) {
        utest_assert(uvec_min_heapq_pop(VTYPE, &heap, &item));
        utest_assert_int(item, ==, sorted[i]);
        utest_assert_uint(uvec_count(VTYPE, &heap), ==, ulib_array_count(arr) - i - 1);
    }

    // An empty queue has nothing to pop, replace or remove.
    utest_assert_false(uvec_min_heapq_pop(VTYPE, &heap, NULL));
    utest_assert_false(uvec_min_heapq_replace(VTYPE, &heap, 0, NULL));
    utest_assert_false(uvec_min_heapq_remove(VTYPE, &heap, 0));

    // Turning an arbitrary vector into a queue.
    uvec_append_array(VTYPE, &heap, arr, ulib_array_count(arr));
    uvec_min_heapq_make(VTYPE, &heap);

    for (unsigned i = 0; i < ulib_array_count(arr); ++i) {
        utest_assert(uvec_min_heapq_pop(VTYPE, &heap, &item));
        utest_assert_int(item, ==, sorted[i]);
    }

    // Push-pop returns the pushed element if it precedes the minimum, and the minimum otherwise.
    uvec_append_array(VTYPE, &heap, arr, ulib_array_count(arr));
    uvec_min_heapq_make(VTYPE, &heap);

    uvec_min_heapq_push_pop(VTYPE, &heap, 0, &item);
    utest_assert_int(item, ==, 0);
    uvec_min_heapq_push_pop(VTYPE, &heap, 5, &item);
    utest_assert_int(item, ==, 1);

    // Removal of arbitrary elements.
    utest_assert(uvec_min_heapq_remove(VTYPE, &heap, 5));
    utest_assert_false(uvec_min_heapq_remove(VTYPE, &heap, 0));

    // Replacement, which returns the previous minimum.
    utest_assert(uvec_min_heapq_replace(VTYPE, &heap, 0, &item));
    utest_assert_int(item, ==, 2);
    utest_assert(uvec_min_heapq_replace(VTYPE, &heap, 1, &item));
    utest_assert_int(item, ==, 0);
    utest_assert(uvec_min_heapq_pop(VTYPE, &heap, &item));
    utest_assert_int(item, ==, 1);

    uvec_deinit(VTYPE, &heap);
}
