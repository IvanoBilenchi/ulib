/**
 * A type-safe, generic C hash table.
 *
 * @author Ivano Bilenchi
 *
 * @copyright Copyright (c) 2019 Ivano Bilenchi <https://ivanobilenchi.com>
 * @copyright SPDX-License-Identifier: ISC
 *
 * @note UHash borrows core functionality from the khashl library, licensed as follows:
 * @copyright Copyright (c) 2019- Attractive Chaos <attractor@live.co.uk>
 * @copyright SPDX-License-Identifier: MIT
 *
 * @file
 */

#ifndef UHASH_H
#define UHASH_H

#include "ualloc.h"
#include "uattrs.h"
#include "ubit.h"
#include "udebug.h"
#include "uhash_func.h" // IWYU pragma: export
#include "uiter.h"      // IWYU pragma: keep, needed for UIter
#include "ulib_ret.h"
#include "unumber.h"
#include "uutils.h"
#include "uwarning.h" // IWYU pragma: keep, needed for ulib_unused
#include <limits.h>
#include <stdint.h>
#include <string.h>

ULIB_BEGIN_DECLS

// Types

/**
 * References a specific hash set type.
 *
 * @note Generated names are built from the element type, so it must be a single identifier: use a
 *       typedef for any other type, such as @ctype{unsigned int} or @ctype{char *}.
 *
 * @param T @ctype{symbol} Type of the elements.
 */
#define UHSet(T) ULIB_MACRO_CONCAT(UHSet_, T)

/**
 * Generic hash set type.
 *
 * @note This is a placeholder for documentation purposes. You should use the
 *       @func{UHSet(T)} macro to reference a specific hash set type.
 * @alias typedef struct UHSet(T) UHSet(T);
 */

/**
 * References a specific hash map type.
 *
 * @note Generated names are built from the key and value types, so both must be single
 *       identifiers: use a typedef for any other type, such as @ctype{unsigned int} or
 *       @ctype{char *}.
 *
 * @param T @ctype{symbol} Type of the keys.
 * @param V @ctype{symbol} Type of the values.
 */
#define UHMap(T, V) ULIB_MACRO_CONCAT(UHMap_, ULIB_MACRO_CONCAT(T, ULIB_MACRO_CONCAT(_, V)))

/**
 * Generic hash map type.
 *
 * @note This is a placeholder for documentation purposes. You should use the
 *       @func{UHMap(T, V)} macro to reference a specific hash map type.
 * @alias typedef struct UHMap(T, V) UHMap(T, V);
 */

/**
 * Hash set type forward declaration.
 *
 * @param T @ctype{symbol} Type of the elements.
 */
#define uhset_decl(T) typedef struct UHSet(T) UHSet(T)

/**
 * @defgroup UHash_constants UHash constants
 * @{
 */

/// Index returned when a key is not present in the hash table.
#define UHASH_INDEX_MISSING ULIB_UINT_MAX

/**
 * Computes the maximum number of elements that the table can contain
 * before it needs to be resized in order to enforce its load factor.
 *
 * @param buckets Number of buckets.
 * @return Upper bound.
 *
 * @note The default load factor is 0.75.
 * @warning Must return a value that is strictly less than the number of buckets.
 * @alias ulib_uint uhash_upper_bound(ulib_uint buckets);
 */
#ifndef uhash_upper_bound
#define uhash_upper_bound(buckets) p_uhash_upper_bound_default(buckets)
#endif

/// @}

// Utilities
#define p_uhash_copy_items(T, dest, src, n)                                                        \
    memcpy((void *)(dest), (void const *)(src), (n) * sizeof(T))
#define p_uhash_size_from_exp(e) ulib_uint_pow2(e)
#define p_uhash_exp_from_size(s) ((ulib_byte)ulib_uint_ceil_log2(s))
#define p_uhash_size_gt0(h) p_uhash_size_from_exp((h)->_exp)
#define P_UHASH_SIZE_MAX ulib_uint_pow2((sizeof(ulib_uint) * CHAR_BIT) - 1)

// Flags manipulation macros. Flags are machine words, so that iterating skips empty buckets
// a word at a time.
#define P_UHF_WORD_BITS ((ulib_uint)(sizeof(size_t) * CHAR_BIT))
#define p_uhf_size(m) (((size_t)(m) + P_UHF_WORD_BITS - 1U) / P_UHF_WORD_BITS)
#define p_uhf_size_from_exp(e) p_uhf_size(p_uhash_size_from_exp(e))
#define p_uhf_bit(i) ((size_t)1U << ((i) % P_UHF_WORD_BITS))
#define p_uhf_is_used(flag, i) ((flag)[(i) / P_UHF_WORD_BITS] & p_uhf_bit(i))
#define p_uhf_set_used(flag, i) ((flag)[(i) / P_UHF_WORD_BITS] |= p_uhf_bit(i))
#define p_uhf_set_empty(flag, i) ((flag)[(i) / P_UHF_WORD_BITS] &= ~p_uhf_bit(i))

// Iterates over the used buckets a flag word at a time, so empty buckets cost no branches.
typedef struct p_uhash_cursor {
    size_t word;
    ulib_uint base;
} p_uhash_cursor;

// Initialized in place: returned by value, the compiler may pack both fields in one register.
ULIB_INLINE void p_uhash_cursor_init(p_uhash_cursor *cursor, size_t const *flags, ulib_uint size) {
    cursor->word = size ? flags[0] : 0;
    cursor->base = 0;
}

ULIB_INLINE bool
p_uhash_cursor_next(p_uhash_cursor *cursor, size_t const *flags, ulib_uint size, ulib_uint *i) {
    while (!cursor->word) {
        cursor->base += P_UHF_WORD_BITS;
        if (cursor->base >= size) return false;
        cursor->word = flags[cursor->base / P_UHF_WORD_BITS];
    }
    ulib_byte const bit = (ulib_byte)ubit_first_set(cursor->word);
    *i = cursor->base;
    *i += bit;
    cursor->word &= cursor->word - 1U;
    return true;
}

ULIB_CONST ULIB_INLINE ulib_uint p_uhash_upper_bound_default(ulib_uint buckets) {
    return (buckets >> 1U) + (buckets >> 2U); // 0.75 * buckets
}

ULIB_CONST ULIB_INLINE unsigned char *p_uhash_val_at(void *vals, ulib_uint i, size_t size) {
    return (unsigned char *)vals + ((size_t)i * size);
}

ULIB_INLINE void p_uhash_free_vals(void **vals) {
    if (!vals) return;
    ulib_free(*vals);
    *vals = NULL;
}

// Values are moved without calls, so that deleting stays a leaf function: a call anywhere in its
// loop makes every delete save and restore registers, even in sets, which have no values.
// Each copy loads into a local, then stores from it: clang would merge plain 4 and 8 byte
// memcpys into a single memcpy of the runtime size, which is a function call.

ULIB_INLINE void p_uhash_copy_u32(unsigned char *d, unsigned char const *s) {
    uint32_t t;
    memcpy(&t, s, sizeof(t));
    memcpy(d, &t, sizeof(t));
}

ULIB_INLINE void p_uhash_copy_u64(unsigned char *d, unsigned char const *s) {
    uint64_t t;
    memcpy(&t, s, sizeof(t));
    memcpy(d, &t, sizeof(t));
}

ULIB_INLINE void p_uhash_swap_u32(unsigned char *a, unsigned char *b) {
    uint32_t ta;
    uint32_t tb;
    memcpy(&ta, a, sizeof(ta));
    memcpy(&tb, b, sizeof(tb));
    memcpy(a, &tb, sizeof(tb));
    memcpy(b, &ta, sizeof(ta));
}

ULIB_INLINE void p_uhash_swap_u64(unsigned char *a, unsigned char *b) {
    uint64_t ta;
    uint64_t tb;
    memcpy(&ta, a, sizeof(ta));
    memcpy(&tb, b, sizeof(tb));
    memcpy(a, &tb, sizeof(tb));
    memcpy(b, &ta, sizeof(ta));
}

ULIB_INLINE void p_uhash_val_copy(void *vals, ulib_uint dst, ulib_uint src, size_t size) {
    unsigned char *d = p_uhash_val_at(vals, dst, size);
    unsigned char const *s = p_uhash_val_at(vals, src, size);

    if (size == sizeof(uint32_t)) {
        p_uhash_copy_u32(d, s);
        return;
    }

    if (size == sizeof(uint64_t)) {
        p_uhash_copy_u64(d, s);
        return;
    }

    for (; size >= sizeof(uint32_t); size -= sizeof(uint32_t)) {
        p_uhash_copy_u32(d, s);
        d += sizeof(uint32_t);
        s += sizeof(uint32_t);
    }

    for (; size; --size) *d++ = *s++;
}

ULIB_INLINE void p_uhash_val_swap(void *vals, ulib_uint i, ulib_uint j, size_t size) {
    unsigned char *a = p_uhash_val_at(vals, i, size);
    unsigned char *b = p_uhash_val_at(vals, j, size);

    if (size == sizeof(uint32_t)) {
        p_uhash_swap_u32(a, b);
        return;
    }

    if (size == sizeof(uint64_t)) {
        p_uhash_swap_u64(a, b);
        return;
    }

    for (; size >= sizeof(uint32_t); size -= sizeof(uint32_t)) {
        p_uhash_swap_u32(a, b);
        a += sizeof(uint32_t);
        b += sizeof(uint32_t);
    }

    for (; size; --size, ++a, ++b) ulib_swap(unsigned char, *a, *b);
}

/*
 * Defines a new hash set type.
 *
 * @param T @ctype{symbol} Type of the elements.
 */
#define P_UHSET_DEF_TYPE_HEAD(T)                                                                   \
    typedef struct UHSet_##T {                                                                     \
        /** @cond */                                                                               \
        ulib_byte _exp;                                                                            \
        ulib_uint _count;                                                                          \
        size_t *_flags;                                                                            \
        T *_keys;                                                                                  \
        /** @endcond */

#define P_UHSET_DEF_TYPE_FOOT(T)                                                                   \
    }                                                                                              \
    UHSet_##T;                                                                                     \
                                                                                                   \
    /** @cond */                                                                                   \
    typedef struct UHSet_Loop_##T {                                                                \
        UHSet(T) const *_h;                                                                        \
        T *key;                                                                                    \
        ulib_uint i;                                                                               \
        ulib_uint _size;                                                                           \
        p_uhash_cursor _cursor;                                                                    \
    } UHSet_Loop_##T;                                                                              \
    /** @endcond */

#define P_UHSET_DEF_TYPE(T)                                                                        \
    P_UHSET_DEF_TYPE_HEAD(T)                                                                       \
    P_UHSET_DEF_TYPE_FOOT(T)

/*
 * Defines a new hash set type with per-instance hash and equality functions.
 *
 * @param T @ctype{symbol} Type of the elements.
 */
#define P_UHSET_DEF_TYPE_PI(T)                                                                     \
    P_UHSET_DEF_TYPE_HEAD(T)                                                                       \
    ulib_uint (*_hfunc)(T key);                                                                    \
    bool (*_efunc)(T lhs, T rhs);                                                                  \
    P_UHSET_DEF_TYPE_FOOT(T)

/*
 * Generates function declarations for the specified hash set type.
 *
 * @param T @ctype{symbol} Type of the elements.
 * @param ATTRS @ctype{attributes} Attributes of the declarations.
 */
#define P_UHSET_DECL(T, ATTRS)                                                                     \
    /** @cond */                                                                                   \
    ATTRS ULIB_CONST UHSet_##T uhset_##T(void);                                                    \
    ATTRS ulib_ret p_uhset_populate_##T(UHSet_##T *h, T const *keys, void const *src_vals,         \
                                        ulib_uint n, void **vals, size_t val_size);                \
    ATTRS void uhset_deinit_##T(UHSet_##T *h);                                                     \
    ATTRS ulib_ret p_uhset_copy_##T(UHSet_##T const *src, UHSet_##T *dest, void const *src_vals,   \
                                    void **dest_vals, size_t val_size);                            \
    ATTRS ulib_ret uhset_copy_##T(UHSet_##T const *src, UHSet_##T *dest);                          \
    ATTRS void uhset_clear_##T(UHSet_##T *h);                                                      \
    ATTRS ULIB_PURE ulib_uint uhset_find_##T(UHSet_##T const *h, T key);                           \
    ATTRS ulib_ret p_uhset_resize_##T(UHSet_##T *h, ulib_uint new_size, void **vals,               \
                                      size_t val_size);                                            \
    ATTRS ulib_ret p_uhset_put_##T(UHSet_##T *h, T key, ulib_uint *idx, void **vals,               \
                                   size_t val_size);                                               \
    ATTRS void p_uhset_delete_##T(UHSet_##T *h, ulib_uint k, void *vals, size_t val_size);         \
    ATTRS ulib_ret uhset_insert_##T(UHSet_##T *h, T key, T *existing);                             \
    ATTRS bool uhset_replace_##T(UHSet_##T *h, T key, T *replaced);                                \
    ATTRS bool uhset_remove_##T(UHSet_##T *h, T key, T *removed);                                  \
    ATTRS ULIB_PURE bool uhset_is_superset_##T(UHSet_##T const *h1, UHSet_##T const *h2);          \
    ATTRS ulib_ret uhset_union_##T(UHSet_##T *h1, UHSet_##T const *h2, UHSet_##T *added);          \
    ATTRS ulib_ret uhset_intersect_##T(UHSet_##T *h1, UHSet_##T const *h2, UHSet_##T *diff);       \
    ATTRS ulib_ret uhset_diff_##T(UHSet_##T *h1, UHSet_##T const *h2, UHSet_##T *inter);           \
    ATTRS ULIB_PURE ulib_uint uhset_hash_##T(UHSet_##T const *h);                                  \
    ATTRS ULIB_PURE T uhset_get_any_##T(UHSet_##T const *h, T if_empty);                           \
    /** @endcond */

/*
 * Generates function declarations for the specified hash set type
 * with per-instance hash and equality functions.
 *
 * @param T @ctype{symbol} Type of the elements.
 * @param ATTRS @ctype{attributes} Attributes of the declarations.
 */
#define P_UHSET_DECL_PI(T, ATTRS)                                                                  \
    P_UHSET_DECL(T, ATTRS)                                                                         \
    /** @cond */                                                                                   \
    ATTRS ULIB_CONST UHSet_##T uhset_pi_##T(ulib_uint (*hash_func)(T key),                         \
                                            bool (*equal_func)(T lhs, T rhs));                     \
                                                                                                   \
    /** @endcond */

/*
 * Generates inline function definitions for the specified hash set type.
 *
 * @param T @ctype{symbol} Type of the elements.
 * @param ATTRS @ctype{attributes} Attributes of the definitions.
 */
#define P_UHSET_DEF_INLINE(T, ATTRS)                                                               \
    /** @cond */                                                                                   \
    ATTRS ULIB_PURE ULIB_INLINE ulib_uint uhset_size_##T(UHSet_##T const *h) {                     \
        if (!h->_exp) return 0;                                                                    \
        return p_uhash_size_from_exp(h->_exp);                                                     \
    }                                                                                              \
                                                                                                   \
    ATTRS ULIB_PURE ULIB_INLINE ulib_uint uhset_count_##T(UHSet_##T const *h) {                    \
        return h->_count;                                                                          \
    }                                                                                              \
                                                                                                   \
    ATTRS ULIB_INLINE UHSet_##T uhset_move_##T(UHSet_##T *h) {                                     \
        UHSet_##T temp = *h;                                                                       \
        UHSet_##T zero = ulib_zero_init;                                                           \
        *h = zero;                                                                                 \
        return temp;                                                                               \
    }                                                                                              \
                                                                                                   \
    ATTRS ULIB_PURE ULIB_INLINE bool uhset_exists_##T(UHSet_##T const *h, ulib_uint i) {           \
        return p_uhf_is_used(h->_flags, i);                                                        \
    }                                                                                              \
                                                                                                   \
    ATTRS ULIB_PURE ULIB_INLINE T uhset_key_##T(UHSet_##T const *h, ulib_uint i) {                 \
        return h->_keys[i];                                                                        \
    }                                                                                              \
                                                                                                   \
    ATTRS ULIB_PURE ULIB_INLINE ulib_uint uhset_key_idx_##T(UHSet_##T const *h, T const *key) {    \
        return (ulib_uint)(key - h->_keys);                                                        \
    }                                                                                              \
                                                                                                   \
    ATTRS ULIB_INLINE void uhset_set_key_##T(UHSet_##T *h, ulib_uint i, T key) {                   \
        h->_keys[i] = key;                                                                         \
    }                                                                                              \
                                                                                                   \
    ATTRS ULIB_PURE ULIB_INLINE ulib_uint uhset_next_##T(UHSet_##T const *h, ulib_uint i) {        \
        ulib_uint const size = uhset_size_##T(h);                                                  \
        for (; i < size && !uhset_exists_##T(h, i); ++i) {}                                        \
        return i;                                                                                  \
    }                                                                                              \
                                                                                                   \
    ATTRS ULIB_PURE ULIB_INLINE bool uhset_contains_##T(UHSet_##T const *h, T key) {               \
        return uhset_find_##T(h, key) != UHASH_INDEX_MISSING;                                      \
    }                                                                                              \
                                                                                                   \
    ATTRS ULIB_INLINE ulib_ret uhset_resize_##T(UHSet_##T *h, ulib_uint new_size) {                \
        return p_uhset_resize_##T(h, new_size, NULL, 0);                                           \
    }                                                                                              \
                                                                                                   \
    ATTRS ULIB_INLINE ulib_ret uhset_shrink_##T(UHSet_##T *h) {                                    \
        return uhset_resize_##T(h, h->_count);                                                     \
    }                                                                                              \
                                                                                                   \
    ATTRS ULIB_INLINE ulib_ret uhset_put_##T(UHSet_##T *h, T key, ulib_uint *idx) {                \
        return p_uhset_put_##T(h, key, idx, NULL, 0);                                              \
    }                                                                                              \
                                                                                                   \
    ATTRS ULIB_INLINE void uhset_delete_##T(UHSet_##T *h, ulib_uint k) {                           \
        p_uhset_delete_##T(h, k, NULL, 0);                                                         \
    }                                                                                              \
                                                                                                   \
    ATTRS ULIB_PURE ULIB_INLINE bool uhset_equals_##T(UHSet_##T const *h1, UHSet_##T const *h2) {  \
        return h1->_count == h2->_count && uhset_is_superset_##T(h1, h2);                          \
    }                                                                                              \
                                                                                                   \
    ATTRS ULIB_PURE ULIB_INLINE UIter uhset_iter_##T(UHSet_##T const *h) {                         \
        return p_uiter_hash((void *)h, uhset_size_##T(h), sizeof(T));                              \
    }                                                                                              \
                                                                                                   \
    ATTRS ULIB_PURE ULIB_INLINE UHSet_Loop_##T p_uhset_loop_##T(UHSet_##T const *h) {              \
        UHSet_Loop_##T loop = ulib_zero_init;                                                      \
        loop._h = h;                                                                               \
        loop._size = uhset_size_##T(h);                                                            \
        p_uhash_cursor_init(&loop._cursor, h->_flags, loop._size);                                 \
        return loop;                                                                               \
    }                                                                                              \
                                                                                                   \
    ATTRS ULIB_INLINE bool p_uhset_loop_next_##T(UHSet_Loop_##T *loop) {                           \
        if (!p_uhash_cursor_next(&loop->_cursor, loop->_h->_flags, loop->_size, &loop->i)) {       \
            return false;                                                                          \
        }                                                                                          \
        loop->key = loop->_h->_keys + loop->i;                                                     \
        return true;                                                                               \
    }                                                                                              \
    /** @endcond */

/*
 * Generates init function definitions for the specified hash set type.
 *
 * @param T @ctype{symbol} Type of the elements.
 * @param ATTRS @ctype{attributes} Attributes of the definitions.
 */
#define P_UHSET_IMPL_INIT(T, ATTRS)                                                                \
                                                                                                   \
    ATTRS UHSet_##T uhset_##T(void) {                                                              \
        UHSet_##T h = ulib_zero_init;                                                              \
        return h;                                                                                  \
    }

/*
 * Generates init function definitions for the specified hash set type
 * with per-instance hash and equality functions.
 *
 * @param T @ctype{symbol} Type of the elements.
 * @param ATTRS @ctype{attributes} Attributes of the definitions.
 * @param default_hfunc @ctype{(T) -> #ulib_uint} Hash function.
 * @param default_efunc @ctype{(T, T) -> bool} Equality function.
 */
#define P_UHSET_IMPL_INIT_PI(T, ATTRS, default_hfunc, default_efunc)                               \
                                                                                                   \
    ATTRS UHSet_##T uhset_pi_##T(ulib_uint (*hash_func)(T key),                                    \
                                 bool (*equal_func)(T lhs, T rhs)) {                               \
        UHSet_##T h = ulib_zero_init;                                                              \
        h._hfunc = hash_func;                                                                      \
        h._efunc = equal_func;                                                                     \
        return h;                                                                                  \
    }                                                                                              \
                                                                                                   \
    ATTRS UHSet_##T uhset_##T(void) {                                                              \
        return uhset_pi_##T(default_hfunc, default_efunc);                                         \
    }

/*
 * Generates common function definitions for the specified hash set type.
 *
 * @param T @ctype{symbol} Type of the elements.
 * @param ATTRS @ctype{attributes} Attributes of the definitions.
 * @param hash_func @ctype{(T) -> #ulib_uint} Hash function.
 * @param equal_func @ctype{(T, T) -> bool} Equality function.
 */
#define P_UHSET_IMPL_COMMON(T, ATTRS, hash_func, equal_func)                                       \
                                                                                                   \
    ATTRS ulib_ret p_uhset_populate_##T(UHSet_##T *h, T const *keys, void const *src_vals,         \
                                        ulib_uint n, void **vals, size_t val_size) {               \
        if (n == 0) return ULIB_OK;                                                                \
        ulib_analyzer_assert(h);                                                                   \
        if (p_uhset_resize_##T(h, n, vals, val_size)) goto err;                                    \
                                                                                                   \
        for (ulib_uint i = 0; i < n; ++i) {                                                        \
            ulib_uint k;                                                                           \
            if (ulib_is_err(p_uhset_put_##T(h, keys[i], &k, vals, val_size))) goto err;            \
            if (!vals) continue;                                                                   \
            memcpy(p_uhash_val_at(*vals, k, val_size),                                             \
                   (unsigned char const *)src_vals + ((size_t)i * val_size), val_size);            \
        }                                                                                          \
                                                                                                   \
        return ULIB_OK;                                                                            \
                                                                                                   \
    err:                                                                                           \
        uhset_deinit_##T(h);                                                                       \
        return ULIB_ERR_MEM;                                                                       \
    }                                                                                              \
                                                                                                   \
    static void p_uhset_free_storage_##T(UHSet_##T *h) {                                           \
        ulib_free((void *)h->_keys);                                                               \
        ulib_free(h->_flags);                                                                      \
        h->_keys = NULL;                                                                           \
        h->_flags = NULL;                                                                          \
        h->_exp = 0;                                                                               \
        h->_count = 0;                                                                             \
    }                                                                                              \
                                                                                                   \
    ATTRS void uhset_deinit_##T(UHSet_##T *h) {                                                    \
        p_uhset_free_storage_##T(h);                                                               \
        UHSet_##T zero = ulib_zero_init;                                                           \
        *h = zero;                                                                                 \
    }                                                                                              \
                                                                                                   \
    static ulib_ret p_uhset_copy_keys_##T(UHSet_##T const *src, UHSet_##T *dest) {                 \
        if (!src->_exp) {                                                                          \
            p_uhset_free_storage_##T(dest);                                                        \
            return ULIB_OK;                                                                        \
        }                                                                                          \
                                                                                                   \
        ulib_uint const size = p_uhash_size_gt0(src);                                              \
        size_t const n_flags = p_uhf_size(size);                                                   \
        size_t *new_flags = (size_t *)ulib_realloc_array(dest->_flags, n_flags);                   \
        if (!new_flags) return ULIB_ERR_MEM;                                                       \
        dest->_flags = new_flags;                                                                  \
                                                                                                   \
        T *new_keys = (T *)ulib_realloc_array(dest->_keys, size);                                  \
        if (!new_keys) {                                                                           \
            /* The flags may have shrunk below the current size, so the table is emptied. */       \
            dest->_exp = 0;                                                                        \
            dest->_count = 0;                                                                      \
            return ULIB_ERR_MEM;                                                                   \
        }                                                                                          \
        dest->_keys = new_keys;                                                                    \
                                                                                                   \
        p_uhash_copy_items(size_t, new_flags, src->_flags, n_flags);                               \
        p_uhash_copy_items(T, new_keys, src->_keys, size);                                         \
        dest->_exp = src->_exp;                                                                    \
        dest->_count = src->_count;                                                                \
                                                                                                   \
        return ULIB_OK;                                                                            \
    }                                                                                              \
                                                                                                   \
    ATTRS ulib_ret p_uhset_copy_##T(UHSet_##T const *src, UHSet_##T *dest, void const *src_vals,   \
                                    void **dest_vals, size_t val_size) {                           \
        ulib_ret const ret = p_uhset_copy_keys_##T(src, dest);                                     \
        if (ulib_is_err(ret) || !dest_vals) return ret;                                            \
                                                                                                   \
        if (!src->_exp) {                                                                          \
            p_uhash_free_vals(dest_vals);                                                          \
            return ULIB_OK;                                                                        \
        }                                                                                          \
                                                                                                   \
        size_t const bytes = (size_t)uhset_size_##T(src) * val_size;                               \
        void *new_vals = ulib_realloc(*dest_vals, bytes);                                          \
        if (!new_vals) {                                                                           \
            /* Keys without values would be inconsistent, so the destination is emptied. */        \
            p_uhset_free_storage_##T(dest);                                                        \
            return ULIB_ERR_MEM;                                                                   \
        }                                                                                          \
        memcpy(new_vals, src_vals, bytes);                                                         \
        *dest_vals = new_vals;                                                                     \
        return ULIB_OK;                                                                            \
    }                                                                                              \
                                                                                                   \
    ATTRS ulib_ret uhset_copy_##T(UHSet_##T const *src, UHSet_##T *dest) {                         \
        return p_uhset_copy_##T(src, dest, NULL, NULL, 0);                                         \
    }                                                                                              \
                                                                                                   \
    ATTRS void uhset_clear_##T(UHSet_##T *h) {                                                     \
        if (!h->_count) return;                                                                    \
        memset(h->_flags, 0, p_uhf_size_from_exp(h->_exp) * sizeof(size_t));                       \
        h->_count = 0;                                                                             \
    }                                                                                              \
                                                                                                   \
    ATTRS ulib_uint uhset_find_##T(UHSet_##T const *h, T key) {                                    \
        if (!h->_exp) return UHASH_INDEX_MISSING;                                                  \
                                                                                                   \
        ulib_uint const mask = uhset_size_##T(h) - 1;                                              \
        ulib_uint i = ulib_hash_fib((ulib_uint)hash_func(key), h->_exp);                           \
                                                                                                   \
        while (p_uhf_is_used(h->_flags, i)) {                                                      \
            if (equal_func(h->_keys[i], key)) return i;                                            \
            i = (i + 1U) & mask;                                                                   \
        }                                                                                          \
                                                                                                   \
        return UHASH_INDEX_MISSING;                                                                \
    }                                                                                              \
                                                                                                   \
    static ulib_ret p_uhset_resize_kv_##T(UHSet_##T *h, ulib_uint new_size, void **vals,           \
                                          size_t val_size) {                                       \
        void *temp = ulib_realloc_array(h->_keys, new_size);                                       \
        if (!temp) return ULIB_ERR_MEM;                                                            \
        h->_keys = (T *)temp;                                                                      \
        if (!vals) return ULIB_OK;                                                                 \
        size_t const bytes = (size_t)new_size * val_size;                                          \
        ulib_analyzer_assert(bytes);                                                               \
        temp = ulib_realloc(*vals, bytes);                                                         \
        if (!temp) return ULIB_ERR_MEM;                                                            \
        *vals = temp;                                                                              \
        return ULIB_OK;                                                                            \
    }                                                                                              \
                                                                                                   \
    static ulib_ret p_uhset_rehash_##T(UHSet_##T *h, ulib_byte new_exp, void *vals,                \
                                       size_t val_size) {                                          \
        ulib_analyzer_assert(new_exp);                                                             \
        size_t const new_flags_size = p_uhf_size_from_exp(new_exp);                                \
        size_t *new_flags = (size_t *)ulib_calloc_array(new_flags, new_flags_size);                \
        if (!new_flags) return ULIB_ERR_MEM;                                                       \
        ulib_uint const mask = p_uhash_size_from_exp(new_exp) - 1;                                 \
        ulib_uint const cur_size = uhset_size_##T(h);                                              \
                                                                                                   \
        for (ulib_uint j = 0; j < cur_size; ++j) {                                                 \
            if (!p_uhf_is_used(h->_flags, j)) continue;                                            \
                                                                                                   \
            T key = h->_keys[j];                                                                   \
            p_uhf_set_empty(h->_flags, j);                                                         \
                                                                                                   \
            /* Kick-out process. It is bound to access uninitialized data. The value of the */     \
            /* entry in flight stays in slot j, which nothing else writes until the entry lands.   \
             */                                                                                    \
            /* NOLINTBEGIN(clang-analyzer-core.uninitialized.Assign) */                            \
            while (true) {                                                                         \
                ulib_uint i = ulib_hash_fib((ulib_uint)hash_func(key), new_exp);                   \
                                                                                                   \
                while (p_uhf_is_used(new_flags, i)) i = (i + 1U) & mask;                           \
                p_uhf_set_used(new_flags, i);                                                      \
                                                                                                   \
                if (i < cur_size && p_uhf_is_used(h->_flags, i)) {                                 \
                    ulib_swap(T, key, h->_keys[i]);                                                \
                    if (vals) p_uhash_val_swap(vals, i, j, val_size);                              \
                    p_uhf_set_empty(h->_flags, i);                                                 \
                } else {                                                                           \
                    h->_keys[i] = key;                                                             \
                    if (vals && i != j) p_uhash_val_copy(vals, i, j, val_size);                    \
                    break;                                                                         \
                }                                                                                  \
            }                                                                                      \
            /* NOLINTEND(clang-analyzer-core.uninitialized.Assign) */                              \
        }                                                                                          \
                                                                                                   \
        ulib_free(h->_flags);                                                                      \
        h->_flags = new_flags;                                                                     \
        return ULIB_OK;                                                                            \
    }                                                                                              \
                                                                                                   \
    ATTRS ulib_ret p_uhset_resize_##T(UHSet_##T *h, ulib_uint new_size, void **vals,               \
                                      size_t val_size) {                                           \
        if (new_size < 4) new_size = 4;                                                            \
        if (new_size > P_UHASH_SIZE_MAX) return ULIB_ERR_MEM;                                      \
        ulib_byte new_exp = p_uhash_exp_from_size(new_size);                                       \
        new_size = p_uhash_size_from_exp(new_exp);                                                 \
        while (h->_count >= uhash_upper_bound(new_size)) {                                         \
            ++new_exp;                                                                             \
            new_size *= 2U;                                                                        \
        }                                                                                          \
        if (h->_exp == new_exp) return ULIB_OK;                                                    \
                                                                                                   \
        bool expand = new_exp > h->_exp;                                                           \
        if (expand && p_uhset_resize_kv_##T(h, new_size, vals, val_size)) return ULIB_ERR_MEM;     \
        if (p_uhset_rehash_##T(h, new_exp, vals ? *vals : NULL, val_size)) return ULIB_ERR_MEM;    \
        if (!expand) p_uhset_resize_kv_##T(h, new_size, vals, val_size);                           \
                                                                                                   \
        h->_exp = new_exp;                                                                         \
        return ULIB_OK;                                                                            \
    }                                                                                              \
                                                                                                   \
    ULIB_INLINE ulib_ret p_uhset_bookkeeping_##T(UHSet_##T *h, void **vals, size_t val_size) {     \
        ulib_uint const size = uhset_size_##T(h);                                                  \
        ulib_uint const upper_bound = uhash_upper_bound(size);                                     \
        if (h->_count < upper_bound) return ULIB_OK;                                               \
        return p_uhset_resize_##T(h, size + 1, vals, val_size);                                    \
    }                                                                                              \
                                                                                                   \
    ATTRS ulib_ret p_uhset_put_##T(UHSet_##T *h, T key, ulib_uint *idx, void **vals,               \
                                   size_t val_size) {                                              \
        ulib_analyzer_assert(h->_flags);                                                           \
        ulib_ret ret;                                                                              \
                                                                                                   \
        if ((ret = p_uhset_bookkeeping_##T(h, vals, val_size))) {                                  \
            if (idx) *idx = UHASH_INDEX_MISSING;                                                   \
            return ret;                                                                            \
        }                                                                                          \
                                                                                                   \
        ulib_analyzer_assert(h->_exp);                                                             \
        ret = ULIB_NO;                                                                             \
        ulib_uint const mask = uhset_size_##T(h) - 1;                                              \
        ulib_uint i = ulib_hash_fib((ulib_uint)hash_func(key), h->_exp);                           \
                                                                                                   \
        while (p_uhf_is_used(h->_flags, i)) {                                                      \
            if (equal_func(h->_keys[i], key)) goto end;                                            \
            i = (i + 1U) & mask;                                                                   \
        }                                                                                          \
                                                                                                   \
        ret = ULIB_OK;                                                                             \
        h->_count++;                                                                               \
        h->_keys[i] = key;                                                                         \
        p_uhf_set_used(h->_flags, i);                                                              \
                                                                                                   \
    end:                                                                                           \
        if (idx) *idx = i;                                                                         \
        return ret;                                                                                \
    }                                                                                              \
                                                                                                   \
    ATTRS void p_uhset_delete_##T(UHSet_##T *h, ulib_uint k, void *vals, size_t val_size) {        \
        if (!p_uhf_is_used(h->_flags, k)) return;                                                  \
        ulib_analyzer_assert(h->_exp);                                                             \
        ulib_uint const mask = uhset_size_##T(h) - 1;                                              \
                                                                                                   \
        /* Moves later entries back into the hole (k), skipping any whose home bucket lies after   \
         * it: lookups start at the home bucket, so they would no longer find the entry. */        \
        for (ulib_uint i = (k + 1U) & mask; p_uhf_is_used(h->_flags, i); i = (i + 1U) & mask) {    \
            ulib_uint const home = ulib_hash_fib((ulib_uint)hash_func(h->_keys[i]), h->_exp);      \
            if (((i - home) & mask) < ((i - k) & mask)) continue;                                  \
            h->_keys[k] = h->_keys[i];                                                             \
            if (vals) p_uhash_val_copy(vals, k, i, val_size);                                      \
            k = i;                                                                                 \
        }                                                                                          \
                                                                                                   \
        p_uhf_set_empty(h->_flags, k);                                                             \
        h->_count--;                                                                               \
    }                                                                                              \
                                                                                                   \
    ATTRS ulib_ret uhset_insert_##T(UHSet_##T *h, T key, T *existing) {                            \
        ulib_uint k;                                                                               \
        ulib_ret ret = uhset_put_##T(h, key, &k);                                                  \
        if (ret == ULIB_NO && existing) *existing = h->_keys[k];                                   \
        return ret;                                                                                \
    }                                                                                              \
                                                                                                   \
    ATTRS bool uhset_replace_##T(UHSet_##T *h, T key, T *replaced) {                               \
        ulib_uint k = uhset_find_##T(h, key);                                                      \
        if (k == UHASH_INDEX_MISSING) return false;                                                \
        if (replaced) *replaced = h->_keys[k];                                                     \
        h->_keys[k] = key;                                                                         \
        return true;                                                                               \
    }                                                                                              \
                                                                                                   \
    ATTRS bool uhset_remove_##T(UHSet_##T *h, T key, T *removed) {                                 \
        ulib_uint k = uhset_find_##T(h, key);                                                      \
        if (k == UHASH_INDEX_MISSING) return false;                                                \
        if (removed) *removed = h->_keys[k];                                                       \
        uhset_delete_##T(h, k);                                                                    \
        return true;                                                                               \
    }                                                                                              \
                                                                                                   \
    ATTRS bool uhset_is_superset_##T(UHSet_##T const *h1, UHSet_##T const *h2) {                   \
        ulib_uint const h2_size = uhset_size_##T(h2);                                              \
        for (ulib_uint i = 0; i < h2_size; ++i) {                                                  \
            if (uhset_exists_##T(h2, i) &&                                                         \
                uhset_find_##T(h1, h2->_keys[i]) == UHASH_INDEX_MISSING) {                         \
                return false;                                                                      \
            }                                                                                      \
        }                                                                                          \
        return true;                                                                               \
    }                                                                                              \
                                                                                                   \
    ATTRS ulib_ret uhset_union_##T(UHSet_##T *h1, UHSet_##T const *h2, UHSet_##T *added) {         \
        ulib_uint const h2_size = uhset_size_##T(h2);                                              \
        for (ulib_uint i = 0; i < h2_size; ++i) {                                                  \
            if (!uhset_exists_##T(h2, i)) continue;                                                \
            if (ulib_is_err(uhset_insert_##T(h1, h2->_keys[i], NULL)) ||                           \
                (added && ulib_is_err(uhset_insert_##T(added, h2->_keys[i], NULL)))) {             \
                return ULIB_ERR_MEM;                                                               \
            }                                                                                      \
        }                                                                                          \
        return ULIB_OK;                                                                            \
    }                                                                                              \
                                                                                                   \
    ATTRS ulib_ret uhset_intersect_##T(UHSet_##T *h1, UHSet_##T const *h2, UHSet_##T *diff) {      \
        ulib_uint const h1_size = uhset_size_##T(h1);                                              \
        for (ulib_uint i = 0; i < h1_size;) {                                                      \
            if (!uhset_exists_##T(h1, i) || uhset_contains_##T(h2, h1->_keys[i])) {                \
                ++i;                                                                               \
                continue;                                                                          \
            }                                                                                      \
            if (diff && ulib_is_err(uhset_insert_##T(diff, h1->_keys[i], NULL)))                   \
                return ULIB_ERR_MEM;                                                               \
            /* Deleting can move a later entry into slot i, so it is examined again. */            \
            uhset_delete_##T(h1, i);                                                               \
        }                                                                                          \
        return ULIB_OK;                                                                            \
    }                                                                                              \
                                                                                                   \
    ATTRS ulib_ret uhset_diff_##T(UHSet_##T *h1, UHSet_##T const *h2, UHSet_##T *inter) {          \
        ulib_uint const h1_size = uhset_size_##T(h1);                                              \
        for (ulib_uint i = 0; i < h1_size;) {                                                      \
            if (!(uhset_exists_##T(h1, i) && uhset_contains_##T(h2, h1->_keys[i]))) {              \
                ++i;                                                                               \
                continue;                                                                          \
            }                                                                                      \
            if (inter && ulib_is_err(uhset_insert_##T(inter, h1->_keys[i], NULL)))                 \
                return ULIB_ERR_MEM;                                                               \
            /* Deleting can move a later entry into slot i, so it is examined again. */            \
            uhset_delete_##T(h1, i);                                                               \
        }                                                                                          \
        return ULIB_OK;                                                                            \
    }                                                                                              \
                                                                                                   \
    ATTRS ulib_uint uhset_hash_##T(UHSet_##T const *h) {                                           \
        ulib_uint const size = uhset_size_##T(h);                                                  \
        p_uhash_cursor cursor;                                                                     \
        p_uhash_cursor_init(&cursor, h->_flags, size);                                             \
        ulib_uint hash = 0;                                                                        \
        ulib_uint i;                                                                               \
        while (p_uhash_cursor_next(&cursor, h->_flags, size, &i)) {                                \
            hash += ulib_hash_mix((ulib_uint)hash_func(h->_keys[i]));                              \
        }                                                                                          \
        return hash;                                                                               \
    }                                                                                              \
                                                                                                   \
    ATTRS T uhset_get_any_##T(UHSet_##T const *h, T if_empty) {                                    \
        ulib_uint const size = uhset_size_##T(h);                                                  \
        p_uhash_cursor cursor;                                                                     \
        p_uhash_cursor_init(&cursor, h->_flags, size);                                             \
        ulib_uint i;                                                                               \
        return p_uhash_cursor_next(&cursor, h->_flags, size, &i) ? h->_keys[i] : if_empty;         \
    }

// Names of generated map functions.
#define P_UHMAP_FN(f, T, V)                                                                        \
    ULIB_MACRO_CONCAT(ULIB_MACRO_CONCAT(uhmap_##f##_, T), ULIB_MACRO_CONCAT(_, V))
#define P_UHMAP_PFN(f, T, V)                                                                       \
    ULIB_MACRO_CONCAT(ULIB_MACRO_CONCAT(p_uhmap_##f##_, T), ULIB_MACRO_CONCAT(_, V))

/*
 * Generates a map type and its API on top of an existing hash set type.
 *
 * @param T @ctype{symbol} Type of the keys.
 * @param V @ctype{symbol} Type of the values.
 */
#define P_UHMAP_DECL(T, V)                                                                         \
    typedef struct UHMap_##T##_##V {                                                               \
        /** @cond */                                                                               \
        UHSet_##T _set;                                                                            \
        void *_vals;                                                                               \
        /** @endcond */                                                                            \
    } UHMap_##T##_##V;                                                                             \
                                                                                                   \
    /** @cond */                                                                                   \
    typedef struct UHMap_Loop_##T##_##V {                                                          \
        UHMap_##T##_##V const *_m;                                                                 \
        T *key;                                                                                    \
        V *val;                                                                                    \
        ulib_uint i;                                                                               \
        ulib_uint _size;                                                                           \
        p_uhash_cursor _cursor;                                                                    \
    } UHMap_Loop_##T##_##V;                                                                        \
                                                                                                   \
    ULIB_CONST ULIB_INLINE ulib_unused UHMap_##T##_##V p_uhmap_wrap_##T##_##V(UHSet_##T h) {       \
        UHMap_##T##_##V m;                                                                         \
        m._set = h;                                                                                \
        m._vals = NULL;                                                                            \
        return m;                                                                                  \
    }                                                                                              \
                                                                                                   \
    ULIB_PURE ULIB_INLINE ulib_unused V *p_uhmap_vals_##T##_##V(UHMap_##T##_##V const *m) {        \
        ulib_analyzer_assert(m->_vals);                                                            \
        return (V *)m->_vals;                                                                      \
    }                                                                                              \
                                                                                                   \
    ULIB_INLINE ulib_unused void uhmap_deinit_##T##_##V(UHMap_##T##_##V *m) {                      \
        uhset_deinit_##T(&m->_set);                                                                \
        p_uhash_free_vals(&m->_vals);                                                              \
    }                                                                                              \
                                                                                                   \
    ULIB_INLINE ulib_unused UHMap_##T##_##V uhmap_move_##T##_##V(UHMap_##T##_##V *m) {             \
        UHMap_##T##_##V moved = p_uhmap_wrap_##T##_##V(uhset_move_##T(&m->_set));                  \
        moved._vals = m->_vals;                                                                    \
        m->_vals = NULL;                                                                           \
        return moved;                                                                              \
    }                                                                                              \
                                                                                                   \
    ULIB_INLINE ulib_unused ulib_ret uhmap_copy_##T##_##V(UHMap_##T##_##V const *src,              \
                                                          UHMap_##T##_##V *dest) {                 \
        return p_uhset_copy_##T(&src->_set, &dest->_set, src->_vals, &dest->_vals, sizeof(V));     \
    }                                                                                              \
                                                                                                   \
    ULIB_INLINE ulib_unused ulib_ret uhmap_populate_##T##_##V(UHMap_##T##_##V *m, T const *keys,   \
                                                              V const *vals, ulib_uint n) {        \
        return p_uhset_populate_##T(&m->_set, keys, (void const *)vals, n, &m->_vals, sizeof(V));  \
    }                                                                                              \
                                                                                                   \
    ULIB_INLINE ulib_unused ulib_ret uhmap_resize_##T##_##V(UHMap_##T##_##V *m, ulib_uint s) {     \
        return p_uhset_resize_##T(&m->_set, s, &m->_vals, sizeof(V));                              \
    }                                                                                              \
                                                                                                   \
    ULIB_INLINE ulib_unused ulib_ret uhmap_shrink_##T##_##V(UHMap_##T##_##V *m) {                  \
        return uhmap_resize_##T##_##V(m, m->_set._count);                                          \
    }                                                                                              \
                                                                                                   \
    ULIB_PURE ULIB_INLINE ulib_unused ulib_uint uhmap_size_##T##_##V(UHMap_##T##_##V const *m) {   \
        return uhset_size_##T(&m->_set);                                                           \
    }                                                                                              \
                                                                                                   \
    ULIB_PURE ULIB_INLINE ulib_unused ulib_uint uhmap_count_##T##_##V(UHMap_##T##_##V const *m) {  \
        return uhset_count_##T(&m->_set);                                                          \
    }                                                                                              \
                                                                                                   \
    ULIB_INLINE ulib_unused void uhmap_clear_##T##_##V(UHMap_##T##_##V *m) {                       \
        uhset_clear_##T(&m->_set);                                                                 \
    }                                                                                              \
                                                                                                   \
    ULIB_PURE ULIB_INLINE ulib_unused bool uhmap_contains_##T##_##V(UHMap_##T##_##V const *m,      \
                                                                    T key) {                       \
        return uhset_contains_##T(&m->_set, key);                                                  \
    }                                                                                              \
                                                                                                   \
    ULIB_PURE ULIB_INLINE ulib_unused ulib_uint uhmap_find_##T##_##V(UHMap_##T##_##V const *m,     \
                                                                     T key) {                      \
        return uhset_find_##T(&m->_set, key);                                                      \
    }                                                                                              \
                                                                                                   \
    ULIB_PURE ULIB_INLINE ulib_unused V uhmap_get_##T##_##V(UHMap_##T##_##V const *m, T key,       \
                                                            V if_missing) {                        \
        ulib_uint const k = uhset_find_##T(&m->_set, key);                                         \
        return k == UHASH_INDEX_MISSING ? if_missing : p_uhmap_vals_##T##_##V(m)[k];               \
    }                                                                                              \
                                                                                                   \
    ULIB_INLINE ulib_unused ulib_ret uhmap_put_##T##_##V(UHMap_##T##_##V *m, T key,                \
                                                         ulib_uint *idx) {                         \
        return p_uhset_put_##T(&m->_set, key, idx, &m->_vals, sizeof(V));                          \
    }                                                                                              \
                                                                                                   \
    ULIB_INLINE ulib_unused ulib_ret uhmap_set_##T##_##V(UHMap_##T##_##V *m, T key, V value,       \
                                                         V *existing) {                            \
        ulib_uint k;                                                                               \
        ulib_ret const ret = uhmap_put_##T##_##V(m, key, &k);                                      \
        if (ulib_is_err(ret)) return ret;                                                          \
        V *vals = p_uhmap_vals_##T##_##V(m);                                                       \
        if (ret == ULIB_NO && existing) *existing = vals[k];                                       \
        vals[k] = value;                                                                           \
        return ret;                                                                                \
    }                                                                                              \
                                                                                                   \
    ULIB_INLINE ulib_unused ulib_ret uhmap_add_##T##_##V(UHMap_##T##_##V *m, T key, V value,       \
                                                         V *existing) {                            \
        ulib_uint k;                                                                               \
        ulib_ret const ret = uhmap_put_##T##_##V(m, key, &k);                                      \
        if (ulib_is_err(ret)) return ret;                                                          \
        V *vals = p_uhmap_vals_##T##_##V(m);                                                       \
        if (ret == ULIB_OK) {                                                                      \
            vals[k] = value;                                                                       \
        } else if (existing) {                                                                     \
            *existing = vals[k];                                                                   \
        }                                                                                          \
        return ret;                                                                                \
    }                                                                                              \
                                                                                                   \
    ULIB_INLINE ulib_unused bool uhmap_replace_##T##_##V(UHMap_##T##_##V *m, T key, V value,       \
                                                         V *replaced) {                            \
        ulib_uint const k = uhset_find_##T(&m->_set, key);                                         \
        if (k == UHASH_INDEX_MISSING) return false;                                                \
        V *vals = p_uhmap_vals_##T##_##V(m);                                                       \
        if (replaced) *replaced = vals[k];                                                         \
        vals[k] = value;                                                                           \
        return true;                                                                               \
    }                                                                                              \
                                                                                                   \
    ULIB_INLINE ulib_unused bool uhmap_remove_##T##_##V(UHMap_##T##_##V *m, T key, T *r_key,       \
                                                        V *r_val) {                                \
        ulib_uint const k = uhset_find_##T(&m->_set, key);                                         \
        if (k == UHASH_INDEX_MISSING) return false;                                                \
        if (r_key) *r_key = m->_set._keys[k];                                                      \
        if (r_val) *r_val = p_uhmap_vals_##T##_##V(m)[k];                                          \
        p_uhset_delete_##T(&m->_set, k, m->_vals, sizeof(V));                                      \
        return true;                                                                               \
    }                                                                                              \
                                                                                                   \
    ULIB_PURE ULIB_INLINE ulib_unused bool uhmap_exists_##T##_##V(UHMap_##T##_##V const *m,        \
                                                                  ulib_uint i) {                   \
        return uhset_exists_##T(&m->_set, i);                                                      \
    }                                                                                              \
                                                                                                   \
    ULIB_PURE ULIB_INLINE ulib_unused T uhmap_key_##T##_##V(UHMap_##T##_##V const *m,              \
                                                            ulib_uint i) {                         \
        return uhset_key_##T(&m->_set, i);                                                         \
    }                                                                                              \
                                                                                                   \
    ULIB_PURE ULIB_INLINE ulib_unused ulib_uint uhmap_key_idx_##T##_##V(UHMap_##T##_##V const *m,  \
                                                                        T const *key) {            \
        return uhset_key_idx_##T(&m->_set, key);                                                   \
    }                                                                                              \
                                                                                                   \
    ULIB_PURE ULIB_INLINE ulib_unused V uhmap_val_##T##_##V(UHMap_##T##_##V const *m,              \
                                                            ulib_uint i) {                         \
        return p_uhmap_vals_##T##_##V(m)[i];                                                       \
    }                                                                                              \
                                                                                                   \
    ULIB_PURE ULIB_INLINE ulib_unused ulib_uint uhmap_val_idx_##T##_##V(UHMap_##T##_##V const *m,  \
                                                                        V const *val) {            \
        return (ulib_uint)(val - p_uhmap_vals_##T##_##V(m));                                       \
    }                                                                                              \
                                                                                                   \
    ULIB_INLINE ulib_unused void uhmap_set_val_##T##_##V(UHMap_##T##_##V *m, ulib_uint i, V val) { \
        p_uhmap_vals_##T##_##V(m)[i] = val;                                                        \
    }                                                                                              \
                                                                                                   \
    ULIB_INLINE ulib_unused void uhmap_delete_##T##_##V(UHMap_##T##_##V *m, ulib_uint i) {         \
        p_uhset_delete_##T(&m->_set, i, m->_vals, sizeof(V));                                      \
    }                                                                                              \
                                                                                                   \
    ULIB_PURE ULIB_INLINE ulib_unused ulib_uint uhmap_next_##T##_##V(UHMap_##T##_##V const *m,     \
                                                                     ulib_uint i) {                \
        return uhset_next_##T(&m->_set, i);                                                        \
    }                                                                                              \
                                                                                                   \
    ULIB_CONST ULIB_INLINE ulib_unused UHSet_##T const *uhmap_keys_##T##_##V(                      \
        UHMap_##T##_##V const *m) {                                                                \
        return &m->_set;                                                                           \
    }                                                                                              \
                                                                                                   \
    ULIB_PURE ULIB_INLINE ulib_unused UIter uhmap_iter_##T##_##V(UHMap_##T##_##V const *m) {       \
        return uhset_iter_##T(&m->_set);                                                           \
    }                                                                                              \
                                                                                                   \
    ULIB_PURE ULIB_INLINE ulib_unused UHMap_Loop_##T##_##V p_uhmap_loop_##T##_##V(                 \
        UHMap_##T##_##V const *m) {                                                                \
        UHMap_Loop_##T##_##V loop = ulib_zero_init;                                                \
        loop._m = m;                                                                               \
        loop._size = uhset_size_##T(&m->_set);                                                     \
        p_uhash_cursor_init(&loop._cursor, m->_set._flags, loop._size);                            \
        return loop;                                                                               \
    }                                                                                              \
                                                                                                   \
    ULIB_INLINE ulib_unused bool p_uhmap_loop_next_##T##_##V(UHMap_Loop_##T##_##V *loop) {         \
        UHSet_##T const *h = &loop->_m->_set;                                                      \
        if (!p_uhash_cursor_next(&loop->_cursor, h->_flags, loop->_size, &loop->i)) return false;  \
        loop->key = h->_keys + loop->i;                                                            \
        loop->val = p_uhmap_vals_##T##_##V(loop->_m) + loop->i;                                    \
        return true;                                                                               \
    }                                                                                              \
    /** @endcond */

/**
 * @defgroup UHash_types UHash type definitions
 * @{
 */

/**
 * Declares a new hash set type.
 *
 * @note Generated names are built from the element type, so it must be a single identifier: use a
 *       typedef for any other type, such as @ctype{unsigned int} or @ctype{char *}.
 *
 * @param T @ctype{symbol} Type of the elements.
 */
#define UHSET_DECL(T)                                                                              \
    P_UHSET_DEF_TYPE(T)                                                                            \
    P_UHSET_DECL(T, ulib_unused)                                                                   \
    P_UHSET_DEF_INLINE(T, ulib_unused)

/**
 * Declares a new hash set type, prepending a specifier to the generated declarations.
 *
 * @param T @ctype{symbol} Type of the elements.
 * @param SPEC @ctype{specifier} Specifier.
 */
#define UHSET_DECL_SPEC(T, SPEC)                                                                   \
    P_UHSET_DEF_TYPE(T)                                                                            \
    P_UHSET_DECL(T, SPEC ulib_unused)                                                              \
    P_UHSET_DEF_INLINE(T, ulib_unused)

/**
 * Declares a new hash set type with per-instance hash and equality functions.
 *
 * @param T @ctype{symbol} Type of the elements.
 */
#define UHSET_DECL_PI(T)                                                                           \
    P_UHSET_DEF_TYPE_PI(T)                                                                         \
    P_UHSET_DECL_PI(T, ulib_unused)                                                                \
    P_UHSET_DEF_INLINE(T, ulib_unused)

/**
 * Declares a new hash set type with per-instance hash and equality functions,
 * prepending a specifier to the generated declarations.
 *
 * @param T @ctype{symbol} Type of the elements.
 * @param SPEC @ctype{specifier} Specifier.
 */
#define UHSET_DECL_PI_SPEC(T, SPEC)                                                                \
    P_UHSET_DEF_TYPE_PI(T)                                                                         \
    P_UHSET_DECL_PI(T, SPEC ulib_unused)                                                           \
    P_UHSET_DEF_INLINE(T, ulib_unused)

/**
 * Implements a previously declared hash set type.
 *
 * @param T @ctype{symbol} Type of the elements.
 * @param hash_func @ctype{(T) -> #ulib_uint} Hash function or expression.
 * @param equal_func @ctype{(T, T) -> bool} Equality function or expression.
 */
#define UHSET_IMPL(T, hash_func, equal_func)                                                       \
    P_UHSET_IMPL_INIT(T, ulib_unused)                                                              \
    P_UHSET_IMPL_COMMON(T, ulib_unused, hash_func, equal_func)

/**
 * Implements a previously declared hash set type with per-instance hash and equality functions.
 *
 * @param T @ctype{symbol} Type of the elements.
 * @param default_hfunc @ctype{(T) -> #ulib_uint} Hash function.
 * @param default_efunc @ctype{(T, T) -> bool} Equality function.
 */
#define UHSET_IMPL_PI(T, default_hfunc, default_efunc)                                             \
    P_UHSET_IMPL_INIT_PI(T, ulib_unused, default_hfunc, default_efunc)                             \
    P_UHSET_IMPL_COMMON(T, ulib_unused, h->_hfunc, h->_efunc)

/**
 * Defines a new static hash set type.
 *
 * @note Generated names are built from the element type, so it must be a single identifier: use a
 *       typedef for any other type, such as @ctype{unsigned int} or @ctype{char *}.
 *
 * @param T @ctype{symbol} Type of the elements.
 * @param hash_func @ctype{(T) -> #ulib_uint} Hash function or expression.
 * @param equal_func @ctype{(T, T) -> bool} Equality function or expression.
 */
#define UHSET_INIT(T, hash_func, equal_func)                                                       \
    P_UHSET_DEF_TYPE(T)                                                                            \
    P_UHSET_DECL(T, ULIB_INLINE ulib_unused)                                                       \
    P_UHSET_DEF_INLINE(T, ulib_unused)                                                             \
    P_UHSET_IMPL_INIT(T, ULIB_INLINE ulib_unused)                                                  \
    P_UHSET_IMPL_COMMON(T, ULIB_INLINE ulib_unused, hash_func, equal_func)

/**
 * Defines a new static hash set type with per-instance hash and equality functions.
 *
 * @param T @ctype{symbol} Type of the elements.
 * @param default_hfunc @ctype{(T) -> #ulib_uint} Hash function.
 * @param default_efunc @ctype{(T, T) -> bool} Equality function.
 */
#define UHSET_INIT_PI(T, default_hfunc, default_efunc)                                             \
    P_UHSET_DEF_TYPE_PI(T)                                                                         \
    P_UHSET_DECL_PI(T, ULIB_INLINE ulib_unused)                                                    \
    P_UHSET_DEF_INLINE(T, ulib_unused)                                                             \
    P_UHSET_IMPL_INIT_PI(T, ULIB_INLINE ulib_unused, default_hfunc, default_efunc)                 \
    P_UHSET_IMPL_COMMON(T, ULIB_INLINE ulib_unused, h->_hfunc, h->_efunc)

/**
 * Defines a new hash map type, built on the hash set type of its keys.
 *
 * The set type provides hashing, equality and all of the map's key handling code, and
 * @func{uhmap_keys} exposes the keys as a set of that type. Builtin set types can be used
 * directly, other set types must be declared first, via @func{UHSET_DECL} or @func{UHSET_INIT}.
 * Any number of maps with different value types can be defined for the same set type at
 * little cost.
 *
 * @note Generated names are built from the key and value types, so both must be single
 *       identifiers: use a typedef for any other type, such as @ctype{unsigned int} or
 *       @ctype{char *}.
 *
 * @note The map API is generated entirely as inline functions, so there is no implementation
 *       counterpart to this macro.
 *
 * @param T @ctype{symbol} Type of the keys.
 * @param V @ctype{symbol} Type of the values.
 */
#define UHMAP_DECL(T, V) P_UHMAP_DECL(T, V)

/// @}

/**
 * @defgroup UHSet_api UHSet API
 * @{
 */

/**
 * Initializes a new hash set.
 *
 * @param T Type of the elements.
 * @return Hash set instance.
 *
 * @destructor{uhset_deinit}
 * @alias UHSet(T) uhset(symbol T);
 */
#define uhset(T) ULIB_MACRO_CONCAT(uhset_, T)()

/**
 * Initializes a new hash set with per-instance hash and equality functions.
 *
 * @param T Type of the elements.
 * @param hash_func Hash function pointer.
 * @param equal_func Equality function pointer.
 * @return Hash set instance.
 *
 * @destructor{uhset_deinit}
 * @alias UHSet(T) uhset_pi(symbol T, ulib_uint (*hash_func)(T key),
 *                             bool (*equal_func)(T a, T b));
 */
#define uhset_pi(T, hash_func, equal_func) ULIB_MACRO_CONCAT(uhset_pi_, T)(hash_func, equal_func)

/**
 * Deinitializes the specified hash set.
 *
 * @param T Type of the elements.
 * @param h Hash set to deinitialize.
 *
 * @alias void uhset_deinit(symbol T, UHSet(T) *h);
 */
#define uhset_deinit(T, h) ULIB_MACRO_CONCAT(uhset_deinit_, T)(h)

/**
 * Invalidates the hash set and returns its storage.
 *
 * @param T Type of the elements.
 * @param h Hash set whose storage should be returned.
 * @return Hash set storage.
 *
 * @destructor{uhset_deinit}
 * @alias UHSet(T) uhset_move(symbol T, UHSet(T) *h);
 */
#define uhset_move(T, h) ULIB_MACRO_CONCAT(uhset_move_, T)(h)

/**
 * Copies the specified hash set.
 *
 * @param T Type of the elements.
 * @param src Hash set to copy.
 * @param dest Hash set to copy into.
 * @return @val{ULIB_OK} if the operation succeeded, @val{ULIB_ERR_MEM} on error.
 *
 * @note To copy the keys of a map into a set, pass @func{uhmap_keys} as `src`.
 * @alias ulib_ret uhset_copy(symbol T, UHSet(T) const *src, UHSet(T) *dest);
 */
#define uhset_copy(T, src, dest) ULIB_MACRO_CONCAT(uhset_copy_, T)(src, dest)

/**
 * Populates a hash set with the specified elements.
 *
 * @param T Type of the elements.
 * @param h Hash set to populate.
 * @param keys Array of elements to insert.
 * @param n Number of elements to insert.
 * @return @val{ULIB_OK} if the operation succeeded, @val{ULIB_ERR_MEM} on error.
 *
 * @alias ulib_ret uhset_populate(symbol T, UHSet(T) *h, T const *keys, ulib_uint n);
 */
#define uhset_populate(T, h, keys, n)                                                              \
    ULIB_MACRO_CONCAT(p_uhset_populate_, T)(h, keys, NULL, n, NULL, 0)

/**
 * Resizes the specified hash set.
 *
 * @param T Type of the elements.
 * @param h Hash set to resize.
 * @param s Number of buckets, rounded up to a power of two and to fit the current elements.
 * @return @val{ULIB_OK} if the operation succeeded, @val{ULIB_ERR_MEM} on error.
 *
 * @alias ulib_ret uhset_resize(symbol T, UHSet(T) *h, ulib_uint s);
 */
#define uhset_resize(T, h, s) ULIB_MACRO_CONCAT(uhset_resize_, T)(h, s)

/**
 * Shrinks the specified hash set so that its allocated size
 * is just large enough to hold the elements it currently contains.
 *
 * @param T Type of the elements.
 * @param h Hash set to shrink.
 * @return @val{ULIB_OK} if the operation succeeded, @val{ULIB_ERR_MEM} on error.
 *
 * @alias ulib_ret uhset_shrink(symbol T, UHSet(T) *h);
 */
#define uhset_shrink(T, h) ULIB_MACRO_CONCAT(uhset_shrink_, T)(h)

/**
 * Returns the number of buckets of the hash set.
 *
 * @param T Type of the elements.
 * @param h Hash set instance.
 * @return Number of buckets.
 *
 * @alias ulib_uint uhset_size(symbol T, UHSet(T) const *h);
 */
#define uhset_size(T, h) ULIB_MACRO_CONCAT(uhset_size_, T)(h)

/**
 * Returns the number of elements in the hash set.
 *
 * @param T Type of the elements.
 * @param h Hash set instance.
 * @return Number of elements.
 *
 * @alias ulib_uint uhset_count(symbol T, UHSet(T) const *h);
 */
#define uhset_count(T, h) ULIB_MACRO_CONCAT(uhset_count_, T)(h)

/**
 * Removes all the elements from the hash set without deallocating it.
 *
 * @param T Type of the elements.
 * @param h Hash set instance.
 *
 * @alias void uhset_clear(symbol T, UHSet(T) *h);
 */
#define uhset_clear(T, h) ULIB_MACRO_CONCAT(uhset_clear_, T)(h)

/**
 * Checks whether the hash set contains the specified element.
 *
 * @param T Type of the elements.
 * @param h Hash set instance.
 * @param k Element to test.
 * @return True if the hash set contains the specified element, false otherwise.
 *
 * @alias bool uhset_contains(symbol T, UHSet(T) const *h, T k);
 */
#define uhset_contains(T, h, k) ULIB_MACRO_CONCAT(uhset_contains_, T)(h, k)

/**
 * Retrieves the index of the bucket holding the specified element.
 *
 * @param T Type of the elements.
 * @param h Hash set instance.
 * @param k Element whose index should be retrieved.
 * @return Index of the element, or @val{UHASH_INDEX_MISSING} if it is absent.
 *
 * @alias ulib_uint uhset_find(symbol T, UHSet(T) const *h, T k);
 */
#define uhset_find(T, h, k) ULIB_MACRO_CONCAT(uhset_find_, T)(h, k)

/**
 * Returns one of the elements in the set.
 *
 * @param T Type of the elements.
 * @param h Hash set instance.
 * @param d Value returned if the set is empty.
 * @return One of the elements in the set.
 *
 * @alias T uhset_get_any(symbol T, UHSet(T) const *h, T d);
 */
#define uhset_get_any(T, h, d) ULIB_MACRO_CONCAT(uhset_get_any_, T)(h, d)

/**
 * Inserts an element in the set.
 *
 * @param T Type of the elements.
 * @param h Hash set instance.
 * @param k Element to insert.
 * @return @val{ULIB_OK} if the element was inserted, @val{ULIB_NO} if it was already present,
 *         @val{ULIB_ERR_MEM} if memory could not be allocated.
 *
 * @alias ulib_ret uhset_insert(symbol T, UHSet(T) *h, T k);
 */
#define uhset_insert(T, h, k) ULIB_MACRO_CONCAT(uhset_insert_, T)(h, k, NULL)

/**
 * Inserts an element in the set, returning the existing element if it was already present.
 *
 * @param T Type of the elements.
 * @param h Hash set instance.
 * @param k Element to insert.
 * @param[out] e Existing element, only set if it was in the set.
 * @return @val{ULIB_OK} if the element was inserted, @val{ULIB_NO} if it was already present,
 *         @val{ULIB_ERR_MEM} if memory could not be allocated.
 *
 * @alias ulib_ret uhset_insert_or_get(symbol T, UHSet(T) *h, T k, T *e);
 */
#define uhset_insert_or_get(T, h, k, e) ULIB_MACRO_CONCAT(uhset_insert_, T)(h, k, e)

/**
 * Replaces an element in the set, only if it exists.
 *
 * @param T Type of the elements.
 * @param h Hash set instance.
 * @param k Element to replace.
 * @param[out] r Replaced element, only set if it was in the set.
 * @return True if the element was replaced, false otherwise.
 *
 * @alias bool uhset_replace(symbol T, UHSet(T) *h, T k, T *r);
 */
#define uhset_replace(T, h, k, r) ULIB_MACRO_CONCAT(uhset_replace_, T)(h, k, r)

/**
 * Removes an element from the set.
 *
 * @param T Type of the elements.
 * @param h Hash set instance.
 * @param k Element to remove.
 * @return True if the element was removed, false otherwise.
 *
 * @alias bool uhset_remove(symbol T, UHSet(T) *h, T k);
 */
#define uhset_remove(T, h, k) ULIB_MACRO_CONCAT(uhset_remove_, T)(h, k, NULL)

/**
 * Removes and returns an element from the set.
 *
 * @param T Type of the elements.
 * @param h Hash set instance.
 * @param k Element to remove.
 * @param[out] d Removed element, only set if it was in the set.
 * @return True if the element was removed, false otherwise.
 *
 * @alias bool uhset_pop(symbol T, UHSet(T) *h, T k, T *d);
 */
#define uhset_pop(T, h, k, d) ULIB_MACRO_CONCAT(uhset_remove_, T)(h, k, d)

/**
 * Inserts an element into the specified hash set, returning the index of its bucket.
 *
 * @param T Type of the elements.
 * @param h Hash set instance.
 * @param k Element to insert.
 * @param[out] i Index of the bucket holding the element.
 * @return @val{ULIB_OK} if the element was inserted, @val{ULIB_NO} if it was already present,
 *         @val{ULIB_ERR_MEM} if memory could not be allocated.
 *
 * @alias ulib_ret uhset_put(symbol T, UHSet(T) *h, T k, ulib_uint *i);
 */
#define uhset_put(T, h, k, i) ULIB_MACRO_CONCAT(uhset_put_, T)(h, k, i)

/**
 * Tests whether a bucket contains data.
 *
 * @param T Type of the elements.
 * @param h Hash set instance.
 * @param i Index of the bucket to test.
 * @return True if the bucket contains data, false otherwise.
 *
 * @alias bool uhset_exists(symbol T, UHSet(T) const *h, ulib_uint i);
 */
#define uhset_exists(T, h, i) ULIB_MACRO_CONCAT(uhset_exists_, T)(h, i)

/**
 * Retrieves the element at the specified index.
 *
 * @param T Type of the elements.
 * @param h Hash set instance.
 * @param i Index of the bucket whose element should be retrieved.
 * @return Element.
 *
 * @alias T uhset_key(symbol T, UHSet(T) const *h, ulib_uint i);
 */
#define uhset_key(T, h, i) ULIB_MACRO_CONCAT(uhset_key_, T)(h, i)

/**
 * Returns the index of the specified element pointer.
 *
 * @param T Type of the elements.
 * @param h Hash set instance.
 * @param k Element pointer.
 * @return Index.
 *
 * @note The pointer must point to a valid element in the hash set,
 *       otherwise the behavior is undefined.
 * @alias ulib_uint uhset_key_idx(symbol T, UHSet(T) const *h, T const *k);
 */
#define uhset_key_idx(T, h, k) ULIB_MACRO_CONCAT(uhset_key_idx_, T)(h, k)

/**
 * Sets the element at the specified index.
 *
 * @param T Type of the elements.
 * @param h Hash set instance.
 * @param i Index of the bucket whose element should be set.
 * @param k Element.
 *
 * @alias void uhset_set_key(symbol T, UHSet(T) *h, ulib_uint i, T k);
 */
#define uhset_set_key(T, h, i, k) ULIB_MACRO_CONCAT(uhset_set_key_, T)(h, i, k)

/**
 * Deletes the bucket at the specified index.
 *
 * @note Deleting can move other elements to different buckets, invalidating their indices.
 *
 * @param T Type of the elements.
 * @param h Hash set instance.
 * @param i Index of the bucket to delete.
 *
 * @alias void uhset_delete(symbol T, UHSet(T) *h, ulib_uint i);
 */
#define uhset_delete(T, h, i) ULIB_MACRO_CONCAT(uhset_delete_, T)(h, i)

/**
 * Returns the index of the first bucket starting from (and including) `i` which contains data.
 *
 * @param T Type of the elements.
 * @param h Hash set instance.
 * @param i Index of the bucket to start searching from.
 * @return Index of the first bucket containing data.
 *
 * @alias ulib_uint uhset_next(symbol T, UHSet(T) const *h, ulib_uint i);
 */
#define uhset_next(T, h, i) ULIB_MACRO_CONCAT(uhset_next_, T)(h, i)

/**
 * Returns an iterator over the elements of the specified hash set.
 *
 * @param T Type of the elements.
 * @param h Hash set instance.
 * @return Iterator.
 *
 * @destructor{uiter_deinit}
 * @note The hash set must not be modified while iterating.
 * @alias UIter uhset_iter(symbol T, UHSet(T) const *h);
 */
#define uhset_iter(T, h) ULIB_MACRO_CONCAT(uhset_iter_, T)(h)

/**
 * Iterates over the elements of the hash set.
 *
 * Usage example:
 * @code
 * uhset_foreach (ulib_int, h, it) {
 *     ulib_int key = *it.key;
 *     ...
 * }
 * @endcode
 *
 * @param T @ctype{symbol} Type of the elements.
 * @param h @ctype{#UHSet(T) *} Hash set instance.
 * @param it @ctype{symbol} Name of the variable holding the current index and element.
 *
 * @note The hash set must not be modified while iterating.
 */
// clang-format off
#define uhset_foreach(T, h, it)                                                                    \
    for (ULIB_MACRO_CONCAT(UHSet_Loop_,T) it = ULIB_MACRO_CONCAT(p_uhset_loop_,T)(h);           \
         ULIB_MACRO_CONCAT(p_uhset_loop_next_,T)(&it);)
// clang-format on

/**
 * Checks whether the set is a superset of another set.
 *
 * @param T Type of the elements.
 * @param h1 Superset.
 * @param h2 Subset.
 * @return True if the superset relation holds, false otherwise.
 *
 * @alias bool uhset_is_superset(symbol T, UHSet(T) const *h1, UHSet(T) const *h2);
 */
#define uhset_is_superset(T, h1, h2) ULIB_MACRO_CONCAT(uhset_is_superset_, T)(h1, h2)

/**
 * Performs the union between `h1` and `h2` (`h1 || h2`), mutating `h1`.
 *
 * @param T Type of the elements.
 * @param h1 Set to mutate, will contain `h1 || h2`.
 * @param h2 Other set.
 * @param[out] added Elements added to `h1` from `h2`. Can be NULL.
 * @return @val{ULIB_OK} if the operation succeeded, @val{ULIB_ERR_MEM} on error.
 *
 * @alias ulib_ret uhset_union(symbol T, UHSet(T) *h1, UHSet(T) const *h2,
 *                             UHSet(T) *added);
 */
#define uhset_union(T, h1, h2, added) ULIB_MACRO_CONCAT(uhset_union_, T)(h1, h2, added)

/**
 * Performs the intersection between `h1` and `h2` (`h1 && h2`), mutating `h1`.
 *
 * @param T Type of the elements.
 * @param h1 Set to mutate, will contain `h1 && h2`.
 * @param h2 Other set.
 * @param[out] diff Elements that were in `h1` but not in `h2`. Can be NULL.
 * @return @val{ULIB_OK} if the operation succeeded, @val{ULIB_ERR_MEM} on error.
 *
 * @alias ulib_ret uhset_intersect(symbol T, UHSet(T) *h1, UHSet(T) const *h2,
 *                                 UHSet(T) *diff);
 */
#define uhset_intersect(T, h1, h2, diff) ULIB_MACRO_CONCAT(uhset_intersect_, T)(h1, h2, diff)

/**
 * Computes the difference between `h1` and `h2` (`h1 - h2`), mutating `h1`.
 *
 * @param T Type of the elements.
 * @param h1 Set to mutate, will contain `h1 - h2`.
 * @param h2 Other set.
 * @param[out] inter Elements of `h1` that were also in `h2`. Can be NULL.
 * @return @val{ULIB_OK} if the operation succeeded, @val{ULIB_ERR_MEM} on error.
 *
 * @alias ulib_ret uhset_diff(symbol T, UHSet(T) *h1, UHSet(T) const *h2,
 *                            UHSet(T) *inter);
 */
#define uhset_diff(T, h1, h2, inter) ULIB_MACRO_CONCAT(uhset_diff_, T)(h1, h2, inter)

/**
 * Checks whether the set is equal to another set.
 *
 * @param T Type of the elements.
 * @param h1 LHS of the equality relation.
 * @param h2 RHS of the equality relation.
 * @return True if the equality relation holds, false otherwise.
 *
 * @alias bool uhset_equals(symbol T, UHSet(T) const *h1, UHSet(T) const *h2);
 */
#define uhset_equals(T, h1, h2) ULIB_MACRO_CONCAT(uhset_equals_, T)(h1, h2)

/**
 * Computes the hash of the set.
 * The computed hash does not depend on the order of the elements.
 *
 * @param T Type of the elements.
 * @param h Hash set instance.
 * @return Hash of the set.
 *
 * @alias ulib_uint uhset_hash(symbol T, UHSet(T) const *h);
 */
#define uhset_hash(T, h) ULIB_MACRO_CONCAT(uhset_hash_, T)(h)

/// @}

/**
 * @defgroup UHMap_api UHMap API
 * @{
 */

/**
 * Initializes a new hash map.
 *
 * @param T Type of the keys.
 * @param V Type of the values.
 * @return Hash map instance.
 *
 * @destructor{uhmap_deinit}
 * @alias UHMap(T, V) uhmap(symbol T, symbol V);
 */
#define uhmap(T, V) P_UHMAP_PFN(wrap, T, V)(ULIB_MACRO_CONCAT(uhset_, T)())

/**
 * Initializes a new hash map with per-instance hash and equality functions.
 *
 * @param T Type of the keys, whose set has per-instance hash and equality functions.
 * @param V Type of the values.
 * @param hash_func Hash function pointer.
 * @param equal_func Equality function pointer.
 * @return Hash map instance.
 *
 * @destructor{uhmap_deinit}
 * @alias UHMap(T, V) uhmap_pi(symbol T, symbol V, ulib_uint (*hash_func)(T key),
 *                                bool (*equal_func)(T a, T b));
 */
#define uhmap_pi(T, V, hash_func, equal_func)                                                      \
    P_UHMAP_PFN(wrap, T, V)(ULIB_MACRO_CONCAT(uhset_pi_, T)(hash_func, equal_func))

/**
 * Deinitializes the specified hash map.
 *
 * @param T Type of the keys.
 * @param V Type of the values.
 * @param m Hash map to deinitialize.
 *
 * @alias void uhmap_deinit(symbol T, symbol V, UHMap(T, V) *m);
 */
#define uhmap_deinit(T, V, m) P_UHMAP_FN(deinit, T, V)(m)

/**
 * Invalidates the hash map and returns its storage.
 *
 * @param T Type of the keys.
 * @param V Type of the values.
 * @param m Hash map whose storage should be returned.
 * @return Hash map storage.
 *
 * @destructor{uhmap_deinit}
 * @alias UHMap(T, V) uhmap_move(symbol T, symbol V, UHMap(T, V) *m);
 */
#define uhmap_move(T, V, m) P_UHMAP_FN(move, T, V)(m)

/**
 * Copies the specified hash map.
 *
 * @param T Type of the keys.
 * @param V Type of the values.
 * @param src Hash map to copy.
 * @param dest Hash map to copy into.
 * @return @val{ULIB_OK} if the operation succeeded, @val{ULIB_ERR_MEM} on error.
 *
 * @alias ulib_ret uhmap_copy(symbol T, symbol V, UHMap(T, V) const *src, UHMap(T, V) *dest);
 */
#define uhmap_copy(T, V, src, dest) P_UHMAP_FN(copy, T, V)(src, dest)

/**
 * Populates a hash map with the specified keys and values.
 *
 * @param T Type of the keys.
 * @param V Type of the values.
 * @param m Hash map to populate.
 * @param keys Array of keys to insert.
 * @param vals Array of values to insert.
 * @param n Number of elements to insert.
 * @return @val{ULIB_OK} if the operation succeeded, @val{ULIB_ERR_MEM} on error.
 *
 * @note This function replaces existing keys and values, though it gives no indication
 *       of which keys and values were replaced. As such, it is best used to populate
 *       an empty hash map.
 * @alias ulib_ret uhmap_populate(symbol T, symbol V, UHMap(T, V) *m, T const *keys,
 *                                V const *vals, ulib_uint n);
 */
#define uhmap_populate(T, V, m, keys, vals, n) P_UHMAP_FN(populate, T, V)(m, keys, vals, n)

/**
 * Resizes the specified hash map.
 *
 * @param T Type of the keys.
 * @param V Type of the values.
 * @param m Hash map to resize.
 * @param s Number of buckets, rounded up to a power of two and to fit the current elements.
 * @return @val{ULIB_OK} if the operation succeeded, @val{ULIB_ERR_MEM} on error.
 *
 * @alias ulib_ret uhmap_resize(symbol T, symbol V, UHMap(T, V) *m, ulib_uint s);
 */
#define uhmap_resize(T, V, m, s) P_UHMAP_FN(resize, T, V)(m, s)

/**
 * Shrinks the specified hash map so that its allocated size
 * is just large enough to hold the elements it currently contains.
 *
 * @param T Type of the keys.
 * @param V Type of the values.
 * @param m Hash map to shrink.
 * @return @val{ULIB_OK} if the operation succeeded, @val{ULIB_ERR_MEM} on error.
 *
 * @alias ulib_ret uhmap_shrink(symbol T, symbol V, UHMap(T, V) *m);
 */
#define uhmap_shrink(T, V, m) P_UHMAP_FN(shrink, T, V)(m)

/**
 * Returns the number of buckets of the hash map.
 *
 * @param T Type of the keys.
 * @param V Type of the values.
 * @param m Hash map instance.
 * @return Number of buckets.
 *
 * @alias ulib_uint uhmap_size(symbol T, symbol V, UHMap(T, V) const *m);
 */
#define uhmap_size(T, V, m) P_UHMAP_FN(size, T, V)(m)

/**
 * Returns the number of elements in the hash map.
 *
 * @param T Type of the keys.
 * @param V Type of the values.
 * @param m Hash map instance.
 * @return Number of elements.
 *
 * @alias ulib_uint uhmap_count(symbol T, symbol V, UHMap(T, V) const *m);
 */
#define uhmap_count(T, V, m) P_UHMAP_FN(count, T, V)(m)

/**
 * Removes all the elements from the hash map without deallocating it.
 *
 * @param T Type of the keys.
 * @param V Type of the values.
 * @param m Hash map instance.
 *
 * @alias void uhmap_clear(symbol T, symbol V, UHMap(T, V) *m);
 */
#define uhmap_clear(T, V, m) P_UHMAP_FN(clear, T, V)(m)

/**
 * Checks whether the hash map contains the specified key.
 *
 * @param T Type of the keys.
 * @param V Type of the values.
 * @param m Hash map instance.
 * @param k Key to test.
 * @return True if the hash map contains the specified key, false otherwise.
 *
 * @alias bool uhmap_contains(symbol T, symbol V, UHMap(T, V) const *m, T k);
 */
#define uhmap_contains(T, V, m, k) P_UHMAP_FN(contains, T, V)(m, k)

/**
 * Retrieves the index of the bucket holding the specified key.
 *
 * @param T Type of the keys.
 * @param V Type of the values.
 * @param m Hash map instance.
 * @param k Key whose index should be retrieved.
 * @return Index of the key, or @val{UHASH_INDEX_MISSING} if it is absent.
 *
 * @alias ulib_uint uhmap_find(symbol T, symbol V, UHMap(T, V) const *m, T k);
 */
#define uhmap_find(T, V, m, k) P_UHMAP_FN(find, T, V)(m, k)

/**
 * Returns the value associated with the specified key.
 *
 * @param T Type of the keys.
 * @param V Type of the values.
 * @param m Hash map instance.
 * @param k Key.
 * @param d Value returned if the key is absent.
 * @return Value associated with the key, or `d` if it is absent.
 *
 * @alias V uhmap_get(symbol T, symbol V, UHMap(T, V) const *m, T k, V d);
 */
#define uhmap_get(T, V, m, k, d) P_UHMAP_FN(get, T, V)(m, k, d)

/**
 * Adds a key:value pair to the map, replacing the value if the key is already present.
 *
 * @param T Type of the keys.
 * @param V Type of the values.
 * @param m Hash map instance.
 * @param k Key.
 * @param v Value.
 * @param[out] e Replaced value, only set if the key was already in the map.
 * @return @val{ULIB_OK} if the key was inserted, @val{ULIB_NO} if it was already present,
 *         @val{ULIB_ERR_MEM} if memory could not be allocated.
 *
 * @alias ulib_ret uhmap_set(symbol T, symbol V, UHMap(T, V) *m, T k, V v, V *e);
 */
#define uhmap_set(T, V, m, k, v, e) P_UHMAP_FN(set, T, V)(m, k, v, e)

/**
 * Adds a key:value pair to the map, only if the key is not already present.
 *
 * @param T Type of the keys.
 * @param V Type of the values.
 * @param m Hash map instance.
 * @param k Key.
 * @param v Value.
 * @param[out] e Existing value, only set if the key was already in the map.
 * @return @val{ULIB_OK} if the key was inserted, @val{ULIB_NO} if it was already present,
 *         @val{ULIB_ERR_MEM} if memory could not be allocated.
 *
 * @alias ulib_ret uhmap_add(symbol T, symbol V, UHMap(T, V) *m, T k, V v, V *e);
 */
#define uhmap_add(T, V, m, k, v, e) P_UHMAP_FN(add, T, V)(m, k, v, e)

/**
 * Replaces a value in the map, only if its associated key exists.
 *
 * @param T Type of the keys.
 * @param V Type of the values.
 * @param m Hash map instance.
 * @param k Key.
 * @param v Value.
 * @param[out] r Replaced value, only set if the key was in the map.
 * @return True if the value was replaced, false otherwise.
 *
 * @alias bool uhmap_replace(symbol T, symbol V, UHMap(T, V) *m, T k, V v, V *r);
 */
#define uhmap_replace(T, V, m, k, v, r) P_UHMAP_FN(replace, T, V)(m, k, v, r)

/**
 * Removes a key:value pair from the map.
 *
 * @param T Type of the keys.
 * @param V Type of the values.
 * @param m Hash map instance.
 * @param k Key.
 * @return True if the key was removed, false otherwise.
 *
 * @alias bool uhmap_remove(symbol T, symbol V, UHMap(T, V) *m, T k);
 */
#define uhmap_remove(T, V, m, k) P_UHMAP_FN(remove, T, V)(m, k, NULL, NULL)

/**
 * Removes a key:value pair from the map, returning the removed key and value.
 *
 * @param T Type of the keys.
 * @param V Type of the values.
 * @param m Hash map instance.
 * @param k Key.
 * @param[out] dk Removed key, only set if the key was in the map.
 * @param[out] dv Removed value, only set if the key was in the map.
 * @return True if the key was removed, false otherwise.
 *
 * @alias bool uhmap_pop(symbol T, symbol V, UHMap(T, V) *m, T k, T *dk,
 *                       V *dv);
 */
#define uhmap_pop(T, V, m, k, dk, dv) P_UHMAP_FN(remove, T, V)(m, k, dk, dv)

/**
 * Inserts a key into the specified hash map, returning the index of its bucket.
 *
 * @param T Type of the keys.
 * @param V Type of the values.
 * @param m Hash map instance.
 * @param k Key to insert.
 * @param[out] i Index of the bucket holding the key.
 * @return @val{ULIB_OK} if the key was inserted, @val{ULIB_NO} if it was already present,
 *         @val{ULIB_ERR_MEM} if memory could not be allocated.
 *
 * @note The value of a newly inserted key is uninitialized: set it via @func{uhmap_set_val}.
 * @alias ulib_ret uhmap_put(symbol T, symbol V, UHMap(T, V) *m, T k, ulib_uint *i);
 */
#define uhmap_put(T, V, m, k, i) P_UHMAP_FN(put, T, V)(m, k, i)

/**
 * Tests whether a bucket contains data.
 *
 * @param T Type of the keys.
 * @param V Type of the values.
 * @param m Hash map instance.
 * @param i Index of the bucket to test.
 * @return True if the bucket contains data, false otherwise.
 *
 * @alias bool uhmap_exists(symbol T, symbol V, UHMap(T, V) const *m, ulib_uint i);
 */
#define uhmap_exists(T, V, m, i) P_UHMAP_FN(exists, T, V)(m, i)

/**
 * Retrieves the key at the specified index.
 *
 * @param T Type of the keys.
 * @param V Type of the values.
 * @param m Hash map instance.
 * @param i Index of the bucket whose key should be retrieved.
 * @return Key.
 *
 * @alias T uhmap_key(symbol T, symbol V, UHMap(T, V) const *m, ulib_uint i);
 */
#define uhmap_key(T, V, m, i) P_UHMAP_FN(key, T, V)(m, i)

/**
 * Returns the index of the specified key pointer.
 *
 * @param T Type of the keys.
 * @param V Type of the values.
 * @param m Hash map instance.
 * @param k Key pointer.
 * @return Index.
 *
 * @note The pointer must point to a valid key in the hash map,
 *       otherwise the behavior is undefined.
 * @alias ulib_uint uhmap_key_idx(symbol T, symbol V, UHMap(T, V) const *m,
 *                                T const *k);
 */
#define uhmap_key_idx(T, V, m, k) P_UHMAP_FN(key_idx, T, V)(m, k)

/**
 * Retrieves the value at the specified index.
 *
 * @param T Type of the keys.
 * @param V Type of the values.
 * @param m Hash map instance.
 * @param i Index of the bucket whose value should be retrieved.
 * @return Value.
 *
 * @alias V uhmap_val(symbol T, symbol V, UHMap(T, V) const *m, ulib_uint i);
 */
#define uhmap_val(T, V, m, i) P_UHMAP_FN(val, T, V)(m, i)

/**
 * Returns the index of the specified value pointer.
 *
 * @param T Type of the keys.
 * @param V Type of the values.
 * @param m Hash map instance.
 * @param v Value pointer.
 * @return Index.
 *
 * @note The pointer must point to a valid value in the hash map,
 *       otherwise the behavior is undefined.
 * @alias ulib_uint uhmap_val_idx(symbol T, symbol V, UHMap(T, V) const *m, V const *v);
 */
#define uhmap_val_idx(T, V, m, v) P_UHMAP_FN(val_idx, T, V)(m, v)

/**
 * Sets the value at the specified index.
 *
 * @param T Type of the keys.
 * @param V Type of the values.
 * @param m Hash map instance.
 * @param i Index of the bucket whose value should be set.
 * @param v Value.
 *
 * @alias void uhmap_set_val(symbol T, symbol V, UHMap(T, V) *m, ulib_uint i, V v);
 */
#define uhmap_set_val(T, V, m, i, v) P_UHMAP_FN(set_val, T, V)(m, i, v)

/**
 * Deletes the bucket at the specified index.
 *
 * @note Deleting can move other entries to different buckets, invalidating their indices.
 *
 * @param T Type of the keys.
 * @param V Type of the values.
 * @param m Hash map instance.
 * @param i Index of the bucket to delete.
 *
 * @alias void uhmap_delete(symbol T, symbol V, UHMap(T, V) *m, ulib_uint i);
 */
#define uhmap_delete(T, V, m, i) P_UHMAP_FN(delete, T, V)(m, i)

/**
 * Returns the index of the first bucket starting from (and including) `i` which contains data.
 *
 * @param T Type of the keys.
 * @param V Type of the values.
 * @param m Hash map instance.
 * @param i Index of the bucket to start searching from.
 * @return Index of the first bucket containing data.
 *
 * @alias ulib_uint uhmap_next(symbol T, symbol V, UHMap(T, V) const *m, ulib_uint i);
 */
#define uhmap_next(T, V, m, i) P_UHMAP_FN(next, T, V)(m, i)

/**
 * Returns the keys of the hash map, as a hash set.
 *
 * @param T Type of the keys.
 * @param V Type of the values.
 * @param m Hash map instance.
 * @return Hash set of the keys, valid until the map is modified.
 *
 * @alias UHSet(T) const *uhmap_keys(symbol T, symbol V, UHMap(T, V) const *m);
 */
#define uhmap_keys(T, V, m) P_UHMAP_FN(keys, T, V)(m)

/**
 * Returns an iterator over the keys of the specified hash map.
 *
 * @param T Type of the keys.
 * @param V Type of the values.
 * @param m Hash map instance.
 * @return Iterator.
 *
 * @destructor{uiter_deinit}
 * @note The hash map must not be modified while iterating.
 * @alias UIter uhmap_iter(symbol T, symbol V, UHMap(T, V) const *m);
 */
#define uhmap_iter(T, V, m) P_UHMAP_FN(iter, T, V)(m)

/**
 * Iterates over the entries of the hash map.
 *
 * Usage example:
 * @code
 * uhmap_foreach (ulib_int, ulib_ptr, m, it) {
 *     ulib_int key = *it.key;
 *     void *val = *it.val;
 *     ...
 * }
 * @endcode
 *
 * @param T @ctype{symbol} Type of the keys.
 * @param V @ctype{symbol} Type of the values.
 * @param m @ctype{#UHMap(T, V) *} Hash map instance.
 * @param it @ctype{symbol} Name of the variable holding the current index, key and value.
 *
 * @note The hash map must not be modified while iterating.
 */
// clang-format off
#define uhmap_foreach(T, V, m, it)                                                                 \
    for (ULIB_MACRO_CONCAT(UHMap_Loop_, ULIB_MACRO_CONCAT(T, ULIB_MACRO_CONCAT(_, V))) it =     \
             P_UHMAP_PFN(loop, T, V)(m);                                                           \
         P_UHMAP_PFN(loop_next, T, V)(&it);)
// clang-format on

/// @}

ULIB_END_DECLS

#endif // UHASH_H
