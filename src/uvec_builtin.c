/**
 * @author Ivano Bilenchi
 *
 * @copyright Copyright (c) 2021 Ivano Bilenchi <https://ivanobilenchi.com>
 * @copyright SPDX-License-Identifier: ISC
 */

#include "uvec_builtin.h"
#include "ualloc.h"
#include "unumber.h"
#include "ustring.h"

UVEC_IMPL_IDENTIFIABLE(char)
UVEC_IMPL_IDENTIFIABLE(ulib_byte)
UVEC_IMPL_IDENTIFIABLE(ulib_int)
UVEC_IMPL_IDENTIFIABLE(ulib_uint)
UVEC_IMPL_COMPARABLE(ulib_float, ulib_eq, ulib_lt)
UVEC_IMPL_IDENTIFIABLE(ulib_ptr)
UVEC_IMPL_COMPARABLE(UString, ustring_equals, ustring_precedes)
