// Self-test fixture (D-028): must make the AVX2 guard fail with a shared code definition.
#include "GuardShared.h"

extern int (*volatile kmGuardCodeRefAvx2)(int);
int (*volatile kmGuardCodeRefAvx2)(int) = &kmGuardSharedFunction;
