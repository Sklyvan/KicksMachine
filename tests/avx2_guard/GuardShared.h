#pragma once
// Fixtures for the avx2_symbol_isolation guard self-tests (cmake/CheckAvx2Symbols.cmake, D-028).
// Each scenario is one *Avx2.cpp built with the AVX2 flags of SimdAvx2.cpp plus one baseline file.
// These objects are never linked into a binary.

// Code leak: an inline function whose address is taken in both units, so each object emits a
// weak or COMDAT definition and the linker may keep the AVX2 copy for baseline callers.
inline int kmGuardSharedFunction(int x)
{
    return x * 3 + 1;
}

// Data leak: our own inline variable defined in both units. Its value could depend on __AVX2__.
inline constexpr int kmGuardSharedTable[4] = {1, 2, 3, 4};

// Used by the dynamic-initialiser scenario; defined in InitLeakBase.cpp.
int kmGuardExternalValue();
