# The 32-bit ARM POSIX host

This document covers running the port on a second host: 32-bit ARM Linux
(armv7-a, hard float), built with clang and lld. Everything here builds
ROM-free.

- No ROM or ROM-derived data goes in the repo or in CI. The guard in
  `.github/workflows/arm32.yml` refuses to run next to any.
- `decomp/` is never edited. Host changes to decomp files go through the port's
  patch layer (`port/decomp_patches/`).
- Host code lives in `port/posix/`, or behind `SM64DS_HOST_POSIX` next to the
  existing `_WIN32` branches, so upstream bumps rebase cleanly.
- The recovered ABI needs 4-byte pointers (`port/host_abi.h`), hence 32-bit
  ARM.

## Status

| Target | State |
|---|---|
| `smoke` (gate 1) | builds and **passes on ARM** (qemu in CI) |
| `smoke_heap` (gate 2) | builds and **passes on ARM** |
| `smoke_fiber` (gate F, new) | builds and **passes on ARM** |
| `smoke_gx`, `smoke_roots` | do not compile yet: mwcc `asm{}` blocks in `MI_Memory.c` (the `_MSC_VER` class below) |
| walk_window objects (`PORT_LINK_ONLY`) | **about 96% compile** (`port/posix/tools/ww_survey.py`; the CI `survey` job prints the current count) |
| walk_window link | blocked: `tools/facegen.py` needs MSVC's `undname.exe`, and the face/alias layer is shaped around MSVC names (below) |

Build:

```bash
cmake -S port -B build/arm32 -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=$PWD/port/posix/arm32-linux.toolchain.cmake
```

```bash
cmake --build build/arm32 --target smoke smoke_heap smoke_fiber
```

The build needs these packages (Ubuntu): `clang lld ninja-build
g++-arm-linux-gnueabihf`, plus `qemu-user-static` to run the results on x86. The
executables are static, so any Linux kernel that runs 32-bit ARM code runs
them.

---

## The DS address map

**Nothing is linker-pinned at 0x02000000.** The `/BASE /FIXED` section trick was
*tried and rejected*, as the "CLAIMING THE DS ADDRESSES" block in
`port/ntr/io.cpp` records:

> MSVC will pin an absolute VA: a `#pragma bss_seg` of 0x400000 bytes ... linking
> with `/ALIGN:0x10000 /BASE:<0x02000000 minus the section RVA> /FIXED
> /DYNAMICBASE:NO` puts that section at exactly 0x02000000 ... What kills it:
> /FIXED means the loader MAY NOT relocate ... The base has to be 0x02000000 minus
> the section's RVA, and that RVA moves whenever any preceding section changes
> size ... It covers ONE range ... So: earliest-possible RUNTIME reservation.

What the Windows build does:

1. **It reserves six DS ranges at runtime, at their literal addresses.** The
   list is `kRegions` in `io.cpp`, and the constants are in
   `ntr/include/ntr/mmio.h`:

   | Range | Base | Size | Required |
   |---|---|---|---|
   | main RAM | `0x02000000` | 4 MB | no (safety net for missed rebases) |
   | I/O registers | `0x04000000` | 8 KB | yes |
   | palettes | `0x05000000` | 2 KB | yes |
   | VRAM (all banks) | `0x06000000` | 9 MB | yes |
   | OAM | `0x07000000` | 2 KB | yes |
   | ARM7/ARM9 shared block | `0x027FF000` | 4 KB | yes |

   The reservation uses `VirtualAlloc` from a TLS callback (`.CRT$XLC`), which
   runs before the CRT, with retries, a main-RAM hole fill and an occupant
   report. The addresses must be the real DS ones because the relocated
   romdata and every overlay pointer table carry literal DS addresses.
2. **`/BASE:0x10000000 /DYNAMICBASE:NO` on walk_window only.** This places
   nothing at 0x02000000. It keeps the exe image out of the low 256 MB, so the
   loader's early heaps don't spill into 0x02000000. It also keeps the image at
   the same base on every launch, which save states need because they store
   absolute image pointers such as vtable pointers.
3. **Hosted DS globals are ordinary host symbols.** They are gathered by
   section (`.dsstate$aaa..$zzz`, `hal/dsstate_seg.h`) so a save state can
   capture them.

**POSIX host (implemented in `io.cpp`):**

- The same six ranges are reserved with `mmap(MAP_FIXED_NOREPLACE)`.
- **Each result is checked against the requested address.** Kernels before
  4.17 ignore the flag and treat the address as a hint.
- It uses the same **retry and backoff ladder** as Windows.
- Main RAM gets a **hole fill** of 64 KB `MAP_FIXED_NOREPLACE` probes.
- A lost range gets an **occupant report from `/proc/self/maps`**.
- The early claim runs from `__attribute__((constructor(101)))`, the ELF
  stand-in for the TLS callback. `SM64DS_IO_LATE=1` keeps its A/B meaning.
- Gate 1's divider test runs through the mapped I/O window at 0x04000000, so the
  map is exercised in CI.

**No copy-and-relocate step and no linker script.** No section has to sit at a DS
address, so the image can be PIE.

**Follow-ups:**

- **Save states need a base-independent pointer format**, because ASLR moves the
  image. Store image pointers as offsets from the module base and add the
  current base on load. This goes in a POSIX-only branch of the state
  writer/reader.
- **`.dsstate` as an ELF section.** Use
  `#pragma clang section bss="dsstate" data="dsstate"` with the linker's
  `__start_dsstate` / `__stop_dsstate`, in place of the `$aaa` / `$zzz`
  sentinels. `dsstate_guard.py` then reads the ELF symbol table.
- **When built as a shared library**, the constructor runs at load time, after
  the host process's own mappings exist. The retry ladder and the occupant
  report are there for that case.

## Fibers

**How the Windows build uses them:**

- **`ntr/rt.cpp`.** `rt_run` converts the host thread to a fiber and creates a
  256 KB game fiber. Each frame it switches to the game. The game runs until
  `rt_vblank_wait()` raises IF bit 0 and switches back. The host then runs 263
  scanlines of HBlank delivery, the frame hook and the IF clear.
- **`hal/boot2_thread.cpp`.** It generalises this to one fiber per DS thread
  (up to 16, the ROM's cap). `OS_SaveContext` binds a ROM thread record to the
  running fiber. `OS_LoadContext` switches to the target fiber, creating it
  lazily.
- **`tests/walk_window.cpp`.** It keeps a pump fiber for modal window drags,
  which is Windows-only.

All of it is cooperative and strictly sequential.

**POSIX host (implemented):** `port/posix/fiber_posix.{h,cpp}` provides the Win32
fiber calls one for one: convert, current, create, switch, delete, unconvert.

- **Why not ucontext.** ucontext was removed from POSIX.1-2008, and some libcs
  don't ship `swapcontext`.
- **How it works.** Every fiber is a pthread parked on its own semaphore. A
  switch posts the target's semaphore and waits on its own, a release/acquire
  pair. `DeleteFiber` on a parked fiber wakes it with a retire flag, and it
  `pthread_exit`s inside the wait, with no C++ unwinding, like
  `DeleteFiber` dropping a stack.
- **`ntr/rt.cpp`** maps the Win32 names onto these, so `rt_run` is the same loop
  on both hosts. `boot2_thread.cpp` ports the same way.
- **Gate F** (`port/posix/tests/smoke_fiber.cpp`) checks:
  - a 2000-round three-fiber ping-pong, with never more than one fiber running;
  - strict handoff order;
  - deleting parked fibers;
  - `rt_run` returning after exactly 120 frames, with IF bit 0 visible to the
    hook;
  - `rt_run` returning when the game returns.

| Difference | Effect | Handling |
|---|---|---|
| `thread_local` is per fiber, not per thread | `hal/pcore.cpp`, `hal/settings_page.cpp`, `ntr/gx.cpp` `g_snap_hold` | Audit each. All three are host bookkeeping. |
| Thread identity differs per fiber | `ntr/gx.cpp` `gx_parallel_rows` owner check | A non-owner fiber runs its rows serially. This affects speed only. |
| Switch cost | A futex wake plus wait, a few µs | A few switches per frame. `sm64ds_fiber_switches()` counts them. |

In reserve: a hand-written AArch32 context switch (save r4-r11, sp and lr,
plus d8-d15) behind the same API. It would keep shared-TLS semantics and is far
cheaper per switch, at a cost in debugger and sanitizer friendliness.

## Toolchain findings

The port has had exactly one host compiler, so "MSVC" and "the port host" are the
same thing in its source. Splitting them is most of the work. Each item below is
evidence from these builds.

1. **`_MSC_VER` means three different things.** The decomp uses it in 42 guards
   across 20 files, the port's patch layer in 394 patched files, and the port
   itself in 289 files.
   - **"Port host, not the DS."** The POSIX host needs the host arm. In
     `nitro/cp/divider.h`, divider stores reached the emulated unit only under
     `_MSC_VER`. Under clang, `FX_Div` returned garbage and gate 1 failed 17
     checks. Fixed in the patch.
   - **"8-byte-aligned u64 host."** The POSIX host needs the host arm, because
     ARM AAPCS aligns `u64` to 8, like MSVC and unlike mwcc. In
     `nitro/cp/context.h`, the `#pragma pack(4)` was MSVC-only, and the size
     assert failed in 40 files. Fixed in the patch.
   - **"MSVC C++ ABI"** (no tail-padding reuse, one destructor vtable slot,
     decorated names). The POSIX host needs the *mwcc* arm, because clang's
     Itanium ABI matches mwcc. Examples: `ROM_BASE_TAIL_PAD` in `types.h`, and
     `HostRomD0SlotPad` in `dFader_c.h`.

   The plan is to classify every site into one of `SM64DS_HOST`,
   `SM64DS_HOST_U64_ALIGN8` and `SM64DS_HOST_MSVC_ABI`, through the patch layer.
2. **The name-bridging layer mostly disappears on ELF.** That layer is about
   9,950 `/alternatename` directives, `pragma comment(linker)` in 249 files, and
   the facegen, `cxx_aliases` and `dtor_forwarders` generators. It exists to
   join mwcc/Itanium *flat names* to MSVC *decorated* bodies. Under clang the
   flat name **is** the body's symbol, so each bridge either vanishes or becomes
   a duplicate. `hal/shims.cpp` showed this on gate 1.

   The plan is an "Itanium mode" for the generators:
   - `/alternatename:A=B` becomes `__attribute__((weak, alias("B")))` (done by
     hand in `ntr/smooth.cpp`);
   - decorated aliases are dropped;
   - the post-link guards get ELF readers.
3. **Per-source MSVC options.** `/FI`, `/Zp4`, `/wd*` and `/vmg /vmm` are set on
   individual sources outside `if(MSVC)`. `port/posix/posix.cmake` translates them
   once at the end of configure, which took walk_window from about 91% to 96% of
   objects compiling. `/Zp4` maps to `-fpack-struct=4`, which is close but needs
   the ABI asserts to confirm.
4. **Code generation flags** (`posix.cmake`):

   | Flag | Why |
   |---|---|
   | `-fsigned-char` | ARM `char` is unsigned. |
   | `-fno-strict-aliasing` | MSVC never exploits type-based aliasing. |
   | `-fwrapv` | Signed overflow wraps, as the code expects. |
   | `-ffp-contract=off` | No FMA, so results stay bit-identical to x86. |
   | `-fno-omit-frame-pointer` | The equivalent of `/Oy-`. |

   The toolchain also sets `-ffunction-sections` with `--gc-sections`,
   equivalent to `/OPT:REF`. Gate 1 relies on it.
5. **SSE.** The 20 intrinsics the transform paths use are implemented *scalar* in
   `port/posix/include/sm64ds_sse_scalar.h`. AArch32 NEON flushes denormals,
   which would break bit-exactness with the x86 selftests.
6. **Open ABI risks to pin with asserts before trusting gameplay:**
   - **Pointer-to-member functions.** On ARM Itanium the virtual bit is in
     `adj`'s low bit and `adj` is doubled. Check every hand-declared
     `{fn, delta}` seat and ROM PMF table.
   - **Bitfield layout.** MSVC and AAPCS differ.
   - **`wchar_t`** is 4 bytes here.
   - **MSVC-only constructs:** `__declspec(naked)` (7 files), `__asm {}`
     (6 files), SEH `__try` (9 files).
7. **The C++ library.** libstdc++ does not leak `size_t` / `ptrdiff_t` through
   `<stdint.h>` the way some other libraries do. Two port files now include
   `<stddef.h>` explicitly.

## windows.h audit

51 port files include `windows.h`. Those that only time, sleep or log get POSIX
branches. The renderer and presenter files (`gpu_device`, `gpu_raster`,
`gpu_present`, `presenter`, `out_win`) are replaced rather than ported.

- **Done (the `ntr` library):**
  - `ntr/io.cpp`: the memory map.
  - `ntr/rt.cpp`: fibers.
  - `ntr/gx.cpp`: affinity and thread id.
  - `ntr/smooth.cpp`: aligned alloc, `__rdtsc` and the weak alias.

  Helpers are in `port/posix/host_compat.h` and `port/posix/include/`.
- **Next, the files the walk_window survey names:**
  - `hal/actor_registry.cpp`, `fs.cpp`, `heap_vtable.cpp`, `level_change.cpp`,
    `narrow_return.cpp`, `oam_lists.cpp`, `os_arena.cpp`, `pace_lock.cpp`,
    `pad_backend.cpp`, `perf_log.cpp`, `pmf_tc.cpp`, `polelog_watch.cpp`,
    `scene_boot.cpp`, `sdat/out_win.cpp`, `sdat/sdat.cpp`, `sub_screen.cpp`,
    `title_entry.cpp`;
  - `tests/walk_window.cpp`;
  - `unmatched/ActorDerived_Spawn.cpp`, `Door_Behavior.cpp`,
    `Pokey_HostSites.cpp`, `func_02043fdc_hostcopy.cpp`.
- **`hal/boot2_thread.cpp`:** a rename onto `fiber_posix.h`.
- **`os_arena.cpp`:** its fixed arenas take the `MAP_FIXED_NOREPLACE` path.
- **Write watch.** The palette, VRAM and OAM reservations use
  `MEM_WRITE_WATCH` on Windows. The POSIX host has no cheap equivalent, so it
  treats every page as dirty, or hashes per bank, until the renderer decides what
  it needs.

## Next steps

- [ ] The `_MSC_VER` three-way classification through the patch layer.
- [ ] Itanium mode for facegen and the alias generators, plus ELF readers for the
  post-link guards.
- [ ] Finish the `windows.h` audit, then `boot2_thread.cpp` and `os_arena.cpp`.
- [ ] Save-state pointer rebasing, and `.dsstate` as an ELF section.
- [ ] PMF, bitfield and alignment asserts on ARM.
- [ ] `smoke_gx`, `smoke_roots`, then walk_window **links** in `PORT_LINK_ONLY`.
- [ ] A headless walk_window run with a locally made `romdata.bin` and assets.
  No ROM in CI.
- [ ] A renderer on a portable GPU API. SDL3 is already vendored, and its GPU API
  is the first candidate. HLSL goes to SPIR-V, and the software raster stays the
  reference.
