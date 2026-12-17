/**
 * @author Ivano Bilenchi
 *
 * @copyright Copyright (c) 2025 Ivano Bilenchi <https://ivanobilenchi.com>
 * @copyright SPDX-License-Identifier: ISC
 */

#include "khashl.h"
#include "ulib.h"
#include <stdint.h>
#include <stdlib.h>

static khint_t khashl_hash(uint32_t key) {
    return key;
}

UHSET_INIT(uint32_t, ulib_hash_int32, ulib_eq)
UHMAP_DECL(uint32_t, uint32_t)
KHASHL_SET_INIT(KH_LOCAL, kh_uint_t, kh_uint, uint32_t, khashl_hash, ulib_eq)
KHASHL_MAP_INIT(KH_LOCAL, kh_umap_t, kh_umap, uint32_t, uint32_t, khashl_hash, ulib_eq)

enum {
    SEED = 31,
    STRIDE = 64,
    COUNT_SMALL = 1000,
#ifdef ULIB_TINY
    COUNT_LARGE = ULIB_UINT_MAX / 2,
#else
    COUNT_LARGE = 1000000,
#endif
};

typedef struct HashTable {
    char const *name;
    void *(*init)(void);
    void (*deinit)(void *);
    bool (*insert)(void *, uint32_t);
    bool (*contains)(void *, uint32_t);
    bool (*remove)(void *, uint32_t);
} HashTable;

// UHSet

static void *bench_uhset_init(void) {
    UHSet(uint32_t) *h = ulib_alloc(h);
    *h = uhset(uint32_t);
    return h;
}

static void bench_uhset_deinit(void *h) {
    uhset_deinit(uint32_t, h);
    ulib_free(h);
}

static bool bench_uhset_insert(void *h, uint32_t key) {
    return uhset_insert(uint32_t, h, key) == ULIB_OK;
}

static bool bench_uhset_contains(void *h, uint32_t key) {
    return uhset_contains(uint32_t, h, key);
}

static bool bench_uhset_remove(void *h, uint32_t key) {
    return uhset_remove(uint32_t, h, key);
}

static HashTable hash_table_uhset(void) {
    return (HashTable){
        .name = "UHSet",
        .init = bench_uhset_init,
        .deinit = bench_uhset_deinit,
        .insert = bench_uhset_insert,
        .contains = bench_uhset_contains,
        .remove = bench_uhset_remove,
    };
}

// UHMap

static void *bench_uhmap_init(void) {
    UHMap(uint32_t, uint32_t) *h = ulib_alloc(h);
    *h = uhmap(uint32_t, uint32_t);
    return h;
}

static void bench_uhmap_deinit(void *h) {
    uhmap_deinit(uint32_t, uint32_t, h);
    ulib_free(h);
}

static bool bench_uhmap_insert(void *h, uint32_t key) {
    return uhmap_set(uint32_t, uint32_t, h, key, key, NULL) == ULIB_OK;
}

static bool bench_uhmap_contains(void *h, uint32_t key) {
    return uhmap_get(uint32_t, uint32_t, h, key, 0) == key;
}

static bool bench_uhmap_remove(void *h, uint32_t key) {
    return uhmap_remove(uint32_t, uint32_t, h, key);
}

static HashTable hash_table_uhmap(void) {
    return (HashTable){
        .name = "UHMap",
        .init = bench_uhmap_init,
        .deinit = bench_uhmap_deinit,
        .insert = bench_uhmap_insert,
        .contains = bench_uhmap_contains,
        .remove = bench_uhmap_remove,
    };
}

// Khashl

static void *bench_khashl_init(void) {
    return kh_uint_init();
}

static void bench_khashl_deinit(void *h) {
    kh_uint_destroy(h);
}

static bool bench_khashl_insert(void *h, uint32_t key) {
    int ret;
    kh_uint_put(h, key, &ret);
    return !!ret;
}

static bool bench_khashl_contains(void *h, uint32_t key) {
    kh_uint_t *ht = h;
    return kh_uint_get(ht, key) != kh_end(ht);
}

static bool bench_khashl_remove(void *h, uint32_t key) {
    kh_uint_t *ht = h;
    khint_t i = kh_uint_get(ht, key);
    if (i != kh_end(ht)) {
        kh_uint_del(ht, i);
        return true;
    }
    return false;
}

static HashTable hash_table_khashl(void) {
    return (HashTable){
        .name = "Khashl set",
        .init = bench_khashl_init,
        .deinit = bench_khashl_deinit,
        .insert = bench_khashl_insert,
        .contains = bench_khashl_contains,
        .remove = bench_khashl_remove,
    };
}

// Khashl map

static void *bench_khashl_map_init(void) {
    return kh_umap_init();
}

static void bench_khashl_map_deinit(void *h) {
    kh_umap_destroy(h);
}

static bool bench_khashl_map_insert(void *h, uint32_t key) {
    kh_umap_t *ht = h;
    int ret;
    khint_t i = kh_umap_put(ht, key, &ret);
    kh_val(ht, i) = key;
    return !!ret;
}

static bool bench_khashl_map_contains(void *h, uint32_t key) {
    kh_umap_t *ht = h;
    khint_t i = kh_umap_get(ht, key);
    return i != kh_end(ht) && kh_val(ht, i) == key;
}

static bool bench_khashl_map_remove(void *h, uint32_t key) {
    kh_umap_t *ht = h;
    khint_t i = kh_umap_get(ht, key);
    if (i != kh_end(ht)) {
        kh_umap_del(ht, i);
        return true;
    }
    return false;
}

static HashTable hash_table_khashl_map(void) {
    return (HashTable){
        .name = "Khashl map",
        .init = bench_khashl_map_init,
        .deinit = bench_khashl_map_deinit,
        .insert = bench_khashl_map_insert,
        .contains = bench_khashl_map_contains,
        .remove = bench_khashl_map_remove,
    };
}

// Workloads

typedef struct Workload {
    char const *name;
    uint32_t (*key)(uint32_t idx);
} Workload;

static uint32_t key_dense(uint32_t idx) {
    return idx;
}

static uint32_t key_strided(uint32_t idx) {
    return idx * STRIDE;
}

// MurmurHash3's finalizer: a bijection, so distinct indices still map to distinct keys.
static uint32_t key_random(uint32_t idx) {
    idx ^= idx >> 16U;
    idx *= 0x85ebca6bU;
    idx ^= idx >> 13U;
    idx *= 0xc2b2ae35U;
    idx ^= idx >> 16U;
    return idx;
}

// Benchmarks

static void bench_hash(HashTable *table, ulib_uint size, Workload const *workload) {
    ulog_info("- Size: %" ULIB_UINT_FMT ", keys: %s", size, workload->name);

    void *h = table->init();
    urand_set_seed(SEED);

    ulib_uint count = 0;
    ulog_elapsed("insert") {
        for (ulib_uint i = 0; i < size; ++i) {
            uint32_t key = workload->key((uint32_t)urand_range(0, size >> 1));
            if (table->insert(h, key)) count++;
        }
    }
    ulog_debug("Inserted: %" ULIB_UINT_FMT, count);

    count = 0;
    ulog_elapsed("get") {
        for (ulib_uint i = 0; i < size; ++i) {
            uint32_t key = workload->key((uint32_t)urand_range(0, size >> 1));
            if (table->contains(h, key)) count++;
        }
    }
    ulog_debug("Found: %" ULIB_UINT_FMT, count);

    ulog_elapsed("remove") {
        for (ulib_uint i = 0; i < size; ++i) {
            uint32_t key = workload->key((uint32_t)urand_range(0, size >> 1));
            if (table->remove(h, key)) count++;
        }
    }
    ulog_debug("Removed: %" ULIB_UINT_FMT, count);

    // Alternates deletions and insertions on a table that stays half full.
    count = 0;
    ulog_elapsed("churn") {
        for (ulib_uint i = 0; i < size; ++i) {
            uint32_t key = workload->key((uint32_t)urand_range(0, size >> 1));
            if (!table->remove(h, key) && table->insert(h, key)) count++;
        }
    }
    ulog_debug("Churn inserted: %" ULIB_UINT_FMT, count);

    table->deinit(h);
}

int main(void) {
    ulib_init();
    ulog_main->level = ULOG_PERF;
    ulog_info("==[ UHash ]==");

    HashTable h[] = {
        hash_table_uhset(),
        hash_table_khashl(),
        hash_table_uhmap(),
        hash_table_khashl_map(),
    };

    Workload const workloads[] = {
        { "dense", key_dense },
        { "strided", key_strided },
        { "random", key_random },
    };

    for (unsigned i = 0; i < ulib_array_count(h); ++i) {
        ulog_info("=== %s ===", h[i].name);
        for (unsigned j = 0; j < ulib_array_count(workloads); ++j) {
            bench_hash(&h[i], COUNT_SMALL, &workloads[j]);
            bench_hash(&h[i], COUNT_LARGE, &workloads[j]);
        }
    }

    return EXIT_SUCCESS;
}
