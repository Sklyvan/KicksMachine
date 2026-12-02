# ODR guard for the AVX2 dispatch units (BRIEF 6.3, DECISIONS D-050 and D-058).
# The AVX2 translation units (every *Avx2.cpp) must not define any symbol that another object also defines: a
# shared weak or COMDAT definition (an inline function such as std::array::operator[] at -O0)
# lets the linker keep the AVX2-compiled copy for baseline callers, which then crash on CPUs
# without AVX2.
#
# Run as a test: cmake -DNM=<nm> -DOBJECTS=<a|b|c> -P CheckAvx2Symbols.cmake
#   NM       llvm-nm or GNU nm (empty or missing: the check is skipped)
#   OBJECTS  object files separated by "|", including the ones built from *Avx2.cpp
# Prints "KM_SKIP" when the check cannot run (tool missing, unreadable objects), so ctest can map
# that to a skip with SKIP_REGULAR_EXPRESSION.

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

# Global definitions only: nm types in upper case (T text, W/V weak, R/D/B/S data, u unique),
# lower-case locals and undefined (U) entries never collide.
function(km_defined_symbols obj outVar)
    execute_process(COMMAND "${NM}" --defined-only --extern-only "${obj}"
        RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err)
    if(NOT _rc EQUAL 0)
        message("KM_SKIP: ${NM} cannot read ${obj} (${_err}), AVX2 symbol check skipped")
        set(${outVar} "KM_UNREADABLE" PARENT_SCOPE)
        return()
    endif()
    string(REPLACE ";" "\\;" _out "${_out}")
    string(REPLACE "\n" ";" _lines "${_out}")
    set(_syms "")
    foreach(_line IN LISTS _lines)
        if(_line MATCHES "^[0-9A-Fa-f ]* ([TWVRDBSu]) (.+)$")
            set(_name "${CMAKE_MATCH_2}")
            # Literal pools and import thunks hold identical constant bytes, never AVX2 code.
            if(_name MATCHES "^(__real@|__xmm@|__ymm@|__zmm@|\\.refptr\\.|@feat\\.)")
                continue()
            endif()
            list(APPEND _syms "${_name}")
        endif()
    endforeach()
    set(${outVar} "${_syms}" PARENT_SCOPE)
endfunction()

# AVX2 objects may share definitions with each other (all their callers run AVX2 code), never
# with a baseline object.
set(_avx2Syms "")
foreach(_avx2 IN LISTS _avx2Objs)
    km_defined_symbols("${_avx2}" _syms)
    if(_syms STREQUAL "KM_UNREADABLE")
        return()
    endif()
    list(LENGTH _syms _n)
    message(STATUS "AVX2 object ${_avx2} defines ${_n} global symbols")
    list(APPEND _avx2Syms ${_syms})
endforeach()
list(REMOVE_DUPLICATES _avx2Syms)

set(_shared "")
foreach(_obj IN LISTS _others)
    km_defined_symbols("${_obj}" _syms)
    if(_syms STREQUAL "KM_UNREADABLE")
        return()
    endif()
    foreach(_s IN LISTS _avx2Syms)
        list(FIND _syms "${_s}" _at)
        if(NOT _at EQUAL -1)
            list(APPEND _shared "${_s} (also in ${_obj})")
        endif()
    endforeach()
endforeach()

if(_shared)
    list(JOIN _shared "\n  " _report)
    message(FATAL_ERROR "The AVX2 object shares symbol definitions with other objects (ODR, D-050):\n  ${_report}")
endif()
list(LENGTH _others _m)
message(STATUS "AVX2 symbol check passed: no definition shared with the ${_m} other objects")
