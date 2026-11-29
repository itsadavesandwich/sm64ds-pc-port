/* Android stand-in for MSVC's <intrin.h>: only what the port calls. */
#ifndef SM64DS_ANDROID_INTRIN_H
#define SM64DS_ANDROID_INTRIN_H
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
#define _ReadWriteBarrier() __asm__ __volatile__("" ::: "memory")
#endif
