#include <rtsync/rtsync.h>

#include <stdatomic.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <time.h>

#define N_TASKS 4
#define N_BUS_CHANNELS 2
#define N_CYCLES 5

static void sleep_ms(unsigned int ms) {
    struct timespec ts = {
        .tv_sec = (time_t)(ms / 1000u),
        .tv_nsec = (long)(ms % 1000u) * 1000000L
    };
    nanosleep(&ts, NULL);
}

struct control_ctx{
    rtsync_sem_t* bus_sem;
    rtsync_barrier_t* barrier;
    rtsync_mutex_t* log_mtx;
    int active_bus_users;
    double readings[N_TASKS];
};

struct worker_arg{
    struct control_ctx *ctx;
    int id;
};

static void *control_worker(void* arg){
    struct worker_arg *w = (struct worker_arg*) arg;
    struct control_ctx *ctx = w->ctx;

    for(int cycle = 1; cycle <= N_CYCLES; cycle++){
        int rc = rtsync_sem_timedwait(ctx->bus_sem, 500);
        if(rc == 0){
            rtsync_mutex_lock(ctx->log_mtx);
            ctx->active_bus_users++;
            printf("[Cycle %d] Task %d acquired bus (active = %d/%d)\n",
                cycle, w->id, ctx->active_bus_users, N_BUS_CHANNELS);
            rtsync_mutex_unlock(ctx->log_mtx);  
            
            sleep_ms((unsigned int)(20 + w->id * 5));
            ctx->readings[w->id] = 20.0 + (double)cycle + (double)w->id * 0.5;
            
            rtsync_mutex_lock(ctx->log_mtx);
            ctx->active_bus_users--;
            rtsync_mutex_unlock(ctx->log_mtx);

            rtsync_sem_post(ctx->bus_sem);
        }else{
            rtsync_mutex_lock(ctx->log_mtx);
            printf("[Cycle %d] Task %d bus timeout (rc=%d)\n", cycle, w->id, rc);
            rtsync_mutex_lock(ctx->log_mtx);
            ctx->readings[w->id] = 0.0;
        }

        int b_rc = rtsync_barrier_wait(ctx->barrier);

        if(b_rc == RTSYNC_BARRIER_SERIAL){
            double sum = 0.0;
            for(int i = 0; i < N_TASKS; i++){
                sum += ctx->readings[i];
            }
            rtsync_mutex_lock(ctx->log_mtx);
            printf("=== Cycle %d COMPLETE (Leader = Task %d) | Avg reading = %.2f ===\n\n",
                cycle, w->id, sum / N_TASKS);
            rtsync_mutex_unlock(ctx->log_mtx);
        }

        rtsync_barrier_wait(ctx->barrier);
    }

    return NULL;
}


int main(){
    struct control_ctx ctx = {0};

    if(rtsync_mutex_create(&ctx.log_mtx) != 0 ||
       rtsync_sem_create(&ctx.bus_sem, N_BUS_CHANNELS, N_BUS_CHANNELS) != 0 ||
       rtsync_barrier_create(&ctx.barrier, N_TASKS) != 0
    ) {
        fprintf(stderr, "Failed to initialize rtsync resources\n");
        return 1;
    }

    printf("=== Starting Synchronized Control Loop (%d tasks, %d bus channels) ===\n\n",
        N_TASKS, N_BUS_CHANNELS);

    pthread_t th[N_TASKS];
    struct worker_arg args[N_TASKS];
    for(int i = 0; i < N_TASKS; i++){
        args[i].ctx = &ctx;
        args[i].id = i;
        pthread_create(&th[i], NULL, control_worker, &args[i]);
    }

    for(int i = 0; i < N_TASKS; i++){
        pthread_join(th[i], NULL);
    }

    rtsync_barrier_destroy(ctx.barrier);
    rtsync_sem_destroy(ctx.bus_sem);
    rtsync_mutex_destroy(ctx.log_mtx);

    printf("=== Control Loop Finished Cleanly ===\n");
    return 0;
}

