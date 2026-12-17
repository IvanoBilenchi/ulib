/*
 * The smallest complete uLib program: initialization, error handling and logging.
 *
 * @author Ivano Bilenchi
 *
 * @copyright Copyright (c) 2026 Ivano Bilenchi <https://ivanobilenchi.com>
 * @copyright SPDX-License-Identifier: ISC
 */

#include "ulib.h"
#include <stdlib.h>

static void parse(char const *text) {
    // Functions that can fail return a ulib_ret code.
    // Negative codes are errors, which ulib_is_err detects.
    ulib_int value;
    ulib_ret const ret = ustring_to_int(ustring_wrap_cstring(text), &value, 10);

    if (ulib_is_err(ret)) {
        UString const reason = ulib_ret_to_string(ret);
        ulog_warn("Cannot parse \"%s\": %s", text, ustring_data(reason));
        return;
    }

    // The format of uLib's numeric types depends on the build
    // configuration, so use the provided format macros to print them.
    ulog_info("Parsed \"%s\" as %" ULIB_INT_FMT, text, value);
}

int main(void) {
    // uLib must be initialized before calling any other
    // function. Initialization can fail, e.g. due to low memory.
    if (ulib_is_err(ulib_init())) return EXIT_FAILURE;

    // Messages below the level of the logger are discarded.
    UVersion const version = ulib_get_version();
    ulog_info("uLib %u.%u.%u initialized", version.major, version.minor,
              version.patch);
    ulog_debug("This message is not shown at the default log level");

    // Loggers start at the level set at build time via
    // ULIB_LOG_LEVEL, and their level can be changed at any time.
    // ulog_main is the logger used by ulog_info and friends.
    ulog_main->level = ULOG_DEBUG;
    ulog_debug("This message is shown after lowering the log level");

    parse("42");
    parse("forty-two");
    parse("99999999999999999999");

    ulib_deinit();
    return EXIT_SUCCESS;
}
