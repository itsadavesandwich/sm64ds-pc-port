# Android port plan: AYN Thor (dual screen)

Goal: turn this port (32-bit Windows, built from the matching decomp in `decomp/`)
into a dual-screen Android app for the **AYN Thor Max**: Snapdragon 8 Gen 2,
Adreno 740. The top screen is 1920x1080, 120 Hz OLED (16:9). The bottom screen is
1240x1080, 60 Hz touch OLED (about 8:7).

Ground rules, which apply to every phase:

- **No ROM or Nintendo data in the repo, in CI, or in any artifact.** Builds are
  ROM-free (`PORT_LINK_ONLY`, `PORT_ROM_CLEAN`). The ROM-derived blob
  (`romdata.bin`) and asset folder are made from the player's own dump: v1 on a PC
  with the Python tools, v2 in-app on the device. CI keeps upstream's "no
  cartridge on the runner" guard.
- **Never edit `decomp/src`** (or anything in `decomp/`). Host changes to decomp
  files go through the port's patch layer (`port/decomp_patches/`, see its
  README). Android code goes in `port/android/`, new `port/hal/` seam files, or
  behind `SM64DS_PLATFORM_ANDROID`, so upstream bumps rebase cleanly.
- **32-bit ARM (`armeabi-v7a`).** The Thor's `ro.product.cpu.abilist` includes
  it, and the recovered ABI needs 4-byte pointers (`port/host_abi.h`).
- Build from source only. No third-party launcher or prebuilt download is part of
  this plan.

Status as of this document: **P2 started.** The gate 1, gate 2 and fiber smokes
build for armeabi-v7a and pass on ARM in CI (under qemu). 96% of walk_window's
objects compile. See [Where P2 stands](#where-p2-stands).

---

## The two blocking unknowns, answered

### A. What sits at 0x02000000, and how Android gets it

**Finding: nothing is linker-pinned at 0x02000000.** The `/BASE /FIXED` section
trick was *tried and rejected*, and `port/ntr/io.cpp` (the "CLAIMING THE DS
ADDRESSES" block, around lines 269-345) records why:

> MSVC will pin an absolute VA: a `#pragma bss_seg` of 0x400000 bytes ... linking
> with `/ALIGN:0x10000 /BASE:<0x02000000 minus the section RVA> /FIXED
> /DYNAMICBASE:NO` puts that section at exactly 0x02000000 ... What kills it:
> /FIXED means the loader MAY NOT relocate ... The base has to be 0x02000000 minus
> the section's RVA, and that RVA moves whenever any preceding section changes
> size ... It covers ONE range ... So: earliest-possible RUNTIME reservation.

What the shipped Windows build actually does:

1. **Runtime reservation of six DS ranges at their literal addresses**
   (`kRegions` in `io.cpp`; constants in `ntr/include/ntr/mmio.h`):

   | Range | Base | Size | Required |
   |---|---|---|---|
   | main RAM | `0x02000000` | 4 MB | no (safety net for missed rebases) |
   | I/O registers | `0x04000000` | 8 KB | yes |
   | palettes | `0x05000000` | 2 KB | yes |
   | VRAM (all banks) | `0x06000000` | 9 MB | yes |
   | OAM | `0x07000000` | 2 KB | yes |
   | ARM7/ARM9 shared block | `0x027FF000` | 4 KB | yes |

   They are reserved with `VirtualAlloc` from a TLS callback (`.CRT$XLC`), which
   runs before the CRT and before any static initialiser. The callback retries
   with backoff, fills holes in main RAM in 64 KB pieces, and records who holds a
   lost range. These must be the real DS addresses because the relocated romdata
   and every overlay pointer table carry **literal DS addresses**: host address ==
   DS address.
2. **`/BASE:0x10000000 /DYNAMICBASE:NO` on walk_window only** (`port/CMakeLists.txt`,
   the `if(MSVC)` block after the walk_window ROM-CLEAN block). This does not
   place anything at 0x02000000. It has two jobs:
   - It moves the *exe image* out of the low 256 MB, so the loader's early heap
     segments do not spill into 0x02000000 before the TLS callback asks (the
     MENUFOLD1 note).
   - It keeps the image at the same base every launch. Disk save states store
     absolute pointers into the image (every actor's vtable pointer) and refuse
     a different base.
3. Hosted DS globals are ordinary host symbols, gathered by section
   (`.dsstate$aaa..$zzz`, `hal/dsstate_seg.h`) so a save state can capture them.

**Android approach (chosen):**

- **Reserve the same six ranges with `mmap(MAP_FIXED_NOREPLACE)`** (implemented).
  `io.cpp` already had a POSIX `map_fixed`. The Android branch adds the following:
  - It **checks that the mapping landed at the requested address**. Kernels
    before 4.17 ignore the flag and treat the address as a hint.
  - The same **retry and backoff ladder**.
  - **Hole fill** for main RAM (64 KB `MAP_FIXED_NOREPLACE` probes).
  - An **occupant report from `/proc/self/maps`**, which names the `.so`, the
    `[anon:dalvik-…]` region or the stack in the way.
  - An **early claim from `__attribute__((constructor(101)))`**, the ELF stand-in
    for the TLS callback. `SM64DS_IO_LATE=1` keeps its A/B meaning.

  Proven: gate 1's divider test runs through the mapped I/O window at
  0x04000000 on ARM.
- **No copy-and-relocate step and no linker script.** There is no section to
  move. ELF executables on Android must be PIE (bionic refuses others since API
  21), and the APK's game is a PIE `.so` anyway. Neither needs a fixed load
  address, because nothing in the image has to be at a DS address.
- **The real risk is the app process, not the linker.** In the APK the `.so` is
  loaded into a zygote-forked process (`app_process32`) after ART has laid out
  its heaps. On a 32-bit process under an arm64 kernel the low 128 MB is usually
  free (PIE images load near `0xAAAAxxxx` and libraries map top-down), but that
  is not guaranteed. The plan, in order:
  1. Reserve from the `.so`'s constructor at `System.loadLibrary` time, as early
     as Java allows. Load the library from the `Application` subclass's static
     initialiser, before any `Activity` exists.
  2. If a required range is lost, the occupant report says who holds it, in
     logcat.
  3. Fallback if (2) ever shows ART holding a range: run the game as a **child
     process**. That means an executable shipped as `lib<game>.so` in
     `nativeLibraryDir` (exec is allowed there with `extractNativeLibs=true`),
     started by the activity, talking to it over a socket plus `AHardwareBuffer`
     or `ASurfaceControl`. A fresh exec has an empty low address space. It costs
     a cross-process presenter, so it is a fallback, not the default.
- **Save states need a base-independent pointer format.** Android randomises
  the load address (ASLR), and there is no `/DYNAMICBASE:NO`. The state header
  already records the image base. P2 changes the persist code to store image
  pointers as offsets from the module base (`dladdr` of a known symbol) and to
  add the current base on load. This is an Android-only branch in the state
  writer and reader. Old Windows states keep their format.
- **`.dsstate` as an ELF section.** Clang supports
  `#pragma clang section bss="dsstate" data="dsstate"`, and the linker provides
  `__start_dsstate` / `__stop_dsstate` for a section whose name is a C
  identifier. `DSSTATE_BEGIN` / `DSSTATE_END` get an Android definition in that
  form, which replaces the `$aaa` / `$zzz` sentinels. `dsstate_guard.py` reads an
  ELF symbol table instead of a `.map`.

### B. How the fiber handoff works, and its bionic replacement

**How it works on Windows.**

- `ntr/rt.cpp`: `rt_run` turns the host thread into a fiber and creates a 256 KB
  game fiber. Each frame it then does `SwitchToFiber(game)`. The game runs until
  `rt_vblank_wait()` raises IF bit 0 and switches back. The host runs 263
  scanlines of HBlank delivery, the frame hook and the IF clear, then repeats. A
  game that returns sets `game_done`.
- `hal/boot2_thread.cpp` generalises this to **one fiber per DS thread** (up to 16,
  the ROM's own cap). `OS_SaveContext` binds a ROM thread record to the running
  fiber. `OS_LoadContext` switches to the target's fiber, creating it lazily at
  the record's entry point. The fiber *is* the context: there is no ARM register
  file to save on a host.
- `tests/walk_window.cpp` uses a third fiber to keep pumping the game during a
  modal window drag. That is Windows-only, and Android has no equivalent need.

All of it is cooperative and strictly sequential: exactly one fiber runs at a
time, and every switch is an explicit call.

**The bionic replacement (chosen and implemented): two (or N) threads with a
semaphore handoff.** Bionic has no `getcontext`, `makecontext` or `swapcontext`
(checked in the NDK r27 sysroot). `port/android/fiber_posix.{h,cpp}` provides the
Win32 fiber calls one for one: convert, current, create, switch, delete,
unconvert.

- Every fiber is a detached pthread parked on its own POSIX semaphore. A switch
  posts the target's semaphore and waits on its own. That is a release/acquire
  pair, so memory effects are ordered exactly as on one thread.
- `DeleteFiber` of a parked fiber wakes it with a "retired" flag, and it calls
  `pthread_exit` inside the wait. Bionic runs no C++ unwinding there, which
  matches `DeleteFiber` simply dropping a stack.
- `ntr/rt.cpp` maps the Win32 names to these, so `rt_run` is literally the same
  loop on both platforms. `boot2_thread.cpp` will port the same way.
- **Gate F** (`port/android/tests/smoke_fiber.cpp`) proves the contract:
  - a 2000-round three-fiber ping-pong, with a check that never more than one
    fiber runs;
  - strict ordering of the handoffs;
  - deleting parked fibers;
  - `rt_run` returning after exactly 120 frames (the hook stops it), with IF
    bit 0 seen by the hook;
  - `rt_run` returning when the game function itself returns.

Known differences, and how each is handled:

| Difference | Effect | Handling |
|---|---|---|
| `thread_local` is per fiber, not per thread | `hal/pcore.cpp` (`__declspec(thread)`), `hal/settings_page.cpp`, `ntr/gx.cpp` `g_snap_hold` | Audit each in P2. All three are host bookkeeping. Any that must be shared becomes a plain global, which is safe because only one fiber runs. |
| Thread identity differs per fiber | `ntr/gx.cpp` `gx_parallel_rows` owner check | The raster pool's first caller owns it. A different fiber just runs its rows serially, which affects speed only. P7 sets the owner explicitly. |
| Switch cost | Futex wake plus wait, about 5-20 µs on device | Two switches per frame in `rt_run`, a handful in boot2. Negligible at 60/120 Hz. Measured in P7 (`sm64ds_fiber_switches()` counts them). |
| Debuggers and crash dumps show N threads | Better than fibers, in practice | None needed. |

**Alternative kept in reserve:** a hand-written AArch32 context switch (save
r4-r11, sp and lr, plus d8-d15 for VFP; about 20 instructions) behind the same
API. It restores shared-TLS semantics and is about 100x cheaper per switch. It
costs unwinder, ASan and debugger friendliness, and it needs care with bionic's
stack guard. It is worth doing only if P7 measurements show switch cost matters.

---

## Where P2 stands

Measured on the NDK r27 toolchain (clang 18, `armeabi-v7a`, API 29) with
`PORT_LINK_ONLY=ON`:

| Target | State |
|---|---|
| `smoke` (gate 1) | builds and **passes on ARM** (qemu in CI) |
| `smoke_heap` (gate 2) | builds and **passes on ARM** |
| `smoke_fiber` (gate F, new) | builds and **passes on ARM** |
| `smoke_gx`, `smoke_roots` | compile errors: mwcc `asm{}` blocks in `MI_Memory.c` (the `_MSC_VER` class below) |
| walk_window objects | **2009 / 2083 compile** (96.4%). 68 fail and 6 are blocked on generated sources |
| walk_window link | blocked: `tools/facegen.py` needs MSVC's `undname.exe`, and the face/alias layer is MSVC-name-shaped (below) |

`port/android/tools/ww_survey.py` reproduces the object count, and the CI
`survey` job prints it on every push.

### What P2 has already taught: the toolchain is the port's biggest seam

The port has had exactly one host compiler, so "MSVC" and "the port host" are the
same thing in its source. Splitting them is the core of P2. Each item below is
evidence from this session's builds.

1. **`_MSC_VER` means three different things.** The decomp has 42 guards in 20
   files, the port's patch layer has 394 patched files that use it, and 289 port
   files do. The meanings are:
   - **"port host, not the DS"**. Android needs the host arm. Example:
     `nitro/cp/divider.h` routes divider stores to the emulated unit only
     `#ifdef _MSC_VER`. Under clang the stores went to plain memory, `FX_Div`
     returned garbage, and gate 1 failed 17 checks. It is fixed in the patch.
   - **"8-byte-aligned u64 host"**. Android needs the host arm, because ARM AAPCS
     aligns `u64` to 8 like MSVC and unlike mwcc. Example: `nitro/cp/context.h`'s
     `#pragma pack(4)`, whose size assert failed in 40 files. It is fixed in the
     patch.
   - **"MSVC C++ ABI"**: no tail-padding reuse, one destructor vtable slot,
     decorated names. Android needs the *mwcc* arm, because clang's Itanium ABI
     matches mwcc. Examples: `ROM_BASE_TAIL_PAD` in `types.h`, and
     `HostRomD0SlotPad` in `dFader_c.h` (Itanium already gives D1 and D0 their
     own slots, as the ROM does).

   The fix is to classify every site into one of three macros: `SM64DS_HOST`,
   `SM64DS_HOST_U64_ALIGN8`, and `SM64DS_HOST_MSVC_ABI`. The rewrite goes through
   the patch layer, so `decomp/` stays untouched. A script can do most of it,
   because the comments next to most guards say which meaning they intend. This
   session patched three headers by hand (`types.h`, `divider.h`, `context.h`) to
   unblock the gates.
2. **The name-bridging layer mostly disappears on ELF.** About 9,950
   `/alternatename` directives, `pragma comment(linker)` in 249 files,
   `tools/facegen.py`, the `cxx_aliases` and `dtor_forwarders` generators: all of
   it exists to join mwcc/Itanium *flat names* (`_ZN8dFader_cD0Ev`) to MSVC
   *decorated* bodies. Under clang the flat name **is** the body's symbol, so each
   bridge either vanishes or becomes a duplicate definition.

   `hal/shims.cpp` showed this on gate 1: three name hops collided with the
   decomp's own definitions and are compiled out for Android. The plan is an
   "Itanium mode" for the generators:
   - facegen emits nothing where the names coincide;
   - `/alternatename:A=B` becomes `__attribute__((weak, alias("B")))` in B's
     translation unit (done by hand for `ntr/smooth.cpp`);
   - decorated `?name@@…` aliases are dropped.

   The post-link guards that read `walk_window.map` and the PE image (facecycle,
   dsstate, pmf, slot16) need ELF readers (`pyelftools`).
3. **Per-source MSVC options.** `/FI`, `/Zp4`, `/wd*` and `/vmg /vmm` are set on
   individual sources outside `if(MSVC)`. `port/android/android.cmake`
   translates them once at the end of configure, which took walk_window from
   1905 to 2009 compiling objects. `/Zp4` maps to `-fpack-struct=4`, which is
   close but not identical in edge cases, so the ABI asserts must confirm it.
4. **Code generation differences that the flags pin** (`port/android/android.cmake`):

   | Flag | Why |
   |---|---|
   | `-fsigned-char` | ARM `char` is unsigned; MSVC and the recovered code assume signed. |
   | `-fno-strict-aliasing` | MSVC never exploits type-based aliasing. |
   | `-fwrapv` | Keeps signed overflow wrapping, as the code expects. |
   | `-ffp-contract=off` | No FMA, so results stay bit-identical to the x86 reference. |
   | `-fno-omit-frame-pointer` | The equivalent of `/Oy-`. |
5. **SSE.** The transform paths use 20 SSE intrinsics. They are implemented
   *scalar* in `port/android/include/sm64ds_sse_scalar.h`, not on NEON. AArch32
   NEON flushes denormals to zero, which would break bit-exactness with the x86
   selftests. Making them faster is a P7 item.
6. **Open ABI risks to pin with asserts before trusting gameplay:**
   - **Pointer-to-member functions.** The ARM Itanium variant stores the
     virtual bit in `adj`'s low bit and doubles `adj`. mwcc and x86-Itanium use
     the low bit of `ptr`. Every hand-declared `{fn, delta}` PMF seat and ROM
     PMF table must be checked on ARM.
   - **Bitfield layout.** MSVC and AAPCS place bitfields differently.
   - **`wchar_t`** is 4 bytes on Android and 2 on Windows, if any DS text path
     uses it.
   - **MSVC-only constructs:** `__declspec(naked)` (7 files), MS `__asm {}`
     (6 files), SEH `__try` (9 files), and `__declspec(thread)`.

### windows.h audit

51 port files include `windows.h`. Those that only time, sleep or log get POSIX
branches behind `SM64DS_PLATFORM_ANDROID`. The renderer and presenter files
(`gpu_device`, `gpu_raster`, `gpu_present`, `presenter`, `out_win`) are replaced
wholesale in P3, P4 and P9 rather than ported.

- **Done this session (the `ntr` library):**
  - `ntr/io.cpp`: the memory map.
  - `ntr/rt.cpp`: fibers.
  - `ntr/gx.cpp`: affinity and thread id.
  - `ntr/smooth.cpp`: aligned alloc, `__rdtsc` and the weak alias.

  Helpers live in `port/android/host_compat.h` and `port/android/include/`.
- **Next, the files the walk_window survey names:**
  - `hal/actor_registry.cpp`, `fs.cpp`, `heap_vtable.cpp`, `level_change.cpp`,
    `narrow_return.cpp`, `oam_lists.cpp`, `os_arena.cpp`, `pace_lock.cpp`,
    `pad_backend.cpp`, `perf_log.cpp`, `pmf_tc.cpp`, `polelog_watch.cpp`,
    `scene_boot.cpp`, `sdat/out_win.cpp`, `sdat/sdat.cpp`, `sub_screen.cpp`,
    `title_entry.cpp`;
  - `tests/walk_window.cpp`;
  - `unmatched/ActorDerived_Spawn.cpp`, `Door_Behavior.cpp`,
    `Pokey_HostSites.cpp`, `func_02043fdc_hostcopy.cpp`.
- **`hal/boot2_thread.cpp`:** a rename onto `fiber_posix.h`, as `rt.cpp` did.
- **`os_arena.cpp`:** its fixed-address arenas take the same
  `MAP_FIXED_NOREPLACE` path as `io.cpp`.
- **Write watch:** the Windows reservation sets `MEM_WRITE_WATCH` on
  palette, VRAM and OAM so a caller can ask which pages a frame wrote. Android has
  no cheap equivalent, because soft-dirty bits are usually compiled out of Android
  kernels. The Android answer is "every page is dirty", or hashing per bank, until
  the P3 renderer decides what it needs.

---

## Roadmap

### P1: fork hygiene

- `main` tracks upstream. Android work lives on `android-port` (this branch) and
  lands on this fork's `main` by PR, never on upstream.
- Upstream bumps rebase cleanly because Android work only goes in the following
  places:
  - new files under `port/android/`;
  - `SM64DS_PLATFORM_ANDROID` branches next to the existing `_WIN32` ones;
  - `if(MSVC)` / `if(ANDROID)` blocks in CMake;
  - patch-layer hunks (regenerated with `decomp_overlay.py cut`).
- The decomp pin stays upstream's (`port/DECOMP_PIN`).
- The upstream READMEs' download and launcher pointers are not part of this
  plan. Everything here builds from source.
- CI: upstream's Windows `build.yml` stays untouched and still runs on PRs.
  `android.yml` is added next to it.

### P2: OS seams (started)

- [x] DS address map via `mmap(MAP_FIXED_NOREPLACE)`, with verification,
  retries, hole fill, a `/proc/self/maps` occupant report and an early ELF
  constructor.
- [x] Decision on 0x02000000: no section to copy and no linker script; runtime
  reservation as above.
- [x] Fibers as threads with a semaphore baton; `rt.cpp` ported, gate F added.
- [x] NDK `armeabi-v7a` configure of the real `port/CMakeLists.txt` (MSVC
  globals guarded, Android flags, per-source option translation).
- [x] Gate 1, gate 2 and gate F build and pass on ARM; CI runs them under
  qemu and uploads device binaries.
- [ ] `_MSC_VER` three-way classification through the patch layer (item 1
  above).
- [ ] Itanium mode for facegen and the alias generators, ELF readers for the
  post-link guards.
- [ ] Finish the `windows.h` audit, then `boot2_thread.cpp` and `os_arena.cpp`.
- [ ] Save-state pointer rebasing, and `.dsstate` as an ELF section.
- [ ] PMF, bitfield and alignment asserts on ARM (`abi_checks.txt` on the new
  host).
- [ ] `smoke_gx`, `smoke_roots`, then walk_window **links** in `PORT_LINK_ONLY`.
- [ ] Headless walk_window on the device (wireless adb, logcat), with the
  player's `romdata.bin` and assets pushed over adb. No ROM in CI.

### P3: renderer

- Replace the D3D11 device, raster and presenter (`hal/gpu_device.cpp`,
  `gpu_raster.cpp`/`.hlsl`, `gpu_present.cpp`/`.hlsl`, `presenter.cpp`).
- Prefer the **SDL3 GPU API**, since SDL3 is already vendored in
  `port/third_party/SDL3`. It gives Vulkan on Android and keeps one backend
  shape across Windows (D3D12/Vulkan) and Android. Fall back to raw Vulkan only
  if the GPU API lacks something the raster needs.
- HLSL to SPIR-V at build time with `dxc -spirv` or SDL_shadercross. Shaders are
  committed as source, and the SPIR-V is a build output.
- Keep the **software raster as the reference**: selftest pictures compare GPU
  against CPU, as they do now.
- Adreno 740: Vulkan 1.3, so plan for `VK_KHR_dynamic_rendering` and avoid
  sub-pass tricks.

### P4: SDL3 Android shell and asset import

- Gradle project under `port/android/app/`: `SDLActivity`, the `.so` (walk_window
  as a library entry), and the `extractNativeLibs` and `largeHeap` decisions.
  The APK is ROM-free.
- **Asset import v1:** the player runs the existing Python tools on a PC
  (`unpack.py`, dsd, `asset_catalog.py`, `ntr_manifest.py`, `romblob`), then
  `adb push`es `romdata.bin` and the asset folder to the app's external files dir.
  `hal/romdata_loader.cpp` and `extracted_root.h` read from there via
  `SM64DS_ASSET_ROOT`.
- **Asset import v2:** the player picks their `.nds` with the Storage Access
  Framework, and the app checks its SHA-1
  (`1367529f2cb23e76ef295cb1727333ae8f0a6cd7`, EU) and extracts on-device. That
  means porting the extraction steps to C++ (or embedding CPython) and replacing
  `dsd`. The ROM never leaves the device.

### P5: true dual screen

- Main activity on the top display (1920x1080) with `preferredDisplayModeId` at
  120 Hz.
- An Android `Presentation` with a `SurfaceView` on the bottom display
  (`DisplayManager`, `DISPLAY_CATEGORY_PRESENTATION`), whose `Surface` is handed
  to native code over JNI (`ANativeWindow_fromSurface`).
- Two swapchains (two `SDL_Window`s wrapped around the native windows, or raw
  Vulkan surfaces), each paced independently.
- Real touch from the `Presentation`'s view into `poll_touch` in
  `hal/sub_screen.cpp`, reusing the pad-pointer mapping (`hal/pad_pointer.*`) run
  backwards from the bottom panel's rectangle.

### P6: panel-native aspect

- **Top:** `Aspect` 1920/1080 with the real frustum change and `WideDrawing`
  (both already in the port), rendered at the panel's native resolution through
  the existing render scale.
- **Bottom, in levels:** the ImprovedMinimap rendered at native resolution,
  filling the 1240x1080 panel.
- **Bottom, for fixed 4:3 menus and minigames:** fit to width at 1240x930,
  with themed fill above and below.

### P7: 120 fps top, 60 bottom; performance and thermals

- Use the existing `FrameRate` (60-240) plus `SmoothMotion` and the timed
  presenter thread: 120 on top, with the bottom presenter at 60.
- Profile on device:
  - the scalar SSE shim (NEON where denormals cannot occur);
  - the fiber switch cost (AArch32 switch if it matters);
  - raster threads pinned to big cores.
- Thermals: sustained-performance mode (`PowerManager`), and Adreno frequency
  behaviour under the Thor's fan curves.

### P8: controls

- Mirror the DS layout 1:1: positional ABXY, L1/R1 = L/R, Start/Select (SDL3
  gamepad, `hal/pad_sdl.cpp`).
- Analog left stick (already in the port). Freecam on the right stick by
  default (the camera modes ds, analog, freecam and hybrid already exist).
- Optional "DS d-pad" digital movement (`stick_digital`).
- L2/R2 for camera mode and a quick menu.
- A rebinding UI (settings page).

### P9: audio, lifecycle, settings

- Audio through SDL3 on AAudio, replacing `hal/sdat/out_win.cpp`. The mixer stays.
- App lifecycle: pause on `onPause`, save state on `onStop`, surface loss and
  recreation for both displays.
- Settings through the existing host settings file in app storage, plus an
  in-app page.

---

## Testing on the Thor (no USB)

CI uploads `android-armv7-smokes`: dynamic binaries for the device, static ones
that CI itself runs under qemu, and a README. With wireless debugging on, use the
pairing `IP:PORT` and code from "Pair device with pairing code", then the
connect `IP:PORT` from the Wireless debugging screen:

```bash
adb pair <ip>:<pairing-port>
```

```bash
adb connect <ip>:<connect-port>
```

```bash
adb push dynamic/smoke dynamic/smoke_heap dynamic/smoke_fiber /data/local/tmp/
```

```bash
adb shell 'cd /data/local/tmp && chmod 755 smoke smoke_heap smoke_fiber && for t in smoke smoke_heap smoke_fiber; do ./$t; echo "$t exit=$?"; done'
```

`/data/local/tmp` is where the adb shell user may execute files (`/sdcard` is
noexec). Later phases use `adb logcat -s sm64ds` for the app build.

## Build environment (cloud)

The setup script provides:

- JDK 17;
- Android cmdline-tools, `ndk;27.2.12479018`, `platforms;android-35`,
  `build-tools;35.0.0` and cmake (`ANDROID_HOME=/opt/android-sdk`);
- pip `ndspy pefile capstone==5.0.9`.

Local build:

```bash
cmake -S port -B build/android -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=$ANDROID_HOME/ndk/27.2.12479018/build/cmake/android.toolchain.cmake -DANDROID_ABI=armeabi-v7a -DANDROID_PLATFORM=android-29
```

```bash
cmake --build build/android --target smoke smoke_heap smoke_fiber
```

Add `-DCMAKE_EXE_LINKER_FLAGS=-static` for binaries that run under
`qemu-arm-static`.
