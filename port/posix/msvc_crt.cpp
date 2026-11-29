// The out-of-line half of port/posix/msvc_crt.h.
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

extern "C" {

static void *const sm64ds_crt_null_ret_slot[2] = {nullptr, nullptr};

__attribute__((noinline)) void *_AddressOfReturnAddress(void) {
    return const_cast<void **>(sm64ds_crt_null_ret_slot);
}

int sm64ds_crt_stricmp(const char *a, const char *b) { return strcasecmp(a, b); }
int sm64ds_crt_strnicmp(const char *a, const char *b, size_t n) { return strncasecmp(a, b, n); }
int sm64ds_crt_mkdir(const char *path) { return mkdir(path, 0755); }
int sm64ds_crt_rmdir(const char *path) { return rmdir(path); }
int sm64ds_crt_chdir(const char *path) { return chdir(path); }
char *sm64ds_crt_getcwd(char *buf, int cap) { return getcwd(buf, cap > 0 ? (size_t)cap : 0); }

// _putenv("NAME=value") sets, _putenv("NAME=") removes. putenv keeps the
// caller's buffer, so the assignment is split and handed to setenv instead.
int sm64ds_crt_putenv(const char *assignment) {
    const char *eq = assignment ? strchr(assignment, '=') : nullptr;
    if (!eq || eq == assignment) return -1;
    char name[256];
    size_t n = (size_t)(eq - assignment);
    if (n >= sizeof name) return -1;
    memcpy(name, assignment, n);
    name[n] = 0;
    return eq[1] ? setenv(name, eq + 1, 1) : unsetenv(name);
}

int sm64ds_crt_putenv_s(const char *name, const char *value) {
    return (value && *value) ? setenv(name, value, 1) : unsetenv(name);
}

}  // extern "C"
