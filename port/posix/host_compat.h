/* Small POSIX stand-ins for the handful of Win32 calls the port's host
 * layers make for bookkeeping (thread identity, affinity, aligned allocation,
 * path buffers). Included only from SM64DS_HOST_POSIX branches, so the
 * Windows build never sees it. docs/POSIX_HOST.md, "windows.h audit".
 */
#ifndef SM64DS_POSIX_HOST_COMPAT_H
#define SM64DS_POSIX_HOST_COMPAT_H

#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1   /* gettid, sched_getaffinity, CPU_COUNT */
#endif
#include <limits.h>
#include <sched.h>
#include <stdlib.h>
#include <unistd.h>

#ifndef MAX_PATH
#define MAX_PATH PATH_MAX
#endif

/* The calling OS thread (GetCurrentThreadId). Never 0 for a live thread. */
static inline unsigned long sm64ds_thread_id(void) {
    return (unsigned long)gettid();
}

/* CPUs this process may run on (GetProcessAffinityMask's popcount); 0 when the
 * kernel will not say, so callers keep their hardware_concurrency fallback. */
static inline unsigned sm64ds_affinity_cpus(void) {
    cpu_set_t set;
    CPU_ZERO(&set);
    if (sched_getaffinity(0, sizeof set, &set) != 0) return 0;
    return (unsigned)CPU_COUNT(&set);
}

/* _aligned_malloc / _aligned_free. */
static inline void *sm64ds_aligned_malloc(size_t size, size_t align) {
    void *p = 0;
    return posix_memalign(&p, align < sizeof(void *) ? sizeof(void *) : align, size) == 0 ? p : 0;
}
static inline void sm64ds_aligned_free(void *p) { free(p); }

#endif
