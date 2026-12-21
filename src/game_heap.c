/*
 * frank-build — the running game's heap: the PSRAM after its own data.
 *
 * frank-sdk makes its PSRAM heap once, at boot, after the linker's
 * __psram_heap_start__: after the largest game's data (the games' PSRAM is
 * one overlay, ld/memmap_build.ld.in). A smaller game would lose the
 * difference (Shadow Warrior's 4 MB tile cache and 1.5 MB sound arena did
 * not fit then). So once a game is loaded its allocations come from a heap
 * of its own, from the end of its data to the end of the PSRAM, as in its
 * single-game port: newlib's allocator calls are wrapped (CMakeLists.txt,
 * -Wl,--wrap) and go to a dlmalloc space (frank-sdk's, ONLY_MSPACES) made
 * over it. Before a game they go on to frank-sdk's heap (the menus'); the
 * menus give all of theirs back before (bld_ui.c), and frank-sdk's heap is
 * then left alone: nothing of it is in use (checked), and the game's heap
 * covers it.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "game_heap.h"

#include <errno.h>
#include <reent.h>
#include <stdio.h>
#include <string.h>

#include "frank/platform.h"
#include "hardware/sync.h"

typedef void *mspace;
extern mspace create_mspace_with_base(void *base, size_t capacity, int locked);
extern void *mspace_malloc(mspace msp, size_t bytes);
extern void *mspace_memalign(mspace msp, size_t alignment, size_t bytes);
extern void *mspace_realloc(mspace msp, void *mem, size_t newsize);
extern void mspace_free(mspace msp, void *mem);
extern size_t mspace_usable_size(const void *mem);

void *__real__malloc_r(struct _reent *r, size_t n);
void __real__free_r(struct _reent *r, void *p);
void *__real__realloc_r(struct _reent *r, void *p, size_t n);
void *__real__calloc_r(struct _reent *r, size_t a, size_t b);
void *__real__memalign_r(struct _reent *r, size_t align, size_t n);
size_t __real__malloc_usable_size_r(struct _reent *r, void *p);

static mspace msp;
static uintptr_t lo, hi;   /* its memory */
static size_t used, peak, size;

/* frank-sdk's heap lock: the other core may allocate too */
#define HEAP_LOCK spin_lock_instance(PICO_SPINLOCK_ID_OS1)
static inline uint32_t lock(void) { return spin_lock_blocking(HEAP_LOCK); }
static inline void unlock(uint32_t s) { spin_unlock(HEAP_LOCK, s); }

static inline bool ours(const void *p) { return (uintptr_t)p >= lo && (uintptr_t)p < hi; }

bool game_heap_start(void *base) {
    if (msp) {   /* a game before this one: its heap again, from this one's data on */
        if (used) printf("game heap: %u KB still taken: dropped\n", (unsigned)(used >> 10));
        lo = ((uintptr_t)base + 4095) & ~(uintptr_t)4095;
        size = hi - lo;
        used = peak = 0;
        msp = create_mspace_with_base((void *)lo, size, 0);
        printf("game heap: %u KB from %p\n", (unsigned)(size >> 10), (void *)lo);
        return msp != NULL;
    }
    const size_t sdk_size = frank_psram_size() ? FRANK_PSRAM_BASE + frank_psram_size() : 0;
    extern uint8_t __psram_heap_start__[];
    const size_t sdk_heap = sdk_size > (uintptr_t)__psram_heap_start__ ? sdk_size - (((uintptr_t)__psram_heap_start__ + 4095) & ~4095u) : 0;
    if (frank_psram_free() != sdk_heap) {   /* something of frank-sdk's heap is still in use */
        printf("game heap: frank-sdk's heap is in use (%u of %u KB free): kept\n",
               (unsigned)(frank_psram_free() >> 10), (unsigned)(sdk_heap >> 10));
        return false;
    }
    lo = ((uintptr_t)base + 4095) & ~(uintptr_t)4095;
    hi = FRANK_PSRAM_BASE + frank_psram_size();
    if (hi < lo + 1024 * 1024) return false;
    size = hi - lo;
    msp = create_mspace_with_base((void *)lo, size, 0);
    printf("game heap: %u KB from %p\n", (unsigned)(size >> 10), (void *)lo);
    return msp != NULL;
}

/* newlib's stdio after a game: the FILE blocks it took from the game's heap
 * (fopen past the first three: __sfmoreglue) are cut out of its list, and a
 * FILE whose buffer is there is closed (stdin/out/err: given a new buffer at
 * their next use). Else the next fopen walked the dropped heap (a HardFault in
 * __sfp, a game started after one quit). */
static void stdio_drop(void) {
    for (struct _glue *g = &__sglue; g; g = g->_next) {
        while (g->_next && ours(g->_next)) g->_next = g->_next->_next;
        for (int i = 0; i < g->_niobs; i++) {
            FILE *f = &g->_iobs[i];
            if (!f->_flags || !ours(f->_bf._base)) continue;
            if (f == stdin || f == stdout || f == stderr) {
                f->_flags &= (short)~__SMBF;
                f->_bf._base = f->_p = NULL;
                f->_bf._size = f->_r = f->_w = f->_lbfsize = 0;
            } else {
                f->_flags = 0;   /* free */
            }
        }
    }
}

void game_heap_reset(void) {
    if (!msp) return;
    stdio_drop();
    msp = create_mspace_with_base((void *)lo, size, 0);
    used = peak = 0;
}

void game_heap_report(void) {
    if (msp) printf("game heap: %u/%u KB (peak %u)\n", (unsigned)(used >> 10), (unsigned)(size >> 10), (unsigned)(peak >> 10));
}

size_t game_heap_free(void) { return msp ? size - used : frank_psram_free(); }

void *__wrap__malloc_r(struct _reent *r, size_t n) {
    if (!msp) return __real__malloc_r(r, n);
    const uint32_t s = lock();
    void *p = mspace_malloc(msp, n);
    if (p && (used += mspace_usable_size(p)) > peak) peak = used;
    unlock(s);
    if (!p) r->_errno = ENOMEM;
    return p;
}

void __wrap__free_r(struct _reent *r, void *p) {
    if (!p) return;
    if (!ours(p)) {
        __real__free_r(r, p);
        return;
    }
    const uint32_t s = lock();
    used -= mspace_usable_size(p);
    mspace_free(msp, p);
    unlock(s);
}

void *__wrap__realloc_r(struct _reent *r, void *p, size_t n) {
    if (!msp) return __real__realloc_r(r, p, n);
    if (!p) return __wrap__malloc_r(r, n);
    if (!n) {
        __wrap__free_r(r, p);
        return NULL;
    }
    if (!ours(p)) {   /* frank-sdk's: moved into the game's */
        void *q = __wrap__malloc_r(r, n);
        if (!q) return NULL;
        const size_t had = __real__malloc_usable_size_r(r, p);
        memcpy(q, p, had < n ? had : n);
        __real__free_r(r, p);
        return q;
    }
    const uint32_t s = lock();
    const size_t was = mspace_usable_size(p);
    void *q = mspace_realloc(msp, p, n);
    if (q) {
        used = used - was + mspace_usable_size(q);
        if (used > peak) peak = used;
    }
    unlock(s);
    if (!q) r->_errno = ENOMEM;
    return q;
}

void *__wrap__calloc_r(struct _reent *r, size_t a, size_t b) {
    if (!msp) return __real__calloc_r(r, a, b);
    if (b && a > SIZE_MAX / b) {
        r->_errno = ENOMEM;
        return NULL;
    }
    void *p = __wrap__malloc_r(r, a * b);
    if (p) memset(p, 0, a * b);
    return p;
}

void *__wrap__memalign_r(struct _reent *r, size_t align, size_t n) {
    if (!msp) return __real__memalign_r(r, align, n);
    const uint32_t s = lock();
    void *p = mspace_memalign(msp, align, n);
    if (p && (used += mspace_usable_size(p)) > peak) peak = used;
    unlock(s);
    if (!p) r->_errno = ENOMEM;
    return p;
}

size_t __wrap__malloc_usable_size_r(struct _reent *r, void *p) {
    if (!p) return 0;
    return ours(p) ? mspace_usable_size(p) : __real__malloc_usable_size_r(r, p);
}
