#pragma once
// A preset load in its two halves (friend of PresetLoader): a load whose thread the system stops halfway,
// for as long as the test likes.

#include "engine/PresetLoader.h"

namespace km::engine {

struct HalfLoad {
    static void begin(PresetLoader& loader, const EngineSnapshot& snapshot, const float* hostValuesNow) {
        loader.loading_.store(true);
        loader.announce(snapshot, hostValuesNow);
    }
    /// The rest of load(), on the thread of begin() or after it.
    static void finish(PresetLoader& loader, const EngineSnapshot& snapshot) {
        loader.engine_.publish(snapshot);
        loader.published_.store(loader.lastLoad_.generation);
        loader.loading_.store(false);
    }
};

} // namespace km::engine
