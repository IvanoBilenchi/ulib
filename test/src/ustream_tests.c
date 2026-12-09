/**
 * @author Ivano Bilenchi
 *
 * @copyright Copyright (c) 2021-2026 Ivano Bilenchi <https://ivanobilenchi.com>
 * @copyright SPDX-License-Identifier: ISC
 */

#include "ustream_tests.h"
#include "ulib.h"
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define STREAM_HAS_FILESYSTEM (!ULIB_OS_IS_ZEPHYR)

enum {
    STREAM_THREAD_COUNT = 8,
    STREAM_WRITE_COUNT = 500,
    TEST_DATA_SIZE = 1024,
    VARINT_BITS = sizeof(ulib_varint) * CHAR_BIT,
    VARINT_MAX_BYTES = (VARINT_BITS + 6) / 7,
    VARINT_LAST_BYTE_BITS = VARINT_BITS - (7 * (VARINT_MAX_BYTES - 1)),
};

static char test_data[TEST_DATA_SIZE + 1] = { 0 };

#if STREAM_HAS_FILESYSTEM

static char const input_path[] = "ustream_test_data.txt";
static char const output_path[] = "ustream_output.txt";

static void storage_setup(void) {
    FILE *file = fopen(input_path, "wb");
    if (!file) return;
    fwrite(test_data, 1, TEST_DATA_SIZE, file);
    fclose(file);
}

static void storage_teardown(void) {
    remove(input_path);
    remove(output_path);
}

static ulib_ret input_open(UIStream *stream) {
    return uistream_from_path(stream, input_path);
}

static ulib_ret output_open(UOStream *stream) {
    return uostream_to_path(stream, output_path);
}

static ulib_ret output_read(UIStream *stream) {
    return uistream_from_path(stream, output_path);
}

#else

static UStrBuf output;

static void storage_setup(void) {
    output = ustrbuf();
}

static void storage_teardown(void) {
    ustrbuf_deinit(&output);
}

static ulib_ret input_open(UIStream *stream) {
    return uistream_from_buf(stream, test_data, TEST_DATA_SIZE);
}

static ulib_ret output_open(UOStream *stream) {
    uvec_clear(char, &output);
    return uostream_to_strbuf(stream, &output);
}

static ulib_ret output_read(UIStream *stream) {
    return uistream_from_strbuf(stream, &output);
}

#endif // STREAM_HAS_FILESYSTEM

static void generate_test_data_buf(void) {
    for (size_t i = 0; i < TEST_DATA_SIZE; ++i) {
        test_data[i] = (char)('0' + (i % 10));
    }
}

static bool istream_check_test_data(UIStream *stream) {
    char buf[32];
    size_t cumulative_read = 0;

    for (size_t count = 1; true; count = (size_t)urand_range(1, sizeof(buf) - 1)) {
        size_t read;
        ulib_ret ret = uistream_read_all(stream, buf, count, &read);
        if (ulib_is_err(ret) || memcmp(buf, test_data + cumulative_read, read) != 0) return false;
        cumulative_read += read;
        if (read < count) break;
    }

    return cumulative_read == TEST_DATA_SIZE;
}

static void istream_test(UIStream *stream) {
    utest_assert(istream_check_test_data(stream));
    utest_assert_ok(uistream_reset(stream));
    utest_assert(istream_check_test_data(stream));
    utest_assert_ok(uistream_deinit(stream));
}

static void output_check(void) {
    UIStream stream;
    utest_assert_ok(output_read(&stream));
    istream_test(&stream);
}

void ustream_init_test(void) {
    generate_test_data_buf();
    storage_setup();
}

void uistream_path_test(void) {
    UIStream stream;
    utest_assert_ok(input_open(&stream));
    istream_test(&stream);
}

void uistream_buf_test(void) {
    UIStream stream;
    utest_assert_ok(uistream_from_buf(&stream, test_data, TEST_DATA_SIZE));
    istream_test(&stream);
}

void uistream_buffered_test(void) {
    UIStream stream;

    utest_assert_ok(uistream_from_buf(&stream, test_data, TEST_DATA_SIZE));
    utest_assert_ok(uistream_buf(&stream, 4));
    istream_test(&stream);

    char buf[TEST_DATA_SIZE];
    utest_assert_ok(uistream_from_buf(&stream, test_data, TEST_DATA_SIZE));
    utest_assert_ok(uistream_buf(&stream, 4));

    for (size_t i = 0; i < TEST_DATA_SIZE;) {
        size_t to_read = (size_t)urand_range(1, 7);
        to_read = ulib_min(to_read, (size_t)(TEST_DATA_SIZE - i));

        size_t read;
        utest_assert_ok(uistream_read(&stream, buf + i, to_read, &read));
        utest_assert_uint(read, ==, to_read);
        i += read;
    }

    utest_assert_buf(buf, ==, test_data, TEST_DATA_SIZE);
    utest_assert_ok(uistream_deinit(&stream));
}

void uostream_null_test(void) {
    size_t written;

    UOStream *stream = uostream_null;
    utest_assert_ok(uostream_write(stream, test_data, TEST_DATA_SIZE, &written));
    utest_assert_uint(written, ==, TEST_DATA_SIZE);

    char const fmt_str[] = "12345";
    utest_assert_ok(uostream_writef(stream, &written, fmt_str));
    utest_assert_uint(written, ==, sizeof(fmt_str) - 1);
    utest_assert_ok(uostream_flush(stream));
}

void uostream_path_test(void) {
    UOStream stream;
    utest_assert_ok(output_open(&stream));

    size_t written;
    utest_assert_ok(uostream_write(&stream, test_data, TEST_DATA_SIZE, &written));
    utest_assert_uint(written, ==, TEST_DATA_SIZE);
    utest_assert_ok(uostream_flush(&stream));
    utest_assert_ok(uostream_deinit(&stream));
    output_check();

    utest_assert_ok(output_open(&stream));
    utest_assert_ok(uostream_writef(&stream, &written, "%s", test_data));
    utest_assert_uint(written, ==, TEST_DATA_SIZE);
    utest_assert_ok(uostream_deinit(&stream));
    output_check();
}

void uostream_buf_test(void) {
    char buf[TEST_DATA_SIZE * 2];
    size_t buf_size = sizeof(buf);

    UOStream stream;
    utest_assert_ok(uostream_to_buf(&stream, buf, buf_size));

    size_t written;
    utest_assert_ok(uostream_writef(&stream, &written, "%s", test_data));
    utest_assert_uint(written, ==, TEST_DATA_SIZE);
    utest_assert_uint(stream.written_bytes, ==, TEST_DATA_SIZE);
    utest_assert_buf(buf, ==, test_data, TEST_DATA_SIZE);

    utest_assert_ok(uostream_write_literal(&stream, test_data, &written));
    utest_assert_uint(written, ==, TEST_DATA_SIZE);
    utest_assert_buf(buf + TEST_DATA_SIZE, ==, test_data, TEST_DATA_SIZE);

    utest_assert_ok(uostream_reset(&stream));
    utest_assert_ok(uostream_write_cstring(&stream, test_data, &written));
    utest_assert_uint(written, ==, TEST_DATA_SIZE);
    utest_assert_buf(buf, ==, test_data, TEST_DATA_SIZE);

    utest_assert_ok(uostream_deinit(&stream));
    utest_assert_ok(uostream_to_buf(&stream, buf, TEST_DATA_SIZE / 2));

    utest_assert_ret(uostream_write(&stream, test_data, TEST_DATA_SIZE, &written), ULIB_ERR_BOUNDS);
    utest_assert_uint(written, ==, TEST_DATA_SIZE / 2);

    utest_assert_ok(uostream_deinit(&stream));
}

void uostream_multi_test(void) {
    char buf_a[TEST_DATA_SIZE];
    char buf_b[TEST_DATA_SIZE];
    size_t const buf_size = sizeof(buf_a);

    UOStream stream_a;
    utest_assert_ok(uostream_to_buf(&stream_a, buf_a, buf_size));
    UOStream stream_b;
    utest_assert_ok(uostream_to_buf(&stream_b, buf_b, buf_size));
    UOStream stream;
    utest_assert_ok(uostream_to_multi(&stream));
    utest_assert_ok(uostream_add_substream(&stream, &stream_a));
    utest_assert_ok(uostream_add_substream(&stream, &stream_b));

    size_t size;
    utest_assert_ok(uostream_write_literal(&stream, test_data, &size));
    utest_assert_uint(size, ==, TEST_DATA_SIZE);
    utest_assert_ok(uostream_deinit(&stream));
    utest_assert_buf(buf_a, ==, test_data, TEST_DATA_SIZE);
    utest_assert_buf(buf_b, ==, test_data, TEST_DATA_SIZE);
}

void uostream_buffered_test(void) {
    char buf[TEST_DATA_SIZE];
    UOStream stream;
    utest_assert_ok(uostream_to_buf(&stream, buf, sizeof(buf)));
    utest_assert_ok(uostream_buf(&stream, 4));

    for (size_t i = 0; i < TEST_DATA_SIZE;) {
        size_t to_write = (size_t)urand_range(1, 7);
        to_write = ulib_min(to_write, TEST_DATA_SIZE - i);

        size_t written;
        utest_assert_ok(uostream_write(&stream, test_data + i, to_write, &written));
        utest_assert_uint(written, ==, to_write);
        i += written;
    }

    utest_assert_ok(uostream_flush(&stream));
    utest_assert_buf(buf, ==, test_data, TEST_DATA_SIZE);

    utest_assert_ok(uostream_reset(&stream));
    utest_assert_ok(uostream_writef(&stream, NULL, "%d", 42));
    utest_assert_ok(uostream_flush(&stream));
    utest_assert_buf(buf, ==, "42", 2);

    // Fits, then needs a flush first, then is larger than the whole buffer.
    utest_assert_ok(uostream_reset(&stream));
    size_t written;
    utest_assert_ok(uostream_writef(&stream, &written, "%s", "ab"));
    utest_assert_uint(written, ==, 2);
    utest_assert_ok(uostream_writef(&stream, &written, "%d", 12));
    utest_assert_uint(written, ==, 2);
    utest_assert_ok(uostream_writef(&stream, &written, "%s", "hello"));
    utest_assert_uint(written, ==, 5);
    utest_assert_ok(uostream_flush(&stream));
    utest_assert_buf(buf, ==, "ab12hello", 9);
    utest_assert_ok(uostream_deinit(&stream));
}

static ulib_ret partial_read(void *ctx, void *buf, ulib_unused size_t count, size_t *read) {
    return uistream_read((UIStream *)ctx, buf, 1, read);
}

static ulib_ret
partial_write(void *ctx, void const *buf, ulib_unused size_t count, size_t *written) {
    return uostream_write((UOStream *)ctx, buf, 1, written);
}

static ulib_ret stalled_write(ulib_unused void *ctx, ulib_unused void const *buf,
                              ulib_unused size_t count, size_t *written) {
    *written = 0;
    return ULIB_OK;
}

void ustream_partial_test(void) {
    UIStream raw_in;
    utest_assert_ok(uistream_from_buf(&raw_in, test_data, TEST_DATA_SIZE));
    UIStream in = ulib_zero_init;
    in.ctx = &raw_in;
    in.read = partial_read;
    utest_assert(istream_check_test_data(&in));
    utest_assert_ok(uistream_deinit(&raw_in));

    char buf[TEST_DATA_SIZE];
    UOStream raw_out;
    utest_assert_ok(uostream_to_buf(&raw_out, buf, sizeof(buf)));
    UOStream out = ulib_zero_init;
    out.ctx = &raw_out;
    out.write = partial_write;
    size_t written;
    utest_assert_ok(uostream_write_all(&out, test_data, TEST_DATA_SIZE, &written));
    utest_assert_uint(written, ==, TEST_DATA_SIZE);
    utest_assert_buf(buf, ==, test_data, TEST_DATA_SIZE);
    utest_assert_ok(uostream_deinit(&raw_out));

    UOStream stalled = ulib_zero_init;
    stalled.write = stalled_write;
    utest_assert_ok(uostream_write_all(&stalled, test_data, TEST_DATA_SIZE, &written));
    utest_assert_uint(written, ==, 0);
}

static void metrics_to_buf(UMetrics const *metrics, char *buf, size_t size, size_t *written) {
    UOStream stream;
    memset(buf, 0, size);
    utest_assert_ok(uostream_to_buf(&stream, buf, size - 1));
    utest_assert_ok(uostream_write_metrics(&stream, metrics, written));
    utest_assert_ok(uostream_deinit(&stream));
}

void uostream_metrics_test(void) {
    char buf[256];
    size_t written = 0;
    UMetrics metrics = ulib_zero_init;

    metrics.cpu_user = utime_span(15, UTIME_MS);
    metrics.cpu_system = utime_span(10, UTIME_MS);
    metrics.mem_peak = 4096;
    metrics.ctx_total = 9;
    metrics.ctx_involuntary = 5;

    metrics_to_buf(&metrics, buf, sizeof(buf), &written);
    utest_assert_uint(written, ==, 0);
    utest_assert_cstring(buf, ==, "");

    metrics.available = UMETRICS_CPU_USER | UMETRICS_CTX_INVOLUNTARY;
    metrics_to_buf(&metrics, buf, sizeof(buf), &written);
    utest_assert_cstring(buf, ==, "user 15.00 ms, invol ctx 5");
    utest_assert_uint(written, ==, strlen(buf));

    metrics.available = UMETRICS_MEM_PEAK;
    metrics_to_buf(&metrics, buf, sizeof(buf), &written);
    utest_assert_cstring(buf, ==, "mem peak 4.00 KB");

    metrics.available = UMETRICS_ALL;
    metrics_to_buf(&metrics, buf, sizeof(buf), &written);
    utest_assert_cstring(buf, ==,
                         "user 15.00 ms, sys 10.00 ms, mem peak 4.00 KB, tot ctx 9, invol ctx 5");
    utest_assert_uint(written, ==, strlen(buf));
}

void ustream_varint_test(void) {
    ulib_varint const boundary = (ulib_varint)-1;
    ulib_varint const max_value = ulib_min(boundary, 1000000);
    ulib_varint const increment = 999;
    ulib_varint value = 0;
    ulib_byte buffer[VARINT_MAX_BYTES] = ulib_zero_init;
    size_t written = 0;
    size_t read = 0;

    UIStream istream;
    uistream_from_buf(&istream, buffer, sizeof(buffer));
    UOStream ostream;
    uostream_to_buf(&ostream, buffer, sizeof(buffer));

    for (ulib_varint i = 0; i < max_value; i += increment) {
        utest_assert_ok(uostream_write_varint(&ostream, i, &written));
        utest_assert_ok(uistream_read_varint(&istream, &value, &read));
        utest_assert_uint(value, ==, i);
        utest_assert_uint(written, ==, read);
        uistream_reset(&istream);
        uostream_reset(&ostream);
    }

    utest_assert_ok(uostream_write_varint(&ostream, boundary, &written));
    utest_assert_ok(uistream_read_varint(&istream, &value, &read));
    utest_assert_uint(value, ==, boundary);
    utest_assert_uint(written, ==, read);

    // Bit 0 plus the first bit past the type's width: truncation would read back as 1.
    memset(buffer, 0x80, sizeof(buffer));
    buffer[0] = 0x81;
    buffer[VARINT_MAX_BYTES - 1] = (ulib_byte)(1U << (unsigned)VARINT_LAST_BYTE_BITS);
    uistream_reset(&istream);
    utest_assert_ret(uistream_read_varint(&istream, &value, &read), ULIB_ERR_BOUNDS);
    utest_assert_uint(read, ==, VARINT_MAX_BYTES);

    memset(buffer, 0x80, sizeof(buffer));
    uistream_reset(&istream);
    utest_assert_ret(uistream_read_varint(&istream, &value, &read), ULIB_ERR);
    utest_assert_uint(read, ==, VARINT_MAX_BYTES);

    uistream_deinit(&istream);
    uostream_deinit(&ostream);
}

void ustream_svarint_test(void) {
    ulib_svarint const boundary = ((ulib_varint)-1) >> 1U;
    ulib_svarint const max_value = ulib_min(boundary, 500000);
    ulib_svarint const increment = 999;
    ulib_svarint value = 0;
    ulib_byte buffer[VARINT_MAX_BYTES] = ulib_zero_init;
    size_t written = 0;
    size_t read = 0;

    UIStream istream;
    uistream_from_buf(&istream, buffer, sizeof(buffer));
    UOStream ostream;
    uostream_to_buf(&ostream, buffer, sizeof(buffer));

    for (ulib_svarint i = -max_value; i < max_value; i += increment) {
        utest_assert_ok(uostream_write_svarint(&ostream, i, &written));
        utest_assert_ok(uistream_read_svarint(&istream, &value, &read));
        utest_assert_int(value, ==, i);
        utest_assert_uint(written, ==, read);
        uistream_reset(&istream);
        uostream_reset(&ostream);
    }

    utest_assert_ok(uostream_write_svarint(&ostream, boundary, &written));
    utest_assert_ok(uistream_read_svarint(&istream, &value, &read));
    utest_assert_int(value, ==, boundary);
    utest_assert_uint(written, ==, read);

    uistream_reset(&istream);
    utest_assert_ok(uistream_read_svarint(&istream, NULL, &read));
    utest_assert_uint(written, ==, read);

    uistream_deinit(&istream);
    uostream_deinit(&ostream);
}

void ustream_teardown_test(void) {
    storage_teardown();
}

static void ustream_shared_worker(void *arg) {
    UOStream *stream = (UOStream *)arg;
    for (unsigned i = 0; i < STREAM_WRITE_COUNT; ++i) {
        uostream_write_literal(stream, "x", NULL);
    }
}

void ustream_shared_test(void) {
    UOStream *stream = uostream_null;
    utest_assert_enum(uostream_reset(stream), ==, ULIB_OK);

    UThread threads[STREAM_THREAD_COUNT];
    for (unsigned i = 0; i < STREAM_THREAD_COUNT; ++i) {
        utest_assert_enum(uthread(&threads[i], ustream_shared_worker, stream), ==, ULIB_OK);
        utest_assert_enum(uthread_start(&threads[i]), ==, ULIB_OK);
    }

    for (unsigned i = 0; i < STREAM_THREAD_COUNT; ++i) {
        utest_assert_enum(uthread_join(&threads[i]), ==, ULIB_OK);
    }

    utest_assert_uint(stream->written_bytes, ==, STREAM_THREAD_COUNT * STREAM_WRITE_COUNT);
    utest_assert_enum(uostream_reset(stream), ==, ULIB_OK);
}
