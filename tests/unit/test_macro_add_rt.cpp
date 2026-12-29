// P5-PAR-006 row 12: adding mappings allocate nothing on the audio thread. The
// host simulator with them runs in unit/test_rt_host.cpp (and under RTSan
// there); here are applyMacros() and MovingParam at their largest, 8 macros
// with 8 targets.

#include "AllocCounter.h"
#include "EngineHost.h"
#include "MacroAddSupport.h"
#include "PointsHost.h"

#include "engine/RunningOutput.h"

#include <catch2/catch_test_macros.hpp>

#include <memory>

using namespace km::engine;
using namespace km::test;
using namespace km::test::macroadd;

TEST_CASE("eight by eight adding mappings allocate nothing",
          "[p5-par-006][engine][realtime]") {
  std::vector<std::vector<MacroTarget>> knobs(kMaxMacros);
  for (std::size_t m = 0; m < kMaxMacros; ++m)
    for (std::size_t t = 0; t < kMaxMacroTargets; ++t)
      knobs[m].push_back(t == 0 && m == 0
                             ? setting("tail.level", -20.0f, -18.0f)
                             : adding(t % 2 == 0 ? "tail.level" : "master.gain",
                                      0.0f, t % 4 < 2 ? 0.25f : -0.125f));
  const MacroSet set = setOf(knobs);
  ParamValues base = valuesOf({{"master.gain", -10.0f}});
  for (std::uint32_t m = 0; m < pid::kNumMacros; ++m)
    base.set(pid::macro(m), 0.75f);
  auto effective = std::make_unique<ParamValues>();
  auto moving = std::make_unique<MovingParam>(idOf("master.gain"));

  auto points = std::make_unique<HostPoints>();
  std::vector<float> values = defaults();
  Points ramp = {{0, 0.2}, {511, 0.8}};
  values[hostSlot("macro3")] =
      hostFromNormalised(hostParams()[hostSlot("macro3")], 0.8f);
  points->addQueue(hostSlot("macro3"), 0.2f, queueOf(ramp));
  points->setLast(values.data());

  const long allocations = audioThreadAllocations(),
             frees = audioThreadDeallocations();
  float moved = 0.0f;
  {
    const AudioThreadScope audio;
    for (int block = 0; block < 200; ++block) {
      applyMacros(set, base, *effective);
      moving->begin(*points, set, base);
      for (std::size_t i = 0; i < 512; ++i)
        if (moving->moves())
          moved += moving->at(i);
      moving->end();
    }
  }
  if (allocCounterActive()) {
    CHECK(audioThreadAllocations() == allocations);
    CHECK(audioThreadDeallocations() == frees);
  }
  CHECK(moved != 0.0f);
  CHECK(offRule(set, base, *effective) == "");
}
