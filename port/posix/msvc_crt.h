/* MSVC C RUNTIME NAMES FOR THE POSIX HOST, force-included into every
 * translation unit (port/posix/posix.cmake, `-include`).
 *
 * These are CRT spellings, not <windows.h> ones: MSVC declares them in
 * <string.h>, <stdio.h>, <direct.h> and <intrin.h>, which every port file
 * reaches without asking. Only what the port calls is here.
 *
 * <stddef.h> is included because MSVC's headers make size_t and ptrdiff_t
 * visible everywhere, and a handful of port files rely on that.
 */
#ifndef SM64DS_POSIX_MSVC_CRT_H
#define SM64DS_POSIX_MSVC_CRT_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Every name maps to a wrapper of this file's own, so nothing here declares a
   libc function itself: a force-included header that did would collide with
   the real declarations (and their exception specifications) in every file. */
int sm64ds_crt_stricmp(const char *a, const char *b);
int sm64ds_crt_strnicmp(const char *a, const char *b, size_t n);
#define _stricmp sm64ds_crt_stricmp
#define _strnicmp sm64ds_crt_strnicmp
/* MSVC's _snprintf does not terminate a truncated result; snprintf always
   does, which no caller here can be hurt by. Callers include <stdio.h>. */
#define _snprintf snprintf
#define _vsnprintf vsnprintf

/* <direct.h> / <stdlib.h> */
int sm64ds_crt_mkdir(const char *path);
int sm64ds_crt_rmdir(const char *path);
int sm64ds_crt_chdir(const char *path);
char *sm64ds_crt_getcwd(char *buf, int cap);
int sm64ds_crt_putenv(const char *assignment);
int sm64ds_crt_putenv_s(const char *name, const char *value);
#define _mkdir(p) sm64ds_crt_mkdir(p)
#define _rmdir(p) sm64ds_crt_rmdir(p)
#define _chdir(p) sm64ds_crt_chdir(p)
#define _getcwd(b, n) sm64ds_crt_getcwd((b), (int)(n))
#define _putenv(s) sm64ds_crt_putenv(s)
#define _putenv_s(n, v) sm64ds_crt_putenv_s((n), (v))

/* <intrin.h>, the parts that are not x86 instructions. */
#define __debugbreak() __builtin_trap()
/* _ReturnAddress is clang's own builtin under -fms-extensions. */
/* x86 RECEIVER PROBES. The port's thunks read the word above their return
   address to tell a receiver passed in ECX (thiscall/fastcall) from one pushed
   on the stack (cdecl), because MSVC x86 has several calling conventions and
   ROM-shaped calls can arrive in either. AAPCS has one: the receiver is always
   r0, which is the register argument every probe falls back to. So the "slot"
   handed back here holds NULL above it, and every probe takes the register.
   A real function with the signature the port's own files declare it with. */
void *_AddressOfReturnAddress(void);

#ifdef __cplusplus
}
#endif

#endif
