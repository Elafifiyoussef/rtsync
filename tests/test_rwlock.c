#include <rtsync/rtsync.h>
#include "test_util.h"

#include <stdio.h>
#include <errno.h>
#include <pthread.h>
#include <stdbool.h>

//
// Basic Lifecycle & Null Arguments
//
static void test_lifecycle_and_null_args() {
    rtsync_rwlock_t *l = NULL;

    CHECK_EQ_INT(rtsync_rwlock_create(&l), 0);
    CHECK(l != NULL);

    // Read lock and unlock 
    CHECK_EQ_INT(rtsync_rwlock_rdlock(l), 0);
    CHECK_EQ_INT(rtsync_rwlock_unlock(l), 0);

    // Write lock and unlock
    CHECK_EQ_INT(rtsync_rwlock_wrlock(l), 0);
    CHECK_EQ_INT(rtsync_rwlock_unlock(l), 0);

    CHECK_EQ_INT(rtsync_rwlock_destroy(l), 0);

    // Null argument checks 
    CHECK_EQ_INT(rtsync_rwlock_create(NULL), EINVAL);
    CHECK_EQ_INT(rtsync_rwlock_destroy(NULL), EINVAL);
    CHECK_EQ_INT(rtsync_rwlock_rdlock(NULL), EINVAL);
    CHECK_EQ_INT(rtsync_rwlock_wrlock(NULL), EINVAL);
    CHECK_EQ_INT(rtsync_rwlock_tryrdlock(NULL), EINVAL);
    CHECK_EQ_INT(rtsync_rwlock_trywrlock(NULL), EINVAL);
    CHECK_EQ_INT(rtsync_rwlock_timedrdlock(NULL, 10), EINVAL);
    CHECK_EQ_INT(rtsync_rwlock_timedwrlock(NULL, 10), EINVAL);
    CHECK_EQ_INT(rtsync_rwlock_unlock(NULL), EINVAL);
}

//
// Error Handling (EPERM on invalid unlock, EBUSY on destroy)
//
static void test_error_handling() {
    rtsync_rwlock_t *l = NULL;
    CHECK_EQ_INT(rtsync_rwlock_create(&l), 0);

    // 1. Unlocking when not held must return EPERM 
    CHECK_EQ_INT(rtsync_rwlock_unlock(l), EPERM);

    // 2. Destroying while held by a reader must return EBUSY 
    CHECK_EQ_INT(rtsync_rwlock_rdlock(l), 0);
    CHECK_EQ_INT(rtsync_rwlock_destroy(l), EBUSY);
    CHECK_EQ_INT(rtsync_rwlock_unlock(l), 0);

    // 3. Destroying while held by a writer must return EBUSY 
    CHECK_EQ_INT(rtsync_rwlock_wrlock(l), 0);
    CHECK_EQ_INT(rtsync_rwlock_destroy(l), EBUSY);
    CHECK_EQ_INT(rtsync_rwlock_unlock(l), 0);

    CHECK_EQ_INT(rtsync_rwlock_destroy(l), 0);
}

//
// Concurrent Readers (Shared Access)
//
 static void *reader_thread_fn(void *arg) {
    rtsync_rwlock_t *l = (rtsync_rwlock_t *)arg;

    // A second reader should enter immediately without blocking 
    CHECK_EQ_INT(rtsync_rwlock_tryrdlock(l), 0);
    sleep_ms(30);
    CHECK_EQ_INT(rtsync_rwlock_unlock(l), 0);

    return NULL;
}

static void test_concurrent_readers() {
    rtsync_rwlock_t *l = NULL;
    CHECK_EQ_INT(rtsync_rwlock_create(&l), 0);

    // Main thread acquires read lock 
    CHECK_EQ_INT(rtsync_rwlock_rdlock(l), 0);

    // Worker thread can ALSO acquire read lock simultaneously 
    pthread_t th;
    CHECK_EQ_INT(pthread_create(&th, NULL, reader_thread_fn, l), 0);
    CHECK_EQ_INT(pthread_join(th, NULL), 0);

    CHECK_EQ_INT(rtsync_rwlock_unlock(l), 0);
    CHECK_EQ_INT(rtsync_rwlock_destroy(l), 0);
}

//
// Exclusive Writer (Blocks Readers & Other Writers)
//
static void *writer_contention_fn(void *arg) {
    rtsync_rwlock_t *l = (rtsync_rwlock_t *)arg;

    // While writer is active, all try-locks must fail with EBUSY 
    CHECK_EQ_INT(rtsync_rwlock_tryrdlock(l), EBUSY);
    CHECK_EQ_INT(rtsync_rwlock_trywrlock(l), EBUSY);

    // Timed lock must expire 
    double t0 = now_ms();
    CHECK_EQ_INT(rtsync_rwlock_timedrdlock(l, 50), ETIMEDOUT);
    double elapsed = now_ms() - t0;
    CHECK_NEAR(elapsed, 50.0, 30.0);

    return NULL;
}

static void test_exclusive_writer() {
    rtsync_rwlock_t *l = NULL;
    CHECK_EQ_INT(rtsync_rwlock_create(&l), 0);

    // Main thread holds write lock 
    CHECK_EQ_INT(rtsync_rwlock_wrlock(l), 0);

    pthread_t th;
    CHECK_EQ_INT(pthread_create(&th, NULL, writer_contention_fn, l), 0);
    CHECK_EQ_INT(pthread_join(th, NULL), 0);

    CHECK_EQ_INT(rtsync_rwlock_unlock(l), 0);
    CHECK_EQ_INT(rtsync_rwlock_destroy(l), 0);
}

//
// Writer Preference (Waiting Writer Blocks New Readers)
//
static void *blocked_writer_thread_fn(void *arg) {
    rtsync_rwlock_t *l = (rtsync_rwlock_t *)arg;

    // Will block because main thread holds rdlock 
    CHECK_EQ_INT(rtsync_rwlock_wrlock(l), 0);

    // Once acquired, release 
    CHECK_EQ_INT(rtsync_rwlock_unlock(l), 0);

    return NULL;
}

static void test_writer_preference() {
    rtsync_rwlock_t *l = NULL;
    CHECK_EQ_INT(rtsync_rwlock_create(&l), 0);

    // 1. Main thread takes read lock 
    CHECK_EQ_INT(rtsync_rwlock_rdlock(l), 0);

    // 2. Spawn writer: writer calls wrlock and blocks (waiting_writers becomes 1) 
    pthread_t th_writer;
    CHECK_EQ_INT(pthread_create(&th_writer, NULL, blocked_writer_thread_fn, l), 0);

    // Allow writer thread time to enter wait queue 
    sleep_ms(50);

    // 3. A NEW reader tries to enter: MUST BE REJECTED because a writer is waiting! 
    CHECK_EQ_INT(rtsync_rwlock_tryrdlock(l), EBUSY);

    // 4. Main thread releases its read lock: the waiting writer gets unblocked 
    CHECK_EQ_INT(rtsync_rwlock_unlock(l), 0);

    // Wait for writer to complete 
    CHECK_EQ_INT(pthread_join(th_writer, NULL), 0);

    CHECK_EQ_INT(rtsync_rwlock_destroy(l), 0);
}


int main() {
    printf("test_rwlock:\n");
    RUN(test_lifecycle_and_null_args);
    RUN(test_error_handling);
    RUN(test_concurrent_readers);
    RUN(test_exclusive_writer);
    RUN(test_writer_preference);
    return test_report();
}