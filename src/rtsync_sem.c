#include <rtsync/rtsync_sem.h>
#include "rtsync_internal.h"
#include<stdlib.h>

// #pragma GCC diagnostic ignored "-Wunused-parameter"   /* remove when implementing */

struct rtsync_sem {
    pthread_mutex_t mutex;
    pthread_cond_t condition;
    unsigned int value;
    unsigned int max;
    unsigned int waiters;
};


int rtsync_sem_create(rtsync_sem_t **s, unsigned initial, unsigned max) { 
    if(s == NULL || max == 0 || initial > max) return EINVAL;

    rtsync_sem_t* obj = malloc(sizeof(struct rtsync_sem));

    if(obj == NULL) return ENOMEM;

    obj->value = initial;
    obj->max = max;
    obj->waiters = 0;

    int rc = rtsync_cond_init(&obj->condition);
    if(rc != 0){
        free(obj);
        return rc;
    }

    rc = rtsync_pi_mutex_init(&obj->mutex);
    if(rc != 0){
        pthread_cond_destroy(&obj->condition);
        free(obj);
        return rc;
    }

    *s = obj;

    return 0;
}



int rtsync_sem_destroy(rtsync_sem_t *s) { 
    if(s == NULL) return EINVAL;

    pthread_mutex_lock(&s->mutex);

    if(s->waiters > 0){
        pthread_mutex_unlock(&s->mutex);
        return EBUSY;
    }

    pthread_mutex_unlock(&s->mutex);

    int rc = pthread_cond_destroy(&s->condition);
    if(rc != 0) return rc;

    pthread_mutex_destroy(&s->mutex);
    free(s);

    return 0;
}


int rtsync_sem_timedwait(rtsync_sem_t *s, uint32_t timeout_ms) { 
    if(s == NULL) return EINVAL;
    
    pthread_mutex_lock(&s->mutex);


    if(timeout_ms == RTSYNC_NO_WAIT){
        if(s->value == 0){
            pthread_mutex_unlock(&s->mutex);
            return EAGAIN;
        }

        s->value--;
        pthread_mutex_unlock(&s->mutex);
        return 0;
    }

    const struct timespec *deadline = NULL;
    struct timespec buff;
    

    if(timeout_ms != RTSYNC_WAIT_FOREVER){
        int rc = rtsync_deadline_from_ms(timeout_ms, &buff);

        if(rc != 0){
            pthread_mutex_unlock(&s->mutex);
            return rc;
        }

        deadline = &buff;
    } 

    while(s->value == 0){
        s->waiters++;
        int rc = rtsync_timed_wait(&s->condition, &s->mutex, deadline);
        s->waiters--;

        if(rc == ETIMEDOUT){
            if(s->value == 0){
                pthread_mutex_unlock(&s->mutex);
                return ETIMEDOUT;
            }
            break;
        }
    }

    s->value--;
    pthread_mutex_unlock(&s->mutex);

    return 0;
}


int rtsync_sem_wait(rtsync_sem_t *s) { 
    return rtsync_sem_timedwait(s, RTSYNC_WAIT_FOREVER);
}

int rtsync_sem_trywait(rtsync_sem_t *s) {
    return rtsync_sem_timedwait(s, RTSYNC_NO_WAIT);
}


int rtsync_sem_post(rtsync_sem_t *s) { 
    if(s == NULL) return EINVAL;

    int rc = pthread_mutex_lock(&s->mutex);
    if(rc != 0) return rc;

    if(s->value == s->max){
        pthread_mutex_unlock(&s->mutex);
        return EOVERFLOW;
    }

    s->value++;

    pthread_cond_signal(&s->condition);
    pthread_mutex_unlock(&s->mutex);
    
    return 0;
}

int rtsync_sem_getvalue(rtsync_sem_t *s, unsigned *v) {
    if(s == NULL || v == NULL) return EINVAL;

    pthread_mutex_lock(&s->mutex);

    *v = s->value;

    pthread_mutex_unlock(&s->mutex);

    return 0;
}
