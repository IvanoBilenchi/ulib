/**
 * Builtin UHash types.
 *
 * @author Ivano Bilenchi
 *
 * @copyright Copyright (c) 2022 Ivano Bilenchi <https://ivanobilenchi.com>
 * @copyright SPDX-License-Identifier: ISC
 *
 * @file
 */

#ifndef UHASH_BUILTIN_H
#define UHASH_BUILTIN_H

#include "ualloc.h"
#include "uattrs.h"
#include "uhash.h" // IWYU pragma: export
#include "unumber.h"
#include "ustring.h"

ULIB_BEGIN_DECLS

/**
 * @defgroup UHash_builtin UHash builtin types
 * @{
 */

/**
 * @type{UHSet(T)} with @type{ulib_int} keys.
 *
 * @alias typedef struct UHSet(ulib_int) UHSet(ulib_int);
 */
UHSET_DECL_SPEC(ulib_int, ULIB_API)

/**
 * @type{UHMap(T, V)} with @type{ulib_int} keys and @type{ulib_ptr} values.
 *
 * @alias typedef struct UHMap(ulib_int, ulib_ptr) UHMap(ulib_int, ulib_ptr);
 */
UHMAP_DECL(ulib_int, ulib_ptr)

/**
 * @type{UHSet(T)} with @type{ulib_uint} keys.
 *
 * @alias typedef struct UHSet(ulib_uint) UHSet(ulib_uint);
 */
UHSET_DECL_SPEC(ulib_uint, ULIB_API)

/**
 * @type{UHMap(T, V)} with @type{ulib_uint} keys and @type{ulib_ptr} values.
 *
 * @alias typedef struct UHMap(ulib_uint, ulib_ptr) UHMap(ulib_uint, ulib_ptr);
 */
UHMAP_DECL(ulib_uint, ulib_ptr)

/**
 * @type{UHSet(T)} with @type{ulib_ptr} keys.
 *
 * @alias typedef struct UHSet(ulib_ptr) UHSet(ulib_ptr);
 */
UHSET_DECL_SPEC(ulib_ptr, ULIB_API)

/**
 * @type{UHMap(T, V)} with @type{ulib_ptr} keys and @type{ulib_ptr} values.
 *
 * @alias typedef struct UHMap(ulib_ptr, ulib_ptr) UHMap(ulib_ptr, ulib_ptr);
 */
UHMAP_DECL(ulib_ptr, ulib_ptr)

/**
 * @type{UHSet(T)} with @type{UString} keys.
 *
 * @alias typedef struct UHSet(UString) UHSet(UString);
 */
UHSET_DECL_SPEC(UString, ULIB_API)

/**
 * @type{UHMap(T, V)} with @type{UString} keys and @type{ulib_ptr} values.
 *
 * @alias typedef struct UHMap(UString, ulib_ptr) UHMap(UString, ulib_ptr);
 */
UHMAP_DECL(UString, ulib_ptr)

/// @}

ULIB_END_DECLS

#endif // UHASH_BUILTIN_H
