/**
 * Low-level string manipulation.
 *
 * @author Ivano Bilenchi
 *
 * @copyright Copyright (c) 2023 Ivano Bilenchi <https://ivanobilenchi.com>
 * @copyright SPDX-License-Identifier: ISC
 *
 * @file
 */

#ifndef USTRING_RAW_H
#define USTRING_RAW_H

#include "uattrs.h"
#include "ulib_ret_t.h"
#include "unumber.h"
#include "uutils.h"
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

ULIB_BEGIN_DECLS

/**
 * @defgroup ulib_str Raw C string API
 * @{
 */

/**
 * Checks if the specified character is an uppercase letter.
 *
 * @param c Character.
 * @return True if the character is an uppercase letter, false otherwise.
 */
ULIB_CONST
ULIB_INLINE
bool ulib_char_is_upper(char c) {
    return (ulib_byte)(c - 'A') < 26U;
}

/**
 * Checks if the specified character is a lowercase letter.
 *
 * @param c Character.
 * @return True if the character is a lowercase letter, false otherwise.
 */
ULIB_CONST
ULIB_INLINE
bool ulib_char_is_lower(char c) {
    return (ulib_byte)(c - 'a') < 26U;
}

/**
 * Converts the given character to uppercase.
 *
 * @param c Character to convert.
 * @return Uppercase character.
 */
ULIB_CONST
ULIB_INLINE
char ulib_char_to_upper(char c) {
    return (char)(ulib_char_is_lower(c) ? c ^ 0x20 : c);
}

/**
 * Converts the given character to lowercase.
 *
 * @param c Character to convert.
 * @return Lowercase character.
 */
ULIB_CONST
ULIB_INLINE
char ulib_char_to_lower(char c) {
    return (char)(ulib_char_is_upper(c) ? c ^ 0x20 : c);
}

/**
 * Checks whether two strings are equal.
 *
 * @param lhs First string.
 * @param rhs Second string.
 * @return True if the two strings are equal, false otherwise.
 */
ULIB_PURE
ULIB_INLINE
bool ulib_str_equals(char const *lhs, char const *rhs) {
    return strcmp(lhs, rhs) == 0;
}

/**
 * Duplicates the specified string.
 *
 * @param string String to duplicate.
 * @param length Length of the string to duplicate.
 * @return Duplicated string.
 *
 * @destructor{ulib_free}
 */
ULIB_API
char *ulib_str_dup(char const *string, size_t length);

/**
 * Returns the length of the specified formatted string.
 *
 * @param format Format string.
 * @param ... Format arguments.
 * @return Length of the formatted string.
 */
ULIB_API
ULIB_PURE
ULIB_PRINTF(1, 2)
size_t ulib_str_flength(char const *format, ...);

/**
 * Returns the length of the specified formatted string.
 *
 * @param format Format string.
 * @param args Format arguments.
 * @return Length of the formatted string.
 */
ULIB_API
ULIB_PURE
ULIB_PRINTF(1, 0)
size_t ulib_str_flength_list(char const *format, va_list args);

/**
 * Checks if the string does not contain lowercase characters.
 *
 * @param string String.
 * @param length String length.
 * @return True if the string does not contain lowercase characters, false otherwise.
 */
ULIB_PURE
ULIB_INLINE
bool ulib_str_is_upper(char const *string, size_t length) {
    while (length--) {
        if (ulib_char_is_lower(string[length])) return false;
    }
    return true;
}

/**
 * Checks if the string does not contain uppercase characters.
 *
 * @param string String.
 * @param length String length.
 * @return True if the string does not contain uppercase characters, false otherwise.
 */
ULIB_PURE
ULIB_INLINE
bool ulib_str_is_lower(char const *string, size_t length) {
    while (length--) {
        if (ulib_char_is_upper(string[length])) return false;
    }
    return true;
}

/**
 * Converts the given string to uppercase.
 *
 * @param dst Destination string.
 * @param src Source string.
 * @param length Length of the source string.
 *
 * @note `dst` and `src` can be equal.
 */
ULIB_INLINE
void ulib_str_to_upper(char *dst, char const *src, size_t length) {
    while (length--) dst[length] = ulib_char_to_upper(src[length]);
}

/**
 * Converts the given string to lowercase.
 *
 * @param dst Destination string.
 * @param src Source string.
 * @param length Length of the source string
 *
 * @note `dst` and `src` can be equal.
 */
ULIB_INLINE
void ulib_str_to_lower(char *dst, char const *src, size_t length) {
    while (length--) dst[length] = ulib_char_to_lower(src[length]);
}

/**
 * Reverses the given string in place.
 *
 * @param string String to reverse.
 * @param length Length of the string.
 */
ULIB_INLINE
void ulib_str_reverse(char *string, size_t length) {
    if (length < 2) return;
    for (size_t i = 0; i < --length; ++i) {
        ulib_swap(char, string[i], string[length]);
    }
}

/**
 * Converts the given string into an integer.
 *
 * @param src Source string.
 * @param[out] out Converted value.
 * @param base Numeric base.
 * @param[out] end Pointer to the first character after the number.
 * @return Return code, @val{ULIB_ERR} if the string does not start with a number,
 *         @val{ULIB_ERR_BOUNDS} if the value does not fit its type.
 *
 * @note Accepts the same syntax as @cfunc{strtoll}.
 */
ULIB_API
ulib_ret ulib_str_to_int(char const *src, ulib_int *out, unsigned base, char const **end);

/**
 * Converts the given string into an unsigned integer.
 *
 * @param src Source string.
 * @param[out] out Converted value.
 * @param base Numeric base.
 * @param[out] end Pointer to the first character after the number.
 * @return Return code, @val{ULIB_ERR} if the string does not start with a number,
 *         @val{ULIB_ERR_BOUNDS} if the value is negative or does not fit its type.
 *
 * @note Accepts the same syntax as @cfunc{strtoull}.
 */
ULIB_API
ulib_ret ulib_str_to_uint(char const *src, ulib_uint *out, unsigned base, char const **end);

/**
 * Converts the given string into a float.
 *
 * @param src Source string.
 * @param[out] out Converted value.
 * @param[out] end Pointer to the first character after the number.
 * @return Return code, @val{ULIB_ERR} if the string does not start with a number,
 *         @val{ULIB_ERR_BOUNDS} if the value overflows its type.
 *
 * @note Accepts the same syntax as @cfunc{strtod}. Underflow is not an error.
 */
ULIB_API
ulib_ret ulib_str_to_float(char const *src, ulib_float *out, char const **end);

/**
 * Finds the last occurrence of a character.
 *
 * @param haystack Memory area.
 * @param c Character to find.
 * @param h_len Length of the memory area.
 * @return Pointer to the first occurrence of the character, or NULL.
 */
ULIB_API
ULIB_PURE
void *ulib_mem_chr_last(void const *haystack, int c, size_t h_len);

/**
 * Finds the first occurrence of the specified substring.
 *
 * @param haystack Memory area.
 * @param h_len Length of the memory area.
 * @param needle Substring.
 * @param n_len Length of the substring.
 * @return Pointer to the first occurrence of the substring, or NULL.
 */
ULIB_API
ULIB_PURE
void *ulib_mem_mem(void const *haystack, size_t h_len, void const *needle, size_t n_len);

/**
 * Finds the last occurrence of the specified substring.
 *
 * @param haystack Memory area.
 * @param h_len Length of the memory area.
 * @param needle Substring.
 * @param n_len Length of the substring.
 * @return Pointer to the last occurrence of the substring, or NULL.
 */
ULIB_API
ULIB_PURE
void *ulib_mem_mem_last(void const *haystack, size_t h_len, void const *needle, size_t n_len);

/// @}

ULIB_END_DECLS

#endif // USTRING_RAW_H
