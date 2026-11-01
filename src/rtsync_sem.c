#include <rtsync/rtsync_sem.h>
#include "rtsync_internal.h"

#pragma GCC diagnostic ignored "-Wunused-parameter"   /* remove when implementing */

int rtsync_sem_create(rtsync_sem_t **s, unsigned initial, unsigned max) { return ENOSYS; }
int rtsync_sem_destroy(rtsync_sem_t *s) { return ENOSYS; }
int rtsync_sem_wait(rtsync_sem_t *s) { return ENOSYS; }
int rtsync_sem_trywait(rtsync_sem_t *s) { return ENOSYS; }
int rtsync_sem_timedwait(rtsync_sem_t *s, uint32_t timeout_ms) { return ENOSYS; }
int rtsync_sem_post(rtsync_sem_t *s) { return ENOSYS; }
int rtsync_sem_getvalue(rtsync_sem_t *s, unsigned *v) { return ENOSYS; }
