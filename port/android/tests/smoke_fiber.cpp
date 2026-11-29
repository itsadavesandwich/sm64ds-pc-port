// Gate F: the fiber seam on bionic (port/android/fiber_posix.*) and the
// host/game handoff ntr::rt_run builds on it. No ROM, no game code: it proves
// the contract the game relies on -- strictly one fiber running at a time,
// switches in program order, a parked fiber retired cleanly, and rt_run's
// frame loop handing control back exactly once per rt_vblank_wait.
#include "android/fiber_posix.h"
#include "ntr/mmio.h"
#include "ntr/rt.h"

#include <atomic>
#include <cstdio>
#include <cstdint>
#include <vector>

static int g_failures;
#define CHECK(cond)                                                            \
    do {                                                                       \
        if (!(cond)) {                                                         \
            ++g_failures;                                                      \
            std::fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); \
        }                                                                      \
    } while (0)

// ---- 1. ping-pong through three fibers ------------------------------------
static sm64ds_fiber *g_host, *g_a, *g_b;
static std::atomic<int> g_running{0};   // must never exceed 1
static int g_max_running;
static std::vector<int> g_order;
static const int kRounds = 2000;

static void enter() {
    const int n = g_running.fetch_add(1) + 1;
    if (n > g_max_running) g_max_running = n;
}
static void leave() { g_running.fetch_sub(1); }

static void fiber_a(void *) {
    for (;;) {
        enter(); g_order.push_back(1); leave();
        sm64ds_fiber_switch(g_b);
    }
}
static void fiber_b(void *) {
    for (;;) {
        enter(); g_order.push_back(2); leave();
        sm64ds_fiber_switch(g_host);
    }
}

static void test_pingpong() {
    g_host = sm64ds_fiber_convert_thread();
    CHECK(g_host && sm64ds_fiber_current() == g_host);
    CHECK(sm64ds_fiber_convert_thread() == g_host);       // idempotent
    g_a = sm64ds_fiber_create(256 * 1024, fiber_a, nullptr);
    g_b = sm64ds_fiber_create(256 * 1024, fiber_b, nullptr);
    CHECK(g_a && g_b);
    for (int i = 0; i < kRounds; ++i) {
        enter(); g_order.push_back(0); leave();
        sm64ds_fiber_switch(g_a);                         // host -> a -> b -> host
    }
    CHECK(sm64ds_fiber_current() == g_host);
    CHECK(g_max_running == 1);
    CHECK((int)g_order.size() == kRounds * 3);
    bool ordered = true;
    for (size_t i = 0; i < g_order.size(); ++i)
        if (g_order[i] != (int)(i % 3)) ordered = false;
    CHECK(ordered);
    sm64ds_fiber_delete(g_a);                             // parked: retired
    sm64ds_fiber_delete(g_b);
}

// ---- 2. rt_run: the game fiber and the frame loop -------------------------
static uint64_t g_game_waits;
static uint64_t g_hook_frames;
static bool g_vblank_seen_by_hook = true;

static void fake_game() {
    for (;;) {
        ++g_game_waits;
        ntr::rt_vblank_wait();     // back to the host for one frame
    }
}
static bool hook(uint64_t frame) {
    ++g_hook_frames;
    // rt_vblank_wait raised IF bit 0 before yielding; rt_run clears it after us.
    if (!(*reinterpret_cast<volatile uint32_t *>(0x04000214u) & 1u))
        g_vblank_seen_by_hook = false;
    return frame < 120;            // stop after 120 frames
}

static int g_short_frames;
static void short_game() {
    for (int i = 0; i < 5; ++i) {
        ++g_short_frames;
        ntr::rt_vblank_wait();
    }
    // returning ends the game: rt_run must notice and come back
}

static void test_rt_run() {
    const uint64_t frames = ntr::rt_run(fake_game, hook, 0);
    CHECK(frames == 120);
    CHECK(g_hook_frames == 120);
    CHECK(g_game_waits == 120);
    CHECK(g_vblank_seen_by_hook);

    const uint64_t f2 = ntr::rt_run(short_game, nullptr, 1000);
    CHECK(g_short_frames == 5);
    CHECK(f2 == 5);
}

int main() {
    test_pingpong();
    test_rt_run();
    if (g_failures) {
        std::fprintf(stderr, "smoke_fiber: %d FAILURE(S)\n", g_failures);
        return 1;
    }
    std::printf("smoke_fiber: all checks passed (%d-round ping-pong, rt_run 120 "
                "frames + early return, %llu switches)\n",
                kRounds, sm64ds_fiber_switches());
    return 0;
}
