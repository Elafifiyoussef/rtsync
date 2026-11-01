#include <rtsync/rtsync_pool.h>
#include "rtsync_internal.h"

#pragma GCC diagnostic ignored "-Wunused-parameter"   /* remove when implementing */

int rtsync_pool_create(rtsync_pool_t **p, unsigned n_workers, size_t queue_capacity) { return ENOSYS; }
int rtsync_pool_submit(rtsync_pool_t *p, rtsync_task_fn fn, void *arg, uint32_t timeout_ms) { return ENOSYS; }
int rtsync_pool_wait_idle(rtsync_pool_t *p) { return ENOSYS; }
int rtsync_pool_destroy(rtsync_pool_t *p) { return ENOSYS; }
