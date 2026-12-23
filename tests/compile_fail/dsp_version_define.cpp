// P1-ENG-011: engine/RenderKey.h must not build without KM_DSP_VERSION (the "missing" variant takes
// the definition away and expects the header's #error); the "control" variant builds. A silent
// fallback version would let a build read cache entries and golden records of another DSP.
#include "engine/RenderKey.h"

static_assert(km::engine::kDspVersion == KM_DSP_VERSION);

int main() {
    return 0;
}
