/* <tlhelp32.h> for the POSIX host: the toolhelp snapshot the port uses to list
   its own threads for a crash report. CreateToolhelp32Snapshot answers
   INVALID_HANDLE_VALUE here, so that report has no thread list. */
#ifndef SM64DS_POSIX_TLHELP32_H
#define SM64DS_POSIX_TLHELP32_H
#include <windows.h>
#define TH32CS_SNAPTHREAD 0x4u
#define TH32CS_SNAPMODULE 0x8u
#define TH32CS_SNAPMODULE32 0x10u
#define TH32CS_SNAPPROCESS 0x2u
typedef struct tagTHREADENTRY32 {
    DWORD dwSize, cntUsage, th32ThreadID, th32OwnerProcessID;
    LONG tpBasePri, tpDeltaPri;
    DWORD dwFlags;
} THREADENTRY32;
typedef struct tagMODULEENTRY32 {
    DWORD dwSize, th32ModuleID, th32ProcessID, GlblcntUsage, ProccntUsage;
    BYTE *modBaseAddr;
    DWORD modBaseSize;
    HMODULE hModule;
    char szModule[256];
    char szExePath[MAX_PATH];
} MODULEENTRY32;
static inline HANDLE CreateToolhelp32Snapshot(DWORD, DWORD) { return INVALID_HANDLE_VALUE; }
static inline BOOL Thread32First(HANDLE, THREADENTRY32 *) { return FALSE; }
static inline BOOL Thread32Next(HANDLE, THREADENTRY32 *) { return FALSE; }
static inline BOOL Module32First(HANDLE, MODULEENTRY32 *) { return FALSE; }
static inline BOOL Module32Next(HANDLE, MODULEENTRY32 *) { return FALSE; }
static inline HANDLE OpenThread(DWORD, BOOL, DWORD) { return NULL; }
#define THREAD_ALL_ACCESS 0x1FFFFFu
#define THREAD_GET_CONTEXT 0x8u
#define THREAD_SUSPEND_RESUME 0x2u
#define THREAD_QUERY_INFORMATION 0x40u
#endif
