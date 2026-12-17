/**
 * @author Ivano Bilenchi
 *
 * @copyright Copyright (c) 2022 Ivano Bilenchi <https://ivanobilenchi.com>
 * @copyright SPDX-License-Identifier: ISC
 */

#include "uhash_builtin.h"
#include "ualloc.h"
#include "unumber.h" // IWYU pragma: keep, required for ulib_eq
#include "ustring.h"

UHSET_IMPL(ulib_int, ulib_hash_int, ulib_eq)
UHSET_IMPL(ulib_uint, ulib_hash_int, ulib_eq)
UHSET_IMPL(ulib_ptr, ulib_hash_ptr, ulib_eq)
UHSET_IMPL(UString, ustring_hash, ustring_equals)
