// Self-test fixture (D-028): baseline half of the shared code definition.
#include "GuardShared.h"

extern int (*volatile kmGuardCodeRefBase)(int);
int (*volatile kmGuardCodeRefBase)(int) = &kmGuardSharedFunction;
