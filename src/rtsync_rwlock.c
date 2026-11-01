#include <rtsync/rtsync_rwlock.h>
#include "rtsync_internal.h"

#pragma GCC diagnostic ignored "-Wunused-parameter"   /* remove when implementing */

int rtsync_rwlock_create(rtsync_rwlock_t **l) { return ENOSYS; }
int rtsync_rwlock_destroy(rtsync_rwlock_t *l) { return ENOSYS; }
int rtsync_rwlock_rdlock(rtsync_rwlock_t *l) { return ENOSYS; }
int rtsync_rwlock_wrlock(rtsync_rwlock_t *l) { return ENOSYS; }
int rtsync_rwlock_tryrdlock(rtsync_rwlock_t *l) { return ENOSYS; }
int rtsync_rwlock_trywrlock(rtsync_rwlock_t *l) { return ENOSYS; }
int rtsync_rwlock_timedrdlock(rtsync_rwlock_t *l, uint32_t timeout_ms) { return ENOSYS; }
int rtsync_rwlock_timedwrlock(rtsync_rwlock_t *l, uint32_t timeout_ms) { return ENOSYS; }
int rtsync_rwlock_unlock(rtsync_rwlock_t *l) { return ENOSYS; }
