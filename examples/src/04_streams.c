/*
 * Working with streams (UOStream, UIStream): writing the
 * same data to different destinations, and reading it back.
 *
 * @author Ivano Bilenchi
 *
 * @copyright Copyright (c) 2026 Ivano Bilenchi <https://ivanobilenchi.com>
 * @copyright SPDX-License-Identifier: ISC
 */

#include "ulib.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

#define REPORT_PATH "ulib_example_report.txt"

typedef struct Item {
    char const *name;
    unsigned quantity;
} Item;

// Output streams abstract the destination away, so this function can write to
// the console, to memory, to a file, or anywhere else a stream can be backed by.
static ulib_ret write_report(UOStream *out) {
    static Item const items[] = {
        { "apples", 12 }, { "bananas", 7 }, { "cherries", 150 }
    };

    uostream_write_literal(out, "Item       Quantity\n", NULL);
    for (size_t i = 0; i < ulib_array_count(items); ++i) {
        uostream_writef(out, NULL, "%-10s %8u\n", items[i].name, items[i].quantity);
    }

    // Streams remember their first error, and skip all writes after
    // it, so it is enough to check for errors once, at the end.
    return out->state;
}

static ulib_ret write_to_buffer(UStrBuf *buf) {
    UOStream stream;
    ulib_ret ret = uostream_to_strbuf(&stream, buf);
    if (ulib_is_err(ret)) return ret;
    ret = write_report(&stream);
    uostream_deinit(&stream);
    return ret;
}

static ulib_ret write_to_file(void) {
    UOStream stream;
    ulib_ret ret = uostream_to_path(&stream, REPORT_PATH);
    if (ulib_is_err(ret)) return ret;
    ret = write_report(&stream);

    // Deinitializing a file stream flushes and closes the file, which can also fail.
    ulib_ret const close_ret = uostream_deinit(&stream);
    return ulib_is_err(ret) ? ret : close_ret;
}

static ulib_ret read_file(UStrBuf *buf) {
    UIStream stream;
    ulib_ret ret = uistream_from_path(&stream, REPORT_PATH);
    if (ulib_is_err(ret)) return ret;

    char chunk[16];
    size_t read;

    // Reads may return fewer bytes than requested, and the end of the
    // stream is reached when a read succeeds without returning any.
    for (;;) {
        ret = uistream_read(&stream, chunk, sizeof(chunk), &read);
        if (ulib_is_err(ret) || !read) break;
        ret = ustrbuf_append_buf(buf, chunk, read);
        if (ulib_is_err(ret)) break;
    }

    uistream_deinit(&stream);
    return ret;
}

static ulib_ret run(void) {
    // uLib provides streams for the standard output and error. They are buffered,
    // so flush them to make sure the output appears before subsequent log messages.
    ulib_ret ret = write_report(uostream_stdout);
    if (ulib_is_ok(ret)) ret = uostream_flush(uostream_stdout);

    UStrBuf memory = ustrbuf();
    UStrBuf file = ustrbuf();
    if (ulib_is_ok(ret)) ret = write_to_buffer(&memory);
    if (ulib_is_ok(ret)) ret = write_to_file();
    if (ulib_is_ok(ret)) ret = read_file(&file);

    if (ulib_is_ok(ret)) {
        // String buffers are vectors of characters, so the vector API works on them.
        bool const match = uvec_equals(char, &memory, &file);
        ulog_info("Wrote %" ULIB_UINT_FMT " bytes, file and memory contents %s",
                  ustrbuf_length(&memory), match ? "match" : "differ");
    }

    ustrbuf_deinit(&memory);
    ustrbuf_deinit(&file);
    remove(REPORT_PATH);
    return ret;
}

int main(void) {
    if (ulib_is_err(ulib_init())) return EXIT_FAILURE;
    ulib_ret const ret = run();
    if (ulib_is_err(ret)) {
        UString const reason = ulib_ret_to_string(ret);
        ulog_error("%s", ustring_data(reason));
    }
    ulib_deinit();
    return ulib_is_ok(ret) ? EXIT_SUCCESS : EXIT_FAILURE;
}
