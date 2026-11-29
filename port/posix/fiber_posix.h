/* WIN32 FIBERS ON A POSIX HOST: one OS thread per fiber, a semaphore baton.
 *
 * The port runs the game on cooperative fibers (ntr/rt.cpp: a host fiber and a
 * game fiber; hal/boot2_thread.cpp: one fiber per DS thread, up to sixteen).
 * ucontext (getcontext/makecontext/swapcontext) was removed from POSIX.1-2008
 * and some libcs do not ship it, so the same contract is kept with threads: every fiber is a pthread parked on its own semaphore, and
 * a switch posts the target's semaphore and waits on its own. Exactly one fiber
 * runs at any moment, the handoff is a full release/acquire pair (sem_post /
 * sem_wait), so the game sees the same strictly sequential world it sees on
 * Windows. docs/POSIX_HOST.md ("Fibers") has the trade-offs, including
 * the one real difference: thread_local storage is per FIBER here, where on
 * Windows all fibers of a thread share it.
 *
 * The calls mirror the Win32 ones one for one so a call site ports by renaming:
 *   ConvertThreadToFiber -> sm64ds_fiber_convert_thread (idempotent: an
 *                           already-converted thread gets its fiber back)
 *   GetCurrentFiber      -> sm64ds_fiber_current
 *   CreateFiber          -> sm64ds_fiber_create   (starts parked)
 *   SwitchToFiber        -> sm64ds_fiber_switch
 *   DeleteFiber          -> sm64ds_fiber_delete   (a parked fiber is retired
 *                           without unwinding, as DeleteFiber frees a stack)
 *   ConvertFiberToThread -> sm64ds_fiber_unconvert_thread
 */
#ifndef SM64DS_POSIX_FIBER_POSIX_H
#define SM64DS_POSIX_FIBER_POSIX_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct sm64ds_fiber sm64ds_fiber;

sm64ds_fiber *sm64ds_fiber_convert_thread(void);
void sm64ds_fiber_unconvert_thread(void);
sm64ds_fiber *sm64ds_fiber_current(void);
sm64ds_fiber *sm64ds_fiber_create(size_t stack_bytes, void (*fn)(void *), void *arg);
void sm64ds_fiber_switch(sm64ds_fiber *to);
void sm64ds_fiber_delete(sm64ds_fiber *f);
/* Switches performed so far (a cost probe for P7; never reset). */
unsigned long long sm64ds_fiber_switches(void);

#ifdef __cplusplus
}
#endif

#endif
