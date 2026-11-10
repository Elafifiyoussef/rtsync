#include <rtsync/rtsync_barrier.h>
#include "rtsync_internal.h"
#include <stdlib.h>

struct rtsync_barrier {
    pthread_mutex_t mutex;
    pthread_cond_t cond;
    unsigned count;      /* threads needed per cycle */
    unsigned arrived;    /* arrivals in the current cycle */
    unsigned long cycle; /* +1 each time the barrier trips */
    unsigned inside;     /* threads still inside wait() */
};

int rtsync_barrier_create(rtsync_barrier_t **b, unsigned count) {
    if (b == NULL || count == 0)
        return EINVAL;

    rtsync_barrier_t *obj = malloc(sizeof(struct rtsync_barrier));
    if (obj == NULL)
        return ENOMEM;

    obj->count = count;
    obj->arrived = 0;
    obj->cycle = 0;
    obj->inside = 0;

    int rc = rtsync_pi_mutex_init(&obj->mutex);
    if (rc != 0) {
        free(obj);
        return rc;
    }

    rc = rtsync_cond_init(&obj->cond);
    if (rc != 0) {
        pthread_mutex_destroy(&obj->mutex);
        free(obj);
        return rc;
    }

    *b = obj;
    return 0;
}

int rtsync_barrier_destroy(rtsync_barrier_t *b) {
    if (b == NULL)
        return EINVAL;

    int rc = pthread_mutex_lock(&b->mutex);
    if (rc != 0)
        return rc;

    /* Released threads may still be leaving wait(): don't free yet. */
    if (b->inside > 0) {
        pthread_mutex_unlock(&b->mutex);
        return EBUSY;
    }

    pthread_mutex_unlock(&b->mutex);

    rc = pthread_cond_destroy(&b->cond);
    if (rc != 0)
        return rc;

    pthread_mutex_destroy(&b->mutex);
    free(b);
    return 0;
}

int rtsync_barrier_wait(rtsync_barrier_t *b) {
    if (b == NULL)
        return EINVAL;

    int rc = pthread_mutex_lock(&b->mutex);
    if (rc != 0)
        return rc;

    b->inside++;

    if (++b->arrived == b->count) {
        /* Last to arrive: start a new cycle, release everyone. */
        b->arrived = 0;
        b->cycle++;
        pthread_cond_broadcast(&b->cond);
        b->inside--;
        pthread_mutex_unlock(&b->mutex);
        return RTSYNC_BARRIER_SERIAL;
    }

    /* Wait on the cycle number: safe against spurious wakeups and reuse. */
    const unsigned long my_cycle = b->cycle;
    while (b->cycle == my_cycle)
        rtsync_timed_wait(&b->cond, &b->mutex, NULL);

    b->inside--;
    pthread_mutex_unlock(&b->mutex);
    return 0;
}
