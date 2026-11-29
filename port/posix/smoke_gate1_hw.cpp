// GATE 1 ON THE POSIX HOST: the 2D-engine half of dFdBrightness_c::AdvanceFade.
//
// On MSVC, hal/shims.cpp replaces the ROM's AdvanceFade with "AdvanceInterp
// and skip the hardware upload", because the ROM body cannot link there. On the
// Itanium ABI the decomp's own body links under its real name (see shims.cpp),
// so the interpolation is the ROM's and only its hardware calls need a home.
// They are inert here, exactly the half the MSVC shim skips: gate 1 proves the
// math, the timer and the fade level, never the palette upload. smoke only.
#include <stddef.h>

extern "C" {
void GXx_SetMasterBrightness_(volatile unsigned short *, int) {}
void GX_LoadBGPltt(const void *, unsigned int, unsigned int) {}
void GXS_LoadBGPltt(const void *, unsigned int, unsigned int) {}
}
// The backdrop palette word the fade reloads past full black (decl_common.h).
char data_0209d3ac[4];
