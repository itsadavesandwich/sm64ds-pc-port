# 32-bit ARM gate smokes

ROM-free test binaries from the `arm32` workflow. Nothing in here contains or
reads Nintendo data.

| Binary | Gate | Proves |
|---|---|---|
| `smoke` | 1 | Host ABI asserts, the C math slice, `Timer`, `dFader_c` (real ROM fade code, the divider unit through the mapped I/O window at `0x04000000`) |
| `smoke_heap` | 2 | The game's allocator family under a torture run |
| `smoke_fiber` | F | The POSIX fiber seam (threads + semaphore baton) and `ntr::rt_run`'s frame loop |
| `smoke_seh` | S | `__try`/`__except` on POSIX signals: real faults caught, nesting, `RaiseException`, 1000 faults without a leak |

They are static armv7-a (hard-float) Linux executables: they need no libc on the
target, so they run on any Linux kernel that can execute 32-bit ARM code, and
under `qemu-arm-static` on an x86 machine. CI runs them that way.

Copy them to a directory on the target that allows execution, then:

```bash
chmod 755 smoke smoke_heap smoke_fiber smoke_seh && for t in smoke smoke_heap smoke_fiber smoke_seh; do ./$t; echo "$t exit=$?"; done
```

Each prints `... all checks passed ...` and `exit=0`. `SHA256SUMS` lists their
hashes.
