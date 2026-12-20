/**
 * @author Ivano Bilenchi
 *
 * @copyright Copyright (c) 2021 Ivano Bilenchi <https://ivanobilenchi.com>
 * @copyright SPDX-License-Identifier: ISC
 */

#ifndef UVEC_TESTS_H
#define UVEC_TESTS_H

void uvec_test_base(void);
void uvec_test_range(void);
void uvec_test_range_aliasing(void);
void uvec_test_removal(void);
void uvec_test_reorder(void);
void uvec_test_iteration(void);
void uvec_test_capacity(void);
void uvec_test_resize(void);
void uvec_test_storage(void);
void uvec_test_equality(void);
void uvec_test_search(void);
void uvec_test_not_found(void);
void uvec_test_sorted(void);
void uvec_test_sort(void);
void uvec_test_max_heapq(void);
void uvec_test_min_heapq(void);

#define UVEC_TESTS                                                                                 \
    uvec_test_base, uvec_test_range, uvec_test_range_aliasing, uvec_test_removal,                  \
        uvec_test_reorder, uvec_test_iteration, uvec_test_capacity, uvec_test_resize,              \
        uvec_test_storage, uvec_test_equality, uvec_test_search, uvec_test_not_found,              \
        uvec_test_sorted, uvec_test_sort, uvec_test_max_heapq, uvec_test_min_heapq

#endif // UVEC_TESTS_H
