/* STRUCTURED EXCEPTION HANDLING, SPELLED FOR EVERY HOST.
 *
 *     PORT_SEH_TRY { body } PORT_SEH_EXCEPT (filter) { handler }
 *
 * is MSVC's __try / __except on Windows, unchanged. On the POSIX host it is the
 * sigsetjmp/siglongjmp emulation in port/posix/include/windows.h
 * (port/posix/seh_posix.cpp): a fault inside the body (SIGSEGV, SIGBUS, SIGFPE,
 * SIGILL) or a RaiseException reaches the filter with GetExceptionCode() and
 * GetExceptionInformation() describing it, exactly as on Windows. It is not
 * spelled `__try` there because libstdc++ uses that name itself. Locals that
 * the body changes and the handler reads must be volatile, as with any setjmp.
 */
#ifndef PORT_HAL_PORT_SEH_H
#define PORT_HAL_PORT_SEH_H

#include <windows.h>

#if defined(SM64DS_HOST_POSIX)
#define PORT_SEH_TRY SM64DS_SEH_TRY
#define PORT_SEH_EXCEPT SM64DS_SEH_EXCEPT
#else
#define PORT_SEH_TRY __try
#define PORT_SEH_EXCEPT __except
#endif

#endif
