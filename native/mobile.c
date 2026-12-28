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
    return (struct area){.base=p, .len=n, .mapped=n};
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
        munmap(a->base, a->mapped);
    *a = (struct area){};
}
// Workers exist only for heavy wallpaper/glass bakes. All slices finish before
// the next pyramid level can sample the previous one. No spinning or affinity.
enum { MAX_HELPERS = 3 };
struct pool;
struct helper_arg {
    struct pool *pool;
    int slot;
};
struct slice {
    int first, end;
};
struct pool {
    pthread_mutex_t m;
    pthread_cond_t wake, done;
    pthread_t id[MAX_HELPERS];
    struct helper_arg args[MAX_HELPERS];
    struct slice slices[MAX_HELPERS];
    raster_fn *task;
    void *ctx;
    uint64_t epoch;
    int count, pending;
    bool stop;
};

// Keep both resources in one POSIX thread key. Android 8 and 9 cannot
// load shared libraries using native ELF thread-local storage.
struct optics {
    struct area cached;
    struct pool job;
};
static void finish(struct pool *job);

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
    // Linux page sizes are powers of two, including Android's 16 KiB pages.
    page_size = page > 0 && !(page & (page - 1)) ? (size_t)page : 1;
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
        bytes = (bytes + page_size - 1) & -page_size;
#ifdef MREMAP_MAYMOVE
        // Only grow parked (unreferenced) memory. Linux can transfer the
        // populated pages without copying or faulting them in again. On
        // failure the old spare is intact and ordinary mmap still works.
        if (a && a->base && a->mapped < bytes) {
            void *p = mremap(a->base, a->mapped, bytes, MREMAP_MAYMOVE);
            if (p != MAP_FAILED) {
#ifdef MADV_HUGEPAGE
                if (a->mapped < (2u << 20) && bytes >= (2u << 20) && current_budget().prefetch)
                    madvise(p, bytes, MADV_HUGEPAGE);
#endif
                *a = (struct area){.base=p, .len=bytes, .mapped=bytes};
            }
        }
#endif
        if (a && a->mapped >= bytes) {
            struct area result = *a;
            // No syscall for reusing a discarded tail. Fresh pages fault
            // only on use. Never advertise more than the high water mark.
            result.len = gnu_max(a->len, bytes);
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
    if (!a->base || a->mapped > current_budget().spare) {
        area_free(a);
        return;
    }
    struct optics *o = optics(true);
    struct area *park = o ? &o->cached : nullptr;
    if (park && a->mapped > park->mapped) {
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
    size_t keep = (warm + page_size - 1) & -page_size;
    if (o->cached.len > keep && o->cached.len - keep >= (64u << 10)) {
        if (madvise(o->cached.base + keep, o->cached.len - keep, MADV_DONTNEED))
            area_free(&o->cached);
        else
            o->cached.len = keep; // Don't discard the same pages again on every small lens.
    }
}
void scratch_trim(void) {
    struct optics *o = optics(false);
    if (o)
        area_free(&o->cached);
}

static void *work(void *arg) {
    struct helper_arg *h = arg;
    struct pool *p = h->pool;
    int slot = h->slot;
    uint64_t seen = 0;
    pthread_mutex_lock(&p->m);
    for (;;) {
        while (!p->stop && p->epoch == seen)
            pthread_cond_wait(&p->wake, &p->m);
        if (p->stop)
            break;
        seen = p->epoch;
        raster_fn *task = p->task;
        void *ctx = p->ctx;
        struct slice s = p->slices[slot];
        pthread_mutex_unlock(&p->m);
        if (s.first < s.end) {
            task(ctx, s.first, s.end);
            pthread_mutex_lock(&p->m);
            if (--p->pending == 0)
                pthread_cond_signal(&p->done);
        } else {
            pthread_mutex_lock(&p->m);
        }
    }
    pthread_mutex_unlock(&p->m);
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
    int want = cpus >= 6 ? 3 : cpus >= 5 ? 2 : cpus >= 3 ? 1 : 0;
    struct optics *o = want ? optics(true) : nullptr;
    if (!o || o->job.count)
        return;
    struct pool *p = &o->job;
    *p = (struct pool){};
    if (pthread_mutex_init(&p->m, nullptr))
        return;
    if (pthread_cond_init(&p->wake, nullptr)) {
        pthread_mutex_destroy(&p->m);
        return;
    }
    if (pthread_cond_init(&p->done, nullptr)) {
        pthread_cond_destroy(&p->wake);
        pthread_mutex_destroy(&p->m);
        return;
    }
    for (int i = 0; i < want; ++i) {
        p->args[i] = (struct helper_arg){p, i};
        if (pthread_create(&p->id[i], nullptr, work, &p->args[i]))
            break;
        p->count++;
    }
    if (!p->count) {
        pthread_cond_destroy(&p->done);
        pthread_cond_destroy(&p->wake);
        pthread_mutex_destroy(&p->m);
    }
}
void raster_compute(raster_fn *f, void *ctx, int rows, size_t bytes) {
    struct optics *o = rows >= 6 && bytes * rows >= 196608 ? optics(false) : nullptr;
    if (!o || !o->job.count) {
        f(ctx, 0, rows);
        return;
    }
    struct pool *p = &o->job;
    int workers = gnu_min(p->count + 1, rows / 2);
    int helpers = workers - 1;
    int base = rows / workers, rem = rows % workers;
    int pos = base + (0 < rem);
    pthread_mutex_lock(&p->m);
    p->task = f;
    p->ctx = ctx;
    p->pending = helpers;
    for (int i = 0; i < p->count; ++i) {
        if (i < helpers) {
            int span = base + (i + 1 < rem);
            p->slices[i] = (struct slice){pos, pos + span};
            pos += span;
        } else {
            p->slices[i] = (struct slice){0, 0};
        }
    }
    ++p->epoch;
    pthread_cond_broadcast(&p->wake);
    pthread_mutex_unlock(&p->m);
    f(ctx, 0, base + (0 < rem));
    pthread_mutex_lock(&p->m);
    while (p->pending)
        pthread_cond_wait(&p->done, &p->m);
    pthread_mutex_unlock(&p->m);
}
static void finish(struct pool *p) {
    if (!p->count)
        return;
    pthread_mutex_lock(&p->m);
    p->stop = true;
    pthread_cond_broadcast(&p->wake);
    pthread_mutex_unlock(&p->m);
    for (int i = 0; i < p->count; ++i)
        pthread_join(p->id[i], nullptr);
    pthread_cond_destroy(&p->done);
    pthread_cond_destroy(&p->wake);
    pthread_mutex_destroy(&p->m);
    p->count = 0;
}
void stop_tiles(void) {
    struct optics *o = optics(false);
    if (o)
        finish(&o->job);
}
