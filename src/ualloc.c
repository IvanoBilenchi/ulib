/**
 * @author Ivano Bilenchi
 *
 * @copyright Copyright (c) 2026 Ivano Bilenchi <https://ivanobilenchi.com>
 * @copyright SPDX-License-Identifier: ISC
 */

#include "ualloc.h"
#include "uplatform.h"
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

// The implementation is chosen here rather than in the header so that every translation unit
// agrees on it: allocating with one and freeing with another corrupts the heap.

static size_t align_min(size_t alignment) {
    return alignment < sizeof(void *) ? sizeof(void *) : alignment;
}

#if !defined(ULIB_MALLOC) && !defined(ULIB_FREE) && ULIB_OS_IS_WIN

#include <malloc.h>

void *ulib_aligned_alloc(size_t size, size_t alignment) {
    return _aligned_malloc(size, align_min(alignment));
}

void ulib_aligned_free(void *ptr) {
    _aligned_free(ptr);
}

#elif !defined(ULIB_MALLOC) && !defined(ULIB_FREE) && ULIB_OS_IS_POSIX && !defined(__STRICT_ANSI__)

void *ulib_aligned_alloc(size_t size, size_t alignment) {
    void *ptr;
    return posix_memalign(&ptr, align_min(alignment), size) ? NULL : ptr;
}

void ulib_aligned_free(void *ptr) {
    ulib_free(ptr);
}

#else

void *ulib_aligned_alloc(size_t size, size_t alignment) {
    alignment = align_min(alignment);
    void *const base = ulib_malloc(size + sizeof(void *) + alignment - 1);
    if (!base) return NULL;

    char *const start = (char *)base + sizeof(void *);
    size_t const misalign = (size_t)((uintptr_t)start & (uintptr_t)(alignment - 1));
    char *const aligned = misalign ? start + (alignment - misalign) : start;
    ((void **)aligned)[-1] = base;
    return aligned;
}

void ulib_aligned_free(void *ptr) {
    if (ptr) ulib_free(((void **)ptr)[-1]);
}

#endif
