# Non-MSVC toolchain settings for the port (today: the Android NDK, armeabi-v7a).
# Included from port/CMakeLists.txt in place of the MSVC-only global switches.
# docs/ANDROID_PLAN.md, section "P2 / toolchain", is the write-up for each flag.

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "The port's recovered ABI is 32-bit (port/host_abi.h). "
            "Configure the NDK build with -DANDROID_ABI=armeabi-v7a.")
endif()

if(ANDROID)
    # The OS seam switch. SM64DS_PLATFORM_PC stays the game-side platform
    # (each target sets it, exactly as on Windows): Android is a PC-flavoured
    # host, and this define only selects the POSIX/bionic implementations of the
    # port's own seams (port/android/, #if guards in port/ntr and port/hal).
    add_compile_definitions(SM64DS_PLATFORM_ANDROID=1)
endif()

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
    # is settled per seam (see the plan doc). Kept so headers parse.
    -fms-extensions
    # Quiet the guest idioms the MSVC build silences with /wd4311 /wd4312
    # /wd4068, so a NEW warning stays visible.
    -Wno-int-to-pointer-cast
    -Wno-pointer-to-int-cast
    -Wno-unknown-pragmas
    -Wno-microsoft-anon-tag
    -Wno-ignored-pragmas
)
# Android executables must be PIE (bionic refuses anything else since API 21).
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(ANDROID)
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
function(port_android_translate_msvc_source_options)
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
    message(STATUS "ANDROID: translated MSVC options on ${_count} source(s)")
    if(_unknown)
        message(WARNING "ANDROID: dropped MSVC source options with no mapping yet: ${_unknown}")
    endif()
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
               CALL port_android_translate_msvc_source_options)
