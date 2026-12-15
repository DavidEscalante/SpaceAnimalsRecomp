/* The part of <windows.h> that renhdrum_recomp_bridge.c uses, on POSIX (macOS port). Only the bridge is compiled
 * with this folder on its include path: it is not a general Windows layer.
 *
 * Differences with Windows that matter here:
 *  - SRWLOCK is created on first use, so a zero-filled one is valid as on Windows.
 *  - "renhdrum.dll" is loaded as librenhdrum.dylib, from the folder asked for, then from the app's Frameworks.
 *  - GetModuleHandleA("SDL3.dll") is the SDL already linked into the game. */
#pragma once

#include <dlfcn.h>
#include <errno.h>
#include <limits.h>
#include <mach-o/dyld.h>
#include <pthread.h>
#include <pthread/qos.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <wchar.h>

typedef uint32_t DWORD;
typedef int32_t LONG;       /* 32 bits, as on Windows */
typedef int64_t LONG64;
typedef wchar_t WCHAR;      /* 32 bits here; the bridge only copies and compares paths */
typedef int BOOL;
typedef void *HMODULE;
typedef void *FARPROC;
typedef union { int64_t QuadPart; } LARGE_INTEGER;

#define WINAPI
#define MAX_PATH 1024
#define INFINITE 0xFFFFFFFFu
#define WAIT_OBJECT_0 0u
#define WAIT_TIMEOUT 258u
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#define TIMER_ALL_ACCESS 0x1F0003

/* ---- atomics ---- */
static inline LONG InterlockedExchange(volatile LONG *p, LONG v) { return __atomic_exchange_n(p, v, __ATOMIC_SEQ_CST); }
static inline LONG64 InterlockedExchange64(volatile LONG64 *p, LONG64 v) { return __atomic_exchange_n(p, v, __ATOMIC_SEQ_CST); }
static inline LONG InterlockedIncrement(volatile LONG *p) { return __atomic_add_fetch(p, 1, __ATOMIC_SEQ_CST); }
static inline LONG InterlockedCompareExchange(volatile LONG *p, LONG exchange, LONG comparand) {
    __atomic_compare_exchange_n(p, &comparand, exchange, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    return comparand;   /* the value that was there */
}
static inline LONG64 InterlockedCompareExchange64(volatile LONG64 *p, LONG64 exchange, LONG64 comparand) {
    __atomic_compare_exchange_n(p, &comparand, exchange, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    return comparand;
}

/* ---- reader/writer locks ---- */
typedef struct {
    atomic_int state;   /* 0 not created, 1 being created, 2 ready */
    pthread_rwlock_t rw;
} SRWLOCK;
#define SRWLOCK_INIT {0}

static inline pthread_rwlock_t *rhw_lock(SRWLOCK *l) {
    if (atomic_load(&l->state) != 2) {
        int none = 0;
        if (atomic_compare_exchange_strong(&l->state, &none, 1)) {
            pthread_rwlock_init(&l->rw, NULL);
            atomic_store(&l->state, 2);
        } else {
            while (atomic_load(&l->state) != 2) sched_yield();
        }
    }
    return &l->rw;
}
static inline void AcquireSRWLockExclusive(SRWLOCK *l) { pthread_rwlock_wrlock(rhw_lock(l)); }
static inline void AcquireSRWLockShared(SRWLOCK *l) { pthread_rwlock_rdlock(rhw_lock(l)); }
static inline void ReleaseSRWLockExclusive(SRWLOCK *l) { pthread_rwlock_unlock(&l->rw); }
static inline void ReleaseSRWLockShared(SRWLOCK *l) { pthread_rwlock_unlock(&l->rw); }

/* ---- threads and timers ---- */
typedef struct {
    int is_timer;
    atomic_int refs;    /* the handle and the running thread */
    atomic_int done;
    pthread_t thread;
    DWORD (*fn)(void *);
    void *arg;
    int64_t due_ns;     /* timer: monotonic time it fires */
} RhwObject;
typedef RhwObject *HANDLE;

static inline int64_t rhw_mono_ns(void) { return (int64_t)clock_gettime_nsec_np(CLOCK_MONOTONIC); }
static inline void rhw_sleep_ns(int64_t ns) {
    if (ns <= 0) return;
    struct timespec t = {(time_t)(ns / 1000000000), (long)(ns % 1000000000)};
    while (nanosleep(&t, &t) != 0 && errno == EINTR) {}
}
static inline void Sleep(DWORD ms) { rhw_sleep_ns((int64_t)ms * 1000000); }
static inline BOOL SwitchToThread(void) { return sched_yield() == 0; }
static inline void rhw_unref(RhwObject *o) {
    if (atomic_fetch_sub(&o->refs, 1) == 1) free(o);
}
static inline void *rhw_thread_main(void *p) {
    RhwObject *o = (RhwObject *)p;
    pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);   /* short, regular waits: no timer coalescing */
    o->fn(o->arg);
    atomic_store(&o->done, 1);
    rhw_unref(o);
    return NULL;
}
static inline HANDLE CreateThread(void *attr, size_t stack, DWORD (*fn)(void *), void *arg, DWORD flags, DWORD *id) {
    (void)attr, (void)stack, (void)flags, (void)id;
    RhwObject *o = (RhwObject *)calloc(1, sizeof *o);
    if (!o) return NULL;
    o->fn = fn, o->arg = arg;
    atomic_store(&o->refs, 2);
    if (pthread_create(&o->thread, NULL, rhw_thread_main, o) != 0) {
        free(o);
        return NULL;
    }
    pthread_detach(o->thread);
    return o;
}
static inline HANDLE CreateWaitableTimerExW(void *attr, const WCHAR *name, DWORD flags, DWORD access) {
    (void)attr, (void)name, (void)flags, (void)access;
    RhwObject *o = (RhwObject *)calloc(1, sizeof *o);
    if (!o) return NULL;
    o->is_timer = 1;
    atomic_store(&o->refs, 1);
    return o;
}
/* due: negative = relative, in units of 100 ns (the only form the bridge uses) */
static inline BOOL SetWaitableTimerEx(HANDLE t, const LARGE_INTEGER *due, LONG period, void *routine, void *arg,
                                      void *context, DWORD tolerable) {
    (void)period, (void)routine, (void)arg, (void)context, (void)tolerable;
    t->due_ns = rhw_mono_ns() + (due->QuadPart < 0 ? -due->QuadPart * 100 : 0);
    return 1;
}
static inline DWORD WaitForSingleObject(HANDLE h, DWORD ms) {
    if (h->is_timer) {
        rhw_sleep_ns(h->due_ns - rhw_mono_ns());
        return WAIT_OBJECT_0;
    }
    const int64_t end = rhw_mono_ns() + (int64_t)ms * 1000000;
    while (!atomic_load(&h->done)) {
        if (ms != INFINITE && rhw_mono_ns() >= end) return WAIT_TIMEOUT;
        rhw_sleep_ns(200000);
    }
    return WAIT_OBJECT_0;
}
static inline BOOL CloseHandle(HANDLE h) {
    rhw_unref(h);
    return 1;
}

/* ---- paths, files and libraries ---- */
static inline void rhw_narrow(const WCHAR *w, char *out, size_t cap) {   /* UTF-32 to UTF-8 */
    size_t n = 0;
    for (; *w && n + 5 < cap; w++) {
        uint32_t c = (uint32_t)*w;
        if (c < 0x80) out[n++] = (char)c;
        else if (c < 0x800) out[n++] = (char)(0xC0 | c >> 6), out[n++] = (char)(0x80 | (c & 63));
        else if (c < 0x10000)
            out[n++] = (char)(0xE0 | c >> 12), out[n++] = (char)(0x80 | (c >> 6 & 63)), out[n++] = (char)(0x80 | (c & 63));
        else
            out[n++] = (char)(0xF0 | c >> 18), out[n++] = (char)(0x80 | (c >> 12 & 63)),
            out[n++] = (char)(0x80 | (c >> 6 & 63)), out[n++] = (char)(0x80 | (c & 63));
    }
    out[n] = 0;
}
static inline DWORD GetModuleFileNameW(HMODULE module, WCHAR *out, DWORD cap) {   /* NULL module: the executable */
    (void)module;
    char path[MAX_PATH], real[PATH_MAX];
    uint32_t size = sizeof path;
    if (_NSGetExecutablePath(path, &size) != 0 || !realpath(path, real)) return 0;
    const unsigned char *s = (const unsigned char *)real;
    DWORD n = 0;
    while (*s && n + 1 < cap) {   /* UTF-8 to UTF-32 */
        uint32_t c = *s++;
        const int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
        if (more) c &= 0x3F >> more;
        for (int i = 0; i < more && *s; i++) c = c << 6 | (*s++ & 63);
        out[n++] = (WCHAR)c;
    }
    out[n] = 0;
    return n;
}
static inline FILE *_wfopen(const WCHAR *path, const WCHAR *mode) {
    char p[MAX_PATH * 4], m[8];
    rhw_narrow(path, p, sizeof p);
    rhw_narrow(mode, m, sizeof m);
    return fopen(p, m);
}
#define LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR 0x00000100
#define LOAD_LIBRARY_SEARCH_SYSTEM32 0x00000800
static inline HMODULE LoadLibraryExW(const WCHAR *path, void *file, DWORD flags) {
    (void)file, (void)flags;
    char p[MAX_PATH * 4], alt[MAX_PATH * 4 + 64];
    rhw_narrow(path, p, sizeof p);
    char *name = strrchr(p, '/');
    if (!name || strcmp(name + 1, "renhdrum.dll") != 0) return NULL;
    *name = 0;
    snprintf(alt, sizeof alt, "%s/librenhdrum.dylib", p);
    HMODULE m = dlopen(alt, RTLD_NOW | RTLD_LOCAL);
    if (!m) {
        snprintf(alt, sizeof alt, "%s/../Frameworks/librenhdrum.dylib", p);
        m = dlopen(alt, RTLD_NOW | RTLD_LOCAL);
    }
    return m;
}
static inline BOOL FreeLibrary(HMODULE m) { return dlclose(m) == 0; }
static inline HMODULE GetModuleHandleA(const char *name) {
    if (strcmp(name, "SDL3.dll") != 0) return NULL;
    return dlsym(RTLD_DEFAULT, "SDL_GetGamepadVendor") ? RTLD_DEFAULT : NULL;
}
static inline FARPROC GetProcAddress(HMODULE m, const char *name) { return dlsym(m, name); }
