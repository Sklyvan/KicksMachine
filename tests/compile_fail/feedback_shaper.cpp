// Compile-fail test (feature P3-DSP-015, BRIEF 6.2): an ADAA shaper must not instantiate in the
// feedback template. tests/CMakeLists.txt builds this file once per variant through ctest; every
// variant except the control must fail with the FeedbackShaper static_assert message, and the
// control (a stateless loop shape) must build, so the failures are known to come from the rule.
#include "dsp/FeedbackShaper.h"
#include "dsp/NonlinearStage.h"
#include "dsp/Shapers.h"

#if defined(KM_FEEDBACK_VARIANT_adaa1)
using Shape = km::dsp::Adaa1<km::dsp::shape::Tanh>;
#elif defined(KM_FEEDBACK_VARIANT_adaa2)
using Shape = km::dsp::Adaa2<km::dsp::shape::HardClip>;
#elif defined(KM_FEEDBACK_VARIANT_shaper_stage)
using Shape = km::dsp::ShaperStage<km::dsp::shape::Tanh>;
#elif defined(KM_FEEDBACK_VARIANT_control)
using Shape = km::dsp::loopshape::Tanh;
#else
#error "define one KM_FEEDBACK_VARIANT_<name>"
#endif

int main() {
    const float y = km::dsp::FeedbackShaper<Shape>::process(0.5f, 2.0f, 0.5f);
    return y > 1.0f ? 1 : 0;
}
