// See fiber_posix.h. Kept dependency-free (pthreads + POSIX semaphores) so it
// links into every gate binary, the same way ntr/rt.cpp does.
#include "android/fiber_posix.h"

#include <errno.h>
#include <limits.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdio.h>
#include <stdlib.h>

#include <atomic>

struct sm64ds_fiber {
    sem_t baton;                 // posted to let this fiber run
    void (*fn)(void *);
    void *arg;
    pthread_t thread;
    bool is_thread_root;         // made by convert_thread, not create
    std::atomic<bool> retired;   // delete asked while it was parked
};

namespace {

thread_local sm64ds_fiber *t_self;      // the fiber this OS thread IS
std::atomic<unsigned long long> g_switches;

[[noreturn]] void die(const char *what) {
    fprintf(stderr, "[fiber] %s (errno %d)\n", what, errno);
    fflush(stderr);
    abort();
}

// Park until someone hands us the baton. A retired fiber never runs again: it
// ends its OS thread right here, inside the wait, which is the closest a thread
// can come to DeleteFiber's "the stack is simply gone". pthread_exit on bionic
// runs cleanup handlers and TLS destructors but no C++ unwinding, so nothing on
// the abandoned game stack is destroyed -- also what DeleteFiber does.
void park(sm64ds_fiber *self) {
    while (sem_wait(&self->baton) != 0) {
        if (errno != EINTR) die("sem_wait failed");
    }
    if (self->retired.load(std::memory_order_acquire)) {
        if (!self->is_thread_root) {
            sem_destroy(&self->baton);
            delete self;
        }
        pthread_exit(nullptr);
    }
}

void *fiber_main(void *p) {
    sm64ds_fiber *self = static_cast<sm64ds_fiber *>(p);
    t_self = self;
    park(self);                       // created parked, like CreateFiber
    self->fn(self->arg);
    // A Win32 fiber routine that returns ends its thread, and with it every
    // fiber that thread was running: there is nobody left to switch to. The
    // port's routines never return (rt.cpp's trampoline loops back to the
    // host), so reaching here is a bug worth a loud stop rather than a hang.
    die("a fiber routine returned; Win32 would have ended the thread");
}

}  // namespace

extern "C" {

sm64ds_fiber *sm64ds_fiber_convert_thread(void) {
    if (t_self) return t_self;
    sm64ds_fiber *f = new sm64ds_fiber();
    if (sem_init(&f->baton, 0, 0) != 0) die("sem_init failed");
    f->thread = pthread_self();
    f->is_thread_root = true;
    t_self = f;
    return f;
}

void sm64ds_fiber_unconvert_thread(void) {
    sm64ds_fiber *f = t_self;
    if (!f || !f->is_thread_root) return;
    t_self = nullptr;
    sem_destroy(&f->baton);
    delete f;
}

sm64ds_fiber *sm64ds_fiber_current(void) { return t_self; }

sm64ds_fiber *sm64ds_fiber_create(size_t stack_bytes, void (*fn)(void *), void *arg) {
    sm64ds_fiber *f = new sm64ds_fiber();
    if (sem_init(&f->baton, 0, 0) != 0) { delete f; return nullptr; }
    f->fn = fn;
    f->arg = arg;
    pthread_attr_t at;
    pthread_attr_init(&at);
    if (stack_bytes < PTHREAD_STACK_MIN) stack_bytes = PTHREAD_STACK_MIN;
    pthread_attr_setstacksize(&at, stack_bytes);
    pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    const int rc = pthread_create(&f->thread, &at, fiber_main, f);
    pthread_attr_destroy(&at);
    if (rc != 0) {
        sem_destroy(&f->baton);
        delete f;
        return nullptr;
    }
    return f;
}

void sm64ds_fiber_switch(sm64ds_fiber *to) {
    sm64ds_fiber *self = t_self;
    if (!self) die("SwitchToFiber from a thread that is not a fiber");
    if (to == self) return;           // Win32 allows it; it is a no-op
    g_switches.fetch_add(1, std::memory_order_relaxed);
    if (sem_post(&to->baton) != 0) die("sem_post failed");
    park(self);
}

void sm64ds_fiber_delete(sm64ds_fiber *f) {
    if (!f) return;
    if (f == t_self) {
        // DeleteFiber on the running fiber ends the calling thread (Win32).
        t_self = nullptr;
        if (!f->is_thread_root) { sem_destroy(&f->baton); delete f; }
        pthread_exit(nullptr);
    }
    // Parked elsewhere: wake it only to let it end itself. It frees its own
    // record, because it is the last one to touch it.
    f->retired.store(true, std::memory_order_release);
    if (sem_post(&f->baton) != 0) die("sem_post failed");
}

unsigned long long sm64ds_fiber_switches(void) {
    return g_switches.load(std::memory_order_relaxed);
}

}  // extern "C"
