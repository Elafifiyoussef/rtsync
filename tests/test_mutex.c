#include<rtsync/rtsync.h>
#include "test_util.h"
#include<pthread.h>
#include<unistd.h>
#include<errno.h>
#include<time.h>


static void sleep_ms(unsigned int ms){
    struct timespec ts = {
        .tv_sec = ms / 1000,
        .tv_nsec = (long)(ms % 1000) * 1000000L
    };
    nanosleep(&ts, NULL);
}

//
// Normal Lifecycle
//
static void test_lifecycle(){
    rtsync_mutex_t* m = NULL;

    CHECK_EQ_INT(rtsync_mutex_create(&m), 0);
    CHECK(m != NULL);

    CHECK_EQ_INT(rtsync_mutex_lock(m), 0);
    CHECK_EQ_INT(rtsync_mutex_unlock(m), 0);

    CHECK_EQ_INT(rtsync_mutex_destroy(m), 0);
}


//
// NULL POinter HAndling
//
static void test_null_args(){
    CHECK_EQ_INT(rtsync_mutex_create(NULL), EINVAL);
    CHECK_EQ_INT(rtsync_mutex_lock(NULL), EINVAL);
    CHECK_EQ_INT(rtsync_mutex_trylock(NULL), EINVAL);
    CHECK_EQ_INT(rtsync_mutex_timedlock(NULL, 50), EINVAL);
    CHECK_EQ_INT(rtsync_mutex_unlock(NULL), EINVAL);
    CHECK_EQ_INT(rtsync_mutex_destroy(NULL), EINVAL);
}


//
// Error Detection
//
static void test_errorcheck(){
    rtsync_mutex_t* m = NULL;
    CHECK_EQ_INT(rtsync_mutex_create(&m), 0);

    // Getting the lock 
    CHECK_EQ_INT(rtsync_mutex_lock(m), 0);

    // Self-deadlock detection meaning the same thread tries to lock again
    CHECK_EQ_INT(rtsync_mutex_lock(m), EDEADLK);
    CHECK_EQ_INT(rtsync_mutex_timedlock(m, 20), EDEADLK);

    // Destroying while still locked
    CHECK_EQ_INT(rtsync_mutex_destroy(m), EBUSY);

    // Unlock cleanly
    CHECK_EQ_INT(rtsync_mutex_unlock(m), 0);

    // Illegal unlock the thread doesn't have the lock anymore
    CHECK_EQ_INT(rtsync_mutex_unlock(m), EPERM);

    // Clean destroy
    CHECK_EQ_INT(rtsync_mutex_destroy(m), 0);
}


//
// Special Timeout Values like RTSYNC_NO_WAIT, RTSYNC_WAIT_FORVER 
//
static void test_special_timeouts(){
    rtsync_mutex_t* m = NULL;
    CHECK_EQ_INT(rtsync_mutex_create(&m), 0);

    CHECK_EQ_INT(rtsync_mutex_timedlock(m, RTSYNC_NO_WAIT), 0);
    CHECK_EQ_INT(rtsync_mutex_unlock(m), 0);

    CHECK_EQ_INT(rtsync_mutex_timedlock(m, RTSYNC_WAIT_FOREVER), 0);
    CHECK_EQ_INT(rtsync_mutex_unlock(m), 0);

    CHECK_EQ_INT(rtsync_mutex_destroy(m), 0);
}


//
// Multi-threaded Contention & Timeouts
//

// Routine for the threads

static void* contention_worker(void * arg){
    rtsync_mutex_t *m = (rtsync_mutex_t *) arg;

    CHECK_EQ_INT(rtsync_mutex_trylock(m), EBUSY);

    double t0 = now_ms();
    CHECK_EQ_INT(rtsync_mutex_timedlock(m, 50), ETIMEDOUT);
    double elapsed = now_ms() - t0;

    CHECK_NEAR(elapsed, 50.0, 30.0);

    CHECK_EQ_INT(rtsync_mutex_timedlock(m, 500), 0);
    CHECK_EQ_INT(rtsync_mutex_unlock(m), 0);

    return NULL;
}

static void test_contention_and_timeout(){
    rtsync_mutex_t* m = NULL;
    CHECK_EQ_INT(rtsync_mutex_create(&m), 0);

    // Getting the lock 
    CHECK_EQ_INT(rtsync_mutex_lock(m), 0);

    pthread_t th;
    CHECK_EQ_INT(pthread_create(&th, NULL, contention_worker, m), 0);

    sleep_ms(120);

    CHECK_EQ_INT(rtsync_mutex_unlock(m), 0);

    CHECK_EQ_INT(pthread_join(th, NULL), 0);
    CHECK_EQ_INT(rtsync_mutex_destroy(m), 0);
}




int main() {
    printf("test_mutex : \n");
    RUN(test_lifecycle);
    RUN(test_null_args);
    RUN(test_errorcheck);
    RUN(test_special_timeouts);
    RUN(test_contention_and_timeout);
    return test_report();
}