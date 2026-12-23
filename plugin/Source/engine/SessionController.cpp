#include "engine/SessionController.h"

#include <array>
#include <utility>

namespace km::engine {

SessionController::SessionController(PresetLoader& loader, const PresetCatalog& catalogue, Host host)
    : loader_(loader), host_(std::move(host)), session_(catalogue) {}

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
    if (!apply(Session::planOf(state.preset), next, Write::Silent)) {
        result.ok = false;
        result.error = "the audio thread is stuck in a block";
    }
    return result;
}

bool SessionController::apply(const LoadPlan& plan, const Session& next, Write how) {
    const std::lock_guard<std::recursive_mutex> one(changing_);
    std::array<float, kMaxAutomatable> before{};
    host_.read(before.data());
    if (!loader_.load(plan.snapshot, before.data())) return false;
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
