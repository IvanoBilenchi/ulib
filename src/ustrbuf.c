/**
 * @author Ivano Bilenchi
 *
 * @copyright Copyright (c) 2021 Ivano Bilenchi <https://ivanobilenchi.com>
 * @copyright SPDX-License-Identifier: ISC
 */

#include "ustrbuf.h"
#include "ualloc.h"
#include "udebug.h"
#include "ulib_ret_t.h"
#include "unumber.h"
#include "ustring.h"
#include "uvec_builtin.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

ulib_ret ustrbuf_append_format(UStrBuf *buf, char const *format, ...) {
    va_list args;
    va_start(args, format);
    ulib_ret ret = ustrbuf_append_format_list(buf, format, args);
    va_end(args);
    return ret;
}

ulib_ret ustrbuf_append_format_list(UStrBuf *buf, char const *format, va_list args) {
    va_list args_copy;
    va_copy(args_copy, args);
    int const pf_ret = vsnprintf(NULL, 0, format, args_copy);
    va_end(args_copy);
    if (pf_ret < 0) return ULIB_ERR;

    size_t const length = (size_t)pf_ret;
    size_t const size = length + 1;
    ulib_ret ret = uvec_expand(char, buf, (ulib_uint)size);

    if (ret == ULIB_OK) {
        ulib_uint old_length = ustrbuf_length(buf);
        vsnprintf(ustrbuf_data(buf) + old_length, size, format, args);
        p_uvec_set_count_char(buf, old_length + (ulib_uint)length);
    }

    return ret;
}

static inline UString ustrbuf_to_string_copy(UStrBuf *buf, ulib_uint length) {
    UString ret;
    char *nbuf = ustring(&ret, length);
    if (nbuf) memcpy(nbuf, ustrbuf_data(buf), length);
    // No need to write NULL terminator as it is already added by ustring().
    ustrbuf_deinit(buf);
    return ret;
}

static inline UString ustrbuf_to_string_reuse(UStrBuf *buf, ulib_uint length) {
    char *nbuf = ulib_realloc(buf->_l._data, length + 1);

    if (!nbuf) {
        ustrbuf_deinit(buf);
        return ustring_null;
    }

    nbuf[length] = '\0';
    UString ret = ustring_wrap(nbuf, length);
    ulib_assert(ret._l._data == nbuf);
    buf->_l = (struct p_uvec_large_char){ 0 };
    return ret;
}

UString ustrbuf_to_string(UStrBuf *buf) {
    ulib_uint length = ustrbuf_length(buf);

    if (p_ustring_length_is_small(length) || p_uvec_is_small(char, buf)) {
        return ustrbuf_to_string_copy(buf, length);
    }

    return ustrbuf_to_string_reuse(buf, length);
}
