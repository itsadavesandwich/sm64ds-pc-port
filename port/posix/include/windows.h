/* <windows.h> FOR THE POSIX HOST.
 *
 * About fifty port files are written straight against Win32 (tests/walk_window.cpp
 * alone is twenty thousand lines with no platform guard). Forking each one would
 * make every upstream bump a merge, so this host gets one header instead, on the
 * include path only for it (port/posix/posix.cmake). Two kinds of entry:
 *
 *  - CORE calls get a real POSIX implementation with the Win32 meaning: clocks,
 *    sleep, critical sections, interlocked ops, environment, files, memory,
 *    thread and process ids, last-error.
 *  - THE WINDOWS GUI AND DRIVERS are absent: LoadLibraryA / GetModuleHandleA
 *    return NULL and GetProcAddress returns NULL. The port already loads user32,
 *    gdi32, d3d11, dxgi, xinput and friends at run time and copes with a failed
 *    load, so on this host those paths simply never run. The replacements
 *    (window, renderer, input, audio) arrive as their own seams.
 *
 * Only what the port calls is here; a new call fails to compile, which is the
 * point. docs/POSIX_HOST.md, "windows.h audit", has the list and the rulings.
 */
#ifndef SM64DS_POSIX_WINDOWS_H
#define SM64DS_POSIX_WINDOWS_H

#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif
#include <errno.h>
#include <stddef.h>
#include <fcntl.h>
#include <limits.h>
#include <pthread.h>
#include <sched.h>
#include <setjmp.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- types --------------------------------------------------------------- */
typedef int BOOL;
typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef unsigned long DWORD;
typedef unsigned long long DWORD64;
typedef unsigned long long ULONGLONG;
typedef long long LONGLONG;
typedef long LONG;
typedef unsigned long ULONG;
typedef unsigned int UINT;
typedef int INT;
typedef short SHORT;
typedef unsigned short USHORT;
typedef char CHAR;
typedef unsigned char UCHAR;
typedef wchar_t WCHAR;
typedef float FLOAT;
typedef uintptr_t ULONG_PTR, DWORD_PTR, UINT_PTR, SIZE_T;
typedef intptr_t LONG_PTR, INT_PTR, SSIZE_T;
typedef void VOID;
typedef void *PVOID, *LPVOID, *HANDLE, *HMODULE, *HINSTANCE, *HWND, *HDC, *HKEY,
             *HGLOBAL, *HLOCAL, *HICON, *HCURSOR, *HBRUSH, *HMENU, *HMONITOR,
             *HBITMAP, *HGDIOBJ, *FARPROC, *HRGN, *HFONT;
typedef const void *LPCVOID;
typedef char *LPSTR, *PSTR;
typedef const char *LPCSTR, *PCSTR;
typedef wchar_t *LPWSTR;
typedef const wchar_t *LPCWSTR;
typedef DWORD *LPDWORD, *PDWORD;
typedef BYTE *LPBYTE, *PBYTE;
typedef LONG *PLONG;
typedef BOOL *LPBOOL;
typedef long HRESULT;
typedef uint8_t UINT8;
typedef uint16_t UINT16;
typedef uint32_t UINT32;
typedef int32_t INT32;
typedef uint64_t UINT64;
typedef int64_t INT64;
typedef ULONG_PTR WPARAM;
typedef LONG_PTR LPARAM, LRESULT;
typedef WORD ATOM;

typedef union _LARGE_INTEGER {
    struct { DWORD LowPart; LONG HighPart; };
    struct { DWORD LowPart; LONG HighPart; } u;
    LONGLONG QuadPart;
} LARGE_INTEGER, *PLARGE_INTEGER;
typedef union _ULARGE_INTEGER {
    struct { DWORD LowPart; DWORD HighPart; };
    ULONGLONG QuadPart;
} ULARGE_INTEGER;
typedef struct _FILETIME { DWORD dwLowDateTime, dwHighDateTime; } FILETIME, *LPFILETIME;
typedef struct _SYSTEMTIME {
    WORD wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds;
} SYSTEMTIME, *LPSYSTEMTIME;
typedef struct tagPOINT { LONG x, y; } POINT, *LPPOINT;
typedef struct tagRECT { LONG left, top, right, bottom; } RECT, *LPRECT;
typedef struct _SYSTEM_INFO {
    WORD wProcessorArchitecture, wReserved;
    DWORD dwPageSize;
    LPVOID lpMinimumApplicationAddress, lpMaximumApplicationAddress;
    DWORD_PTR dwActiveProcessorMask;
    DWORD dwNumberOfProcessors, dwProcessorType, dwAllocationGranularity;
    WORD wProcessorLevel, wProcessorRevision;
} SYSTEM_INFO, *LPSYSTEM_INFO;
typedef struct _MEMORY_BASIC_INFORMATION {
    PVOID BaseAddress, AllocationBase;
    DWORD AllocationProtect;
    SIZE_T RegionSize;
    DWORD State, Protect, Type;
} MEMORY_BASIC_INFORMATION, *PMEMORY_BASIC_INFORMATION;
typedef struct _SECURITY_ATTRIBUTES {
    DWORD nLength; LPVOID lpSecurityDescriptor; BOOL bInheritHandle;
} SECURITY_ATTRIBUTES, *LPSECURITY_ATTRIBUTES;

typedef struct _GUID {
    unsigned int Data1;
    unsigned short Data2, Data3;
    unsigned char Data4[8];
} GUID, IID, CLSID, *LPGUID;
#ifdef __cplusplus
typedef const GUID &REFGUID;
typedef const IID &REFIID;
typedef const CLSID &REFCLSID;
#else
typedef const GUID *REFGUID;
typedef const IID *REFIID;
typedef const CLSID *REFCLSID;
#endif
#define FIELD_OFFSET(type, field) ((LONG)offsetof(type, field))
#define WINAPI
typedef BOOL (*WNDENUMPROC)(HWND, LPARAM);
#define APIENTRY
#define CALLBACK
#define NTAPI
#define WINAPIV
#ifndef __stdcall
#define __stdcall
#endif
#ifndef __cdecl
#define __cdecl
#endif
#define TRUE 1
#define FALSE 0
#define INFINITE 0xFFFFFFFFu
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#ifndef MAX_PATH
#define MAX_PATH 260
#endif
#define S_OK ((HRESULT)0)
#define E_FAIL ((HRESULT)0x80004005L)
#define SUCCEEDED(hr) (((HRESULT)(hr)) >= 0)
#define FAILED(hr) (((HRESULT)(hr)) < 0)
#define LOWORD(l) ((WORD)(((DWORD_PTR)(l)) & 0xffff))
#define HIWORD(l) ((WORD)((((DWORD_PTR)(l)) >> 16) & 0xffff))
#define MAKELONG(a, b) ((LONG)(((WORD)(a)) | ((DWORD)((WORD)(b))) << 16))
#define UNREFERENCED_PARAMETER(p) (void)(p)
#define WAIT_OBJECT_0 0u
#define WAIT_TIMEOUT 258u
#define WAIT_FAILED 0xFFFFFFFFu
#define ERROR_SUCCESS 0L
#define ERROR_FILE_NOT_FOUND 2L
#define ERROR_ALREADY_EXISTS 183L
#define ERROR_ALREADY_FIBER 1280L
#define ERROR_ENVVAR_NOT_FOUND 203L

/* ---- last error: errno ---------------------------------------------------- */
static inline DWORD GetLastError(void) { return (DWORD)errno; }
static inline void SetLastError(DWORD e) { errno = (int)e; }

/* ---- time ----------------------------------------------------------------- */
static inline uint64_t sm64ds_win_mono_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}
/* The counter ticks in nanoseconds; callers divide by the frequency. */
static inline BOOL QueryPerformanceCounter(LARGE_INTEGER *c) {
    c->QuadPart = (LONGLONG)sm64ds_win_mono_ns();
    return TRUE;
}
static inline BOOL QueryPerformanceFrequency(LARGE_INTEGER *f) {
    f->QuadPart = 1000000000LL;
    return TRUE;
}
static inline DWORD GetTickCount(void) { return (DWORD)(sm64ds_win_mono_ns() / 1000000ull); }
static inline ULONGLONG GetTickCount64(void) { return sm64ds_win_mono_ns() / 1000000ull; }
static inline void Sleep(DWORD ms) {
    struct timespec ts;
    ts.tv_sec = (time_t)(ms / 1000u);
    ts.tv_nsec = (long)(ms % 1000u) * 1000000L;
    while (nanosleep(&ts, &ts) != 0 && errno == EINTR) {
    }
}
static inline void GetLocalTime(SYSTEMTIME *st) {
    struct timespec ts;
    struct tm tmv;
    clock_gettime(CLOCK_REALTIME, &ts);
    localtime_r(&ts.tv_sec, &tmv);
    st->wYear = (WORD)(tmv.tm_year + 1900);
    st->wMonth = (WORD)(tmv.tm_mon + 1);
    st->wDayOfWeek = (WORD)tmv.tm_wday;
    st->wDay = (WORD)tmv.tm_mday;
    st->wHour = (WORD)tmv.tm_hour;
    st->wMinute = (WORD)tmv.tm_min;
    st->wSecond = (WORD)tmv.tm_sec;
    st->wMilliseconds = (WORD)(ts.tv_nsec / 1000000L);
}
static inline void GetSystemTime(SYSTEMTIME *st) { GetLocalTime(st); }
/* 100 ns ticks since 1601-01-01, as Win32 counts. */
static inline void GetSystemTimeAsFileTime(FILETIME *ft) {
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    ULONGLONG t = (ULONGLONG)ts.tv_sec * 10000000ull + (ULONGLONG)ts.tv_nsec / 100ull +
                  116444736000000000ull;
    ft->dwLowDateTime = (DWORD)t;
    ft->dwHighDateTime = (DWORD)(t >> 32);
}
typedef UINT MMRESULT;
static inline MMRESULT timeBeginPeriod(UINT) { return 0; }
static inline MMRESULT timeEndPeriod(UINT) { return 0; }
static inline DWORD timeGetTime(void) { return GetTickCount(); }

/* ---- critical sections: recursive mutexes ---------------------------------- */
typedef struct _CRITICAL_SECTION { pthread_mutex_t m; } CRITICAL_SECTION, *LPCRITICAL_SECTION;
static inline void InitializeCriticalSection(CRITICAL_SECTION *cs) {
    pthread_mutexattr_t a;
    pthread_mutexattr_init(&a);
    pthread_mutexattr_settype(&a, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init(&cs->m, &a);
    pthread_mutexattr_destroy(&a);
}
static inline BOOL InitializeCriticalSectionAndSpinCount(CRITICAL_SECTION *cs, DWORD) {
    InitializeCriticalSection(cs);
    return TRUE;
}
static inline void EnterCriticalSection(CRITICAL_SECTION *cs) { pthread_mutex_lock(&cs->m); }
static inline BOOL TryEnterCriticalSection(CRITICAL_SECTION *cs) { return pthread_mutex_trylock(&cs->m) == 0; }
static inline void LeaveCriticalSection(CRITICAL_SECTION *cs) { pthread_mutex_unlock(&cs->m); }
static inline void DeleteCriticalSection(CRITICAL_SECTION *cs) { pthread_mutex_destroy(&cs->m); }

/* ---- interlocked: sequentially consistent, as on x86 ----------------------- */
static inline LONG InterlockedIncrement(volatile LONG *p) { return __atomic_add_fetch(p, 1, __ATOMIC_SEQ_CST); }
static inline LONG InterlockedDecrement(volatile LONG *p) { return __atomic_sub_fetch(p, 1, __ATOMIC_SEQ_CST); }
static inline LONG InterlockedExchange(volatile LONG *p, LONG v) { return __atomic_exchange_n(p, v, __ATOMIC_SEQ_CST); }
static inline LONG InterlockedExchangeAdd(volatile LONG *p, LONG v) { return __atomic_fetch_add(p, v, __ATOMIC_SEQ_CST); }
static inline LONG InterlockedCompareExchange(volatile LONG *p, LONG xchg, LONG cmp) {
    __atomic_compare_exchange_n(p, &cmp, xchg, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    return cmp;
}
static inline PVOID InterlockedCompareExchangePointer(PVOID volatile *p, PVOID xchg, PVOID cmp) {
    __atomic_compare_exchange_n(p, &cmp, xchg, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    return cmp;
}
static inline PVOID InterlockedExchangePointer(PVOID volatile *p, PVOID v) { return __atomic_exchange_n(p, v, __ATOMIC_SEQ_CST); }
#define _InterlockedIncrement InterlockedIncrement
#define _InterlockedDecrement InterlockedDecrement
#define _InterlockedExchange InterlockedExchange
#define _InterlockedCompareExchange InterlockedCompareExchange
#define MemoryBarrier() __atomic_thread_fence(__ATOMIC_SEQ_CST)
#define YieldProcessor() __asm__ __volatile__("yield")

/* ---- process and thread identity ------------------------------------------ */
static inline DWORD GetCurrentThreadId(void) { return (DWORD)gettid(); }
static inline DWORD GetCurrentProcessId(void) { return (DWORD)getpid(); }
static inline HANDLE GetCurrentProcess(void) { return (HANDLE)(intptr_t)-1; }
static inline HANDLE GetCurrentThread(void) { return (HANDLE)(intptr_t)-2; }
static inline BOOL SwitchToThread(void) { return sched_yield() == 0; }
static inline BOOL SetThreadPriority(HANDLE, int) { return TRUE; }
static inline int GetThreadPriority(HANDLE) { return 0; }
static inline BOOL SetPriorityClass(HANDLE, DWORD) { return TRUE; }
static inline DWORD_PTR SetThreadAffinityMask(HANDLE, DWORD_PTR m) { return m; }
static inline BOOL GetProcessAffinityMask(HANDLE, DWORD_PTR *p, DWORD_PTR *s) {
    cpu_set_t set;
    DWORD_PTR m = 0;
    CPU_ZERO(&set);
    if (sched_getaffinity(0, sizeof set, &set) == 0)
        for (unsigned i = 0; i < sizeof(DWORD_PTR) * 8 && i < CPU_SETSIZE; ++i)
            if (CPU_ISSET(i, &set)) m |= (DWORD_PTR)1 << i;
    *p = *s = m;
    return m != 0;
}
static inline void GetSystemInfo(SYSTEM_INFO *si) {
    memset(si, 0, sizeof *si);
    si->dwPageSize = (DWORD)sysconf(_SC_PAGESIZE);
    si->dwAllocationGranularity = 0x10000;
    si->dwNumberOfProcessors = (DWORD)sysconf(_SC_NPROCESSORS_ONLN);
    si->lpMinimumApplicationAddress = (LPVOID)0x10000;
    si->lpMaximumApplicationAddress = (LPVOID)0xBFFFFFFF;
}
static inline BOOL GetProcessTimes(HANDLE, FILETIME *c, FILETIME *e, FILETIME *k, FILETIME *u) {
    struct timespec ts;
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts);
    ULONGLONG t = (ULONGLONG)ts.tv_sec * 10000000ull + (ULONGLONG)ts.tv_nsec / 100ull;
    memset(c, 0, sizeof *c);
    memset(e, 0, sizeof *e);
    memset(k, 0, sizeof *k);
    u->dwLowDateTime = (DWORD)t;
    u->dwHighDateTime = (DWORD)(t >> 32);
    return TRUE;
}
static inline void ExitProcess(UINT code) { exit((int)code); }
static inline BOOL TerminateProcess(HANDLE, UINT code) { _exit((int)code); }

/* ---- kernel objects: threads and events (port/posix/win32_posix.cpp) ------- */
typedef DWORD(WINAPI *LPTHREAD_START_ROUTINE)(LPVOID);
HANDLE CreateThread(LPSECURITY_ATTRIBUTES, SIZE_T stack, LPTHREAD_START_ROUTINE fn, LPVOID arg,
                    DWORD flags, LPDWORD id);
HANDLE CreateEventA(LPSECURITY_ATTRIBUTES, BOOL manual_reset, BOOL initial, LPCSTR);
BOOL SetEvent(HANDLE);
BOOL ResetEvent(HANDLE);
DWORD WaitForSingleObject(HANDLE, DWORD ms);
BOOL CloseHandle(HANDLE);
BOOL GetExitCodeThread(HANDLE, LPDWORD);
/* Suspending another thread has no POSIX equivalent; callers treat -1 as
   failure, which is what Win32 returns for a thread it cannot suspend. */
static inline DWORD SuspendThread(HANDLE) { return (DWORD)-1; }
static inline DWORD ResumeThread(HANDLE) { return (DWORD)-1; }
#define DUPLICATE_SAME_ACCESS 2u
static inline BOOL DuplicateHandle(HANDLE, HANDLE src, HANDLE, HANDLE *dst, DWORD, BOOL, DWORD) {
    *dst = src;
    return TRUE;
}
#define STILL_ACTIVE 259u

/* ---- modules: the Windows DLLs are absent here ----------------------------- */
static inline HMODULE LoadLibraryA(LPCSTR) { return NULL; }
static inline HMODULE LoadLibraryExA(LPCSTR, HANDLE, DWORD) { return NULL; }
/* The executable itself is the one module there is: GetModuleHandleA(NULL)
   answers a small PE header that describes this ELF image (one executable
   section spanning its code), so the port's image-walking diagnostics work.
   Any named module (user32.dll, ...) is absent. */
HMODULE sm64ds_win_self_module(void);
static inline HMODULE GetModuleHandleA(LPCSTR name) { return name ? NULL : sm64ds_win_self_module(); }
static inline FARPROC GetProcAddress(HMODULE, LPCSTR) { return NULL; }
static inline BOOL FreeLibrary(HMODULE) { return TRUE; }
static inline DWORD GetModuleFileNameA(HMODULE, LPSTR buf, DWORD cap) {
    ssize_t n = cap ? readlink("/proc/self/exe", buf, cap - 1) : -1;
    if (n < 0) { if (cap) buf[0] = 0; return 0; }
    buf[n] = 0;
    return (DWORD)n;
}

/* ---- environment ----------------------------------------------------------- */
static inline DWORD GetEnvironmentVariableA(LPCSTR name, LPSTR buf, DWORD cap) {
    const char *v = getenv(name);
    size_t n;
    if (!v) { errno = ERROR_ENVVAR_NOT_FOUND; return 0; }
    n = strlen(v);
    if (n + 1 > cap) return (DWORD)(n + 1);
    memcpy(buf, v, n + 1);
    return (DWORD)n;
}
static inline BOOL SetEnvironmentVariableA(LPCSTR name, LPCSTR value) {
    return (value ? setenv(name, value, 1) : unsetenv(name)) == 0;
}
static inline LPSTR GetEnvironmentStringsA(void) {
    static char empty[2] = {0, 0};
    return empty;
}
static inline BOOL FreeEnvironmentStringsA(LPSTR) { return TRUE; }

/* ---- memory ---------------------------------------------------------------- */
#define MEM_COMMIT 0x1000u
#define MEM_RESERVE 0x2000u
#define MEM_DECOMMIT 0x4000u
#define MEM_RELEASE 0x8000u
#define MEM_FREE 0x10000u
#define MEM_PRIVATE 0x20000u
#define MEM_MAPPED 0x40000u
#define MEM_IMAGE 0x1000000u
#define MEM_WRITE_WATCH 0x200000u
#define PAGE_NOACCESS 0x01u
#define PAGE_READONLY 0x02u
#define PAGE_READWRITE 0x04u
#define PAGE_EXECUTE_READ 0x20u
#define PAGE_EXECUTE_READWRITE 0x40u
#define PAGE_GUARD 0x100u
static inline int sm64ds_win_prot(DWORD p) {
    if (p & (PAGE_READWRITE | PAGE_EXECUTE_READWRITE)) return PROT_READ | PROT_WRITE;
    if (p & (PAGE_READONLY | PAGE_EXECUTE_READ)) return PROT_READ;
    return PROT_NONE;
}
/* A fixed address is only taken if it is free (MAP_FIXED_NOREPLACE) and the
   result is checked, exactly as VirtualAlloc refuses an occupied range. */
static inline LPVOID VirtualAlloc(LPVOID at, SIZE_T size, DWORD type, DWORD prot) {
    int flags = MAP_PRIVATE | MAP_ANONYMOUS | (at ? MAP_FIXED_NOREPLACE : 0);
    void *p;
    if (!(type & (MEM_RESERVE | MEM_COMMIT))) return NULL;
    p = mmap(at, size, sm64ds_win_prot(prot), flags, -1, 0);
    if (p == MAP_FAILED) return NULL;
    if (at && p != at) { munmap(p, size); errno = EEXIST; return NULL; }
    return p;
}
static inline BOOL VirtualFree(LPVOID p, SIZE_T size, DWORD type) {
    if (type & MEM_RELEASE) {
        /* Win32 releases the whole reservation with size 0; munmap needs a size,
           so a size-0 release can only be honoured by the callers that pass one. */
        return size ? munmap(p, size) == 0 : TRUE;
    }
    return madvise(p, size, MADV_DONTNEED) == 0;
}
static inline BOOL VirtualProtect(LPVOID p, SIZE_T size, DWORD prot, DWORD *old) {
    if (old) *old = PAGE_READWRITE;
    return mprotect(p, size, sm64ds_win_prot(prot)) == 0;
}
/* From /proc/self/maps: the mapping holding `a`, or the free gap before the next. */
static inline SIZE_T VirtualQuery(LPCVOID a, MEMORY_BASIC_INFORMATION *mbi, SIZE_T len) {
    uintptr_t addr = (uintptr_t)a, gap_lo = 0, lo, hi;
    char line[512], perms[8];
    FILE *f;
    if (len < sizeof *mbi) return 0;
    memset(mbi, 0, sizeof *mbi);
    f = fopen("/proc/self/maps", "re");
    if (!f) return 0;
    while (fgets(line, sizeof line, f)) {
        unsigned long l = 0, h = 0;
        if (sscanf(line, "%lx-%lx %7s", &l, &h, perms) < 3) continue;
        lo = l; hi = h;
        if (addr < lo) break;
        if (addr < hi) {
            fclose(f);
            mbi->BaseAddress = mbi->AllocationBase = (PVOID)lo;
            mbi->RegionSize = hi - lo;
            mbi->State = MEM_COMMIT;
            mbi->Type = strchr(line, '/') ? MEM_IMAGE : MEM_PRIVATE;
            mbi->Protect = perms[1] == 'w' ? PAGE_READWRITE : perms[0] == 'r' ? PAGE_READONLY : PAGE_NOACCESS;
            mbi->AllocationProtect = mbi->Protect;
            return sizeof *mbi;
        }
        gap_lo = hi;
    }
    fclose(f);
    mbi->BaseAddress = (PVOID)(addr & ~(uintptr_t)0xFFF);
    mbi->AllocationBase = (PVOID)gap_lo;
    mbi->RegionSize = 0x1000;
    mbi->State = MEM_FREE;
    mbi->Protect = PAGE_NOACCESS;
    return sizeof *mbi;
}
/* Probes the range by asking the kernel to copy out of it: a bad page fails the
   write with EFAULT instead of faulting this process. */
static inline BOOL sm64ds_win_bad_ptr(const void *p, uintptr_t n) {
    int fd[2];
    BOOL bad = FALSE;
    if (!p) return TRUE;
    if (!n) return FALSE;
    if (pipe2(fd, O_CLOEXEC | O_NONBLOCK) != 0) return FALSE;
    while (n) {
        uintptr_t chunk = n > 4096 ? 4096 : n;
        if (write(fd[1], p, chunk) < 0) {
            if (errno == EFAULT) bad = TRUE;
            break;
        }
        {   char sink[4096];
            while (read(fd[0], sink, sizeof sink) > 0) {
            }
        }
        p = (const char *)p + chunk;
        n -= chunk;
    }
    close(fd[0]);
    close(fd[1]);
    return bad;
}
static inline BOOL IsBadReadPtr(const void *p, UINT_PTR n) { return sm64ds_win_bad_ptr(p, n); }
static inline BOOL IsBadWritePtr(LPVOID p, UINT_PTR n) { return sm64ds_win_bad_ptr(p, n); }
static inline BOOL IsBadCodePtr(FARPROC p) { return sm64ds_win_bad_ptr((const void *)p, 4); }
static inline BOOL FlushInstructionCache(HANDLE, LPCVOID p, SIZE_T n) {
    __builtin___clear_cache((char *)p, (char *)p + n);
    return TRUE;
}

/* ---- files ----------------------------------------------------------------- */
#define GENERIC_READ 0x80000000u
#define GENERIC_WRITE 0x40000000u
#define FILE_SHARE_READ 1u
#define FILE_SHARE_WRITE 2u
#define CREATE_NEW 1u
#define CREATE_ALWAYS 2u
#define OPEN_EXISTING 3u
#define OPEN_ALWAYS 4u
#define TRUNCATE_EXISTING 5u
#define FILE_ATTRIBUTE_NORMAL 0x80u
#define FILE_ATTRIBUTE_DIRECTORY 0x10u
#define FILE_FLAG_WRITE_THROUGH 0x80000000u
#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFu
#define MOVEFILE_REPLACE_EXISTING 1u
#define MOVEFILE_WRITE_THROUGH 8u
/* A file HANDLE is the descriptor plus one, so a NULL never names a file. */
static inline HANDLE CreateFileA(LPCSTR path, DWORD access, DWORD, LPSECURITY_ATTRIBUTES, DWORD disp,
                                 DWORD, HANDLE) {
    int fl = (access & GENERIC_WRITE) ? ((access & GENERIC_READ) ? O_RDWR : O_WRONLY) : O_RDONLY;
    int fd;
    switch (disp) {
        case CREATE_NEW: fl |= O_CREAT | O_EXCL; break;
        case CREATE_ALWAYS: fl |= O_CREAT | O_TRUNC; break;
        case OPEN_ALWAYS: fl |= O_CREAT; break;
        case TRUNCATE_EXISTING: fl |= O_TRUNC; break;
        default: break;
    }
    fd = open(path, fl | O_CLOEXEC, 0644);
    return fd < 0 ? INVALID_HANDLE_VALUE : (HANDLE)(intptr_t)(fd + 1);
}
static inline int sm64ds_win_fd(HANDLE h) { return (int)(intptr_t)h - 1; }
static inline BOOL WriteFile(HANDLE h, LPCVOID p, DWORD n, LPDWORD done, LPVOID) {
    ssize_t r = write(sm64ds_win_fd(h), p, n);
    if (done) *done = r < 0 ? 0 : (DWORD)r;
    return r >= 0;
}
static inline BOOL ReadFile(HANDLE h, LPVOID p, DWORD n, LPDWORD done, LPVOID) {
    ssize_t r = read(sm64ds_win_fd(h), p, n);
    if (done) *done = r < 0 ? 0 : (DWORD)r;
    return r >= 0;
}
static inline BOOL FlushFileBuffers(HANDLE h) { return fsync(sm64ds_win_fd(h)) == 0; }
static inline DWORD GetFileAttributesA(LPCSTR path) {
    struct stat st;
    if (stat(path, &st) != 0) return INVALID_FILE_ATTRIBUTES;
    return S_ISDIR(st.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
}
static inline BOOL CreateDirectoryA(LPCSTR path, LPSECURITY_ATTRIBUTES) {
    if (mkdir(path, 0755) == 0) return TRUE;
    if (errno == EEXIST) errno = ERROR_ALREADY_EXISTS;
    return FALSE;
}
static inline BOOL DeleteFileA(LPCSTR path) { return unlink(path) == 0; }
static inline BOOL MoveFileExA(LPCSTR from, LPCSTR to, DWORD) { return rename(from, to) == 0; }
static inline DWORD GetTempPathA(DWORD cap, LPSTR buf) {
    const char *t = getenv("TMPDIR");
    size_t n;
    if (!t || !*t) t = "/tmp";
    n = strlen(t);
    if (n + 2 > cap) return (DWORD)(n + 2);
    memcpy(buf, t, n);
    buf[n] = '/';
    buf[n + 1] = 0;
    return (DWORD)(n + 1);
}
static inline DWORD GetCurrentDirectoryA(DWORD cap, LPSTR buf) {
    return getcwd(buf, cap) ? (DWORD)strlen(buf) : 0;
}

/* ---- debug output ---------------------------------------------------------- */
static inline void OutputDebugStringA(LPCSTR s) { fputs(s, stderr); }
static inline BOOL IsDebuggerPresent(void) { return FALSE; }
static inline void DebugBreak(void) { __builtin_trap(); }

/* ---- the Windows GUI: there is none on this host --------------------------- */
#define MB_OK 0u
#define MB_ICONERROR 0x10u
#define MB_ICONWARNING 0x30u
#define MB_ICONINFORMATION 0x40u
#define MB_TOPMOST 0x40000u
#define MB_SETFOREGROUND 0x10000u
static inline int MessageBoxA(HWND, LPCSTR text, LPCSTR caption, UINT) {
    fprintf(stderr, "[%s] %s\n", caption ? caption : "message", text ? text : "");
    return 1;
}
static inline SHORT GetAsyncKeyState(int) { return 0; }
static inline SHORT GetKeyState(int) { return 0; }

/* ---- strings ------------------------------------------------------------- */
typedef char *LPCH;
static inline LPSTR lstrcpyA(LPSTR d, LPCSTR s) { return strcpy(d, s); }
static inline LPSTR lstrcatA(LPSTR d, LPCSTR s) { return strcat(d, s); }
/* Copies at most n-1 characters and always terminates, as Win32 does. */
static inline LPSTR lstrcpynA(LPSTR d, LPCSTR s, int n) {
    if (n <= 0) return d;
    strncpy(d, s, (size_t)n - 1);
    d[n - 1] = 0;
    return d;
}
static inline int lstrlenA(LPCSTR s) { return s ? (int)strlen(s) : 0; }
static inline int lstrcmpiA(LPCSTR a, LPCSTR b) { return strcasecmp(a, b); }
#define ERROR_FILE_EXISTS 80L
#define ERROR_ACCESS_DENIED 5L
#define ERROR_PATH_NOT_FOUND 3L

/* ---- more files ------------------------------------------------------------ */
#define FILE_BEGIN 0u
#define FILE_CURRENT 1u
#define FILE_END 2u
#define INVALID_SET_FILE_POINTER 0xFFFFFFFFu
static inline BOOL GetFileSizeEx(HANDLE h, LARGE_INTEGER *sz) {
    struct stat st;
    if (fstat(sm64ds_win_fd(h), &st) != 0) return FALSE;
    sz->QuadPart = (LONGLONG)st.st_size;
    return TRUE;
}
static inline DWORD GetFileSize(HANDLE h, LPDWORD high) {
    LARGE_INTEGER sz;
    if (!GetFileSizeEx(h, &sz)) return 0xFFFFFFFFu;
    if (high) *high = (DWORD)(sz.QuadPart >> 32);
    return (DWORD)sz.QuadPart;
}
static inline DWORD SetFilePointer(HANDLE h, LONG lo, PLONG hi, DWORD how) {
    off_t off = (off_t)lo;
    off_t r;
    if (hi) off |= (off_t)*hi << 32;
    r = lseek(sm64ds_win_fd(h), off, how == FILE_END ? SEEK_END : how == FILE_CURRENT ? SEEK_CUR : SEEK_SET);
    if (r < 0) return INVALID_SET_FILE_POINTER;
    if (hi) *hi = (LONG)((long long)r >> 32);
    return (DWORD)r;
}
static inline LONG CompareFileTime(const FILETIME *a, const FILETIME *b) {
    ULONGLONG x = ((ULONGLONG)a->dwHighDateTime << 32) | a->dwLowDateTime;
    ULONGLONG y = ((ULONGLONG)b->dwHighDateTime << 32) | b->dwLowDateTime;
    return x < y ? -1 : x > y ? 1 : 0;
}
typedef struct _WIN32_FIND_DATAA {
    DWORD dwFileAttributes;
    FILETIME ftCreationTime, ftLastAccessTime, ftLastWriteTime;
    DWORD nFileSizeHigh, nFileSizeLow, dwReserved0, dwReserved1;
    CHAR cFileName[MAX_PATH];
    CHAR cAlternateFileName[14];
} WIN32_FIND_DATAA, *LPWIN32_FIND_DATAA;
/* "dir\\pattern" with * and ? in the last component (port/posix/win32_posix.cpp). */
HANDLE FindFirstFileA(LPCSTR pattern, WIN32_FIND_DATAA *out);
BOOL FindNextFileA(HANDLE, WIN32_FIND_DATAA *out);
BOOL FindClose(HANDLE);

/* ---- console ------------------------------------------------------------- */
#define STD_INPUT_HANDLE ((DWORD)-10)
#define STD_OUTPUT_HANDLE ((DWORD)-11)
#define STD_ERROR_HANDLE ((DWORD)-12)
#define CTRL_C_EVENT 0u
#define CTRL_BREAK_EVENT 1u
#define CTRL_CLOSE_EVENT 2u
#define CTRL_LOGOFF_EVENT 5u
#define CTRL_SHUTDOWN_EVENT 6u
typedef BOOL(WINAPI *PHANDLER_ROUTINE)(DWORD);
static inline HANDLE GetStdHandle(DWORD which) {
    int fd = which == STD_INPUT_HANDLE ? 0 : which == STD_OUTPUT_HANDLE ? 1 : 2;
    return (HANDLE)(intptr_t)(fd + 1);
}
/* Ctrl-C ends the process the POSIX way; there is no close/logoff event. */
static inline BOOL SetConsoleCtrlHandler(PHANDLER_ROUTINE, BOOL) { return TRUE; }

/* ---- the thread's stack bounds (the TEB's NT_TIB) -------------------------- */
typedef struct _NT_TIB {
    PVOID ExceptionList, StackBase, StackLimit, SubSystemTib, FiberData, ArbitraryUserPointer;
    struct _NT_TIB *Self;
} NT_TIB;
/* StackBase is the high end, StackLimit the low end, as on Windows. */
NT_TIB *sm64ds_win_current_tib(void);
#define NtCurrentTeb() ((void *)sm64ds_win_current_tib())

/* ---- stack traces ---------------------------------------------------------- */
typedef ULONG *PULONG;
USHORT CaptureStackBackTrace(ULONG skip, ULONG count, PVOID *frames, PULONG hash);

/* ---- the PE image (see GetModuleHandleA) ----------------------------------- */
#define IMAGE_DOS_SIGNATURE 0x5A4Du
#define IMAGE_NT_SIGNATURE 0x00004550u
#define IMAGE_SIZEOF_SHORT_NAME 8
#define IMAGE_SCN_CNT_CODE 0x00000020u
#define IMAGE_SCN_MEM_EXECUTE 0x20000000u
#define IMAGE_SCN_MEM_READ 0x40000000u
#define IMAGE_SCN_MEM_WRITE 0x80000000u
#define IMAGE_NUMBEROF_DIRECTORY_ENTRIES 16
typedef struct _IMAGE_DOS_HEADER {
    WORD e_magic, e_cblp, e_cp, e_crlc, e_cparhdr, e_minalloc, e_maxalloc, e_ss, e_sp, e_csum,
         e_ip, e_cs, e_lfarlc, e_ovno, e_res[4], e_oemid, e_oeminfo, e_res2[10];
    LONG e_lfanew;
} IMAGE_DOS_HEADER, *PIMAGE_DOS_HEADER;
typedef struct _IMAGE_FILE_HEADER {
    WORD Machine, NumberOfSections;
    DWORD TimeDateStamp, PointerToSymbolTable, NumberOfSymbols;
    WORD SizeOfOptionalHeader, Characteristics;
} IMAGE_FILE_HEADER;
typedef struct _IMAGE_DATA_DIRECTORY { DWORD VirtualAddress, Size; } IMAGE_DATA_DIRECTORY;
typedef struct _IMAGE_OPTIONAL_HEADER32 {
    WORD Magic;
    BYTE MajorLinkerVersion, MinorLinkerVersion;
    DWORD SizeOfCode, SizeOfInitializedData, SizeOfUninitializedData, AddressOfEntryPoint,
          BaseOfCode, BaseOfData, ImageBase, SectionAlignment, FileAlignment;
    WORD MajorOperatingSystemVersion, MinorOperatingSystemVersion, MajorImageVersion,
         MinorImageVersion, MajorSubsystemVersion, MinorSubsystemVersion;
    DWORD Win32VersionValue, SizeOfImage, SizeOfHeaders, CheckSum;
    WORD Subsystem, DllCharacteristics;
    DWORD SizeOfStackReserve, SizeOfStackCommit, SizeOfHeapReserve, SizeOfHeapCommit,
          LoaderFlags, NumberOfRvaAndSizes;
    IMAGE_DATA_DIRECTORY DataDirectory[IMAGE_NUMBEROF_DIRECTORY_ENTRIES];
} IMAGE_OPTIONAL_HEADER32, IMAGE_OPTIONAL_HEADER;
typedef struct _IMAGE_NT_HEADERS32 {
    DWORD Signature;
    IMAGE_FILE_HEADER FileHeader;
    IMAGE_OPTIONAL_HEADER32 OptionalHeader;
} IMAGE_NT_HEADERS32, IMAGE_NT_HEADERS, *PIMAGE_NT_HEADERS32, *PIMAGE_NT_HEADERS;
typedef struct _IMAGE_SECTION_HEADER {
    BYTE Name[IMAGE_SIZEOF_SHORT_NAME];
    union { DWORD PhysicalAddress, VirtualSize; } Misc;
    DWORD VirtualAddress, SizeOfRawData, PointerToRawData, PointerToRelocations,
          PointerToLinenumbers;
    WORD NumberOfRelocations, NumberOfLinenumbers;
    DWORD Characteristics;
} IMAGE_SECTION_HEADER, *PIMAGE_SECTION_HEADER;
#define IMAGE_FIRST_SECTION(nt)                                                \
    ((PIMAGE_SECTION_HEADER)((ULONG_PTR)(nt) + offsetof(IMAGE_NT_HEADERS32, OptionalHeader) + \
                             ((PIMAGE_NT_HEADERS32)(nt))->FileHeader.SizeOfOptionalHeader))

/* ---- system information ---------------------------------------------------- */
typedef struct _MEMORYSTATUSEX {
    DWORD dwLength, dwMemoryLoad;
    ULONGLONG ullTotalPhys, ullAvailPhys, ullTotalPageFile, ullAvailPageFile, ullTotalVirtual,
              ullAvailVirtual, ullAvailExtendedVirtual;
} MEMORYSTATUSEX, *LPMEMORYSTATUSEX;
typedef struct _SYSTEM_POWER_STATUS {
    BYTE ACLineStatus, BatteryFlag, BatteryLifePercent, SystemStatusFlag;
    DWORD BatteryLifeTime, BatteryFullLifeTime;
} SYSTEM_POWER_STATUS, *LPSYSTEM_POWER_STATUS;
#define PAGE_EXECUTE 0x10u
#define PAGE_EXECUTE_WRITECOPY 0x80u
#define PAGE_WRITECOPY 0x08u
#define CONTEXT_INTEGER 0x10002u

/* ---- the Windows GUI's types (no window exists on this host) --------------- */
typedef LRESULT(CALLBACK *WNDPROC)(HWND, UINT, WPARAM, LPARAM);
typedef struct tagMSG {
    HWND hwnd;
    UINT message;
    WPARAM wParam;
    LPARAM lParam;
    DWORD time;
    POINT pt;
} MSG, *LPMSG;
typedef struct tagWNDCLASSA {
    UINT style;
    WNDPROC lpfnWndProc;
    int cbClsExtra, cbWndExtra;
    HINSTANCE hInstance;
    HICON hIcon;
    HCURSOR hCursor;
    HBRUSH hbrBackground;
    LPCSTR lpszMenuName, lpszClassName;
} WNDCLASSA;
typedef struct tagBITMAPINFOHEADER {
    DWORD biSize;
    LONG biWidth, biHeight;
    WORD biPlanes, biBitCount;
    DWORD biCompression, biSizeImage;
    LONG biXPelsPerMeter, biYPelsPerMeter;
    DWORD biClrUsed, biClrImportant;
} BITMAPINFOHEADER;
typedef struct tagRGBQUAD { BYTE rgbBlue, rgbGreen, rgbRed, rgbReserved; } RGBQUAD;
typedef struct tagBITMAPINFO { BITMAPINFOHEADER bmiHeader; RGBQUAD bmiColors[1]; } BITMAPINFO;
typedef struct tagMONITORINFO { DWORD cbSize; RECT rcMonitor, rcWork; DWORD dwFlags; } MONITORINFO;
typedef struct tagWINDOWPLACEMENT {
    UINT length, flags, showCmd;
    POINT ptMinPosition, ptMaxPosition;
    RECT rcNormalPosition;
} WINDOWPLACEMENT;
typedef struct _devicemodeA {
    BYTE dmDeviceName[32];
    WORD dmSpecVersion, dmDriverVersion, dmSize, dmDriverExtra;
    DWORD dmFields;
    POINT dmPosition;
    DWORD dmDisplayOrientation, dmDisplayFixedOutput;
    short dmColor, dmDuplex, dmYResolution, dmTTOption, dmCollate;
    BYTE dmFormName[32];
    WORD dmLogPixels;
    DWORD dmBitsPerPel, dmPelsWidth, dmPelsHeight, dmDisplayFlags, dmDisplayFrequency;
    DWORD dmICMMethod, dmICMIntent, dmMediaType, dmDitherType, dmReserved1, dmReserved2,
          dmPanningWidth, dmPanningHeight;
} DEVMODEA;
#define ENUM_CURRENT_SETTINGS ((DWORD)-1)
#define MONITOR_DEFAULTTONULL 0u
#define MONITOR_DEFAULTTOPRIMARY 1u
#define MONITOR_DEFAULTTONEAREST 2u
#define MONITORINFOF_PRIMARY 1u
#define VK_LBUTTON 0x01
#define VK_RBUTTON 0x02
#define VK_MBUTTON 0x04
#define VK_BACK 0x08
#define VK_TAB 0x09
#define VK_RETURN 0x0D
#define VK_SHIFT 0x10
#define VK_CONTROL 0x11
#define VK_MENU 0x12
#define VK_PAUSE 0x13
#define VK_ESCAPE 0x1B
#define VK_SPACE 0x20
#define VK_PRIOR 0x21
#define VK_NEXT 0x22
#define VK_END 0x23
#define VK_HOME 0x24
#define VK_LEFT 0x25
#define VK_UP 0x26
#define VK_RIGHT 0x27
#define VK_DOWN 0x28
#define VK_INSERT 0x2D
#define VK_DELETE 0x2E
#define VK_F1 0x70
#define VK_F2 0x71
#define VK_F3 0x72
#define VK_F4 0x73
#define VK_F5 0x74
#define VK_F6 0x75
#define VK_F7 0x76
#define VK_F8 0x77
#define VK_F9 0x78
#define VK_F10 0x79
#define VK_F11 0x7A
#define VK_F12 0x7B
#define VK_LSHIFT 0xA0
#define VK_RSHIFT 0xA1
#define VK_LCONTROL 0xA2
#define VK_RCONTROL 0xA3
#define VK_OEM_PLUS 0xBB
#define VK_OEM_MINUS 0xBD

/* ---- fibers: port/posix/fiber_posix.h ------------------------------------- */
typedef void(WINAPI *LPFIBER_START_ROUTINE)(LPVOID);
#ifdef __cplusplus
}
#endif
#include "../fiber_posix.h"
#ifdef __cplusplus
extern "C" {
#endif
static inline LPVOID ConvertThreadToFiber(LPVOID) { return sm64ds_fiber_convert_thread(); }
static inline BOOL ConvertFiberToThread(void) { sm64ds_fiber_unconvert_thread(); return TRUE; }
static inline LPVOID GetCurrentFiber(void) { return sm64ds_fiber_current(); }
static inline LPVOID CreateFiber(SIZE_T stack, LPFIBER_START_ROUTINE fn, LPVOID arg) {
    return sm64ds_fiber_create(stack, (void (*)(void *))fn, arg);
}
static inline void SwitchToFiber(LPVOID f) { sm64ds_fiber_switch((sm64ds_fiber *)f); }
static inline void DeleteFiber(LPVOID f) { sm64ds_fiber_delete((sm64ds_fiber *)f); }

/* ---- more time ------------------------------------------------------------- */
static inline void GetSystemTimePreciseAsFileTime(FILETIME *ft) { GetSystemTimeAsFileTime(ft); }
static inline BOOL GetThreadTimes(HANDLE, FILETIME *c, FILETIME *e, FILETIME *k, FILETIME *u) {
    struct timespec ts;
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts);
    ULONGLONG t = (ULONGLONG)ts.tv_sec * 10000000ull + (ULONGLONG)ts.tv_nsec / 100ull;
    memset(c, 0, sizeof *c); memset(e, 0, sizeof *e); memset(k, 0, sizeof *k);
    u->dwLowDateTime = (DWORD)t;
    u->dwHighDateTime = (DWORD)(t >> 32);
    return TRUE;
}
typedef void(CALLBACK *PTIMERAPCROUTINE)(LPVOID, DWORD, DWORD);
#define TIMER_ALL_ACCESS 0x1F0003u
#define EVENT_MODIFY_STATE 0x2u
/* No named kernel objects and no high-resolution waitable timer here: both
   report absence, and the pacer falls back to its own sleep. */
static inline HANDLE OpenEventA(DWORD, BOOL, LPCSTR) { return NULL; }
static inline HANDLE CreateWaitableTimerExW(LPSECURITY_ATTRIBUTES, LPCWSTR, DWORD, DWORD) { return NULL; }
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x2u
static inline BOOL SetWaitableTimer(HANDLE, const LARGE_INTEGER *, LONG, PTIMERAPCROUTINE, LPVOID, BOOL) { return FALSE; }
#define THREAD_PRIORITY_NORMAL 0
#define THREAD_PRIORITY_ABOVE_NORMAL 1
#define THREAD_PRIORITY_HIGHEST 2
#define THREAD_PRIORITY_TIME_CRITICAL 15

/* ---- processes ------------------------------------------------------------- */
extern char **environ;
#define _environ environ
typedef struct _STARTUPINFOA {
    DWORD cb;
    LPSTR lpReserved, lpDesktop, lpTitle;
    DWORD dwX, dwY, dwXSize, dwYSize, dwXCountChars, dwYCountChars, dwFillAttribute, dwFlags;
    WORD wShowWindow, cbReserved2;
    LPBYTE lpReserved2;
    HANDLE hStdInput, hStdOutput, hStdError;
} STARTUPINFOA;
typedef struct _PROCESS_INFORMATION {
    HANDLE hProcess, hThread;
    DWORD dwProcessId, dwThreadId;
} PROCESS_INFORMATION;
#define STARTF_USESHOWWINDOW 0x1u
static inline BOOL GetExitCodeProcess(HANDLE, LPDWORD code) { *code = 0; return FALSE; }
static inline void GetStartupInfoA(STARTUPINFOA *si) { memset(si, 0, sizeof *si); si->cb = sizeof *si; }
/* Relaunching through CreateProcessA is a Windows-console convenience (the
   debug menu's level row); on this host it reports failure and the caller
   stays in the running process. */
static inline BOOL CreateProcessA(LPCSTR, LPSTR, LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES, BOOL,
                                  DWORD, LPVOID, LPCSTR, STARTUPINFOA *, PROCESS_INFORMATION *pi) {
    if (pi) memset(pi, 0, sizeof *pi);
    errno = ENOSYS;
    return FALSE;
}
/* Only this process's own memory is ever read here; a bad range fails, as it
   does on Windows, instead of faulting. */
static inline BOOL ReadProcessMemory(HANDLE, LPCVOID from, LPVOID to, SIZE_T n, SIZE_T *done) {
    if (sm64ds_win_bad_ptr(from, n)) { if (done) *done = 0; return FALSE; }
    memcpy(to, from, n);
    if (done) *done = n;
    return TRUE;
}

/* ---- the Windows GUI, continued: messages, styles and input ---------------- */
typedef VOID(CALLBACK *TIMERPROC)(HWND, UINT, UINT_PTR, DWORD);
typedef struct tagMINMAXINFO { POINT ptReserved, ptMaxSize, ptMaxPosition, ptMinTrackSize, ptMaxTrackSize; } MINMAXINFO;
typedef struct tagMOUSEINPUT { LONG dx, dy; DWORD mouseData, dwFlags, time; ULONG_PTR dwExtraInfo; } MOUSEINPUT;
typedef struct tagKEYBDINPUT { WORD wVk, wScan; DWORD dwFlags, time; ULONG_PTR dwExtraInfo; } KEYBDINPUT;
typedef struct tagINPUT { DWORD type; union { MOUSEINPUT mi; KEYBDINPUT ki; }; } INPUT;
#define INPUT_MOUSE 0u
#define INPUT_KEYBOARD 1u
#define MOUSEEVENTF_LEFTDOWN 0x0002u
#define MOUSEEVENTF_LEFTUP 0x0004u
#define WM_DESTROY 0x0002
#define WM_MOVE 0x0003
#define WM_SIZE 0x0005
#define WM_SETFOCUS 0x0007
#define WM_KILLFOCUS 0x0008
#define WM_PAINT 0x000F
#define WM_QUIT 0x0012
#define WM_ERASEBKGND 0x0014
#define WM_GETMINMAXINFO 0x0024
#define WM_NCLBUTTONDOWN 0x00A1
#define WM_NCLBUTTONUP 0x00A2
#define WM_KEYDOWN 0x0100
#define WM_KEYUP 0x0101
#define WM_CHAR 0x0102
#define WM_SYSKEYDOWN 0x0104
#define WM_SYSKEYUP 0x0105
#define WM_TIMER 0x0113
#define WM_ENTERMENULOOP 0x0211
#define WM_EXITMENULOOP 0x0212
#define WM_MOUSEMOVE 0x0200
#define WM_LBUTTONDOWN 0x0201
#define WM_LBUTTONUP 0x0202
#define WM_RBUTTONDOWN 0x0204
#define WM_RBUTTONUP 0x0205
#define WM_MBUTTONDOWN 0x0207
#define WM_MBUTTONUP 0x0208
#define WM_MOUSEWHEEL 0x020A
#define WM_XBUTTONDOWN 0x020B
#define WM_XBUTTONUP 0x020C
#define WM_SIZING 0x0214
#define WM_CAPTURECHANGED 0x0215
#define WM_DEVICECHANGE 0x0219
#define WM_ENTERSIZEMOVE 0x0231
#define WM_EXITSIZEMOVE 0x0232
#define WM_APP 0x8000
#define WHEEL_DELTA 120
#define MK_LBUTTON 0x0001
#define HTCAPTION 2
#define PM_NOREMOVE 0x0000u
#define PM_REMOVE 0x0001u
#define CS_OWNDC 0x0020u
#define CW_USEDEFAULT ((int)0x80000000)
#define GWL_STYLE (-16)
#define GWL_EXSTYLE (-20)
#define HWND_TOP ((HWND)0)
#define IDC_ARROW ((LPCSTR)(uintptr_t)32512)
#define WS_POPUP 0x80000000u
#define WS_VISIBLE 0x10000000u
#define WS_OVERLAPPEDWINDOW 0x00CF0000u
#define WS_EX_NOACTIVATE 0x08000000u
#define SW_HIDE 0
#define SW_SHOWNORMAL 1
#define SW_SHOWMINIMIZED 2
#define SW_SHOWMAXIMIZED 3
#define SW_SHOWNOACTIVATE 4
#define SW_SHOW 5
#define SW_MINIMIZE 6
#define SW_SHOWMINNOACTIVE 7
#define SW_SHOWNA 8
#define SW_RESTORE 9
#define SWP_NOSIZE 0x0001u
#define SWP_NOMOVE 0x0002u
#define SWP_NOZORDER 0x0004u
#define SWP_FRAMECHANGED 0x0020u
#define SWP_NOOWNERZORDER 0x0200u
#define BI_RGB 0L
#define DIB_RGB_COLORS 0u
#define SRCCOPY 0x00CC0020u
#define BLACKNESS 0x00000042u
#define VK_CAPITAL 0x14
#define VK_NUMPAD0 0x60
#define VK_NUMPAD1 0x61
#define VK_NUMPAD2 0x62
#define VK_NUMPAD3 0x63
#define VK_NUMPAD4 0x64
#define VK_NUMPAD5 0x65
#define VK_NUMPAD6 0x66
#define VK_NUMPAD7 0x67
#define VK_NUMPAD8 0x68
#define VK_NUMPAD9 0x69
#define VK_MULTIPLY 0x6A
#define VK_ADD 0x6B
#define VK_SUBTRACT 0x6D
#define VK_DECIMAL 0x6E
#define VK_DIVIDE 0x6F
#define VK_F24 0x87
#define VK_LMENU 0xA4
#define VK_RMENU 0xA5
#define VK_OEM_1 0xBA
#define VK_OEM_COMMA 0xBC
#define VK_OEM_PERIOD 0xBE
#define VK_OEM_2 0xBF
#define VK_OEM_3 0xC0
#define VK_OEM_4 0xDB
#define VK_OEM_5 0xDC
#define VK_OEM_6 0xDD
#define VK_OEM_7 0xDE

/* ---- structured exception handling ---------------------------------------- */
#define EXCEPTION_ACCESS_VIOLATION 0xC0000005u
#define EXCEPTION_ILLEGAL_INSTRUCTION 0xC000001Du
#define EXCEPTION_INT_DIVIDE_BY_ZERO 0xC0000094u
#define EXCEPTION_STACK_OVERFLOW 0xC00000FDu
#define EXCEPTION_BREAKPOINT 0x80000003u
#define EXCEPTION_SINGLE_STEP 0x80000004u
#define EXCEPTION_DATATYPE_MISALIGNMENT 0x80000002u
#define EXCEPTION_NONCONTINUABLE 0x1u
#define EXCEPTION_EXECUTE_HANDLER 1
#define EXCEPTION_CONTINUE_SEARCH 0
#define EXCEPTION_CONTINUE_EXECUTION (-1)
#define EXCEPTION_MAXIMUM_PARAMETERS 15
typedef struct _EXCEPTION_RECORD {
    DWORD ExceptionCode, ExceptionFlags;
    struct _EXCEPTION_RECORD *ExceptionRecord;
    PVOID ExceptionAddress;
    DWORD NumberParameters;
    ULONG_PTR ExceptionInformation[EXCEPTION_MAXIMUM_PARAMETERS];
} EXCEPTION_RECORD, *PEXCEPTION_RECORD;
/* The x86 register names the port's filters print, filled with the nearest ARM
   register (Eip = pc, Esp = sp, Ebp = fp, Eax..Edx = r0..r3). They are for
   diagnostics only on this host; nothing here can resume at a changed context. */
#define CONTEXT_DEBUG_REGISTERS 0x10010u
#define CONTEXT_CONTROL 0x10001u
#define CONTEXT_FULL 0x10007u
typedef struct _CONTEXT {
    DWORD ContextFlags;
    DWORD Dr0, Dr1, Dr2, Dr3, Dr6, Dr7;
    DWORD Edi, Esi, Ebx, Edx, Ecx, Eax, Ebp, Eip, SegCs, EFlags, Esp, SegSs;
    /* The x64 names the fault reporter's non-x86 branch reads: same values. */
    DWORD64 Rip, Rsp, Rbp;
} CONTEXT, *PCONTEXT, *LPCONTEXT;
typedef struct _EXCEPTION_POINTERS {
    PEXCEPTION_RECORD ExceptionRecord;
    PCONTEXT ContextRecord;
} EXCEPTION_POINTERS, *PEXCEPTION_POINTERS, *LPEXCEPTION_POINTERS;
typedef LONG(WINAPI *PVECTORED_EXCEPTION_HANDLER)(EXCEPTION_POINTERS *);
typedef LONG(WINAPI *LPTOP_LEVEL_EXCEPTION_FILTER)(EXCEPTION_POINTERS *);

/* One __try scope (port/posix/seh_posix.cpp keeps the per-thread chain). */
typedef struct sm64ds_seh_frame {
    sigjmp_buf jb;
    struct sm64ds_seh_frame *prev;
    int sig;
    EXCEPTION_RECORD rec;
    CONTEXT ctx;
    EXCEPTION_POINTERS ptrs;
} sm64ds_seh_frame;
void sm64ds_seh_push(sm64ds_seh_frame *f);
void sm64ds_seh_pop(sm64ds_seh_frame *f);
/* Pops f; nonzero runs the __except body. CONTINUE_SEARCH hands the fault to
   the next frame out, or crashes normally when there is none. */
int sm64ds_seh_filter(sm64ds_seh_frame *f, int verdict);
void RaiseException(DWORD code, DWORD flags, DWORD nargs, const ULONG_PTR *args);
static inline PVOID AddVectoredExceptionHandler(ULONG, PVECTORED_EXCEPTION_HANDLER) { return NULL; }
static inline ULONG RemoveVectoredExceptionHandler(PVOID) { return 0; }
static inline LPTOP_LEVEL_EXCEPTION_FILTER SetUnhandledExceptionFilter(LPTOP_LEVEL_EXCEPTION_FILTER) { return NULL; }
/* x86 debug registers (hardware watchpoints): no equivalent from user space
   here, so reading them reports none set and writing them is refused. */
static inline BOOL GetThreadContext(HANDLE, CONTEXT *c) {
    DWORD flags = c->ContextFlags;
    memset(c, 0, sizeof *c);
    c->ContextFlags = flags;
    return TRUE;
}
static inline BOOL SetThreadContext(HANDLE, const CONTEXT *) { return FALSE; }

#ifdef __cplusplus
}

/* SM64DS_SEH_TRY { body } SM64DS_SEH_EXCEPT (filter) { handler }: MSVC's
   __try/__except on sigsetjmp/siglongjmp, spelled through port/hal/port_seh.h
   (PORT_SEH_TRY / PORT_SEH_EXCEPT) rather than as `__try` itself, because
   libstdc++ uses `__try` / `__catch` internally and a macro of that name would
   break its headers, or, included later, be silently redefined. The
   if-with-initializer keeps break and continue inside the body meaning the
   enclosing loop, as they do under MSVC. A fault inside the body (SIGSEGV,
   SIGBUS, SIGFPE, SIGILL) or a RaiseException lands in the filter with
   GetExceptionCode() / GetExceptionInformation() describing it. Locals that the
   body changes and the handler reads must be volatile, as with any setjmp. */
struct sm64ds_seh_scope {
    sm64ds_seh_frame f;
    bool live;
    sm64ds_seh_scope() : live(true) { sm64ds_seh_push(&f); }
    ~sm64ds_seh_scope() { if (live) sm64ds_seh_pop(&f); }
    sm64ds_seh_scope(const sm64ds_seh_scope &) = delete;
    sm64ds_seh_scope &operator=(const sm64ds_seh_scope &) = delete;
};
static inline bool sm64ds_seh_decide(sm64ds_seh_scope *s, int verdict) {
    s->live = false;
    return sm64ds_seh_filter(&s->f, verdict) != 0;
}
#define SM64DS_SEH_TRY if (sm64ds_seh_scope sm64ds_seh_s_; sigsetjmp(sm64ds_seh_s_.f.jb, 1) == 0)
#define SM64DS_SEH_EXCEPT(...) else if (sm64ds_seh_decide(&sm64ds_seh_s_, (int)(__VA_ARGS__)))
#define GetExceptionCode() (sm64ds_seh_s_.f.rec.ExceptionCode)
#define GetExceptionInformation() (&sm64ds_seh_s_.f.ptrs)
#endif

#endif /* SM64DS_POSIX_WINDOWS_H */
