#pragma once
// Loads presets, saves and restores the state of an instance (P5-PRE-001, P5-PLG-004, D-542): the order
// of steps between the engine, the host parameters and the Session, and who may run them when. No JUCE;
// the glue supplies the two functions that reach the host parameters.
//
// Threads: every function may be called from any thread but the audio thread, several at a time. The
// audio thread is never waited for longer than PresetLoader::load() does, and never waits itself: it
// sees the complete old state or the complete new one. Loads and restores run one after another. One that
// comes from inside the host's answer to a value, or waits over two seconds for another (a host that holds a
// lock of its own in both), is refused, with nothing changed. save()
// does not wait for the host: a host may ask for the state while it is being told new values, from
// another thread that holds the host's own lock. It then gets the new state whole.

#include "engine/PluginState.h"
#include "engine/PresetLoader.h"
#include "engine/Session.h"

#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace km::engine {

class SessionController {
public:
    /// How the host is told: a preset load is a change made by the user, recorded in change gestures; a
    /// restore is the host's own doing.
    enum class Write { Gestures, Silent };
    struct Host {
        /// Plain values of the host parameters in hostParams() order. Takes no lock.
        std::function<void(float* values)> read;
        std::function<void(const float* values, Write how)> write;
    };

    /// The loader and the catalogue must outlive the controller.
    SessionController(PresetLoader& loader, const PresetCatalog& catalogue, Host host);

    /// False, with nothing changed, for an unknown id, when the audio thread is stuck in a block, or when
    /// another change is in the way (see above).
    bool loadPreset(std::string_view id);
    [[nodiscard]] std::string save() const;
    /// Refused input changes nothing.
    StateResult restore(std::string_view bytes);
    /// The preset that is loaded. A copy: another thread may restore at any time.
    [[nodiscard]] Session session() const;

private:
    /// recent: of a restored state, else null.
    bool apply(const LoadPlan& plan, const Session& next, Write how, const RecentNotes* recent = nullptr);

    PresetLoader& loader_;
    Host host_;
    std::timed_mutex changing_;            ///< one load or restore at a time
    std::atomic<std::thread::id> changer_; ///< the thread that holds it
    mutable std::mutex data_; ///< guards what follows; never held while the host is told values
    Session session_;
    std::vector<float> underway_; ///< host values of a change that is being written; else empty
};

} // namespace km::engine
