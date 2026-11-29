// Gate S: __try/__except on the POSIX host (port/posix/include/windows.h,
// port/posix/seh_posix.cpp). The per-actor quarantine
// (port/unmatched/func_02043fdc_hostcopy.cpp) depends on exactly these
// behaviours, so each one is proved here with a real fault, not a simulation.
#include "hal/port_seh.h"

#include <cstdio>

static int g_failures;
#define CHECK(cond)                                                            \
    do {                                                                       \
        if (!(cond)) {                                                         \
            ++g_failures;                                                      \
            std::fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); \
        }                                                                      \
    } while (0)

static int *volatile g_null;                 // volatile: keep the load real
static volatile int g_sink;

__attribute__((noinline)) static void touch_null() { g_sink = *g_null; }

static int filter_av(EXCEPTION_POINTERS *ep, ULONG_PTR *addr) {
    *addr = ep->ExceptionRecord->ExceptionInformation[1];
    return ep->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION
               ? EXCEPTION_EXECUTE_HANDLER
               : EXCEPTION_CONTINUE_SEARCH;
}

static void test_fault_caught() {
    volatile int reached_after = 0, handled = 0;
    ULONG_PTR addr = 1;
    PORT_SEH_TRY {
        touch_null();
        reached_after = 1;
    } PORT_SEH_EXCEPT (filter_av(GetExceptionInformation(), &addr)) {
        handled = 1;
    }
    CHECK(handled == 1);
    CHECK(reached_after == 0);
    CHECK(addr == 0);                                    // the null it read
}

static void test_no_fault_no_handler() {
    volatile int body = 0, handled = 0;
    PORT_SEH_TRY {
        body = 1;
    } PORT_SEH_EXCEPT (EXCEPTION_EXECUTE_HANDLER) {
        handled = 1;
    }
    CHECK(body == 1 && handled == 0);
}

static void test_continue_search_reaches_outer() {
    volatile int inner_filter = 0, outer = 0, inner_handler = 0;
    PORT_SEH_TRY {
        PORT_SEH_TRY {
            touch_null();
        } PORT_SEH_EXCEPT (inner_filter = 1, EXCEPTION_CONTINUE_SEARCH) {
            inner_handler = 1;
        }
    } PORT_SEH_EXCEPT (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION) {
        outer = 1;
    }
    CHECK(inner_filter == 1 && inner_handler == 0 && outer == 1);
}

static void test_raise() {
    volatile DWORD code = 0;
    volatile ULONG_PTR arg = 0;
    const ULONG_PTR args[1] = {0x1234};
    PORT_SEH_TRY {
        RaiseException(0xE0000001u, 0, 1, args);
    } PORT_SEH_EXCEPT (EXCEPTION_EXECUTE_HANDLER) {
        code = GetExceptionCode();
        arg = GetExceptionInformation()->ExceptionRecord->ExceptionInformation[0];
    }
    CHECK(code == 0xE0000001u && arg == 0x1234);
}

static void test_break_leaves_the_loop() {
    volatile int iterations = 0;
    for (int i = 0; i < 10; ++i) {
        ++iterations;
        PORT_SEH_TRY {
            if (i == 2) break;                           // the user's loop
        } PORT_SEH_EXCEPT (EXCEPTION_EXECUTE_HANDLER) {
        }
    }
    CHECK(iterations == 3);
}

static void test_many_faults() {
    // The quarantine can fire every frame: the chain must not leak.
    int caught = 0;
    for (int i = 0; i < 1000; ++i) {
        PORT_SEH_TRY {
            touch_null();
        } PORT_SEH_EXCEPT (EXCEPTION_EXECUTE_HANDLER) {
            ++caught;
        }
    }
    CHECK(caught == 1000);
}

int main() {
    test_fault_caught();
    test_no_fault_no_handler();
    test_continue_search_reaches_outer();
    test_raise();
    test_break_leaves_the_loop();
    test_many_faults();
    // After all that, a fault inside a fresh frame must still be caught.
    test_fault_caught();
    if (g_failures) {
        std::fprintf(stderr, "smoke_seh: %d FAILURE(S)\n", g_failures);
        return 1;
    }
    std::printf("smoke_seh: all checks passed (fault, nesting, RaiseException, "
                "break, 1000 faults)\n");
    return 0;
}
