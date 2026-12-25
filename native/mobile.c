// SPDX-License-Identifier: GPL-3.0-only
#include "glass/mobile.h"
#include "gnu23.h"
#include "power.h"
#ifdef __ANDROID__
atomic_uint render_flags;
#endif
#include <pthread.h>
#include <sched.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>

struct area area_new(size_t n, bool prefault) {
    void *p = mmap(nullptr, n, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS | (prefault ? MAP_POPULATE : 0), -1, 0);
    if (gnu_unlikely(p == MAP_FAILED))
        return (struct area){};
#ifdef MADV_HUGEPAGE
    if (n >= 2u << 20 && current_budget().prefetch)
        madvise(p, n, MADV_HUGEPAGE);
#endif
    return (struct area){p, n, 0};
}
void *take(struct area *a, size_t n) {
    size_t i = (a->used + 63) & ~(size_t)63;
    if (gnu_unlikely(i > a->len || n > a->len - i))
        return nullptr;
    a->used = i + n;
    return a->base + i;
}
void area_free(struct area *a) {
    if (a->base)
        munmap(a->base, a->len);
    *a = (struct area){};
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

// Keep both resources in one POSIX thread key. Android 8 and 9 cannot
// load shared libraries using native ELF thread-local storage.
struct optics {
    struct area cached;
    struct worker job;
};
static void finish(struct worker *job);

// Reuse one bounded mapping across adjacent glass passes on the optics
// worker. Return it to Linux on memory pressure, while hidden or at thread
// exit. Live allocations never alias, including nested renders.
static pthread_once_t scratch_once = PTHREAD_ONCE_INIT;
static pthread_key_t scratch_key;
static bool scratch_ready;
static size_t page_size;
static void discard(void *value) {
    struct optics *o = value;
    finish(&o->job);
    area_free(&o->cached);
    free(value);
}
static void scratch_init(void) {
    long page = sysconf(_SC_PAGESIZE);
    page_size = page > 0 ? (size_t)page : 1;
    scratch_ready = !pthread_key_create(&scratch_key, discard);
}
static struct optics *optics(bool create) {
    pthread_once(&scratch_once, scratch_init);
    if (!scratch_ready)
        return nullptr;
    struct optics *o = pthread_getspecific(scratch_key);
    if (!o && create) {
        o = calloc(1, sizeof *o);
        if (o && pthread_setspecific(scratch_key, o)) {
            free(o);
            return nullptr;
        }
    }
    return o;
}
static struct area scratch(size_t bytes, bool dense) {
    if (!bytes)
        return (struct area){};
    if (bytes <= current_budget().spare) {
        struct optics *o = optics(false);
        struct area *a = o ? &o->cached : nullptr;
        // Reuse the last partial page too, including on 16 KiB Android.
        bytes = (bytes + page_size - 1) / page_size * page_size;
#ifdef MREMAP_MAYMOVE
        // Only grow parked (unreferenced) memory. Linux can transfer the
        // populated pages without copying or faulting them in again. On
        // failure the old spare is intact and ordinary mmap still works.
        if (a && a->base && a->len < bytes) {
            void *p = mremap(a->base, a->len, bytes, MREMAP_MAYMOVE);
            if (p != MAP_FAILED) {
#ifdef MADV_HUGEPAGE
                if (a->len < (2u << 20) && bytes >= (2u << 20) && current_budget().prefetch)
                    madvise(p, bytes, MADV_HUGEPAGE);
#endif
                *a = (struct area){p, bytes, 0};
            }
        }
#endif
        if (a && a->len >= bytes) {
            struct area result = *a;
            *a = (struct area){};
            return result;
        }
    }
    // Populate bounded, fully written buffers in one Linux VM operation
    // on the optics thread. Never prefault sparse wallpaper tiles or
    // penalize a cache hit. Older kernels may ignore or reject the flag.
    if (dense && bytes >= 64u * 1024 && bytes <= current_budget().prefetch) {
        struct area populated = area_new(bytes, true);
        if (populated.base) return populated;
    }
    return area_new(bytes, false);
}
struct area scratch_new(size_t bytes) {
    return scratch(bytes, false);
}
struct area scratch_dense(size_t bytes) {
    return scratch(bytes, true);
}
void scratch_free(struct area *a) {
    if (!a->base || a->len > current_budget().spare) {
        area_free(a);
        return;
    }
    struct optics *o = optics(true);
    struct area *park = o ? &o->cached : nullptr;
    if (park && a->len > park->len) {
        area_free(park);
        *park = *a;
        park->used = 0;
        *a = (struct area){};
    } else
        area_free(a);
}
void scratch_idle(void) {
    struct optics *o = optics(false);
    if (!o || !o->cached.base) return;
    // Only this worker can borrow its private anonymous mapping. A large
    // wallpaper bake is usually followed by much smaller lenses. Return
    // cold pages to Linux outside animation callbacks, keeping a small
    // hot prefix for icons. The next pass always initializes its own data.
    const size_t warm = current_budget().prefetch ? 256u << 10 : 64u << 10;
    size_t keep = (warm + page_size - 1) / page_size * page_size;
    if (o->cached.len > keep && o->cached.len - keep >= (64u << 10)) {
        if (madvise(o->cached.base + keep, o->cached.len - keep, MADV_DONTNEED))
            area_free(&o->cached);
    }
}
void scratch_trim(void) {
    struct optics *o = optics(false);
    if (o)
        area_free(&o->cached);
}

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
        w->task = nullptr;
        pthread_cond_signal(&w->c);
    }
    pthread_mutex_unlock(&w->m);
    return nullptr;
}
void start_tiles(void) {
    if (!current_budget().parallel)
        return;
    // Android cpusets can restrict background work to a subset of cores.
    // Honor the effective Linux mask, even when sysconf reports more CPUs.
    cpu_set_t allowed;
    int cpus = sched_getaffinity(0, sizeof allowed, &allowed) == 0 ? CPU_COUNT(&allowed)
                                                                   : (int)sysconf(_SC_NPROCESSORS_ONLN);
    struct optics *o = cpus >= 3 ? optics(true) : nullptr;
    if (!o || o->job.ready)
        return;
    struct worker *job = &o->job;
    *job = (struct worker){};
    if (pthread_mutex_init(&job->m, nullptr))
        return;
    if (!pthread_cond_init(&job->c, nullptr)) {
        if (!pthread_create(&job->id, nullptr, work, job)) {
            job->ready = true;
            return;
        }
        pthread_cond_destroy(&job->c);
    }
    pthread_mutex_destroy(&job->m);
}
void raster_compute(raster_fn *f, void *ctx, int rows, size_t bytes) {
    struct optics *o = rows >= 6 && bytes * rows >= 196608 ? optics(false) : nullptr;
    if (!o || !o->job.ready) {
        f(ctx, 0, rows);
        return;
    }
    struct worker *job = &o->job;
    pthread_mutex_lock(&job->m);
    job->ctx = ctx;
    job->mid = rows / 2;
    job->rows = rows;
    job->task = f;
    pthread_cond_signal(&job->c);
    pthread_mutex_unlock(&job->m);
    f(ctx, 0, rows / 2);
    pthread_mutex_lock(&job->m);
    while (job->task)
        pthread_cond_wait(&job->c, &job->m);
    pthread_mutex_unlock(&job->m);
}
static void finish(struct worker *job) {
    if (!job->ready)
        return;
    pthread_mutex_lock(&job->m);
    job->stop = true;
    pthread_cond_signal(&job->c);
    pthread_mutex_unlock(&job->m);
    pthread_join(job->id, nullptr);
    pthread_cond_destroy(&job->c);
    pthread_mutex_destroy(&job->m);
    job->ready = false;
}
void stop_tiles(void) {
    struct optics *o = optics(false);
    if (o)
        finish(&o->job);
}
