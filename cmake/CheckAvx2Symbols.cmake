# ODR guard for the AVX2 dispatch units (BRIEF 6.3, DECISIONS D-050, D-058 and D-028).
# An AVX2 translation unit (every *Avx2.cpp) is compiled with AVX2 flags, so any code it emits may
# use AVX2 instructions. Two ways that code can run on a CPU without AVX2:
#   1. A shared code definition: an inline function or template instantiated in the AVX2 unit and in
#      a baseline unit (std::array::operator[] at -O0, __clang_call_terminate) is a weak or COMDAT
#      symbol, and the linker may keep the AVX2 copy for every caller.
#   2. A dynamic initialiser: static-initialisation code in the AVX2 unit runs at program start on
#      every CPU, before any cpuid check.
# Both fail. The only shared code allowed is the compiler-generated helpers named in
# KM_AVX2_ALLOWED_CODE below (no AVX2 instruction, checked by disassembly). Shared data is not
# code, but our own inline variables could hold a value that depends on __AVX2__, so it fails too,
# except the toolchain runtime constants named in KM_AVX2_ALLOWED_DATA (constant-initialised,
# identical bytes under any arch flag).
#
# Run as a test: cmake -DNM=<nm> -DOBJECTS=<a|b|c> -P CheckAvx2Symbols.cmake
#   NM       llvm-nm or GNU nm (empty or missing: the check is skipped)
#   OBJECTS  object files separated by "|", including the ones built from *Avx2.cpp
# Prints "KM_SKIP" when the check cannot run (tool missing, unreadable objects), so ctest can map
# that to a skip with SKIP_REGULAR_EXPRESSION. The self-tests in tests/avx2_guard check that each
# failure mode is still caught and that the allowlist passes.

cmake_policy(VERSION 3.25) # IN_LIST and the list() forms below

# Toolchain runtime data that every MSVC translation unit defines, whatever its flags (D-028).
# Evidence (dumpbin /headers /symbols on SimdAvx2.cpp.obj, MSVC 14.44 and 14.52):
#   _Avx2WmemEnabledWeakValue: UCRT <wchar.h>, "__declspec(selectany) int
#     _Avx2WmemEnabledWeakValue = 0;", the weak default behind
#     /alternatename:_Avx2WmemEnabled. 4 bytes in a .bss COMDAT (pick any, uninitialised data,
#     no relocations). The name contains "Avx2" because the UCRT's wmemchr and wmemcmp test it at
#     run time; it is an int, not code.
#   std::_Digit_pairs<char> and <wchar_t>: MSVC STL <xutility>, "template <class _Elem> constexpr
#     _Digit_pair_table<_Elem> _Digit_pairs{};", a constant-initialised table of the digit pairs
#     "00" to "99" in .rdata (llvm-nm type R). Same bytes in every object.
# Names are exact (mangled); add an entry only with the same evidence and a DECISIONS update.
set(KM_AVX2_ALLOWED_DATA
    "_Avx2WmemEnabledWeakValue"
    "??$_Digit_pairs@D@std@@3U?$_Digit_pair_table@D@1@B"
    "??$_Digit_pairs@_W@std@@3U?$_Digit_pair_table@_W@1@B"
    # AddressSanitizer builds only (CI asan job): LLVM AddressSanitizer.cpp creates
    # ___asan_globals_registered in every module with instrumented globals, "CommonLinkage,
    # ConstantInt::get(IntptrTy, 0)", hidden: a zero intptr flag that stops double registration.
    # Mach-O adds one leading underscore.
    "___asan_globals_registered"
    "____asan_globals_registered")
# Compiler-generated code that MSVC emits at /Od (Debug) in every object, whatever its flags.
# Evidence (llvm-objdump -d on SimdAvx2.cpp.obj and Simd.cpp.obj, MSVC 14.44 Debug): the four
# __empty_global_delete overloads only spill their argument registers, push and pop rdi and
# return; the AVX2 copy is the same instruction sequence as the baseline copy, with no VEX
# instruction and no relocation. Nothing else is allowed as shared code.
set(KM_AVX2_ALLOWED_CODE
    "?__empty_global_delete@@YAXPEAX@Z"
    "?__empty_global_delete@@YAXPEAX_K@Z"
    "?__empty_global_delete@@YAXPEAXW4align_val_t@std@@@Z"
    "?__empty_global_delete@@YAXPEAX_KW4align_val_t@std@@@Z")

# llvm-nm and GNU nm type letters for defined data. Every other defined global type (T text, W weak
# symbol not tagged as an object, i indirect function, and anything unknown) counts as code.
set(_km_data_types "B;C;D;G;R;S;V;u")
# Dynamic initialisers: MSVC and clang-cl "??__E" (initialiser) and "??__F" (atexit destructor);
# clang and GCC "__cxx_global_var_init" and "_GLOBAL__sub_I_" (with an extra "_" on Mach-O).
set(_km_init_regex "^(\\?\\?__[EF]|_?__cxx_global_var_init|_?_GLOBAL__sub_I_|_?_GLOBAL__I_)")

if(NOT NM OR NOT EXISTS "${NM}")
    message("KM_SKIP: no llvm-nm or nm found, AVX2 symbol check skipped")
    return()
endif()

string(REPLACE "|" ";" _objects "${OBJECTS}")
set(_avx2Objs "")
set(_others "")
foreach(_obj IN LISTS _objects)
    if(_obj MATCHES "Avx2\\.cpp\\.(o|obj)$")
        list(APPEND _avx2Objs "${_obj}")
    elseif(NOT _obj STREQUAL "")
        list(APPEND _others "${_obj}")
    endif()
endforeach()
if(NOT _avx2Objs)
    message("KM_SKIP: no AVX2 object in the list (AVX2 dispatch is off for this target)")
    return()
endif()

# Runs nm on obj. Sets <prefix>_CODE and <prefix>_DATA to the global definitions, and <prefix>_INIT
# to the dynamic initialisers (local or global). Sets <prefix>_CODE to KM_UNREADABLE on failure.
function(km_read_symbols obj prefix)
    execute_process(COMMAND "${NM}" --defined-only "${obj}"
        RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err)
    if(NOT _rc EQUAL 0)
        message("KM_SKIP: ${NM} cannot read ${obj} (${_err}), AVX2 symbol check skipped")
        set(${prefix}_CODE "KM_UNREADABLE" PARENT_SCOPE)
        return()
    endif()
    string(REPLACE ";" "\\;" _out "${_out}")
    string(REPLACE "\n" ";" _lines "${_out}")
    set(_code "")
    set(_data "")
    set(_init "")
    foreach(_line IN LISTS _lines)
        if(NOT _line MATCHES "^[0-9A-Fa-f ]* ([A-Za-z?-]) (.+)$")
            continue()
        endif()
        set(_type "${CMAKE_MATCH_1}")
        set(_name "${CMAKE_MATCH_2}")
        if(_name MATCHES "${_km_init_regex}")
            list(APPEND _init "${_name}")
        endif()
        # Globals only (upper case, plus u for GNU unique objects); locals never collide.
        # Absolute (A) symbols are tool markers such as @feat.00, not definitions.
        if(NOT _type MATCHES "^[A-Zu]$" OR _type STREQUAL "A" OR _type STREQUAL "U")
            continue()
        endif()
        # Literal pools and import thunks hold identical constant bytes, never AVX2 code. MSVC
        # names its floating-point constants (__real@, __xmm@, __ymm@, __zmm@) and string literals
        # (??_C@, length and a hash of the bytes) after their content.
        if(_name MATCHES "^(__real@|__xmm@|__ymm@|__zmm@|\\?\\?_C@|\\.refptr\\.|@feat\\.)")
            continue()
        endif()
        if(_type IN_LIST _km_data_types)
            list(APPEND _data "${_name}")
        else()
            list(APPEND _code "${_name}")
        endif()
    endforeach()
    set(${prefix}_CODE "${_code}" PARENT_SCOPE)
    set(${prefix}_DATA "${_data}" PARENT_SCOPE)
    set(${prefix}_INIT "${_init}" PARENT_SCOPE)
endfunction()

# AVX2 objects may share definitions with each other (all their callers run AVX2 code), never
# with a baseline object.
set(_avx2Code "")
set(_avx2Data "")
set(_inits "")
foreach(_avx2 IN LISTS _avx2Objs)
    km_read_symbols("${_avx2}" _s)
    if(_s_CODE STREQUAL "KM_UNREADABLE")
        return()
    endif()
    list(LENGTH _s_CODE _nc)
    list(LENGTH _s_DATA _nd)
    message(STATUS "AVX2 object ${_avx2} defines ${_nc} global code and ${_nd} global data symbols")
    list(APPEND _avx2Code ${_s_CODE})
    list(APPEND _avx2Data ${_s_DATA})
    foreach(_i IN LISTS _s_INIT)
        list(APPEND _inits "${_i} (in ${_avx2})")
    endforeach()
endforeach()
list(REMOVE_DUPLICATES _avx2Code)
list(REMOVE_DUPLICATES _avx2Data)

set(_sharedCode "")
set(_sharedData "")
set(_allowed "")
foreach(_obj IN LISTS _others)
    km_read_symbols("${_obj}" _s)
    if(_s_CODE STREQUAL "KM_UNREADABLE")
        return()
    endif()
    # A name the AVX2 side defines as data and the other side as code (or the reverse) is still a
    # collision, so compare each AVX2 list against both lists of the other object.
    set(_otherAll ${_s_CODE} ${_s_DATA})
    foreach(_sym IN LISTS _avx2Code)
        if(_sym IN_LIST _s_CODE AND _sym IN_LIST KM_AVX2_ALLOWED_CODE)
            list(APPEND _allowed "${_sym}")
        elseif(_sym IN_LIST _otherAll)
            list(APPEND _sharedCode "${_sym} (also in ${_obj})")
        endif()
    endforeach()
    foreach(_sym IN LISTS _avx2Data)
        if(_sym IN_LIST _s_CODE)
            list(APPEND _sharedCode "${_sym} (code in ${_obj})")
        elseif(_sym IN_LIST _s_DATA)
            if(_sym IN_LIST KM_AVX2_ALLOWED_DATA)
                list(APPEND _allowed "${_sym}")
            else()
                list(APPEND _sharedData "${_sym} (also in ${_obj})")
            endif()
        endif()
    endforeach()
endforeach()

set(_report "")
if(_sharedCode)
    list(JOIN _sharedCode "\n  " _txt)
    string(APPEND _report "The AVX2 object shares code definitions with other objects (ODR, D-050):\n  ${_txt}\n")
endif()
if(_sharedData)
    list(JOIN _sharedData "\n  " _txt)
    string(APPEND _report "The AVX2 object shares data definitions that are not on the allowlist (D-028):\n  ${_txt}\n")
endif()
if(_inits)
    list(JOIN _inits "\n  " _txt)
    string(APPEND _report "The AVX2 object has a dynamic initialiser, which runs on every CPU at start-up (D-028):\n  ${_txt}\n")
endif()
if(_report)
    message(FATAL_ERROR "${_report}")
endif()

list(REMOVE_DUPLICATES _allowed)
if(_allowed)
    list(JOIN _allowed ", " _txt)
    message(STATUS "Allowed toolchain runtime symbols shared with baseline objects (D-028): ${_txt}")
endif()
list(LENGTH _others _m)
message(STATUS "AVX2 symbol check passed: no code, non-allowlisted data or dynamic initialiser shared with the ${_m} other objects")
