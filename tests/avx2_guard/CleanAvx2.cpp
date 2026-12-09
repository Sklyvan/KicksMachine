// Self-test fixture (D-028): an AVX2 unit that only defines its own function must pass. It includes
// the same runtime headers as the baseline half, so with MSVC both objects define the allowlisted
// UCRT and STL constants (_Avx2WmemEnabledWeakValue, std::_Digit_pairs).
#include <cstddef>
#include <cwchar>
#include <string>

extern float kmGuardCleanSumAvx2(const float* x, std::size_t n);
float kmGuardCleanSumAvx2(const float* x, std::size_t n)
{
    float s = 0.0f;
    for (std::size_t i = 0; i < n; ++i)
        s += x[i];
    return s;
}
