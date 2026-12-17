// Self-test fixture (D-028): must make the AVX2 guard fail with a dynamic initialiser, which would
// run AVX2 code at start-up on every CPU.
#include "GuardShared.h"

extern int kmGuardInitValue;
int kmGuardInitValue = kmGuardExternalValue();
