# Non-MSVC toolchain settings for the port: the 32-bit ARM POSIX host
# (port/posix/arm32-linux.toolchain.cmake). Included from port/CMakeLists.txt in
# place of the MSVC-only global switches. docs/POSIX_HOST.md, "Toolchain", is
# the write-up for each flag.

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "The port's recovered ABI is 32-bit (port/host_abi.h). "
            "Configure with -DCMAKE_TOOLCHAIN_FILE=port/posix/arm32-linux.toolchain.cmake.")
endif()

# The OS seam switch. SM64DS_PLATFORM_PC stays the game-side platform (each
# target sets it, exactly as on Windows); this only selects the POSIX
# implementations of the port's own seams (port/posix/, #if guards in port/ntr
# and port/hal).
set(SM64DS_HOST_POSIX ON)
add_compile_definitions(SM64DS_HOST_POSIX=1)

add_compile_options(
    # /Oy- : keep frame pointers (fault dumps, unwinding through game code).
    -fno-omit-frame-pointer
    # MSVC never exploits type-based aliasing; the decomp type-puns everywhere
    # (u32 <-> fx32 <-> pointers, ROM structs read as words).
    -fno-strict-aliasing
    # The decomp was matched against mwcc and run on MSVC, neither of which
    # treats signed overflow as an optimisation licence in practice.
    -fwrapv
    # ARM's plain char is UNSIGNED; MSVC x86 (the port's reference host) and the
    # recovered code assume signed.
    -fsigned-char
    # No FMA contraction: keep float results bit-identical to the x86 reference
    # (selftest pictures, traces).
    -ffp-contract=off
    # __declspec / __pragma / #pragma section in port/hal; the ELF meaning of each
    # is settled per seam (see the doc). Kept so headers parse.
    -fms-extensions
    # TAKE THE PORT'S HOST ARMS. In the decomp, its patch layer and port/,
    # `_MSC_VER` almost always means "the PC port, not the DS" (about 600
    # guards in what walk_window compiles, nearly all commented "host: ..."), so
    # this host claims it and inherits every tested host arm. clang on an ARM
    # Linux target never defines it itself, and the C++ ABI stays Itanium
    # (mangling, tail padding, vtables): the guards that encode MSVC's OBJECT
    # MODEL rather than "host" are split with `!defined(SM64DS_HOST_POSIX)` in
    # the patch layer, and port/posix/tools/msvc_guard_audit.py fails CI on any
    # new one. _M_IX86 / _WIN32 stay undefined, so x86-only code stays out.
    -D_MSC_VER=1944
    # Quiet the guest idioms the MSVC build silences with /wd4311 /wd4312
    # /wd4068, so a NEW warning stays visible.
    -Wno-int-to-pointer-cast
    -Wno-pointer-to-int-cast
    -Wno-unknown-pragmas
    -Wno-microsoft-anon-tag
    -Wno-ignored-pragmas
)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# The MSVC C runtime's own names (_stricmp, _snprintf, _putenv, ...), which every
# port file sees on Windows without including anything: port/posix/msvc_crt.h.
add_compile_options("SHELL:-include \"${CMAKE_CURRENT_LIST_DIR}/msvc_crt.h\"")

if(NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86|i.86|AMD64|x86_64)$")
    # Stand-ins for the x86/MSVC intrinsic headers (scalar SSE, __rdtsc), ahead
    # of the system include path so `#include <emmintrin.h>` finds them.
    include_directories(BEFORE SYSTEM "${CMAKE_CURRENT_LIST_DIR}/include")
endif()

# ---- PER-SOURCE MSVC OPTIONS ------------------------------------------------
# port/CMakeLists.txt sets MSVC switches on individual sources through
# set_source_files_properties(... COMPILE_OPTIONS ...), outside any if(MSVC),
# because until now there was only one compiler. Rather than touch each of
# those (hundreds of rows, each with its own history), translate them once, at
# the end of configure, for every source of every target in this directory:
#   /FI<file>       -> -include <file>        (force-included host ABI headers)
#   /Zp<n>          -> -fpack-struct=<n>      (the same max-member-alignment)
#   /wd<n>          -> dropped                (MSVC warning numbers)
#   /vmg /vmm /vms /vmv -> dropped            (Itanium PMFs are already the
#                                              ROM's 8-byte {fn, adj} pair; see
#                                              the plan doc for the ARM adj bit)
#   /Oy-            -> dropped (global -fno-omit-frame-pointer)
# Anything else that starts with "/" is reported, not guessed at.
function(port_posix_translate_msvc_source_options)
    get_property(_targets DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" PROPERTY BUILDSYSTEM_TARGETS)
    set(_seen "")
    set(_unknown "")
    set(_count 0)
    foreach(_t IN LISTS _targets)
        get_target_property(_type ${_t} TYPE)
        if(_type STREQUAL "INTERFACE_LIBRARY" OR _type STREQUAL "UTILITY")
            continue()
        endif()
        get_target_property(_srcs ${_t} SOURCES)
        if(NOT _srcs)
            continue()
        endif()
        foreach(_s IN LISTS _srcs)
            if(_s MATCHES "^\\$<")
                continue()
            endif()
            foreach(_mc IN LISTS PORT_POSIX_MS_COMPAT_TU)
                string(REGEX REPLACE "[.](c|cpp)$" "" _mc_stem "${_mc}")
                if(_s MATCHES "/${_mc_stem}[.](c|cpp)$")
                    set_property(SOURCE "${_s}" APPEND PROPERTY COMPILE_OPTIONS -fms-compatibility)
                endif()
            endforeach()
            get_source_file_property(_opts "${_s}" COMPILE_OPTIONS)
            if(NOT _opts)
                continue()
            endif()
            set(_new "")
            set(_changed FALSE)
            foreach(_o IN LISTS _opts)
                if(_o MATCHES "^/FI(.+)$")
                    list(APPEND _new "-include${CMAKE_MATCH_1}")
                    set(_changed TRUE)
                elseif(_o MATCHES "^/Zp([0-9]+)$")
                    list(APPEND _new "-fpack-struct=${CMAKE_MATCH_1}")
                    set(_changed TRUE)
                elseif(_o MATCHES "^/(wd[0-9]+|vm[gmsv]|Oy-)$")
                    set(_changed TRUE)
                elseif(_o MATCHES "^/")
                    list(APPEND _unknown "${_o}")
                    set(_changed TRUE)
                else()
                    list(APPEND _new "${_o}")
                endif()
            endforeach()
            if(_changed)
                set_source_files_properties("${_s}" PROPERTIES COMPILE_OPTIONS "${_new}")
                math(EXPR _count "${_count} + 1")
            endif()
        endforeach()
    endforeach()
    list(REMOVE_DUPLICATES _unknown)
    message(STATUS "POSIX host: translated MSVC options on ${_count} source(s)")
    if(_unknown)
        message(WARNING "POSIX host: dropped MSVC source options with no mapping yet: ${_unknown}")
    endif()
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
               CALL port_posix_translate_msvc_source_options)

# ---- DECOMP TUs THAT CLANG REJECTS AS WRITTEN -------------------------------
# Recovered code redeclares ROM globals inside functions with differing types,
# and mixes C and C++ linkage on one variable; mwccarm and MSVC accept both.
# On this host these TUs go through the whole-TU hostgen copy (build dir only),
# and port/posix/tools/redecl.py gives each block-scope extern its own name
# bound to the same symbol (__asm__ label) and aligns the linkage. The object
# code is the same; nothing in decomp/ or the patch layer changes.
set(PORT_POSIX_REDECL_TU
    src/game/actors/d_a_gmch.cpp
    src/game/actors/d_a_mip.cpp
    src/game/actors/d_a_mky.cpp
    src/game/actors/d_a_demo.cpp
    src/game/player/d_a_ply_methods.cpp
    src/game/stages/d_s_entry_entry.cpp
    src/minigames/d_s_mg_panel.cpp
    src/minigames/d_s_mg_luigi.cpp)
# Of those, the ones that are not already whole-TU hostgen copies upstream.
set(PORT_POSIX_EXTRA_HOSTGEN_TU src/minigames/d_s_mg_luigi.cpp)
# `goto` past a declaration with an initializer: MSVC allows it, clang only in
# MS-compatibility mode (which these TUs, unlike most, can take: they include no
# system header that the mode breaks).
set(PORT_POSIX_MS_COMPAT_TU
    src/game/actors/d_a_bombking.cpp
    src/game/player/d_a_ply_methods.cpp)
