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

#define WINAPI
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

/* ---- handles: nothing creates a kernel object on this host ----------------- */
static inline BOOL CloseHandle(HANDLE) { return TRUE; }
static inline DWORD WaitForSingleObject(HANDLE, DWORD) { return WAIT_FAILED; }
static inline BOOL SetEvent(HANDLE) { return FALSE; }
static inline BOOL ResetEvent(HANDLE) { return FALSE; }
static inline HANDLE CreateEventA(LPSECURITY_ATTRIBUTES, BOOL, BOOL, LPCSTR) { return NULL; }

/* ---- modules: the Windows DLLs are absent here ----------------------------- */
static inline HMODULE LoadLibraryA(LPCSTR) { return NULL; }
static inline HMODULE LoadLibraryExA(LPCSTR, HANDLE, DWORD) { return NULL; }
static inline HMODULE GetModuleHandleA(LPCSTR) { return NULL; }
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

/* __try { body } __except (filter) { handler }, on sigsetjmp/siglongjmp. The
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
#define __try if (sm64ds_seh_scope sm64ds_seh_s_; sigsetjmp(sm64ds_seh_s_.f.jb, 1) == 0)
#define __except(...) else if (sm64ds_seh_decide(&sm64ds_seh_s_, (int)(__VA_ARGS__)))
#define GetExceptionCode() (sm64ds_seh_s_.f.rec.ExceptionCode)
#define GetExceptionInformation() (&sm64ds_seh_s_.f.ptrs)
#endif

#endif /* SM64DS_POSIX_WINDOWS_H */
