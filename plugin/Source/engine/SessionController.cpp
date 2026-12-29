#include "engine/SessionController.h"

#include "engine/HostParams.h"

#include <array>
#include <chrono>
#include <utility>

namespace km::engine {

SessionController::SessionController(PresetLoader& loader, const PresetCatalog& catalogue, Host host)
    : loader_(loader), host_(std::move(host)), session_(catalogue) {
    underway_.reserve(hostParams().size()); // so that nothing in apply() can throw half way
    // The engine starts with the values of the first preset, but knows nothing of its knobs. The host has these
    // values already and is told nothing.
    if (loader_.loaded()) return;
    if (const auto plan = session_.planFor(session_.current().id); plan && loader_.load(plan->snapshot, plan->hostValues.data()))
        loader_.hostValuesWritten();
}

bool SessionController::loadPreset(std::string_view id) {
    Session next = session();
    const auto plan = next.planFor(id);
    return plan && next.setCurrent(id) && apply(*plan, next, Write::Gestures);
}

StateResult SessionController::restore(std::string_view bytes) {
    PluginState state;
    StateResult result = loadState(bytes, state);
    if (!result.ok) return result;
    Session next = session();
    next.restore(state);
    if (!apply(Session::planOf(state.preset), next, Write::Silent, &state.recent)) {
        result.ok = false;
        result.error = "another change or a block of the audio thread is in the way";
    }
    return result;
}

bool SessionController::apply(const LoadPlan& plan, const Session& next, Write how, const RecentNotes* recent) {
    if (changer_ == std::this_thread::get_id()) return false; // from inside host_.write() below
    const std::unique_lock<std::timed_mutex> one(changing_, std::chrono::seconds(2));
    if (!one.owns_lock()) return false;
    struct Mark {
        std::atomic<std::thread::id>& id;
        ~Mark() { id = std::thread::id(); }
    } const mark{changer_};
    changer_ = std::this_thread::get_id();
    std::array<float, kMaxAutomatable> before{};
    host_.read(before.data());
    if (!(recent != nullptr ? loader_.restore(plan.snapshot, before.data(), *recent)
                            : loader_.load(plan.snapshot, before.data())))
        return false;
    {
        const std::lock_guard<std::mutex> lock(data_);
        session_ = next;
        underway_ = plan.hostValues;
    }
    host_.write(plan.hostValues.data(), how);
    loader_.hostValuesWritten();
    const std::lock_guard<std::mutex> lock(data_);
    underway_.clear();
    return true;
}

std::string SessionController::save() const {
    std::array<float, kMaxAutomatable> values{};
    PluginState state;
    {
        const std::lock_guard<std::mutex> lock(data_);
        if (underway_.empty()) host_.read(values.data());
        state = session_.state(underway_.empty() ? values.data() : underway_.data());
    }
    return saveState(state);
}

Session SessionController::session() const {
    const std::lock_guard<std::mutex> lock(data_);
    return session_;
}

} // namespace km::engine
