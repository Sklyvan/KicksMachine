// Self-test fixture (D-028): baseline half of the clean scenario.
#include <cstddef>
#include <cwchar>
#include <string>

extern float kmGuardCleanSumBase(const float* x, std::size_t n);
float kmGuardCleanSumBase(const float* x, std::size_t n)
{
    float s = 0.0f;
    for (std::size_t i = 0; i < n; ++i)
        s += x[i];
    return s;
}
