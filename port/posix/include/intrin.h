/* Non-x86 stand-in for MSVC's <intrin.h>: only what the port calls. */
#ifndef SM64DS_POSIX_INTRIN_H
#define SM64DS_POSIX_INTRIN_H
#include <time.h>
#include "sm64ds_sse_scalar.h"

/* __rdtsc: the port only uses it as a cheap monotonic counter that it
 * calibrates against a wall clock (ntr/smooth.cpp, hal/perf_log.cpp), so a
 * nanosecond monotonic clock is a faithful stand-in. (CNTVCT is not readable
 * from AArch32 EL0 on every kernel; clock_gettime goes through the vDSO.) */
static inline unsigned long long __rdtsc(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (unsigned long long)ts.tv_sec * 1000000000ull + (unsigned long long)ts.tv_nsec;
}
/* __cpuid: no x86 CPUID here; every leaf reads as zero (no brand string). */
static inline void __cpuid(int r[4], int) { r[0] = r[1] = r[2] = r[3] = 0; }
#define _ReadWriteBarrier() __asm__ __volatile__("" ::: "memory")
#endif
