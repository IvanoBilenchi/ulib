/**
 * @author Ivano Bilenchi
 *
 * @copyright Copyright (c) 2022 Ivano Bilenchi <https://ivanobilenchi.com>
 * @copyright SPDX-License-Identifier: ISC
 */

#ifndef UHASH_TESTS_H
#define UHASH_TESTS_H

void uhash_test_hash_func(void);
void uhash_test_base(void);
void uhash_test_capacity(void);
void uhash_test_storage(void);
void uhash_test_iteration(void);
void uhash_test_set(void);
void uhash_test_set_ops(void);
void uhash_test_set_hash(void);
void uhash_test_map(void);
void uhash_test_per_instance(void);
void uhash_test_churn(void);
void uhash_test_val_size(void);

#define UHASH_TESTS                                                                                \
    uhash_test_hash_func, uhash_test_base, uhash_test_capacity, uhash_test_storage,                \
        uhash_test_iteration, uhash_test_set, uhash_test_set_ops, uhash_test_set_hash,             \
        uhash_test_map, uhash_test_per_instance, uhash_test_churn, uhash_test_val_size

#endif // UHASH_TESTS_H
