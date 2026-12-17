// Self-test fixture (D-028): must make the AVX2 guard fail with shared data not on the allowlist.
#include "GuardShared.h"

extern const int* volatile kmGuardDataRefAvx2;
const int* volatile kmGuardDataRefAvx2 = kmGuardSharedTable;
