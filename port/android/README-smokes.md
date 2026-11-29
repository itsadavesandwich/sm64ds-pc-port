# Android gate smokes (armeabi-v7a)

ROM-free test binaries from the `android` workflow. Nothing in here contains or
reads Nintendo data.

| Binary | Gate | Proves |
|---|---|---|
| `smoke` | 1 | Host ABI asserts, the C math slice, `Timer`, `dFader_c` (real ROM fade code, the divider unit through the mapped I/O window at `0x04000000`) |
| `smoke_heap` | 2 | The game's allocator family under a torture run |
| `smoke_fiber` | F | The bionic fiber seam (threads + semaphore baton) and `ntr::rt_run`'s frame loop |

`dynamic/` is what to run on the Thor. `static/` is the same code linked
statically (CI runs it under qemu); it also runs on the device.

## Running on the Thor over wireless debugging

On the Thor: Settings > Developer options > Wireless debugging > on, then
"Pair device with pairing code". Note the pairing `IP:PORT` and the six-digit code,
and the separate `IP:PORT` shown on the Wireless debugging screen itself.

```bash
adb pair 192.168.1.50:37123
```

```bash
adb connect 192.168.1.50:41234
```

```bash
adb push dynamic/smoke dynamic/smoke_heap dynamic/smoke_fiber /data/local/tmp/
```

```bash
adb shell 'cd /data/local/tmp && chmod 755 smoke smoke_heap smoke_fiber && for t in smoke smoke_heap smoke_fiber; do ./$t; echo "$t exit=$?"; done'
```

Each prints `... all checks passed ...` and `exit=0`. Anything else: copy the
whole output into an issue. `/data/local/tmp` is the one place adb's shell user
may execute files; `/sdcard` is mounted noexec.
