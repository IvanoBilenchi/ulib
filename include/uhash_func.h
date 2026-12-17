/**
 * Non-cryptographic hash functions.
 *
 * @author Ivano Bilenchi
 *
 * @copyright Copyright (c) 2024 Ivano Bilenchi <https://ivanobilenchi.com>
 * @copyright SPDX-License-Identifier: ISC
 *
 * @file
 */

#ifndef UHASH_FUNC_H
#define UHASH_FUNC_H

#include "uattrs.h"
#include "unumber.h"
#include <limits.h>
#include <stddef.h>
#include <stdint.h>

ULIB_BEGIN_DECLS

/**
 * @defgroup UHash_func Non-cryptographic hash functions
 * @{
 */

/**
 * Hash function for @type{ulib_int} and @type{ulib_uint} numbers.
 *
 * @param key Number.
 * @return Hash value.
 *
 * @alias ulib_uint ulib_hash_int(ulib_int key);
 */
#define ulib_hash_int(key) ((ulib_uint)(key))

/**
 * Hash function for 8 bit numbers.
 *
 * @param key Number.
 * @return Hash value.
 *
 * @alias ulib_uint ulib_hash_int8(uint8_t key);
 */
#define ulib_hash_int8(key) ((ulib_uint)(key))

/**
 * Hash function for 16 bit numbers.
 *
 * @param key Number.
 * @return Hash value.
 *
 * @alias ulib_uint ulib_hash_int16(uint16_t key);
 */
#define ulib_hash_int16(key) ((ulib_uint)(key))

/**
 * Hash function for 32 bit numbers.
 *
 * @param key Number.
 * @return Hash value.
 *
 * @alias ulib_uint ulib_hash_int32(uint32_t key);
 */

/**
 * Hash function for 64 bit numbers.
 *
 * @param key Number.
 * @return Hash value.
 *
 * @alias ulib_uint ulib_hash_int64(uint64_t key);
 */

/// @cond

#ifdef ULIB_TINY

ULIB_CONST
ULIB_INLINE
ulib_uint p_ulib_hash_int32(uint32_t key) {
    return (ulib_uint)key ^ (ulib_uint)(key >> 16U);
}

#define ulib_hash_int32(key) p_ulib_hash_int32((uint32_t)(key))

ULIB_CONST
ULIB_INLINE
ulib_uint p_ulib_hash_int64(uint64_t key) {
    return (ulib_uint)key ^ (ulib_uint)(key >> 16U) ^ (ulib_uint)(key >> 32U) ^
           (ulib_uint)(key >> 48U);
}

#define ulib_hash_int64(key) p_ulib_hash_int64((uint64_t)(key))

#elif defined ULIB_HUGE

#define ulib_hash_int32(key) ((ulib_uint)(key))
#define ulib_hash_int64(key) ((ulib_uint)(key))

#else

#define ulib_hash_int32(key) ((ulib_uint)(key))

ULIB_CONST
ULIB_INLINE
ulib_uint p_ulib_hash_int64(uint64_t key) {
    return (ulib_uint)key ^ (ulib_uint)(key >> 32U);
}

#define ulib_hash_int64(key) p_ulib_hash_int64((uint64_t)(key))

#endif

/// @endcond

/**
 * Hash function for pointers.
 *
 * @param key The pointer.
 * @return The hash value.
 *
 * @alias ulib_uint ulib_hash_ptr(T *key);
 */
#if UINTPTR_MAX <= 0xffff
#define ulib_hash_ptr(key) ulib_hash_int16(key)
#elif UINTPTR_MAX <= 0xffffffff
#define ulib_hash_ptr(key) ulib_hash_int32(key)
#else
#define ulib_hash_ptr(key) ulib_hash_int64(key)
#endif

/**
 * Hash function for strings.
 *
 * @param key Pointer to a null-terminated string.
 * @return Hash value.
 *
 * @alias ulib_uint ulib_hash_str(char const *key);
 */
#ifndef ulib_hash_str
#define ulib_hash_str(key) ulib_hash_kr2(key)
#endif

/**
 * Hash function for strings.
 * K&R 2nd edition hash function.
 *
 * @param key Pointer to a null-terminated string.
 * @return Hash value.
 */
ULIB_PURE
ULIB_INLINE
ulib_uint ulib_hash_kr2(char const *key) {
    ulib_uint h = 0;
    for (ulib_byte const *s = (ulib_byte const *)key; *s; ++s) {
        h *= 31U;
        h += *s;
    }
    return h;
}

/**
 * Hash function for memory buffers.
 * K&R 2nd edition hash function.
 *
 * @param init Hash initialization constant.
 * @param buf Pointer to the start of the buffer.
 * @param size Size of the buffer.
 * @return Hash value.
 */
ULIB_PURE
ULIB_INLINE
ulib_uint ulib_hash_mem_kr2(ulib_uint init, void const *buf, size_t size) {
    ulib_byte const *s = (ulib_byte const *)buf;
    ulib_byte const *e = s + size;
    for (; s != e; ++s) {
        init *= 31U;
        init += *s;
    }
    return init;
}

/**
 * Hash function for strings.
 * Daniel J. Bernstein's "djb2" hash function.
 *
 * @param key Pointer to a null-terminated string.
 * @return Hash value.
 */
ULIB_PURE
ULIB_INLINE
ulib_uint ulib_hash_djb2(char const *key) {
    ulib_uint h = 5381;
    for (ulib_byte const *s = (ulib_byte const *)key; *s; ++s) {
        h *= 33U;
        h += *s;
    }
    return h;
}

/**
 * Hash function for memory buffers.
 * Daniel J. Bernstein's "djb2" hash function.
 *
 * @param init Hash initialization constant.
 * @param buf Pointer to the start of the buffer.
 * @param size Size of the buffer.
 * @return Hash value.
 */
ULIB_PURE
ULIB_INLINE
ulib_uint ulib_hash_djb2_mem(ulib_uint init, void const *buf, size_t size) {
    ulib_byte const *s = (ulib_byte const *)buf;
    ulib_byte const *e = s + size;
    for (; s != e; ++s) {
        init *= 33U;
        init += *s;
    }
    return init;
}

// The golden ratio as a fraction of 2^64, truncated to the width of type T.
#define P_UHASH_GOLDEN(T) ((T)((uint64_t)0x9e3779b97f4a7c15LLU >> (64U - (sizeof(T) * CHAR_BIT))))
#define P_UHASH_MIX_DIV ((ulib_uint)((uint64_t)1U << (sizeof(ulib_uint) * CHAR_BIT / 2U)))

/**
 * Combines two hashes.
 *
 * @param h1 First hash.
 * @param h2 Second hash.
 * @return Combined hash.
 *
 * @note The result is not mixed, as hash sets mix hashes via @func{ulib_hash_fib}, so it is
 *       unsuitable for tables that mask off the low bits of a hash.
 */
ULIB_CONST
ULIB_INLINE
ulib_uint ulib_hash_combine(ulib_uint h1, ulib_uint h2) {
    h1 *= P_UHASH_GOLDEN(ulib_uint);
    h1 += h2;
    return h1;
}

/**
 * Scrambles a hash.
 *
 * Unordered collections can be hashed by summing the mixed hashes of their elements: unlike
 * combining them via @func{ulib_hash_combine}, the result does not depend on their order, and
 * unlike summing unmixed hashes, it does not collide whenever those sums do.
 *
 * @param h Hash.
 * @return Mixed hash.
 */
ULIB_CONST
ULIB_INLINE
ulib_uint ulib_hash_mix(ulib_uint h) {
    // The offset keeps zero from mapping to zero. One round would be too weak for sums.
    h += P_UHASH_GOLDEN(ulib_uint);
    h ^= h / P_UHASH_MIX_DIV;
    h *= P_UHASH_GOLDEN(ulib_uint);
    h ^= h / P_UHASH_MIX_DIV;
    h *= P_UHASH_GOLDEN(ulib_uint);
    h ^= h / P_UHASH_MIX_DIV;
    return h;
}

// ulib_hash_fib multiplies in a machine word, which may be wider than ulib_uint.
#if defined ULIB_HUGE || UINTPTR_MAX > UINT32_MAX
#define P_UHASH_FIB_WORD uint64_t
#define P_UHASH_FIB_BITS 64U
#else
#define P_UHASH_FIB_WORD uint32_t
#define P_UHASH_FIB_BITS 32U
#endif

/**
 * Maps a hash to the range `[0, 2^bits)` via Fibonacci hashing.
 *
 * Unlike masking off its low bits, the result depends on every bit of the hash,
 * which makes it suitable even for weak hashes, such as the identity of strided keys.
 *
 * @param hash Hash value.
 * @param bits Number of bits of the result, greater than zero and not exceeding
 *             the width of @type{ulib_uint}.
 * @return Value in the range `[0, 2^bits)`.
 */
ULIB_CONST
ULIB_INLINE
ulib_uint ulib_hash_fib(ulib_uint hash, ulib_byte bits) {
    return (ulib_uint)((hash * P_UHASH_GOLDEN(P_UHASH_FIB_WORD)) >> (P_UHASH_FIB_BITS - bits));
}

/// @}

ULIB_END_DECLS

#endif // UHASH_FUNC_H
