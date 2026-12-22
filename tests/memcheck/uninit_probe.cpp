// Control of the valgrind memcheck tests (P1-ENG-005, D-258): a program that really branches on an
// uninitialised heap int. Under `valgrind --error-exitcode=99` it must fail; ctest registers it as
// memcheck.selftest with WILL_FAIL, so a valgrind that sees nothing (a broken install, a flag that
// hides the error) turns the memcheck label red instead of passing silently.
// Plain malloc and a volatile read keep the compiler from folding the branch away.
#include <cstdio>
#include <cstdlib>

int main() {
    int* p = static_cast<int*>(std::malloc(sizeof(int)));
    if (!p) return 1;
    const volatile int* q = p; // never written
    if (*q == 42) std::puts("uninitialised value was 42");
    else std::puts("uninitialised value was not 42");
    std::free(p);
    return 0;
}
