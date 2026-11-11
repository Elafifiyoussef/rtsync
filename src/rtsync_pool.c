#include <rtsync/rtsync_pool.h>
#include <rtsync/rtsync_queue.h>
#include "rtsync_internal.h"
#include <stdlib.h>
#include <stdbool.h>

/* 1 message of the task queue */
struct task {
    rtsync_task_fn fn;
    void *arg;
};

struct rtsync_pool {
    rtsync_queue_t *tasks;      /* queue of struct task */
    pthread_t *threads;
    unsigned n_workers;         /* threads really started */
    pthread_mutex_t mutex;      /* protects pending */
    pthread_cond_t idle;        /* signaled when pending drops to 0 */
    size_t pending;             /* submitted but not finished (queued + running) */
};

static void *worker_main(void *arg) {
    rtsync_pool_t *p = arg;
    struct task t;

    /* after close(), pop drains the remaining tasks, then returns ECANCELED*/
    while (rtsync_queue_pop(p->tasks, &t, RTSYNC_WAIT_FOREVER) == 0) {
        t.fn(t.arg);

        pthread_mutex_lock(&p->mutex);
        p->pending--;
        if (p->pending == 0)
            pthread_cond_broadcast(&p->idle);
        pthread_mutex_unlock(&p->mutex);
    }
    return NULL;
}

int rtsync_pool_create(rtsync_pool_t **p, unsigned n_workers, size_t queue_capacity) {
    if (p == NULL || n_workers == 0 || queue_capacity == 0)
        return EINVAL;

    rtsync_pool_t *pool = malloc(sizeof(struct rtsync_pool));
    if (pool == NULL)
        return ENOMEM;

    pool->threads = malloc(n_workers * sizeof(pthread_t));
    if (pool->threads == NULL) {
        free(pool);
        return ENOMEM;
    }

    int rc = rtsync_queue_create(&pool->tasks, queue_capacity, sizeof(struct task));
    if (rc != 0) {
        free(pool->threads);
        free(pool);
        return rc;
    }

    rc = rtsync_pi_mutex_init(&pool->mutex);
    if (rc != 0) {
        rtsync_queue_destroy(pool->tasks);
        free(pool->threads);
        free(pool);
        return rc;
    }

    rc = rtsync_cond_init(&pool->idle);
    if (rc != 0) {
        pthread_mutex_destroy(&pool->mutex);
        rtsync_queue_destroy(pool->tasks);
        free(pool->threads);
        free(pool);
        return rc;
    }

    pool->pending = 0;
    pool->n_workers = 0;

    for (unsigned i = 0; i < n_workers; i++) {
        if (pthread_create(&pool->threads[i], NULL, worker_main, pool) != 0) {
            /* destroy() stops and joins the workers already started */
            rtsync_pool_destroy(pool);
            return EAGAIN;
        }
        pool->n_workers++;
    }

    *p = pool;
    return 0;
}

int rtsync_pool_submit(rtsync_pool_t *p, rtsync_task_fn fn, void *arg, uint32_t timeout_ms) {
    if (p == NULL || fn == NULL)
        return EINVAL;

    struct task t = { fn, arg };

    /* count the task BEFORE the push, else a fast worker could
       decrement pending before we increment it */
    pthread_mutex_lock(&p->mutex);
    p->pending++;
    pthread_mutex_unlock(&p->mutex);

    int rc = rtsync_queue_push(p->tasks, &t, timeout_ms);
    if (rc != 0) {
        /* not queued: undo the count */
        pthread_mutex_lock(&p->mutex);
        p->pending--;
        if (p->pending == 0)
            pthread_cond_broadcast(&p->idle);
        pthread_mutex_unlock(&p->mutex);
    }
    return rc;
}

int rtsync_pool_wait_idle(rtsync_pool_t *p) {
    if (p == NULL)
        return EINVAL;

    pthread_mutex_lock(&p->mutex);
    while (p->pending > 0)
        pthread_cond_wait(&p->idle, &p->mutex);
    pthread_mutex_unlock(&p->mutex);
    return 0;
}

/* Must not be called from a task (a worker can't join itself),
   nor while another thread is still calling submit. */
int rtsync_pool_destroy(rtsync_pool_t *p) {
    if (p == NULL)
        return EINVAL;

    /* no new task; workers finish what is queued, then pop gives ECANCELED */
    rtsync_queue_close(p->tasks);

    for (unsigned i = 0; i < p->n_workers; i++)
        pthread_join(p->threads[i], NULL);

    rtsync_queue_destroy(p->tasks);
    pthread_cond_destroy(&p->idle);
    pthread_mutex_destroy(&p->mutex);
    free(p->threads);
    free(p);
    return 0;
}