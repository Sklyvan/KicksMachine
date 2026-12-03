// Self-test fixture (D-028): baseline half of the shared data definition.
#include "GuardShared.h"

extern const int* volatile kmGuardDataRefBase;
const int* volatile kmGuardDataRefBase = kmGuardSharedTable;
