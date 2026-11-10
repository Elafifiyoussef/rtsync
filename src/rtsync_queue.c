#include <rtsync/rtsync_queue.h>
#include "rtsync_internal.h"
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

struct rtsync_queue
{
    pthread_mutex_t mutex;
    pthread_cond_t not_full;  /* pushers sleep here */
    pthread_cond_t not_empty; /* poppers sleep here */
    unsigned char *buf;       /* ring buffer: capacity * item_size bytes */
    size_t capacity;
    size_t item_size;
    size_t head;      /* next slot to read (pop) */
    size_t tail;      /* next slot to write (push) */
    size_t count;     /* messages stored right now */
    unsigned waiters; /* threads blocked in push or pop */
    bool closed;
};

int rtsync_queue_create(rtsync_queue_t **q, size_t capacity, size_t item_size)
{
    if (q == NULL || capacity == 0 || item_size == 0)
        return EINVAL;

    /* capacity * item_size must fit in a size_t */
    if (capacity > SIZE_MAX / item_size)
        return ENOMEM;

    rtsync_queue_t *obj = malloc(sizeof(struct rtsync_queue));
    if (obj == NULL)
        return ENOMEM;

    obj->buf = malloc(capacity * item_size);
    if (obj->buf == NULL)
    {
        free(obj);
        return ENOMEM;
    }

    int rc = rtsync_pi_mutex_init(&obj->mutex);
    if (rc != 0)
    {
        free(obj->buf);
        free(obj);
        return rc;
    }

    rc = rtsync_cond_init(&obj->not_full);
    if (rc != 0)
    {
        pthread_mutex_destroy(&obj->mutex);
        free(obj->buf);
        free(obj);
        return rc;
    }

    rc = rtsync_cond_init(&obj->not_empty);
    if (rc != 0)
    {
        pthread_cond_destroy(&obj->not_full);
        pthread_mutex_destroy(&obj->mutex);
        free(obj->buf);
        free(obj);
        return rc;
    }

    obj->capacity = capacity;
    obj->item_size = item_size;
    obj->head = 0;
    obj->tail = 0;
    obj->count = 0;
    obj->waiters = 0;
    obj->closed = false;

    *q = obj;
    return 0;
}

int rtsync_queue_destroy(rtsync_queue_t *q)
{
    if (q == NULL)
        return EINVAL;

    int rc = pthread_mutex_lock(&q->mutex);
    if (rc != 0)
        return rc;

    /* someone is still blocked in push/pop: don't free !! */
    if (q->waiters > 0)
    {
        pthread_mutex_unlock(&q->mutex);
        return EBUSY;
    }

    pthread_mutex_unlock(&q->mutex);

    pthread_cond_destroy(&q->not_full);
    pthread_cond_destroy(&q->not_empty);
    pthread_mutex_destroy(&q->mutex);
    free(q->buf);
    free(q);
    return 0;
}

int rtsync_queue_push(rtsync_queue_t *q, const void *item, uint32_t timeout_ms)
{
    if (q == NULL || item == NULL)
        return EINVAL;

    int rc = pthread_mutex_lock(&q->mutex);
    if (rc != 0)
        return rc;

    if (q->closed)
    {
        pthread_mutex_unlock(&q->mutex);
        return ECANCELED;
    }

    if (q->count == q->capacity)
    {
        if (timeout_ms == RTSYNC_NO_WAIT)
        {
            pthread_mutex_unlock(&q->mutex);
            return EAGAIN;
        }

        /* deadline computed ONCE, NULL = wait forever */
        struct timespec dl;
        const struct timespec *deadline = NULL;
        if (timeout_ms != RTSYNC_WAIT_FOREVER)
        {
            rc = rtsync_deadline_from_ms(timeout_ms, &dl);
            if (rc != 0)
            {
                pthread_mutex_unlock(&q->mutex);
                return rc;
            }
            deadline = &dl;
        }

        q->waiters++;
        while (q->count == q->capacity && !q->closed)
        {
            rc = rtsync_timed_wait(&q->not_full, &q->mutex, deadline);
            if (rc != 0)
                break; /* timeout (or error): checked just below */
        }
        q->waiters--;

        if (q->closed)
        {
            pthread_mutex_unlock(&q->mutex);
            return ECANCELED;
        }

        /* still full: the wait ended because of the timeout */
        if (q->count == q->capacity)
        {
            pthread_mutex_unlock(&q->mutex);
            return rc != 0 ? rc : ETIMEDOUT;
        }
    }

    memcpy(q->buf + q->tail * q->item_size, item, q->item_size);
    q->tail = (q->tail + 1) % q->capacity;
    q->count++;

    pthread_cond_signal(&q->not_empty);
    pthread_mutex_unlock(&q->mutex);
    return 0;
}

int rtsync_queue_pop(rtsync_queue_t *q, void *out, uint32_t timeout_ms)
{
    if (q == NULL || out == NULL)
        return EINVAL;

    int rc = pthread_mutex_lock(&q->mutex);
    if (rc != 0)
        return rc;

    if (q->count == 0)
    {
        /* closed and nothing left to drain */
        if (q->closed)
        {
            pthread_mutex_unlock(&q->mutex);
            return ECANCELED;
        }

        if (timeout_ms == RTSYNC_NO_WAIT)
        {
            pthread_mutex_unlock(&q->mutex);
            return EAGAIN;
        }

        struct timespec dl;
        const struct timespec *deadline = NULL;
        if (timeout_ms != RTSYNC_WAIT_FOREVER)
        {
            rc = rtsync_deadline_from_ms(timeout_ms, &dl);
            if (rc != 0)
            {
                pthread_mutex_unlock(&q->mutex);
                return rc;
            }
            deadline = &dl;
        }

        q->waiters++;
        while (q->count == 0 && !q->closed)
        {
            rc = rtsync_timed_wait(&q->not_empty, &q->mutex, deadline);
            if (rc != 0)
                break;
        }
        q->waiters--;

        /* still empty: closed, or timeout */
        if (q->count == 0)
        {
            bool closed = q->closed;
            pthread_mutex_unlock(&q->mutex);
            if (closed)
                return ECANCELED;
            return rc != 0 ? rc : ETIMEDOUT;
        }
    }

    memcpy(out, q->buf + q->head * q->item_size, q->item_size);
    q->head = (q->head + 1) % q->capacity;
    q->count--;

    pthread_cond_signal(&q->not_full);
    pthread_mutex_unlock(&q->mutex);
    return 0;
}

int rtsync_queue_close(rtsync_queue_t *q)
{
    if (q == NULL)
        return EINVAL;

    int rc = pthread_mutex_lock(&q->mutex);
    if (rc != 0)
        return rc;

    q->closed = true;

    /* wake everybody: they must see the closed flag */
    pthread_cond_broadcast(&q->not_full);
    pthread_cond_broadcast(&q->not_empty);

    pthread_mutex_unlock(&q->mutex);
    return 0;
}

int rtsync_queue_count(rtsync_queue_t *q, size_t *n)
{
    if (q == NULL || n == NULL)
        return EINVAL;

    int rc = pthread_mutex_lock(&q->mutex);
    if (rc != 0)
        return rc;

    *n = q->count;

    pthread_mutex_unlock(&q->mutex);
    return 0;
}