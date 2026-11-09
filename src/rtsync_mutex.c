#include <rtsync/rtsync_mutex.h>
#include "rtsync_internal.h"
#include<stdlib.h>
#include<stdatomic.h>
#include<stdbool.h>



// #pragma GCC diagnostic ignored "-Wunused-parameter"   /* remove when implementing */


struct rtsync_mutex{
    pthread_mutex_t lock;
    atomic_bool is_locked;
};

int rtsync_mutex_create(rtsync_mutex_t **m) { 
    if(m == NULL) return EINVAL;

    rtsync_mutex_t *obj = malloc(sizeof(struct rtsync_mutex));

    if(obj == NULL) return ENOMEM;
    
    int rc = rtsync_pi_mutex_init(&obj->lock);

    if(rc != 0){
        free(obj);
        return rc;
    }

    atomic_init(&obj->is_locked, false);

    *m = obj;

    return 0;
}

int rtsync_mutex_destroy(rtsync_mutex_t *m) { 
    if(m == NULL) return EINVAL;

    if(atomic_load(&m->is_locked)){
        return EBUSY;
    }

    int rc = pthread_mutex_destroy(&m->lock);

    if(rc == 0){
        free(m);
    }

    return rc;
}

int rtsync_mutex_lock(rtsync_mutex_t *m) {
    if(m == NULL) return EINVAL;

    int rc = pthread_mutex_lock(&m->lock);

    if(rc == 0){
        atomic_store(&m->is_locked, true);
    }

    return rc;
}

int rtsync_mutex_trylock(rtsync_mutex_t *m) { 
    if(m == NULL) return EINVAL;

    int rc = pthread_mutex_trylock(&m->lock);    

    if(rc == 0){
        atomic_store(&m->is_locked, true);
    }

    return rc;
}


int rtsync_mutex_timedlock(rtsync_mutex_t *m, uint32_t timeout_ms) { 
    if(m == NULL) return EINVAL;

    if(timeout_ms == RTSYNC_WAIT_FOREVER) return rtsync_mutex_lock(m);
    
    if(timeout_ms == RTSYNC_NO_WAIT) return rtsync_mutex_trylock(m);
   
    int rc;

#if defined(__linux__) && defined(_GNU_SOURCE)
    struct timespec deadline;
    rc = rtsync_deadline_from_ms(timeout_ms, &deadline);
    
    if(rc != 0) return rc;
    
    rc = pthread_mutex_clocklock(&m->lock, CLOCK_MONOTONIC, &deadline);
#else
    struct timespec now, deadline;

    if(clock_gettime(CLOCK_REALTIME, &now) != 0) return errno;

    rc = rtsync_timespec_add_ms(&now, timeout_ms, &deadline);
    
    if(rc != 0) return rc;
    
    rc =  pthread_mutex_timedlock(&m->lock, &deadline);

#endif

    if(rc == 0){
        atomic_store(&m->is_locked, true);
    }

    return rc;
}


int rtsync_mutex_unlock(rtsync_mutex_t *m) { 
    if(m == NULL) return EINVAL;

    int rc =  pthread_mutex_unlock(&m->lock);

    if(rc == 0){
        atomic_store(&m->is_locked, false);
    }

#if defined(_WIN32) || defined(__MINGW32__)
    // winpthreads returns EINVAL for "not the owner"; the API promises EPERM.
    if(rc == EINVAL) rc = EPERM;
#endif

    return rc;
}
