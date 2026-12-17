# P1-DSP-003 (D-026): the std:: reference path of fastmath is for tests and comparisons only.
# A plugin built with it would ship the slow path, so configuring both fails. Included by
# CompilerOptions.cmake; also runs in script mode for tests/scripts/test_fastmath_guard.py:
#   cmake -DKM_FASTMATH_REFERENCE=ON -DKM_BUILD_PLUGIN=ON -P cmake/FastMathGuard.cmake
if(KM_FASTMATH_REFERENCE AND KM_BUILD_PLUGIN)
    message(FATAL_ERROR
        "KM_FASTMATH_REFERENCE=ON is for tests and comparisons only and cannot be combined with "
        "KM_BUILD_PLUGIN=ON. Configure the plugin without it (km_tests_refmath sets the reference "
        "path on its own).")
endif()
