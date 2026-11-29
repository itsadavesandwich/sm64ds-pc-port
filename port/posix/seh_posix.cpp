// SEH on the POSIX host: the runtime half of the __try/__except emulation in
// port/posix/include/windows.h.
//
// Each thread (and so each fiber, port/posix/fiber_posix.h) has its own chain of
// active __try frames, as each Win32 fiber has its own SEH chain. A fault
// signal with a frame active is turned into an EXCEPTION_RECORD on that frame
// and control jumps back to its __try, where the filter decides. With no frame
// active the signal takes whatever action was installed before this one
// (normally the default: the process dies with the usual crash), so code
// outside any __try behaves exactly as it would without this file.
#include <windows.h>

#include <pthread.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <ucontext.h>

namespace {

thread_local sm64ds_seh_frame *t_top;
pthread_once_t g_once = PTHREAD_ONCE_INIT;
const int kSignals[] = {SIGSEGV, SIGBUS, SIGFPE, SIGILL};
struct sigaction g_prev[sizeof kSignals / sizeof kSignals[0]];

DWORD code_for(int sig, int si_code) {
    switch (sig) {
        case SIGSEGV: return EXCEPTION_ACCESS_VIOLATION;
        case SIGBUS: return si_code == BUS_ADRALN ? EXCEPTION_DATATYPE_MISALIGNMENT
                                                  : EXCEPTION_ACCESS_VIOLATION;
        case SIGFPE: return EXCEPTION_INT_DIVIDE_BY_ZERO;
        default: return EXCEPTION_ILLEGAL_INSTRUCTION;
    }
}

void fill_context(CONTEXT *c, void *uc_v) {
    memset(c, 0, sizeof *c);
#if defined(__arm__)
    const ucontext_t *uc = static_cast<const ucontext_t *>(uc_v);
    const mcontext_t &m = uc->uc_mcontext;
    c->Eip = (DWORD)m.arm_pc;
    c->Esp = (DWORD)m.arm_sp;
    c->Ebp = (DWORD)m.arm_fp;
    c->Eax = (DWORD)m.arm_r0;
    c->Ecx = (DWORD)m.arm_r1;
    c->Edx = (DWORD)m.arm_r2;
    c->Ebx = (DWORD)m.arm_r3;
    c->EFlags = (DWORD)m.arm_cpsr;
#else
    (void)uc_v;
#endif
    c->ContextFlags = CONTEXT_FULL;
}

void on_fault(int sig, siginfo_t *si, void *uc) {
    sm64ds_seh_frame *f = t_top;
    if (!f) {
        // Not ours to handle: give the signal back to whoever had it.
        for (unsigned i = 0; i < sizeof kSignals / sizeof kSignals[0]; ++i)
            if (kSignals[i] == sig) sigaction(sig, &g_prev[i], nullptr);
        return;   // the faulting instruction runs again under that action
    }
    memset(&f->rec, 0, sizeof f->rec);
    f->sig = sig;
    f->rec.ExceptionCode = code_for(sig, si->si_code);
    fill_context(&f->ctx, uc);
    f->rec.ExceptionAddress = (PVOID)(uintptr_t)f->ctx.Eip;
    f->rec.NumberParameters = 2;
    f->rec.ExceptionInformation[0] = 0;   // read/write is not reported on ARM
    f->rec.ExceptionInformation[1] = (ULONG_PTR)si->si_addr;
    f->ptrs.ExceptionRecord = &f->rec;
    f->ptrs.ContextRecord = &f->ctx;
    siglongjmp(f->jb, 1);
}

void install() {
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = on_fault;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&sa.sa_mask);
    for (unsigned i = 0; i < sizeof kSignals / sizeof kSignals[0]; ++i)
        sigaction(kSignals[i], &sa, &g_prev[i]);
}

[[noreturn]] void unhandled(const sm64ds_seh_frame *f) {
    // CONTINUE_SEARCH past the last frame: the fault is unhandled. Re-deliver it
    // with the action installed before this file's, so it ends the process the
    // way it would have.
    int sig = f->sig ? f->sig : SIGABRT;
    for (unsigned i = 0; i < sizeof kSignals / sizeof kSignals[0]; ++i)
        if (kSignals[i] == sig) sigaction(sig, &g_prev[i], nullptr);
    raise(sig);
    abort();
}

}  // namespace

extern "C" {

void sm64ds_seh_push(sm64ds_seh_frame *f) {
    pthread_once(&g_once, install);
    f->prev = t_top;
    f->sig = 0;
    t_top = f;
}

void sm64ds_seh_pop(sm64ds_seh_frame *f) {
    // Frames deeper than f were abandoned by a jump past them; f is the scope
    // being left, so everything from the top down to it goes.
    if (t_top == f || !t_top) {
        t_top = f->prev;
        return;
    }
    for (sm64ds_seh_frame *p = t_top; p; p = p->prev)
        if (p == f) { t_top = f->prev; return; }
}

int sm64ds_seh_filter(sm64ds_seh_frame *f, int verdict) {
    sm64ds_seh_pop(f);
    if (verdict == EXCEPTION_EXECUTE_HANDLER || verdict > 0) return 1;
    // CONTINUE_SEARCH, and CONTINUE_EXECUTION, which cannot resume here: the
    // next frame out gets the same exception.
    sm64ds_seh_frame *next = t_top;
    if (!next) unhandled(f);
    next->sig = f->sig;
    next->rec = f->rec;
    next->ctx = f->ctx;
    next->ptrs.ExceptionRecord = &next->rec;
    next->ptrs.ContextRecord = &next->ctx;
    siglongjmp(next->jb, 1);
}

void RaiseException(DWORD code, DWORD flags, DWORD nargs, const ULONG_PTR *args) {
    sm64ds_seh_frame *f = t_top;
    if (!f) abort();
    memset(&f->rec, 0, sizeof f->rec);
    memset(&f->ctx, 0, sizeof f->ctx);
    f->sig = SIGABRT;
    f->rec.ExceptionCode = code;
    f->rec.ExceptionFlags = flags;
    f->rec.ExceptionAddress = __builtin_return_address(0);
    if (nargs > EXCEPTION_MAXIMUM_PARAMETERS) nargs = EXCEPTION_MAXIMUM_PARAMETERS;
    f->rec.NumberParameters = nargs;
    for (DWORD i = 0; i < nargs && args; ++i) f->rec.ExceptionInformation[i] = args[i];
    f->ptrs.ExceptionRecord = &f->rec;
    f->ptrs.ContextRecord = &f->ctx;
    siglongjmp(f->jb, 1);
}

}  // extern "C"
