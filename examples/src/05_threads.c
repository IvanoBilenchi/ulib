/*
 * Splitting work across threads (UThread), and synchronizing
 * them via locks (ULock) and atomics (UAtomic).
 *
 * The same code also builds and runs with ULIB_CONCURRENCY off: threads then run to
 * completion as soon as they are started, locks do nothing, and atomics become plain
 * variables. Compare the logs of the two builds: with concurrency on, all workers
 * start before any finishes, and the whole run takes about as long as a single
 * worker. With concurrency off, each worker finishes before the next one starts.
 *
 * @author Ivano Bilenchi
 *
 * @copyright Copyright (c) 2026 Ivano Bilenchi <https://ivanobilenchi.com>
 * @copyright SPDX-License-Identifier: ISC
 */

#include "ulib.h"
#include <inttypes.h>
#include <stdint.h>
#include <stdlib.h>

enum { WORKERS = 4, NUMBERS_PER_WORKER = 1000, WORK_MS = 100 };

typedef struct Shared {
    ULock lock;
    uint64_t total;
    UAtomic(unsigned) finished;
} Shared;

typedef struct Worker {
    UThread thread;
    Shared *shared;
    unsigned index;
} Worker;

static void worker_run(void *arg) {
    Worker const *worker = arg;
    Shared *shared = worker->shared;
    ulog_info("Worker %u started", worker->index);

    uint64_t const first = ((uint64_t)worker->index * NUMBERS_PER_WORKER) + 1;
    uint64_t sum = 0;
    for (uint64_t n = first; n < first + NUMBERS_PER_WORKER; ++n) sum += n;

    // Simulates a longer task, so that workers
    // visibly overlap when they run concurrently.
    uthread_sleep(WORK_MS * UTIME_NS_PER_MS);

    // The lock serializes updates to the total, so that none is lost. Do not exit
    // the block early, e.g. via return, as that would skip releasing the lock.
    ulock_with (&shared->lock) {
        shared->total += sum;
    }

    // Atomics allow simple updates without locking.
    uatomic_fetch_add(&shared->finished, 1U);
    ulog_info("Worker %u finished", worker->index);
}

static unsigned start_workers(Worker *workers, Shared *shared) {
    for (unsigned i = 0; i < WORKERS; ++i) {
        Worker *worker = &workers[i];
        worker->shared = shared;
        worker->index = i;

        ulib_ret ret = uthread(&worker->thread, worker_run, worker);
        if (ulib_is_ok(ret)) ret = uthread_start(&worker->thread);
        if (ulib_is_err(ret)) return i;
    }
    return WORKERS;
}

static bool run(void) {
    Shared shared = { .total = 0 };
    uatomic(&shared.finished, 0U);

    if (ulib_is_err(ulock(&shared.lock))) return false;

    Worker workers[WORKERS];
    unsigned started = 0;

    // Logs the message, along with the time taken by the block, at the PERF level.
    // The message is formatted after the block runs, so it reports the final values.
    ulog_elapsed("%u of %u workers finished, total: %" PRIu64,
                 uatomic_load(&shared.finished), (unsigned)WORKERS, shared.total) {
        started = start_workers(workers, &shared);

        // Joining waits for each thread to end, and releases its resources.
        for (unsigned i = 0; i < started; ++i) uthread_join(&workers[i].thread);
    }

    ulock_deinit(&shared.lock);
    return started == WORKERS;
}

int main(void) {
    if (ulib_is_err(ulib_init())) return EXIT_FAILURE;

    // PERF is below the default INFO level, so
    // lower the level to see the time taken.
    ulog_main->level = ULOG_PERF;

    bool const ok = run();
    if (!ok) ulog_error("Could not start all workers");
    ulib_deinit();
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
