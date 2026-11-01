#include <rtsync/rtsync_barrier.h>
#include "rtsync_internal.h"

#pragma GCC diagnostic ignored "-Wunused-parameter"   /* remove when implementing */

int rtsync_barrier_create(rtsync_barrier_t **b, unsigned count) { return ENOSYS; }
int rtsync_barrier_destroy(rtsync_barrier_t *b) { return ENOSYS; }
int rtsync_barrier_wait(rtsync_barrier_t *b) { return ENOSYS; }
