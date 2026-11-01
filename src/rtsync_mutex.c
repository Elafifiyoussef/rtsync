#include <rtsync/rtsync_mutex.h>
#include "rtsync_internal.h"

#pragma GCC diagnostic ignored "-Wunused-parameter"   /* remove when implementing */

int rtsync_mutex_create(rtsync_mutex_t **m) { return ENOSYS; }
int rtsync_mutex_destroy(rtsync_mutex_t *m) { return ENOSYS; }
int rtsync_mutex_lock(rtsync_mutex_t *m) { return ENOSYS; }
int rtsync_mutex_trylock(rtsync_mutex_t *m) { return ENOSYS; }
int rtsync_mutex_timedlock(rtsync_mutex_t *m, uint32_t timeout_ms) { return ENOSYS; }
int rtsync_mutex_unlock(rtsync_mutex_t *m) { return ENOSYS; }
