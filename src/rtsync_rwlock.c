#include <rtsync/rtsync_rwlock.h>
#include "rtsync_internal.h"
#include<stdlib.h>
#include<stdbool.h>

// #pragma GCC diagnostic ignored "-Wunused-parameter"   /* remove when implementing */


struct rtsync_rwlock{
    pthread_mutex_t mutex;
    pthread_cond_t cond_read;
    pthread_cond_t cond_write;
    unsigned int active_readers;
    bool writer_active;
    unsigned int waiting_writers;
    unsigned int waiting_readers;
};


int rtsync_rwlock_create(rtsync_rwlock_t **l) {
    if(l == NULL) return EINVAL;

    rtsync_rwlock_t *lock = malloc(sizeof(struct rtsync_rwlock));

    if(lock == NULL){
        return ENOMEM;
    }

    int rc = rtsync_pi_mutex_init(&lock->mutex);
    if(rc != 0){
        free(lock);
        return rc;
    }

    rc = rtsync_cond_init(&lock->cond_read);
    if(rc != 0){
        pthread_mutex_destroy(&lock->mutex);
        free(lock);
        return rc;
    }

    rc = rtsync_cond_init(&lock->cond_write);
    if(rc != 0){
        pthread_mutex_destroy(&lock->mutex);
        pthread_cond_destroy(&lock->cond_read);
        free(lock);
        return rc;
    }

    lock->active_readers = 0;
    lock->writer_active = false;
    lock->waiting_readers = 0;
    lock->waiting_writers = 0;

    *l = lock;

    return 0; 
}


int rtsync_rwlock_destroy(rtsync_rwlock_t *l) { 
    if(l == NULL) return EINVAL;

    pthread_mutex_lock(&l->mutex);

    if(l->active_readers != 0 || l->writer_active || l->waiting_readers > 0 || l->waiting_writers > 0){
        pthread_mutex_unlock(&l->mutex);
        return EBUSY;
    }

    pthread_mutex_unlock(&l->mutex);

    pthread_cond_destroy(&l->cond_read);
    pthread_cond_destroy(&l->cond_write);
    pthread_mutex_destroy(&l->mutex);
   
    free(l);
    return 0;
}


int rtsync_rwlock_tryrdlock(rtsync_rwlock_t *l) { 
    if(l == NULL) return EINVAL;

    pthread_mutex_lock(&l->mutex);

    if(l->writer_active || l->waiting_writers > 0){
        pthread_mutex_unlock(&l->mutex);
        return EBUSY;
    }

    l->active_readers++;
    pthread_mutex_unlock(&l->mutex);

    return 0;
}


int rtsync_rwlock_trywrlock(rtsync_rwlock_t *l) { 
    if(l == NULL) return EINVAL;

    pthread_mutex_lock(&l->mutex);

    if(l->writer_active || l->active_readers > 0){
        pthread_mutex_unlock(&l->mutex);
        return EBUSY;
    }

    l->writer_active = true;
    pthread_mutex_unlock(&l->mutex);

    return 0;
}


int rtsync_rwlock_timedrdlock(rtsync_rwlock_t *l, uint32_t timeout_ms) { 
    if(l == NULL) return EINVAL;

    if(timeout_ms == RTSYNC_NO_WAIT) return rtsync_rwlock_tryrdlock(l);

    pthread_mutex_lock(&l->mutex);

    struct timespec *deadline = NULL;
    struct timespec buff;

    if(timeout_ms != RTSYNC_WAIT_FOREVER){
        int rc = rtsync_deadline_from_ms(timeout_ms, &buff);
        if(rc != 0){ 
            pthread_mutex_unlock(&l->mutex);
            return rc;
        }
        deadline = &buff;
    }

    while(l->writer_active || l->waiting_writers > 0){
        l->waiting_readers++;
        int rc = rtsync_timed_wait(&l->cond_read, &l->mutex, deadline);
        l->waiting_readers--;

        if(rc == ETIMEDOUT){
            if(l->writer_active || l->waiting_writers > 0){
                pthread_mutex_unlock(&l->mutex);
                return ETIMEDOUT;
            }
            break;
        }
    }

    l->active_readers++;
    pthread_mutex_unlock(&l->mutex);

    return 0; 
}


int rtsync_rwlock_rdlock(rtsync_rwlock_t *l) { 
    return rtsync_rwlock_timedrdlock(l, RTSYNC_WAIT_FOREVER);
}


int rtsync_rwlock_timedwrlock(rtsync_rwlock_t *l, uint32_t timeout_ms) { 
    if(l == NULL) return EINVAL;
    
    if(timeout_ms == RTSYNC_NO_WAIT) return rtsync_rwlock_trywrlock(l);

    pthread_mutex_lock(&l->mutex);

    
    struct timespec *deadline = NULL;
    struct timespec buff;

    if(timeout_ms != RTSYNC_WAIT_FOREVER){
        int rc = rtsync_deadline_from_ms(timeout_ms, &buff);
        if(rc != 0){ 
            pthread_mutex_unlock(&l->mutex);
            return rc;
        }
        deadline = &buff;
    }

    l->waiting_writers++;
    while(l->writer_active || l->active_readers > 0){
        int rc = rtsync_timed_wait(&l->cond_write, &l->mutex, deadline);
        if(rc == ETIMEDOUT){
            if(l->writer_active || l->active_readers > 0){
                l->waiting_writers--;
                pthread_mutex_unlock(&l->mutex);
                return ETIMEDOUT;
            }
            break;
        }
    }
    l->waiting_writers--;
    l->writer_active = true;
    
    pthread_mutex_unlock(&l->mutex);
    return 0; 
}


int rtsync_rwlock_wrlock(rtsync_rwlock_t *l) { 
    return rtsync_rwlock_timedwrlock(l, RTSYNC_WAIT_FOREVER);
}


int rtsync_rwlock_unlock(rtsync_rwlock_t *l) { 
    if(l == NULL) return EINVAL;

    pthread_mutex_lock(&l->mutex);

    if(!l->writer_active && l->active_readers == 0){
        pthread_mutex_unlock(&l->mutex);
        return EPERM;
    }

    if(l->writer_active){
        l->writer_active = false;
    }else{
        l->active_readers--;
    }

    if(l->active_readers == 0){
        if(l->waiting_writers > 0){
            pthread_cond_signal(&l->cond_write);
        } else if(l->waiting_readers > 0){
            pthread_cond_broadcast(&l->cond_read);
        }
    }

    pthread_mutex_unlock(&l->mutex);
    return 0; 
}
