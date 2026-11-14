#include <rtsync/rtsync.h>

#include <stdatomic.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <time.h>

#define N_SAMPLES_PER_SENSOR 15
#define QUEUE_CAPACITY 8
#define POOL_WORKERS 3
#define POOL_QUEUE_CAPACITY 16

static void sleep_ms(unsigned int ms) {
    struct timespec ts = {
        .tv_sec = (time_t)(ms / 1000u),
        .tv_nsec = (long)(ms % 1000u) * 1000000L
    };
    nanosleep(&ts, NULL);
}


struct sensor_sample{
    int sensor_id; //0 = Temperature (C), 1 = Pressure (hPa)
    int seq;
    double value;
};

struct telemetry_state{
    rtsync_rwlock_t *rwlock;
    double latest_temp;
    double latest_pressure;
    unsigned long processed_count;
};

struct app_ctx{
    rtsync_queue_t *queue;
    rtsync_pool_t *pool;
    rtsync_mutex_t *log_mtx;
    struct telemetry_state telemetry;
    atomic_bool readers_running;
    atomic_int dropped_samples;
};

struct producer_arg{
    struct app_ctx *ctx;
    int sensor_id;
};

struct reader_arg{
    struct app_ctx *ctx;
    int reader_id;
};

struct process_job{
    struct app_ctx *ctx;
    struct sensor_sample sample;
};


static void process_task(void *arg){
    struct process_job *job = (struct process_job*) arg;
    struct app_ctx *ctx = job->ctx;

    sleep_ms(12);

    rtsync_rwlock_wrlock(ctx->telemetry.rwlock);

    if(job->sample.sensor_id == 0){
        ctx->telemetry.latest_temp = job->sample.value;
    }else{
        ctx->telemetry.latest_pressure = job->sample.value;
    }

    ctx->telemetry.processed_count++;
    rtsync_rwlock_unlock(ctx->telemetry.rwlock);

    free(job);
}

static void* sensor_producer(void *arg){
    struct producer_arg *p = (struct producer_arg*) arg;
    struct app_ctx *ctx = p->ctx;

    for(int seq = 1; seq <= N_SAMPLES_PER_SENSOR; seq++){
        sleep_ms(p->sensor_id == 0 ? 35 : 45);

        struct sensor_sample sample = {
            .sensor_id = p->sensor_id,
            .seq = seq,
            .value = (p->sensor_id == 0) 
                        ? (22.0 + 0.3 * seq) 
                        : (1012.0 + 0.5 * seq)
        };

        int rc = rtsync_queue_push(ctx->queue, &sample, RTSYNC_NO_WAIT);
        if(rc == EAGAIN || rc == ETIMEDOUT){
            atomic_fetch_add(&ctx->dropped_samples, 1);
            rtsync_mutex_lock(ctx->log_mtx);
            printf("[Sensor %d] Queue full! Dropped sample #%d\n", p->sensor_id, seq);
            rtsync_mutex_unlock(ctx->log_mtx);
        }
    }

    return NULL;
}

static void* dispatcher_thread(void* arg){
    struct app_ctx* ctx = (struct app_ctx*) arg;
    struct sensor_sample sample;

    while(rtsync_queue_pop(ctx->queue, &sample, RTSYNC_WAIT_FOREVER) == 0){
        struct process_job* job = malloc(sizeof(*job));
        if(job == NULL){
            continue;
        }
        job->ctx = ctx;
        job->sample = sample;
        
        if(rtsync_pool_submit(ctx->pool, process_task, job, RTSYNC_WAIT_FOREVER) != 0){
            free(job);
        }
    }

    return NULL;
}

static void* monitor_reader(void* arg){
    struct reader_arg* r = (struct reader_arg*) arg;
    struct app_ctx* ctx = r->ctx;

    while(atomic_load(&ctx->readers_running)){
        sleep_ms(90);

        rtsync_rwlock_rdlock(ctx->telemetry.rwlock);
        double temp = ctx->telemetry.latest_temp;
        double press = ctx->telemetry.latest_pressure;
        unsigned long count = ctx->telemetry.processed_count;
        rtsync_rwlock_unlock(ctx->telemetry.rwlock);

        rtsync_mutex_lock(ctx->log_mtx);
        printf("[Monitor %d] Temp: %.2f C | Pressure: %.2f hPa | Processed: %lu\n",
               r->reader_id, temp, press, count);
        rtsync_mutex_unlock(ctx->log_mtx);
    }

    return NULL;
}


int main(){
    struct app_ctx ctx = {0};
    atomic_init(&ctx.readers_running, true);
    atomic_init(&ctx.dropped_samples, 0);

    if(rtsync_mutex_create(&ctx.log_mtx) != 0 ||
       rtsync_rwlock_create(&ctx.telemetry.rwlock) != 0 ||
       rtsync_queue_create(&ctx.queue, QUEUE_CAPACITY, sizeof(struct sensor_sample)) != 0 ||
       rtsync_pool_create(&ctx.pool, POOL_WORKERS, POOL_QUEUE_CAPACITY) != 0
    ) {
        fprintf(stderr, "Failed to initialize rtsync resources\n");
        return 1;
    }

    printf("=== Starting Sensor Telemetry Pipeline ===\n");

    pthread_t prod[2], disp, readers[2];
    struct producer_arg p_args[2] = {{&ctx, 0}, {&ctx, 1}};
    struct reader_arg r_args[2] = {{&ctx, 1}, {&ctx, 2}};
    
    pthread_create(&disp, NULL, dispatcher_thread, &ctx);

    for(int i = 0; i < 2; i++){
        pthread_create(&prod[i], NULL, sensor_producer, &p_args[i]);
        pthread_create(&readers[i], NULL, monitor_reader, &r_args[i]);
    }

    for (int i = 0; i < 2; i++){
        pthread_join(prod[i], NULL);
    }

    rtsync_queue_close(ctx.queue);
    pthread_join(disp, NULL);

    rtsync_pool_wait_idle(ctx.pool);

    atomic_store(&ctx.readers_running, false);
    for(int i = 0; i < 2; i++){
        pthread_join(readers[i], NULL);
    }

    printf("=== Pipeline Complete | Processed: %lu | Dropped: %d ===\n",
        ctx.telemetry.processed_count, atomic_load(&ctx.dropped_samples));
    
    rtsync_pool_destroy(ctx.pool);
    rtsync_queue_destroy(ctx.queue);
    rtsync_rwlock_destroy(ctx.telemetry.rwlock);
    rtsync_mutex_destroy(ctx.log_mtx);

    return 0;
}


