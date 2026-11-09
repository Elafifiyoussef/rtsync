#include<rtsync/rtsync.h>
#include "test_util.h"
#include<pthread.h>
#include<errno.h>


//
// Basic Lifecycle & P/V Accounting
//
static void test_lifecycle_and_accounting(){
    rtsync_sem_t* s = NULL;
    unsigned val = 0;

    CHECK_EQ_INT(rtsync_sem_create(&s, 2, 3), 0);
    CHECK(s != NULL);

    CHECK_EQ_INT(rtsync_sem_getvalue(s, &val), 0);
    CHECK_EQ_INT(val, 2);

    // P operation (wait) decrements
    CHECK_EQ_INT(rtsync_sem_wait(s), 0);
    CHECK_EQ_INT(rtsync_sem_getvalue(s, &val), 0);
    CHECK_EQ_INT(val, 1);

    CHECK_EQ_INT(rtsync_sem_wait(s), 0);
    CHECK_EQ_INT(rtsync_sem_getvalue(s, &val), 0);
    CHECK_EQ_INT(val, 0);

    // V operation (post) increments
    CHECK_EQ_INT(rtsync_sem_post(s), 0);
    CHECK_EQ_INT(rtsync_sem_getvalue(s, &val), 0);
    CHECK_EQ_INT(val, 1);

    CHECK_EQ_INT(rtsync_sem_destroy(s), 0);
}

//
// Input Validation (Null pointers & Invalid parameters)
//
static void test_invalid_args(){
    rtsync_sem_t* s = NULL;
    unsigned val = 0;

    // Bad create parameters 
    CHECK_EQ_INT(rtsync_sem_create(NULL, 1, 1), EINVAL);
    // max == 0 
    CHECK_EQ_INT(rtsync_sem_create(&s, 1, 0), EINVAL);      
    // initial > max 
    CHECK_EQ_INT(rtsync_sem_create(&s, 3, 2), EINVAL);  
    
    // NULL handle checks on all functions
    CHECK_EQ_INT(rtsync_sem_destroy(NULL), EINVAL);
    CHECK_EQ_INT(rtsync_sem_wait(NULL), EINVAL);
    CHECK_EQ_INT(rtsync_sem_trywait(NULL), EINVAL);
    CHECK_EQ_INT(rtsync_sem_timedwait(NULL, 10), EINVAL);
    CHECK_EQ_INT(rtsync_sem_post(NULL), EINVAL);
    CHECK_EQ_INT(rtsync_sem_getvalue(NULL, &val), EINVAL);

    // NULL destination check on getvalue
    CHECK_EQ_INT(rtsync_sem_create(&s, 1, 1), 0);
    CHECK_EQ_INT(rtsync_sem_getvalue(s, NULL), EINVAL);
    CHECK_EQ_INT(rtsync_sem_destroy(s), 0);
}

//
// Upper-bound Capacity Check (EOVERFLOW)
//
static void test_overflow() {
    rtsync_sem_t *s = NULL;
    CHECK_EQ_INT(rtsync_sem_create(&s, 2, 2), 0);

    // Already at max capacity (2/2): posting must return EOVERFLOW
    CHECK_EQ_INT(rtsync_sem_post(s), EOVERFLOW);

    // Consume one
    CHECK_EQ_INT(rtsync_sem_trywait(s), 0);

    // Now we can post once
    CHECK_EQ_INT(rtsync_sem_post(s), 0);

    // Posting again hits max
    CHECK_EQ_INT(rtsync_sem_post(s), EOVERFLOW);

    CHECK_EQ_INT(rtsync_sem_destroy(s), 0);
}

//
// Non-blocking Trywait (EAGAIN)
//
static void test_trywait_eagain() {
    rtsync_sem_t *s = NULL;

    CHECK_EQ_INT(rtsync_sem_create(&s, 0, 1), 0);

    // Empty: trywait must immediately return EAGAIN
    CHECK_EQ_INT(rtsync_sem_trywait(s), EAGAIN);

    // timedwait with RTSYNC_NO_WAIT must also return EAGAIN
    CHECK_EQ_INT(rtsync_sem_timedwait(s, RTSYNC_NO_WAIT), EAGAIN);

    // Make available
    CHECK_EQ_INT(rtsync_sem_post(s), 0);

    // Now trywait succeeds
    CHECK_EQ_INT(rtsync_sem_trywait(s), 0);

    // Empty again
    CHECK_EQ_INT(rtsync_sem_trywait(s), EAGAIN);

    CHECK_EQ_INT(rtsync_sem_destroy(s), 0);
}

// 
// Bounded Timedwait Expiration (ETIMEDOUT)
// 
static void test_timedwait_timeout() {
    rtsync_sem_t *s = NULL;

    CHECK_EQ_INT(rtsync_sem_create(&s, 0, 1), 0);

    double t0 = now_ms();
    CHECK_EQ_INT(rtsync_sem_timedwait(s, 50), ETIMEDOUT);
    double elapsed = now_ms() - t0;
    CHECK_NEAR(elapsed, 50.0, 30.0);

    CHECK_EQ_INT(rtsync_sem_destroy(s), 0);
}


// 
// Multi-threaded Signaling & EBUSY on Destruction
// 
static void *worker_waiting_thread(void *arg) {
    rtsync_sem_t *s = (rtsync_sem_t *)arg;

    // Will block until main thread posts
    CHECK_EQ_INT(rtsync_sem_wait(s), 0);

    return NULL;
}

static void test_multithreaded_and_busy_destroy() {
    rtsync_sem_t *s = NULL;

    CHECK_EQ_INT(rtsync_sem_create(&s, 0, 1), 0);

    pthread_t th;

    CHECK_EQ_INT(pthread_create(&th, NULL, worker_waiting_thread, s), 0);

    // Allow the worker thread to start and block inside rtsync_sem_wait 
    sleep_ms(50);

    // A thread is blocked waiting: destroy MUST fail with EBUSY and not free
    CHECK_EQ_INT(rtsync_sem_destroy(s), EBUSY);

    // Post to unblock worker
    CHECK_EQ_INT(rtsync_sem_post(s), 0);

    // Join worker
    CHECK_EQ_INT(pthread_join(th, NULL), 0);

    // Worker is done, no more waiters: clean destroy succeeds
    CHECK_EQ_INT(rtsync_sem_destroy(s), 0);
}



int main(){
    printf("test_sem:\n");
    RUN(test_lifecycle_and_accounting);
    RUN(test_invalid_args);
    RUN(test_overflow);
    RUN(test_trywait_eagain);
    RUN(test_timedwait_timeout);
    RUN(test_multithreaded_and_busy_destroy);
    return test_report();
}
