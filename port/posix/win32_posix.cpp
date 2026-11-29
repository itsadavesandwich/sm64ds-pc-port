// The out-of-line half of port/posix/include/windows.h: kernel objects
// (threads, events), find-file, the self-describing PE header, the thread's
// stack bounds and stack traces.
#include <windows.h>

#include <dirent.h>
#include <execinfo.h>
#include <fnmatch.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include <atomic>

namespace {

// Object handles are heap records with a tag, so they can never collide with a
// file handle (a descriptor plus one, always below 4096).
enum Kind : unsigned { kThread = 0x54485244u, kEvent = 0x45564e54u, kFind = 0x46494e44u };

struct Object {
    unsigned kind;
    pthread_mutex_t m;
    pthread_cond_t cv;
    bool signaled;          // event state, or "thread finished"
    bool manual_reset;
    // thread
    pthread_t thread;
    bool joined;
    LPTHREAD_START_ROUTINE fn;
    LPVOID arg;
    DWORD exit_code;
    std::atomic<int> refs;  // the handle, and the running thread
};

Object *as_object(HANDLE h) {
    uintptr_t v = (uintptr_t)h;
    if (v < 4096 || h == INVALID_HANDLE_VALUE) return nullptr;
    Object *o = static_cast<Object *>(h);
    return (o->kind == kThread || o->kind == kEvent) ? o : nullptr;
}

Object *new_object(unsigned kind) {
    Object *o = new Object();
    o->kind = kind;
    pthread_mutex_init(&o->m, nullptr);
    pthread_cond_init(&o->cv, nullptr);
    o->refs = 1;
    return o;
}

void release(Object *o) {
    if (o->refs.fetch_sub(1) == 1) {
        pthread_cond_destroy(&o->cv);
        pthread_mutex_destroy(&o->m);
        o->kind = 0;
        delete o;
    }
}

void *thread_main(void *p) {
    Object *o = static_cast<Object *>(p);
    DWORD rc = o->fn(o->arg);
    pthread_mutex_lock(&o->m);
    o->exit_code = rc;
    o->signaled = true;
    pthread_cond_broadcast(&o->cv);
    pthread_mutex_unlock(&o->m);
    release(o);
    return nullptr;
}

struct Find {
    unsigned kind;
    DIR *dir;
    char dirpath[PATH_MAX];
    char pattern[MAX_PATH];
};

bool find_next(Find *f, WIN32_FIND_DATAA *out) {
    while (dirent *e = readdir(f->dir)) {
        if (fnmatch(f->pattern, e->d_name, FNM_CASEFOLD) != 0) continue;
        memset(out, 0, sizeof *out);
        snprintf(out->cFileName, sizeof out->cFileName, "%s", e->d_name);
        char full[PATH_MAX + MAX_PATH + 2];
        snprintf(full, sizeof full, "%s/%s", f->dirpath, e->d_name);
        struct stat st;
        if (stat(full, &st) == 0) {
            out->dwFileAttributes = S_ISDIR(st.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
            out->nFileSizeLow = (DWORD)st.st_size;
            out->nFileSizeHigh = (DWORD)((unsigned long long)st.st_size >> 32);
            ULONGLONG t = (ULONGLONG)st.st_mtime * 10000000ull + 116444736000000000ull;
            out->ftLastWriteTime.dwLowDateTime = (DWORD)t;
            out->ftLastWriteTime.dwHighDateTime = (DWORD)(t >> 32);
        }
        return true;
    }
    return false;
}

// THE SELF-DESCRIBING IMAGE HEADER. MSVC's __ImageBase is the exe's own DOS
// header; the port walks it to ask "is this address code?" and to print
// addresses relative to the image. This builds the same shape for the ELF image
// at startup: one section, .text, from the linker's __executable_start to
// etext. RVAs are 32-bit offsets from the header's own address, so code laid
// out below the header still lands right under 32-bit wrap-around.
pthread_once_t g_self_once = PTHREAD_ONCE_INIT;

}  // namespace

struct SelfImage {
    IMAGE_DOS_HEADER dos;
    IMAGE_NT_HEADERS32 nt;
    IMAGE_SECTION_HEADER text;
};
extern "C" SelfImage sm64ds_win_self_image;
SelfImage sm64ds_win_self_image;
#define g_self sm64ds_win_self_image

extern "C" char __executable_start[];
extern "C" char etext[];
// pmf_tc.cpp and friends name MSVC's linker symbol directly; on this host it is
// the synthesized header.
extern "C" IMAGE_DOS_HEADER __ImageBase __attribute__((alias("sm64ds_win_self_image")));

namespace {
void build_self() {
    const uintptr_t base = (uintptr_t)&g_self;
    memset(&g_self, 0, sizeof g_self);
    g_self.dos.e_magic = IMAGE_DOS_SIGNATURE;
    g_self.dos.e_lfanew = (LONG)offsetof(SelfImage, nt);
    g_self.nt.Signature = IMAGE_NT_SIGNATURE;
    g_self.nt.FileHeader.NumberOfSections = 1;
    g_self.nt.FileHeader.SizeOfOptionalHeader = sizeof(IMAGE_OPTIONAL_HEADER32);
    g_self.nt.OptionalHeader.Magic = 0x10b;
    g_self.nt.OptionalHeader.ImageBase = (DWORD)base;
    g_self.nt.OptionalHeader.SizeOfImage = (DWORD)((uintptr_t)etext - base);
    memcpy(g_self.text.Name, ".text", 5);
    g_self.text.VirtualAddress = (DWORD)((uintptr_t)__executable_start - base);
    g_self.text.Misc.VirtualSize = (DWORD)((uintptr_t)etext - (uintptr_t)__executable_start);
    g_self.text.SizeOfRawData = g_self.text.Misc.VirtualSize;
    g_self.text.Characteristics = IMAGE_SCN_CNT_CODE | IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_MEM_READ;
}
__attribute__((constructor(102))) void build_self_early() { pthread_once(&g_self_once, build_self); }

thread_local NT_TIB t_tib;
thread_local bool t_tib_ready;
}  // namespace

extern "C" {

HMODULE sm64ds_win_self_module(void) {
    pthread_once(&g_self_once, build_self);
    return &g_self;
}

HANDLE CreateThread(LPSECURITY_ATTRIBUTES, SIZE_T stack, LPTHREAD_START_ROUTINE fn, LPVOID arg,
                    DWORD, LPDWORD id) {
    Object *o = new_object(kThread);
    o->fn = fn;
    o->arg = arg;
    o->exit_code = STILL_ACTIVE;
    o->refs = 2;                        // the handle and the thread
    pthread_attr_t at;
    pthread_attr_init(&at);
    if (stack) pthread_attr_setstacksize(&at, stack < PTHREAD_STACK_MIN ? PTHREAD_STACK_MIN : stack);
    const int rc = pthread_create(&o->thread, &at, thread_main, o);
    pthread_attr_destroy(&at);
    if (rc != 0) {
        o->refs = 1;
        release(o);
        return NULL;
    }
    if (id) *id = (DWORD)(uintptr_t)o;  // an id that is unique while it runs
    return o;
}

HANDLE CreateEventA(LPSECURITY_ATTRIBUTES, BOOL manual_reset, BOOL initial, LPCSTR) {
    Object *o = new_object(kEvent);
    o->manual_reset = manual_reset != 0;
    o->signaled = initial != 0;
    return o;
}

BOOL SetEvent(HANDLE h) {
    Object *o = as_object(h);
    if (!o || o->kind != kEvent) return FALSE;
    pthread_mutex_lock(&o->m);
    o->signaled = true;
    pthread_cond_broadcast(&o->cv);
    pthread_mutex_unlock(&o->m);
    return TRUE;
}

BOOL ResetEvent(HANDLE h) {
    Object *o = as_object(h);
    if (!o || o->kind != kEvent) return FALSE;
    pthread_mutex_lock(&o->m);
    o->signaled = false;
    pthread_mutex_unlock(&o->m);
    return TRUE;
}

DWORD WaitForSingleObject(HANDLE h, DWORD ms) {
    Object *o = as_object(h);
    if (!o) return WAIT_FAILED;
    pthread_mutex_lock(&o->m);
    int rc = 0;
    if (ms == INFINITE) {
        while (!o->signaled) pthread_cond_wait(&o->cv, &o->m);
    } else {
        struct timespec dl;
        clock_gettime(CLOCK_REALTIME, &dl);
        dl.tv_sec += ms / 1000u;
        dl.tv_nsec += (long)(ms % 1000u) * 1000000L;
        if (dl.tv_nsec >= 1000000000L) { dl.tv_sec += 1; dl.tv_nsec -= 1000000000L; }
        while (!o->signaled && rc == 0) rc = pthread_cond_timedwait(&o->cv, &o->m, &dl);
    }
    const bool got = o->signaled;
    if (got && o->kind == kEvent && !o->manual_reset) o->signaled = false;
    pthread_mutex_unlock(&o->m);
    if (got && o->kind == kThread && !o->joined) {
        pthread_join(o->thread, nullptr);
        o->joined = true;
    }
    return got ? WAIT_OBJECT_0 : WAIT_TIMEOUT;
}

BOOL GetExitCodeThread(HANDLE h, LPDWORD code) {
    Object *o = as_object(h);
    if (!o || o->kind != kThread) return FALSE;
    pthread_mutex_lock(&o->m);
    *code = o->exit_code;
    pthread_mutex_unlock(&o->m);
    return TRUE;
}

BOOL CloseHandle(HANDLE h) {
    if (!h || h == INVALID_HANDLE_VALUE) return FALSE;
    if (Object *o = as_object(h)) {
        if (o->kind == kThread && !o->joined) pthread_detach(o->thread);
        release(o);
        return TRUE;
    }
    if ((uintptr_t)h < 4096) return close(sm64ds_win_fd(h)) == 0;
    return FALSE;
}

HANDLE FindFirstFileA(LPCSTR pattern, WIN32_FIND_DATAA *out) {
    Find *f = new Find();
    f->kind = kFind;
    const char *slash = strrchr(pattern, '/');
    const char *bslash = strrchr(pattern, '\\');
    if (!slash || (bslash && bslash > slash)) slash = bslash;
    if (slash) {
        snprintf(f->dirpath, sizeof f->dirpath, "%.*s", (int)(slash - pattern), pattern);
        snprintf(f->pattern, sizeof f->pattern, "%s", slash + 1);
    } else {
        snprintf(f->dirpath, sizeof f->dirpath, ".");
        snprintf(f->pattern, sizeof f->pattern, "%s", pattern);
    }
    for (char *c = f->dirpath; *c; ++c)
        if (*c == '\\') *c = '/';
    if (!f->dirpath[0]) snprintf(f->dirpath, sizeof f->dirpath, "/");
    f->dir = opendir(f->dirpath);
    if (!f->dir || !find_next(f, out)) {
        if (f->dir) closedir(f->dir);
        delete f;
        errno = ERROR_FILE_NOT_FOUND;
        return INVALID_HANDLE_VALUE;
    }
    return f;
}

BOOL FindNextFileA(HANDLE h, WIN32_FIND_DATAA *out) {
    Find *f = static_cast<Find *>(h);
    return (f && f->kind == kFind && find_next(f, out)) ? TRUE : FALSE;
}

BOOL FindClose(HANDLE h) {
    Find *f = static_cast<Find *>(h);
    if (!f || h == INVALID_HANDLE_VALUE || f->kind != kFind) return FALSE;
    closedir(f->dir);
    f->kind = 0;
    delete f;
    return TRUE;
}

NT_TIB *sm64ds_win_current_tib(void) {
    if (!t_tib_ready) {
        pthread_attr_t at;
        void *lo = nullptr;
        size_t sz = 0;
        if (pthread_getattr_np(pthread_self(), &at) == 0) {
            pthread_attr_getstack(&at, &lo, &sz);
            pthread_attr_destroy(&at);
        }
        t_tib.StackLimit = lo;
        t_tib.StackBase = (char *)lo + sz;
        t_tib.Self = &t_tib;
        t_tib_ready = true;
    }
    return &t_tib;
}

USHORT CaptureStackBackTrace(ULONG skip, ULONG count, PVOID *frames, PULONG hash) {
    void *buf[128];
    int n = backtrace(buf, 128);
    int first = (int)skip + 1;          // this function's own frame
    int got = 0;
    ULONG h = 0;
    for (int i = first; i < n && got < (int)count; ++i, ++got) {
        frames[got] = buf[i];
        h += (ULONG)(uintptr_t)buf[i];
    }
    if (hash) *hash = h;
    return (USHORT)got;
}

}  // extern "C"
