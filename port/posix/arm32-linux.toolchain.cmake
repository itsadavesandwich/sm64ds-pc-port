# 32-bit ARM Linux (armv7-a, hard float), built with clang + lld against the
# distribution's arm-linux-gnueabihf sysroot (Ubuntu: g++-arm-linux-gnueabihf).
# Executables are static, so they run on any 32-bit-capable ARM Linux kernel
# without that system's libc, and under qemu-arm on an x86 build machine
# (CMAKE_CROSSCOMPILING_EMULATOR below).
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR arm)

set(SM64DS_ARM32_TRIPLE arm-linux-gnueabihf)
set(CMAKE_C_COMPILER clang)
set(CMAKE_CXX_COMPILER clang++)
set(CMAKE_C_COMPILER_TARGET ${SM64DS_ARM32_TRIPLE})
set(CMAKE_CXX_COMPILER_TARGET ${SM64DS_ARM32_TRIPLE})
set(CMAKE_ASM_COMPILER_TARGET ${SM64DS_ARM32_TRIPLE})

# Per-function sections and --gc-sections: the linker drops what nothing
# references, as MSVC's release /OPT:REF does. Gate 1 depends on it (the fader
# TU's wipe and colour classes are unreferenced and need game code that gate 1
# does not link).
set(_sm64ds_arm32_cflags "-march=armv7-a -mfpu=neon-vfpv4 -mfloat-abi=hard -ffunction-sections -fdata-sections")
set(CMAKE_C_FLAGS_INIT "${_sm64ds_arm32_cflags}")
set(CMAKE_CXX_FLAGS_INIT "${_sm64ds_arm32_cflags}")
set(CMAKE_EXE_LINKER_FLAGS_INIT "-fuse-ld=lld -static -Wl,--gc-sections")

set(CMAKE_FIND_ROOT_PATH /usr/${SM64DS_ARM32_TRIPLE})
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

find_program(SM64DS_QEMU_ARM NAMES qemu-arm-static qemu-arm)
if(SM64DS_QEMU_ARM)
    set(CMAKE_CROSSCOMPILING_EMULATOR ${SM64DS_QEMU_ARM})
endif()
