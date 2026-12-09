/**
 * @author Ivano Bilenchi
 *
 * @copyright Copyright (c) 2021-2026 Ivano Bilenchi <https://ivanobilenchi.com>
 * @copyright SPDX-License-Identifier: ISC
 */

#include "ustream.h"
#include "ualloc.h"
#include "uattrs.h"
#include "ulib_ret.h"
#include "ulib_ret_t.h"
#include "ulock.h"
#include "umetrics.h"
#include "unumber.h"
#include "ustrbuf.h"
#include "ustream_p.h"
#include "ustring.h"
#include "ustring_raw.h"
#include "utime.h"
#include "uutils.h"
#include "uvec_builtin.h"
#include "uversion.h"
#include "uwarning.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

typedef struct UStreamBuf {
    size_t size;
    char *orig;
    char *cur;
} UStreamBuf;

typedef struct UIStreamBuffered {
    UIStream raw_stream;
    size_t size;
    size_t available;
    char *cur;
    char buf[];
} UIStreamBuffered;

typedef struct UOStreamBuffered {
    UOStream raw_stream;
    size_t size;
    char *cur;
    char buf[];
} UOStreamBuffered;

static UIStream stdin_stream;
static URLock stdin_lock;
UIStream *const uistream_stdin = &stdin_stream;

static UOStream stdout_stream;
static URLock stdout_lock;
UOStream *const uostream_stdout = &stdout_stream;

static UOStream stderr_stream;
static URLock stderr_lock;
UOStream *const uostream_stderr = &stderr_stream;

static UOStream null_stream;
static URLock null_lock;
UOStream *const uostream_null = &null_stream;

static ulib_ret ustream_file_read(void *file, void *buf, size_t count, size_t *read) {
    *read = fread(buf, 1, count, file);
    return count != *read && ferror((FILE *)file) ? ULIB_ERR_IO : ULIB_OK;
}

static ulib_ret ustream_file_write(void *file, void const *buf, size_t count, size_t *written) {
    *written = fwrite(buf, 1, count, file);
    return count != *written ? ULIB_ERR_IO : ULIB_OK;
}

ULIB_PRINTF(3, 0)
static ulib_ret ustream_file_writef(void *file, size_t *written, char const *format, va_list args) {
    int pf_ret = vfprintf(file, format, args);
    ulib_ret ret;

    if (pf_ret < 0) {
        *written = 0;
        ret = ULIB_ERR_IO;
    } else {
        *written = (size_t)pf_ret;
        ret = ULIB_OK;
    }

    return ret;
}

static ulib_ret ustream_file_reset(void *file) {
    return fseek(file, 0, SEEK_SET) == 0 ? ULIB_OK : ULIB_ERR_IO;
}

static ulib_ret ustream_file_flush(void *file) {
    return fflush(file) == 0 ? ULIB_OK : ULIB_ERR_IO;
}

static ulib_ret ustream_file_close(void *file) {
    return fclose(file) == 0 ? ULIB_OK : ULIB_ERR_IO;
}

static ulib_ret ustream_buf_read(void *ctx, void *buf, size_t count, size_t *read) {
    UStreamBuf *ibuf = ctx;
    *read = count < ibuf->size ? count : ibuf->size;
    memcpy(buf, ibuf->cur, *read);
    ibuf->cur += *read;
    ibuf->size -= *read;
    return ULIB_OK;
}

static ulib_ret ustream_buf_write(void *ctx, void const *buf, size_t count, size_t *written) {
    UStreamBuf *ibuf = ctx;
    ulib_ret ret;

    if (ulib_unlikely(count > ibuf->size)) {
        ret = ULIB_ERR_BOUNDS;
        *written = ibuf->size;
    } else {
        ret = ULIB_OK;
        *written = count;
    }

    memcpy(ibuf->cur, buf, *written);
    ibuf->cur += *written;
    ibuf->size -= *written;

    return ret;
}

ULIB_PRINTF(3, 0)
static ulib_ret ustream_buf_writef(void *ctx, size_t *written, char const *format, va_list args) {
    UStreamBuf *ibuf = ctx;
    int pf_ret = vsnprintf(ibuf->cur, ibuf->size, format, args);
    ulib_ret ret;

    if (ulib_unlikely(pf_ret < 0)) {
        *written = 0;
        ret = ULIB_ERR_IO;
    } else if (ulib_likely((size_t)pf_ret < ibuf->size)) {
        *written = (size_t)pf_ret;
        ret = ULIB_OK;
    } else {
        *written = ibuf->size;
        ret = ULIB_ERR_BOUNDS;
    }

    ibuf->cur += *written;
    ibuf->size -= *written;

    return ret;
}

static ulib_ret ustream_buf_reset(void *ctx) {
    UStreamBuf *ibuf = ctx;
    ibuf->size += (size_t)(ibuf->cur - ibuf->orig);
    ibuf->cur = ibuf->orig;
    return ULIB_OK;
}

static ulib_ret ustream_buf_free(void *buf) {
    ulib_free(buf);
    return ULIB_OK;
}

static ulib_ret ustream_strbuf_write(void *ctx, void const *buf, size_t count, size_t *written) {
    ulib_uint start_count = uvec_count(char, ctx);
    ulib_ret ret = ustrbuf_append_buf(ctx, buf, (ulib_uint)count);
    *written = uvec_count(char, ctx) - start_count;
    return ret;
}

ULIB_PRINTF(3, 0)
static ulib_ret
ustream_strbuf_writef(void *ctx, size_t *written, char const *format, va_list args) {
    ulib_uint start_count = uvec_count(char, ctx);
    ulib_ret ret = ustrbuf_append_format_list(ctx, format, args);
    *written = uvec_count(char, ctx) - start_count;
    return ret;
}

static ulib_ret ustream_strbuf_reset(void *ctx) {
    uvec_clear(char, ctx);
    return ULIB_OK;
}

static ulib_ret ustream_strbuf_free(void *ctx) {
    ustrbuf_deinit(ctx);
    ulib_free(ctx);
    return ULIB_OK;
}

static ulib_ret ustream_null_write(ulib_unused void *ctx, ulib_unused void const *buf,
                                   ulib_unused size_t count, size_t *written) {
    *written = count;
    return ULIB_OK;
}

ULIB_PRINTF(3, 0)
static ulib_ret
ustream_null_writef(ulib_unused void *ctx, size_t *written, char const *format, va_list args) {
    *written = ulib_str_flength_list(format, args);
    return ULIB_OK;
}

static ulib_ret ustream_multi_write(void *ctx, void const *buf, size_t count, size_t *written) {
    ulib_ret ret = ULIB_OK;
    *written = 0;

    uvec_foreach (ulib_ptr, ctx, stream) {
        size_t lwritten;
        ulib_ret lret = uostream_write(*stream.item, buf, count, &lwritten);
        if (*written < lwritten) *written = lwritten;
        if (ulib_is_ok(ret)) ret = lret;
    }

    return ret;
}

ULIB_PRINTF(3, 0)
static ulib_ret ustream_multi_writef(void *ctx, size_t *written, char const *format, va_list args) {
    ulib_ret ret = ULIB_OK;
    *written = 0;

    uvec_foreach (ulib_ptr, ctx, stream) {
        size_t lwritten;
        va_list cargs;
        va_copy(cargs, args);
        ulib_ret lret = uostream_writef_list(*stream.item, &lwritten, format, cargs);
        va_end(cargs);
        if (*written < lwritten) *written = lwritten;
        if (ulib_is_ok(ret)) ret = lret;
    }

    return ret;
}

static ulib_ret ustream_multi_flush(void *ctx) {
    ulib_ret ret = ULIB_OK;

    uvec_foreach (ulib_ptr, ctx, stream) {
        ulib_ret lret = uostream_flush(*stream.item);
        if (ulib_is_ok(ret)) ret = lret;
    }

    return ret;
}

static ulib_ret ustream_multi_reset(void *ctx) {
    ulib_ret ret = ULIB_OK;

    uvec_foreach (ulib_ptr, ctx, stream) {
        ulib_ret lret = uostream_reset(*stream.item);
        if (ulib_is_ok(ret)) ret = lret;
    }

    return ret;
}

static ulib_ret ustream_multi_free(void *ctx) {
    ulib_ret ret = ULIB_OK;

    uvec_foreach (ulib_ptr, ctx, stream) {
        ulib_ret lret = uostream_deinit(*stream.item);
        if (ulib_is_ok(ret)) ret = lret;
    }

    uvec_deinit(ulib_ptr, ctx);
    ulib_free(ctx);

    return ret;
}

static ulib_ret uistream_buffered_read(void *ctx, void *buf, size_t count, size_t *read) {
    UIStreamBuffered *bs = ctx;
    ulib_byte *bbuf = buf;
    ulib_ret ret = ULIB_OK;

    if (count > bs->available) {
        // Available data not enough to serve request.
        if (bs->available) {
            // Serve buffered data.
            memcpy(bbuf, bs->cur, bs->available);
            bbuf += bs->available;
            count -= bs->available;
            bs->cur = bs->buf;
            bs->available = 0;
        }
        if (count >= bs->size) {
            // Requested read overruns buffer, read directly.
            ret = uistream_read(&bs->raw_stream, bbuf, count, &bs->available);
            bbuf += bs->available;
            bs->available = count = 0;
        } else {
            // Fill buffer.
            ret = uistream_read(&bs->raw_stream, bs->buf, bs->size, &bs->available);
            bs->cur = bs->buf;
            if (count > bs->available) count = bs->available;
        }
    }

    // Serve remaining data from buffer.
    memcpy(bbuf, bs->cur, count);
    bbuf += count;
    bs->cur += count;
    bs->available -= count;

    if (read) *read = (size_t)(bbuf - (ulib_byte *)buf);
    return ret;
}

static ulib_ret uistream_buffered_reset(void *ctx) {
    UIStreamBuffered *bs = ctx;
    bs->available = 0;
    bs->cur = bs->buf;
    return uistream_reset(&bs->raw_stream);
}

static UIStreamBuffered *uistream_buffered_alloc(UIStream const *raw, size_t buffer_size) {
    UIStreamBuffered *bs = ulib_malloc(sizeof(UIStreamBuffered) + buffer_size);
    if (ulib_unlikely(!bs)) return NULL;
    bs->raw_stream = *raw;
    bs->size = buffer_size;
    bs->available = 0;
    bs->cur = bs->buf;
    return bs;
}

static ulib_ret uistream_buffered_free(void *ctx) {
    UIStreamBuffered *bs = ctx;
    ulib_ret ret = uistream_deinit(&bs->raw_stream);
    ulib_free(bs);
    return ret;
}

static ulib_ret uostream_buffered_flush_impl(void *ctx) {
    UOStreamBuffered *bs = ctx;
    size_t unflushed = (size_t)(bs->cur - bs->buf);
    if (!unflushed) return ULIB_OK;

    size_t flushed;
    ulib_ret ret = uostream_write_all(&bs->raw_stream, bs->buf, unflushed, &flushed);
    bs->cur = bs->buf;
    unflushed -= flushed;

    if (unflushed) {
        memmove(bs->buf, bs->buf + flushed, unflushed);
        bs->cur += unflushed;
    }

    return ret;
}

static ulib_ret uostream_buffered_write(void *ctx, void const *buf, size_t count, size_t *written) {
    UOStreamBuffered *bs = ctx;
    ulib_ret ret = ULIB_OK;
    size_t const unflushed = (size_t)(bs->cur - bs->buf);

    if (unflushed + count >= bs->size) {
        // Requested write overruns buffer, flush first.
        ret = uostream_buffered_flush_impl(ctx);

        if (bs->cur != bs->buf) {
            // End of stream or error, don't accept more data.
            count = 0;
            goto end;
        }

        if (count >= bs->size) {
            // Data too large to fit in buffer, write directly.
            ret = uostream_write(&bs->raw_stream, buf, count, &count);
            goto end;
        }
    }

    memcpy(bs->cur, buf, count);
    bs->cur += count;

end:
    if (written) *written = count;
    return ret;
}

ULIB_PRINTF(3, 0)
static ulib_ret
uostream_buffered_writef(void *ctx, size_t *written, char const *format, va_list args) {
    UOStreamBuffered *bs = ctx;
    size_t const available = bs->size - (size_t)(bs->cur - bs->buf);
    va_list args_copy;
    va_copy(args_copy, args);
    int const pf_ret = vsnprintf(bs->cur, available, format, args_copy);
    va_end(args_copy);

    *written = 0;
    if (ulib_unlikely(pf_ret < 0)) return ULIB_ERR_IO;
    size_t const len = (size_t)pf_ret;

    if (len < available) {
        bs->cur += len;
        *written = len;
        return ULIB_OK;
    }

    ulib_ret const ret = uostream_buffered_flush_impl(ctx);
    // End of stream or error, don't accept more data.
    if (bs->cur != bs->buf) return ret;
    // Data too large to fit in buffer, let the raw stream handle it.
    if (len >= bs->size) return uostream_writef_list(&bs->raw_stream, written, format, args);
    // The buffer is now empty, so this attempt is guaranteed to fit.
    return uostream_buffered_writef(ctx, written, format, args);
}

static ulib_ret uostream_buffered_flush(void *ctx) {
    UOStreamBuffered *bs = ctx;
    ulib_ret write_ret = uostream_buffered_flush_impl(bs);
    ulib_ret flush_ret = uostream_flush(&bs->raw_stream);
    return ulib_is_err(flush_ret) ? flush_ret : write_ret;
}

static ulib_ret uostream_buffered_reset(void *ctx) {
    UOStreamBuffered *bs = ctx;
    bs->cur = bs->buf;
    return uostream_reset(&bs->raw_stream);
}

static UOStreamBuffered *uostream_buffered_alloc(UOStream const *raw, size_t buffer_size) {
    UOStreamBuffered *bs = ulib_malloc(sizeof(UOStreamBuffered) + buffer_size);
    if (ulib_unlikely(!bs)) return NULL;
    bs->raw_stream = *raw;
    bs->size = buffer_size;
    bs->cur = bs->buf;
    return bs;
}

static ulib_ret uostream_buffered_free(void *ctx) {
    UOStreamBuffered *bs = ctx;
    ulib_ret flush_ret = uostream_buffered_flush(ctx);
    ulib_ret deinit_ret = uostream_deinit(&bs->raw_stream);
    ulib_free(bs);
    return ulib_is_err(deinit_ret) ? deinit_ret : flush_ret;
}

ulib_ret uistream_deinit(UIStream *stream) {
    ulib_ret ret = ULIB_OK;
    uistream_with (stream) {
        if (stream->free && stream->ctx) {
            ret = stream->state = stream->free(stream->ctx);
            stream->ctx = NULL;
        }
    }
    return ret;
}

ulib_ret uistream_reset(UIStream *stream) {
    ulib_ret ret = ULIB_OK;
    uistream_with (stream) {
        stream->read_bytes = 0;
        ret = stream->state = stream->reset ? stream->reset(stream->ctx) : ULIB_OK;
    }
    return ret;
}

ulib_ret uistream_read(UIStream *stream, void *buf, size_t count, size_t *read) {
    size_t read_bytes = 0;
    ulib_ret ret = ULIB_OK;

    uistream_with (stream) {
        if (ulib_likely(count && ulib_ret_is_ok(stream->state))) {
            stream->state = stream->read(stream->ctx, buf, count, &read_bytes);
            stream->read_bytes += read_bytes;
        }
        ret = stream->state;
    }

    if (read) *read = read_bytes;
    return ret;
}

ulib_ret uistream_read_all(UIStream *stream, void *buf, size_t count, size_t *read) {
    ulib_ret ret = ULIB_OK;
    size_t to_read = count;

    uistream_with (stream) {
        for (ulib_byte *cur = buf; to_read;) {
            size_t read_bytes;
            ret = uistream_read(stream, cur, to_read, &read_bytes);
            if (ulib_is_err(ret) || read_bytes == 0) break;
            cur += read_bytes;
            to_read -= read_bytes;
        }
    }

    if (read) *read = count - to_read;
    return ret;
}

ulib_ret uistream_from_path(UIStream *stream, char const *path) {
    FILE *in_file = fopen(path, "rb");
    ulib_ret ret = uistream_from_file(stream, in_file);
    if (!ret) stream->free = ustream_file_close;
    return ret;
}

ulib_ret uistream_from_file(UIStream *stream, FILE *file) {
    ulib_ret state = file ? ULIB_OK : ULIB_ERR_IO;
    *stream = (UIStream){ .state = state };
    if (ulib_is_ok(state)) {
        stream->ctx = file;
        stream->read = ustream_file_read;
        stream->reset = ustream_file_reset;
    }
    return state;
}

ulib_ret uistream_from_buf(UIStream *stream, void const *buf, size_t size) {
    UStreamBuf *raw_buf = ulib_alloc(raw_buf);
    ulib_ret state = raw_buf ? ULIB_OK : ULIB_ERR_MEM;
    *stream = (UIStream){ .state = state };
    if (ulib_is_ok(state)) {
        raw_buf->orig = raw_buf->cur = (void *)buf;
        raw_buf->size = size;
        stream->ctx = raw_buf;
        stream->read = ustream_buf_read;
        stream->reset = ustream_buf_reset;
        stream->free = ustream_buf_free;
    }
    return state;
}

ulib_ret uistream_from_cstring(UIStream *stream, char const *string) {
    return uistream_from_buf(stream, string, strlen(string));
}

ulib_ret uistream_from_string(UIStream *stream, UString const *string) {
    return uistream_from_buf(stream, ustring_data(*string), ustring_length(*string));
}

ulib_ret uistream_from_strbuf(UIStream *stream, UStrBuf const *buf) {
    return uistream_from_buf(stream, ustrbuf_data(buf), ustrbuf_length(buf));
}

bool uistream_is_buf(UIStream const *stream) {
    return stream->read == uistream_buffered_read;
}

size_t uistream_buf_size(UIStream const *stream) {
    return uistream_is_buf(stream) ? ((UIStreamBuffered *)stream->ctx)->size : 0;
}

ulib_ret uistream_buf(UIStream *stream, size_t buf_size) {
    if (uistream_is_buf(stream)) return uistream_buf_size(stream) == buf_size ? ULIB_OK : ULIB_ERR;
    UIStreamBuffered *bs = uistream_buffered_alloc(stream, buf_size);
    if (ulib_unlikely(!bs)) return ULIB_ERR_MEM;
    stream->ctx = bs;
    stream->read = uistream_buffered_read;
    stream->reset = uistream_buffered_reset;
    stream->free = uistream_buffered_free;
    return ULIB_OK;
}

ulib_ret uistream_unbuf(UIStream *stream) {
    if (!uistream_is_buf(stream)) return ULIB_OK;
    UIStreamBuffered *bs = stream->ctx;
    *stream = bs->raw_stream;
    ulib_free(bs);
    return ULIB_OK;
}

ulib_ret uostream_deinit(UOStream *stream) {
    ulib_ret ret = ULIB_OK;
    uostream_with (stream) {
        if (stream->free && stream->ctx) {
            ret = stream->state = stream->free(stream->ctx);
            stream->ctx = NULL;
        }
    }
    return ret;
}

ulib_ret uostream_flush(UOStream *stream) {
    ulib_ret ret = ULIB_OK;
    uostream_with (stream) {
        ret = stream->state = stream->flush ? stream->flush(stream->ctx) : ULIB_OK;
    }
    return ret;
}

ulib_ret uostream_reset(UOStream *stream) {
    ulib_ret ret = ULIB_OK;
    uostream_with (stream) {
        stream->written_bytes = 0;
        ret = stream->state = stream->reset ? stream->reset(stream->ctx) : ULIB_OK;
    }
    return ret;
}

ulib_ret uostream_write(UOStream *stream, void const *buf, size_t count, size_t *written) {
    size_t written_bytes = 0;
    ulib_ret ret = ULIB_OK;

    uostream_with (stream) {
        if (ulib_likely(count && ulib_ret_is_ok(stream->state))) {
            stream->state = stream->write(stream->ctx, buf, count, &written_bytes);
            stream->written_bytes += written_bytes;
        }
        ret = stream->state;
    }

    if (written) *written = written_bytes;
    return ret;
}

ulib_ret uostream_write_all(UOStream *stream, void const *buf, size_t count, size_t *written) {
    ulib_ret ret = ULIB_OK;
    size_t to_write = count;

    uostream_with (stream) {
        for (ulib_byte const *cur = buf; to_write;) {
            size_t written_bytes;
            ret = uostream_write(stream, cur, to_write, &written_bytes);
            if (ulib_is_err(ret) || written_bytes == 0) break;
            cur += written_bytes;
            to_write -= written_bytes;
        }
    }

    if (written) *written = count - to_write;
    return ret;
}

ulib_ret uostream_writef(UOStream *stream, size_t *written, char const *format, ...) {
    va_list args;
    va_start(args, format);
    ulib_ret ret = uostream_writef_list(stream, written, format, args);
    va_end(args);
    return ret;
}

ULIB_PRINTF(3, 0)
static ulib_ret
writef_list_fallback(UOStream *stream, size_t *written, char const *format, va_list args) {
    va_list args_copy;
    va_copy(args_copy, args);
    int const pf_ret = vsnprintf(NULL, 0, format, args_copy);
    va_end(args_copy);

    if (ulib_unlikely(pf_ret < 0)) {
        *written = 0;
        return stream->state = ULIB_ERR_IO;
    }

    size_t const len = (size_t)pf_ret;
    size_t const size = len + 1;
    char *buf = ulib_malloc(size);

    if (ulib_likely(buf)) {
        vsnprintf(buf, size, format, args);
        stream->state = uostream_write_all(stream, buf, len, written);
        ulib_free(buf);
    } else {
        *written = 0;
        stream->state = ULIB_ERR_MEM;
    }

    return stream->state;
}

ULIB_PRINTF(3, 0)
static ulib_ret writef_list(UOStream *stream, size_t *written, char const *format, va_list args) {
    if (ulib_is_err(stream->state)) return stream->state;
    if (!stream->writef) return writef_list_fallback(stream, written, format, args);
    stream->state = stream->writef(stream->ctx, written, format, args);
    stream->written_bytes += *written;
    return stream->state;
}

ulib_ret uostream_writef_list(UOStream *stream, size_t *written, char const *format, va_list args) {
    size_t written_bytes = 0;
    ulib_ret ret = ULIB_OK;
    uostream_with (stream) ret = writef_list(stream, &written_bytes, format, args);
    if (written) *written = written_bytes;
    return ret;
}

ulib_ret uostream_write_cstring(UOStream *stream, char const *buf, size_t *written) {
    return uostream_write_all(stream, buf, strlen(buf), written);
}

ulib_ret uostream_write_string(UOStream *stream, UString const *string, size_t *written) {
    return uostream_write_all(stream, ustring_data(*string), ustring_length(*string), written);
}

ulib_ret uostream_write_time(UOStream *stream, UTime const *time, size_t *written) {
    return uostream_writef(stream, written, UTIME_FMT, utime_fmt_args(*time));
}

ulib_ret uostream_write_date(UOStream *stream, UTime const *time, size_t *written) {
    return uostream_writef(stream, written, UTIME_DATE_FMT, utime_date_fmt_args(*time));
}

ulib_ret uostream_write_time_of_day(UOStream *stream, UTime const *time, size_t *written) {
    return uostream_writef(stream, written, UTIME_TIME_FMT, utime_time_fmt_args(*time));
}

ulib_ret uostream_write_time_span(UOStream *stream, utime_ns span, utime_unit unit,
                                  unsigned decimal_digits, size_t *written) {
    static char const *str[] = { "ns", "us", "ms", "s", "m", "h", "d" };
    unit = ulib_clamp(unit, UTIME_NS, UTIME_DAYS);
    double c_span = utime_span_to(span, unit);
    return uostream_writef(stream, written, "%.*f %s", decimal_digits, c_span, str[unit]);
}

static ulib_ret write_metric_uint(UOStream *stream, char const *sep, char const *name,
                                  unsigned long long value, char const *unit, size_t *tot) {
    size_t written = 0;
    ulib_ret ret = uostream_writef(stream, &written, "%s%s %llu%s", sep, name, value, unit);
    *tot += written;
    return ret;
}

static ulib_ret write_metric_double(UOStream *stream, char const *sep, char const *name,
                                    double value, char const *unit, size_t *tot) {
    size_t written = 0;
    ulib_ret ret = uostream_writef(stream, &written, "%s%s %.2f%s", sep, name, value, unit);
    *tot += written;
    return ret;
}

static ulib_ret write_metrics(UOStream *stream, UMetrics const *metrics, size_t *tot_out) {
    umetrics_flags const available = metrics->available;
    char const *sep = "";
    size_t tot = 0;
    ulib_ret ret = ULIB_OK;

    if (available & UMETRICS_CPU_USER) {
        double const ms = utime_span_to(metrics->cpu_user, UTIME_MS);
        ret = write_metric_double(stream, sep, "user", ms, " ms", &tot);
        sep = ", ";
    }
    if (available & UMETRICS_CPU_SYSTEM) {
        double const ms = utime_span_to(metrics->cpu_system, UTIME_MS);
        ret = write_metric_double(stream, sep, "sys", ms, " ms", &tot);
        sep = ", ";
    }
    if (available & UMETRICS_MEM_PEAK) {
        double const kb = (double)metrics->mem_peak / 1024.0;
        ret = write_metric_double(stream, sep, "mem peak", kb, " KB", &tot);
        sep = ", ";
    }
    if (available & UMETRICS_CTX_TOTAL) {
        ret = write_metric_uint(stream, sep, "tot ctx", metrics->ctx_total, "", &tot);
        sep = ", ";
    }
    if (available & UMETRICS_CTX_INVOLUNTARY) {
        ret = write_metric_uint(stream, sep, "invol ctx", metrics->ctx_involuntary, "", &tot);
    }

    *tot_out = tot;
    return ret;
}

ulib_ret uostream_write_metrics(UOStream *stream, UMetrics const *metrics, size_t *written) {
    size_t tot = 0;
    ulib_ret ret = ULIB_OK;
    uostream_with (stream) ret = write_metrics(stream, metrics, &tot);
    if (written) *written = tot;
    return ret;
}

ulib_ret uostream_write_version(UOStream *stream, UVersion const *version, size_t *written) {
    return uostream_writef(stream, written, "%u.%u.%u", version->major, version->minor,
                           version->patch);
}

ulib_ret uostream_to_path(UOStream *stream, char const *path) {
    FILE *out_file = fopen(path, "wb");
    ulib_ret state = uostream_to_file(stream, out_file);
    if (!state) stream->free = ustream_file_close;
    return state;
}

ulib_ret uostream_to_file(UOStream *stream, FILE *file) {
    *stream = (UOStream){ .state = file ? ULIB_OK : ULIB_ERR_IO };

    if (ulib_is_ok(stream->state)) {
        stream->ctx = file;
        stream->write = ustream_file_write;
        stream->writef = ustream_file_writef;
        stream->flush = ustream_file_flush;
        stream->reset = ustream_file_reset;
    }

    return stream->state;
}

ulib_ret uostream_to_buf(UOStream *stream, void *buf, size_t size) {
    UStreamBuf *raw_buf = ulib_alloc(raw_buf);
    *stream = (UOStream){ .state = raw_buf ? ULIB_OK : ULIB_ERR_MEM };

    if (ulib_is_ok(stream->state)) {
        raw_buf->orig = raw_buf->cur = buf;
        raw_buf->size = size;
        stream->ctx = raw_buf;
        stream->write = ustream_buf_write;
        stream->writef = ustream_buf_writef;
        stream->reset = ustream_buf_reset;
        stream->free = ustream_buf_free;
    }

    return stream->state;
}

ulib_ret uostream_to_strbuf(UOStream *stream, UStrBuf *buf) {
    *stream = (UOStream){ .state = ULIB_OK };

    if (!buf) {
        buf = ulib_alloc(buf);
        if (ulib_likely(buf)) {
            *buf = ustrbuf();
            stream->free = ustream_strbuf_free;
        } else {
            stream->state = ULIB_ERR_MEM;
        }
    }

    if (ulib_is_ok(stream->state)) {
        stream->ctx = buf;
        stream->write = ustream_strbuf_write;
        stream->writef = ustream_strbuf_writef;
        stream->reset = ustream_strbuf_reset;
    }

    return stream->state;
}

ulib_ret uostream_to_multi(UOStream *stream) {
    UVec(ulib_ptr) *vec = ulib_alloc(vec);

    if (ulib_likely(vec)) {
        *vec = uvec(ulib_ptr);
        *stream = (UOStream){
            .state = ULIB_OK,
            .ctx = vec,
            .write = ustream_multi_write,
            .writef = ustream_multi_writef,
            .flush = ustream_multi_flush,
            .reset = ustream_multi_reset,
            .free = ustream_multi_free,
        };
    } else {
        *stream = (UOStream){ .state = ULIB_ERR_MEM };
    }

    return stream->state;
}

ulib_ret uostream_add_substream(UOStream *stream, UOStream const *other) {
    return stream->state = uvec_push(ulib_ptr, stream->ctx, (void *)other);
}

bool uostream_is_buf(UOStream const *stream) {
    return stream->write == uostream_buffered_write;
}

size_t uostream_buf_size(UOStream const *stream) {
    return uostream_is_buf(stream) ? ((UOStreamBuffered *)stream->ctx)->size : 0;
}

ulib_ret uostream_buf(UOStream *stream, size_t buf_size) {
    if (uostream_is_buf(stream)) return uostream_buf_size(stream) == buf_size ? ULIB_OK : ULIB_ERR;
    UOStreamBuffered *bs = uostream_buffered_alloc(stream, buf_size);
    if (ulib_unlikely(!bs)) return ULIB_ERR_MEM;
    stream->ctx = bs;
    stream->write = uostream_buffered_write;
    stream->writef = uostream_buffered_writef;
    stream->flush = uostream_buffered_flush;
    stream->reset = uostream_buffered_reset;
    stream->free = uostream_buffered_free;
    return ULIB_OK;
}

ulib_ret uostream_unbuf(UOStream *stream) {
    if (!uostream_is_buf(stream)) return ULIB_OK;
    UOStreamBuffered *bs = stream->ctx;
    *stream = bs->raw_stream;
    ulib_free(bs);
    return ULIB_OK;
}

ulib_ret p_ustream_init(void) {
    URLock *const locks[] = { &stdin_lock, &stdout_lock, &stderr_lock, &null_lock };

    for (unsigned i = 0; i < ulib_array_count(locks); ++i) {
        ulib_ret const ret = ulock(locks[i]);
        if (ulib_is_err(ret)) {
            while (i--) ulock_deinit(locks[i]);
            return ret;
        }
    }

    stdin_stream = (UIStream){
        .ctx = stdin,
        .read = ustream_file_read,
        .reset = ustream_file_reset,
        .lock = &stdin_lock,
    };
    stdout_stream = (UOStream){
        .ctx = stdout,
        .write = ustream_file_write,
        .writef = ustream_file_writef,
        .flush = ustream_file_flush,
        .reset = ustream_file_reset,
        .lock = &stdout_lock,
    };
    stderr_stream = (UOStream){
        .ctx = stderr,
        .write = ustream_file_write,
        .writef = ustream_file_writef,
        .flush = ustream_file_flush,
        .reset = ustream_file_reset,
        .lock = &stderr_lock,
    };
    null_stream = (UOStream){
        .write = ustream_null_write,
        .writef = ustream_null_writef,
        .lock = &null_lock,
    };
    return ULIB_OK;
}

void p_ustream_deinit(void) {
    URLock *const locks[] = { &stdin_lock, &stdout_lock, &stderr_lock, &null_lock };
    for (unsigned i = 0; i < ulib_array_count(locks); ++i) ulock_deinit(locks[i]);
}
