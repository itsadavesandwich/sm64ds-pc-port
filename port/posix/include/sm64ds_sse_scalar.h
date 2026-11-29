/* SCALAR SSE FOR THE 32-BIT ARM HOST.
 *
 * The port's software transform paths (ntr/gx.cpp, ntr/smooth.cpp,
 * hal/gpu_raster.cpp, hal/settings_page.cpp) use a small set of SSE/SSE2
 * intrinsics. They are implemented here as plain 4-float structs, deliberately
 * NOT on NEON: AArch32 Advanced SIMD always flushes denormals to zero and has no
 * IEEE division, so a NEON mapping would change results against the x86
 * reference the port's selftests compare to. Scalar float math compiles to VFP,
 * which is IEEE with denormals, i.e. the same answers SSE gives at its default
 * MXCSR. Speed comes later (docs/POSIX_HOST.md); correctness first.
 *
 * Only the intrinsics the port actually calls are here. A new one fails to
 * compile, which is the point: add it with its exact SSE semantics.
 */
#ifndef SM64DS_SSE_SCALAR_H
#define SM64DS_SSE_SCALAR_H

#include <stdint.h>
#include <string.h>

typedef struct { float f[4]; } __m128;
typedef struct { int32_t i[4]; } __m128i;

static inline __m128 sm64ds_m128(float a, float b, float c, float d) {
    __m128 r; r.f[0] = a; r.f[1] = b; r.f[2] = c; r.f[3] = d; return r;
}
static inline uint32_t sm64ds_fbits(float v) { uint32_t u; memcpy(&u, &v, 4); return u; }
static inline float sm64ds_bitsf(uint32_t u) { float v; memcpy(&v, &u, 4); return v; }

#define SM64DS_M128_BINOP(name, OP)                                            \
    static inline __m128 name(__m128 a, __m128 b) {                            \
        __m128 r;                                                              \
        for (int k = 0; k < 4; ++k) r.f[k] = a.f[k] OP b.f[k];                 \
        return r;                                                              \
    }
SM64DS_M128_BINOP(_mm_add_ps, +)
SM64DS_M128_BINOP(_mm_sub_ps, -)
SM64DS_M128_BINOP(_mm_mul_ps, *)
SM64DS_M128_BINOP(_mm_div_ps, /)
#undef SM64DS_M128_BINOP

/* Comparisons return all-ones / all-zero lanes, like SSE (NaN compares false). */
#define SM64DS_M128_CMP(name, OP)                                              \
    static inline __m128 name(__m128 a, __m128 b) {                            \
        __m128 r;                                                              \
        for (int k = 0; k < 4; ++k)                                            \
            r.f[k] = sm64ds_bitsf((a.f[k] OP b.f[k]) ? 0xFFFFFFFFu : 0u);      \
        return r;                                                              \
    }
SM64DS_M128_CMP(_mm_cmpge_ps, >=)
SM64DS_M128_CMP(_mm_cmpgt_ps, >)
SM64DS_M128_CMP(_mm_cmplt_ps, <)
SM64DS_M128_CMP(_mm_cmple_ps, <=)
#undef SM64DS_M128_CMP

static inline __m128 _mm_and_ps(__m128 a, __m128 b) {
    __m128 r;
    for (int k = 0; k < 4; ++k)
        r.f[k] = sm64ds_bitsf(sm64ds_fbits(a.f[k]) & sm64ds_fbits(b.f[k]));
    return r;
}
static inline int _mm_movemask_ps(__m128 a) {
    int m = 0;
    for (int k = 0; k < 4; ++k) m |= (int)(sm64ds_fbits(a.f[k]) >> 31) << k;
    return m;
}
static inline __m128 _mm_setzero_ps(void) { return sm64ds_m128(0.f, 0.f, 0.f, 0.f); }
static inline __m128 _mm_set1_ps(float v) { return sm64ds_m128(v, v, v, v); }
static inline __m128 _mm_setr_ps(float a, float b, float c, float d) { return sm64ds_m128(a, b, c, d); }
static inline __m128 _mm_set_ps(float d, float c, float b, float a) { return sm64ds_m128(a, b, c, d); }
static inline __m128 _mm_loadu_ps(const float *p) { return sm64ds_m128(p[0], p[1], p[2], p[3]); }
static inline void _mm_storeu_ps(float *p, __m128 a) { p[0] = a.f[0]; p[1] = a.f[1]; p[2] = a.f[2]; p[3] = a.f[3]; }
static inline __m128i _mm_set1_epi32(int v) { __m128i r; for (int k = 0; k < 4; ++k) r.i[k] = v; return r; }
static inline __m128 _mm_castsi128_ps(__m128i a) { __m128 r; memcpy(&r, &a, 16); return r; }
static inline __m128i _mm_castps_si128(__m128 a) { __m128i r; memcpy(&r, &a, 16); return r; }
/* _MM_SHUFFLE semantics: result lanes 0,1 from a, lanes 2,3 from b. */
#define _mm_shuffle_ps(a, b, imm)                                              \
    sm64ds_m128((a).f[(imm) & 3], (a).f[((imm) >> 2) & 3],                    \
                (b).f[((imm) >> 4) & 3], (b).f[((imm) >> 6) & 3])
#define _MM_SHUFFLE(z, y, x, w) (((z) << 6) | ((y) << 4) | ((x) << 2) | (w))
static inline __m128i _mm_loadu_si128(const __m128i *p) { __m128i r; memcpy(&r, p, 16); return r; }
static inline void _mm_storeu_si128(__m128i *p, __m128i a) { memcpy(p, &a, 16); }
static inline __m128i _mm_or_si128(__m128i a, __m128i b) { for (int k = 0; k < 4; ++k) a.i[k] |= b.i[k]; return a; }
static inline __m128i _mm_and_si128(__m128i a, __m128i b) { for (int k = 0; k < 4; ++k) a.i[k] &= b.i[k]; return a; }
/* Logical shift right of each 32-bit lane; a count past 31 clears it, as SSE2. */
static inline __m128i _mm_andnot_si128(__m128i a, __m128i b) { for (int k = 0; k < 4; ++k) a.i[k] = ~a.i[k] & b.i[k]; return a; }
static inline __m128i _mm_cmpeq_epi32(__m128i a, __m128i b) { for (int k = 0; k < 4; ++k) a.i[k] = a.i[k] == b.i[k] ? -1 : 0; return a; }
static inline __m128i _mm_setzero_si128(void) { __m128i r; memset(&r, 0, 16); return r; }
static inline int _mm_movemask_epi8(__m128i a) {
    unsigned char b[16]; int m = 0;
    memcpy(b, &a, 16);
    for (int k = 0; k < 16; ++k) m |= (b[k] >> 7) << k;
    return m;
}
static inline __m128i _mm_srli_epi32(__m128i a, int n) {
    for (int k = 0; k < 4; ++k) a.i[k] = n > 31 ? 0 : (int32_t)((uint32_t)a.i[k] >> n);
    return a;
}
static inline void _mm_pause(void) { __asm__ __volatile__("yield"); }

#endif
