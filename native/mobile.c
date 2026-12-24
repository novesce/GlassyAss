// SPDX-License-Identifier: GPL-3.0-only
#include "glass/mobile.h"
#include <pthread.h>
#include <sched.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>

struct area area_new(size_t n, bool prefault) {
    void *p = mmap(NULL, n, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS | (prefault ? MAP_POPULATE : 0), -1, 0);
    if (p == MAP_FAILED)
        return (struct area){0};
#ifdef MADV_HUGEPAGE
    if (n >= 2u << 20)
        madvise(p, n, MADV_HUGEPAGE);
#endif
    return (struct area){p, n, 0};
}
void *take(struct area *a, size_t n) {
    size_t i = (a->used + 63) & ~(size_t)63;
    if (i > a->len || n > a->len - i)
        return NULL;
    a->used = i + n;
    return a->base + i;
}
void area_free(struct area *a) {
    if (a->base)
        munmap(a->base, a->len);
    *a = (struct area){0};
}
// A worker exists only for a wallpaper bake. Both halves finish before the
// next pyramid level can sample the previous one. No spinning or affinity.
struct worker {
    pthread_mutex_t m;
    pthread_cond_t c;
    pthread_t id;
    raster_fn *task;
    void *ctx;
    int mid, rows;
    bool stop, ready;
};
static _Thread_local struct worker job;
static void *work(void *arg) {
    struct worker *w = arg;
    pthread_mutex_lock(&w->m);
    for (;;) {
        while (!w->stop && !w->task)
            pthread_cond_wait(&w->c, &w->m);
        if (w->stop)
            break;
        pthread_mutex_unlock(&w->m);
        w->task(w->ctx, w->mid, w->rows);
        pthread_mutex_lock(&w->m);
        w->task = NULL;
        pthread_cond_signal(&w->c);
    }
    pthread_mutex_unlock(&w->m);
    return NULL;
}
void start_tiles(void) {
    // Android cpusets can restrict background work to a subset of cores.
    // Honor the effective Linux mask, even when sysconf reports more CPUs.
    cpu_set_t allowed;
    int cpus = sched_getaffinity(0, sizeof allowed, &allowed) == 0 ? CPU_COUNT(&allowed)
                                                                   : (int)sysconf(_SC_NPROCESSORS_ONLN);
    if (job.ready || cpus < 3)
        return;
    job = (struct worker){0};
    pthread_mutex_init(&job.m, NULL);
    pthread_cond_init(&job.c, NULL);
    if (!pthread_create(&job.id, NULL, work, &job)) {
        job.ready = true;
        return;
    }
    pthread_cond_destroy(&job.c);
    pthread_mutex_destroy(&job.m);
}
void raster_compute(raster_fn *f, void *ctx, int rows, size_t bytes) {
    if (!job.ready || rows < 6 || bytes * rows < 196608) {
        f(ctx, 0, rows);
        return;
    }
    pthread_mutex_lock(&job.m);
    job.ctx = ctx;
    job.mid = rows / 2;
    job.rows = rows;
    job.task = f;
    pthread_cond_signal(&job.c);
    pthread_mutex_unlock(&job.m);
    f(ctx, 0, rows / 2);
    pthread_mutex_lock(&job.m);
    while (job.task)
        pthread_cond_wait(&job.c, &job.m);
    pthread_mutex_unlock(&job.m);
}
void stop_tiles(void) {
    if (!job.ready)
        return;
    pthread_mutex_lock(&job.m);
    job.stop = true;
    pthread_cond_signal(&job.c);
    pthread_mutex_unlock(&job.m);
    pthread_join(job.id, NULL);
    pthread_cond_destroy(&job.c);
    pthread_mutex_destroy(&job.m);
    job.ready = false;
}
