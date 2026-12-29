#include "engine/RunningOutput.h"

#include "engine/HostParams.h"
#include "engine/ParamIds.h"
#include "engine/ParamRegistry.h"

#include <algorithm>
#include <cmath>

namespace km::engine {

std::size_t moveSamples(double sampleRate) noexcept {
    return static_cast<std::size_t>(std::max(1L, std::lround(sampleRate * 0.004 / 3.0)));
}

// ---- MovingParam ----

MovingParam::Source MovingParam::sourceOf(ParamId id) {
    Source s;
    const auto list = hostParams();
    const auto index = ParamRegistry::instance().indexOf(id);
    for (std::size_t i = 0; i < list.size() && index; ++i)
        if (list[i].index == *index) {
            s.slot = i;
            s.param = &list[i];
            s.spec = &ParamRegistry::instance()[*index];
        }
    return s;
}

MovingParam::MovingParam(ParamId id) : id_(id), spec_(ParamRegistry::instance().find(id)), own_(sourceOf(id)) {
    for (std::size_t m = 0; m < knobs_.size(); ++m) knobs_[m] = sourceOf(pid::macro(static_cast<std::uint32_t>(m)));
}

void MovingParam::Source::begin(const HostPoints& points, const ParamValues& base) noexcept KM_REALTIME {
    curved = slot != kNoSlot && points.curveOf(slot, curve);
    if (slot == kNoSlot) return;
    value = curved ? sanitise(*spec, points.last(slot)) : base.at(param->index);
}

float MovingParam::Source::at(std::int64_t sample) noexcept KM_REALTIME {
    return curved ? sanitise(*spec, curve.at(sample, *param, value)) : value;
}

void MovingParam::begin(const HostPoints& points, const MacroSet& macros, const ParamValues& base) noexcept KM_REALTIME {
    termCount_ = 0;
    macros_ = &macros;
    still_ = false;
    if (block_ != points.block()) left_ = false;
    block_ = points.block();
    std::array<bool, kMaxMacros> used{};
    for (const MacroMode mode : {MacroMode::Set, MacroMode::Add}) {
        for (std::size_t m = 0; m < macros.count && m < kMaxMacros; ++m)
            for (std::size_t t = 0; t < macros.macros[m].targetCount && t < kMaxMacroTargets; ++t) {
                const MacroTarget& target = macros.macros[m].targets[t];
                if (target.param != id_ || target.mode != mode || !std::isfinite(target.from) || !std::isfinite(target.to) ||
                    !std::isfinite(target.curve))
                    continue; // as applyMacros()
                terms_[termCount_++] = {static_cast<std::uint8_t>(m), static_cast<std::uint8_t>(t)};
                used[m] = true;
            }
        if (mode == MacroMode::Set) setCount_ = termCount_;
    }
    // With a setting mapping the parameter has the macros' value, whatever the host sends for itself.
    if (setCount_ == 0) own_.begin(points, base);
    moves_ = setCount_ == 0 && own_.curved;
    for (std::size_t m = 0; m < kMaxMacros; ++m) {
        if (!used[m]) continue;
        knobs_[m].begin(points, base);
        moves_ = moves_ || knobs_[m].curved;
    }
    if (moves_) before_ = valueAt(-1);
}

float MovingParam::at(std::size_t sample) noexcept KM_REALTIME {
    if (!still_) value_ = valueAt(static_cast<std::int64_t>(sample));
    left_ = left_ || value_ != before_;
    return value_;
}

float MovingParam::valueAt(std::int64_t now) noexcept KM_REALTIME {
    float v = 0.0f;
    still_ = true;
    if (setCount_ == 0) {
        v = own_.at(now);
        still_ = own_.done();
    }
    double offsets = 0.0;
    for (std::size_t i = 0; i < termCount_; ++i) { // the first setting mapping sets, the others add, as in applyMacros()
        Source& knob = knobs_[terms_[i].macro];
        const MacroTarget& target = macros_->macros[terms_[i].macro].targets[terms_[i].target];
        const float position = knob.at(now);
        still_ = still_ && knob.done();
        if (i >= setCount_) {
            offsets += macroTargetOffset(target, position);
            continue;
        }
        const float mapped = macroTargetValue(target, position);
        v = sanitise(*spec_, i == 0 ? mapped : v + (mapped - target.from));
    }
    if (termCount_ > setCount_) v = sanitise(*spec_, withOffsets(v, offsets));
    return quantise(*spec_, v);
}

// ---- NoteGain ----

void NoteGain::prepare(double sampleRate, std::size_t delay, std::size_t maxChunk) {
    delay_ = delay;
    goals_.assign(moveSamples(sampleRate), 1.0f);
    late_.assign(delay + maxChunk, 1.0f);
    latch(1.0f, 1.0f);
}

void NoteGain::latch(float velocityGain, float gain) noexcept KM_REALTIME {
    velocity_ = velocityGain;
    gain_ = gain;
    moving_ = false;
}

bool NoteGain::next(const float* master, std::size_t first, std::size_t n, float* ups, float* downs) noexcept KM_REALTIME {
    const std::size_t length = goals_.size();
    if (!moving_) {
        std::size_t same = std::min(first, n);
        if (master != nullptr)
            while (same < n && velocity_ * master[same] == gain_) ++same;
        if (master == nullptr || same == n) return false;
        moving_ = true;
        std::fill(goals_.begin(), goals_.end(), gain_);
        std::fill(late_.begin(), late_.end(), gain_);
        sum_ = static_cast<double>(gain_) * static_cast<double>(length);
        at_ = 0;
        held_ = length + delay_;
    }
    for (std::size_t i = 0; i < n; ++i) {
        const float goal = master != nullptr && i >= first ? velocity_ * master[i] : gain_;
        held_ = goal == gain_ ? held_ + 1 : 1;
        gain_ = goal;
        sum_ += static_cast<double>(goal) - static_cast<double>(goals_[at_]);
        goals_[at_] = goal;
        at_ = at_ + 1 < length ? at_ + 1 : 0;
        if (held_ == length) sum_ = static_cast<double>(goal) * static_cast<double>(length); // no rounding is carried on
        const float gain = held_ >= length ? goal : static_cast<float>(sum_ / static_cast<double>(length));
        late_[delay_ + i] = gain;
        ups[i] = std::max(gain, 1.0f);
        downs[i] = std::min(late_[i], 1.0f);
    }
    std::copy_n(late_.begin() + static_cast<std::ptrdiff_t>(n), delay_, late_.begin());
    if (held_ >= length + delay_) moving_ = false; // what was handed out holds, and so does all that is late
    return true;
}

// ---- WidthMoves ----

WidthMoves::WidthMoves()
    : params_{MovingParam(pid::fx(pid::Fx::Widener, pid::kWidenerWidth)), MovingParam(pid::fx(pid::Fx::Widener, pid::kWidenerFreq)),
              MovingParam(pid::fx(pid::Fx::Widener, pid::kWidenerLowBypass)), MovingParam(pid::fx(pid::Fx::MonoBelow, pid::kMonoBelowFreq))} {}

void WidthMoves::prepare(double sampleRate, std::size_t delay, std::size_t maxChunk) {
    length_ = moveSamples(sampleRate);
    delay_ = delay;
    maxChunk_ = maxChunk;
    piece_ = std::clamp<std::size_t>(length_ / 4, 1, delay);
    goals_.assign(length_, Stored{});
    bends_.assign(length_, 0);
    ahead_.assign(delay + maxChunk, Point{});
    fadeLeft_ = 0;
    moves_ = leading_ = false;
}

void WidthMoves::beginBlock(const HostPoints& points, const MacroSet& macros, const ParamValues& base) noexcept KM_REALTIME {
    moves_ = false;
    for (auto& p : params_) {
        p.begin(points, macros, base);
        moves_ = moves_ || p.moves();
    }
}

void WidthMoves::endBlock() noexcept KM_REALTIME {
    moves_ = false;
    for (auto& p : params_) p.end();
}

// Frequencies are averaged as logarithms: a jump over octaves then takes the same time for each of them. Rounded
// to what goals_ holds, so the sum takes off exactly what it was given.
WidthMoves::Values WidthMoves::scaled(const Values& v) noexcept KM_REALTIME {
    return {static_cast<double>(static_cast<float>(v[0])), static_cast<double>(static_cast<float>(std::log(v[1]))),
            static_cast<double>(static_cast<float>(std::log(v[2])))};
}

WidthMoves::Stored WidthMoves::stored(const Values& v) noexcept KM_REALTIME {
    return {static_cast<float>(v[0]), static_cast<float>(v[1]), static_cast<float>(v[2])};
}

WidthMoves::Values WidthMoves::average() const noexcept KM_REALTIME {
    const double part = 1.0 / static_cast<double>(length_);
    return {sum_[0] * part, std::exp(sum_[1] * part), std::exp(sum_[2] * part)};
}

WidthMoves::Values WidthMoves::goal() const noexcept KM_REALTIME { // stereoSettings() of the values
    return {widener_ ? static_cast<double>(raw_[0]) : 1.0, static_cast<double>(raw_[1]),
            static_cast<double>(monoBelow_ ? std::max(raw_[2], raw_[3]) : raw_[2])};
}

WidthMoves::Values WidthMoves::faded() const noexcept KM_REALTIME {
    const double part = static_cast<double>(fadeLeft_) / static_cast<double>(fadeLen_);
    return {fadeFrom_[0] * part, fadeFrom_[1] * part, fadeFrom_[2] * part};
}

void WidthMoves::settleAt(const Values& settings) noexcept KM_REALTIME {
    goal_ = settings;
    const Values v = scaled(settings);
    std::fill(goals_.begin(), goals_.end(), stored(v));
    std::fill(bends_.begin(), bends_.end(), std::uint8_t{0});
    for (std::size_t c = 0; c < kValues; ++c) sum_[c] = v[c] * static_cast<double>(length_);
    last_ = beforeLast_ = v;
    at_ = 0;
    held_ = length_;
}

bool WidthMoves::note(const ParamValues& effective, std::size_t fade, bool fromSilence) noexcept KM_REALTIME {
    const auto step = [&](pid::Fx fx, std::uint32_t slot) noexcept KM_REALTIME {
        const ParamId id = pid::fx(fx, slot);
        return quantise(*ParamRegistry::instance().find(id), effective.get(id));
    };
    Values before = goal();
    if (leading_ && calm_ >= delay_ + piece_) leading_ = false; // the stage stands where it was sent
    if (leading_ && held_ < length_) before = average();
    const Values rest = faded();
    raw_ = {step(pid::Fx::Widener, pid::kWidenerWidth), step(pid::Fx::Widener, pid::kWidenerFreq),
            step(pid::Fx::Widener, pid::kWidenerLowBypass), step(pid::Fx::MonoBelow, pid::kMonoBelowFreq)};
    widener_ = step(pid::Fx::Widener, pid::kFxEnabled) >= 0.5f;
    monoBelow_ = step(pid::Fx::MonoBelow, pid::kFxEnabled) >= 0.5f;
    const Values goes = goal();
    for (std::size_t c = 0; c < kValues; ++c) fadeFrom_[c] = before[c] + rest[c] - goes[c];
    fadeLen_ = std::max<std::size_t>(fade, 1);
    fadeLeft_ = fromSilence || fadeFrom_ == Values{} ? 0 : fadeLen_;
    if (fromSilence) leading_ = false;
    if (!leading_) return true;
    settleAt(goes);
    return false;
}

bool WidthMoves::same(const Stored& a, const Stored& b) noexcept KM_REALTIME {
    return (a[0] <= 1.0f && b[0] <= 1.0f) || a == b; // without a side the filters do not matter
}

dsp::StereoWidth::Settings WidthMoves::settingsOf(const Stored& v) noexcept KM_REALTIME {
    return {v[0], v[1], v[2]};
}

void WidthMoves::read(std::size_t sample) noexcept KM_REALTIME {
    for (std::size_t p = 0; p < params_.size(); ++p) {
        if (!params_[p].moves()) continue;
        const float v = params_[p].at(sample);
        if (params_[p].left()) raw_[p] = v;
    }
}

void WidthMoves::lead(std::size_t sample, std::size_t n) noexcept KM_REALTIME {
    for (std::size_t i = 0; i < n; ++i) {
        read(sample + i);
        const Values settings = goal();
        const bool stays = settings == goal_;
        held_ = stays ? held_ + 1 : 1;
        goal_ = settings;
        const Values g = stays ? last_ : scaled(settings);
        // A bend: the line turns by more than 0.02 or 2 percent within a sample. Smaller ones are part of a curve.
        bool bend = false;
        for (std::size_t c = 0; c < kValues; ++c) bend = bend || std::abs(g[c] - 2.0 * last_[c] + beforeLast_[c]) > 0.02;
        beforeLast_ = last_;
        last_ = g;
        Point& to = ahead_[delay_ + i];
        to.cut = bend || bends_[at_] != 0;
        bends_[at_] = bend ? 1 : 0;
        const Stored& old = goals_[at_];
        for (std::size_t c = 0; c < kValues; ++c) sum_[c] += g[c] - static_cast<double>(old[c]);
        goals_[at_] = stored(g);
        at_ = at_ + 1 < length_ ? at_ + 1 : 0;
        if (held_ == length_) // no rounding is carried on
            for (std::size_t c = 0; c < kValues; ++c) sum_[c] = g[c] * static_cast<double>(length_);
        Values v = held_ < length_ ? average() : settings;
        if (fadeLeft_ > 0) {
            --fadeLeft_;
            const Values rest = faded();
            for (std::size_t c = 0; c < kValues; ++c) v[c] += rest[c];
        }
        to.v = stored(v);
        calm_ = held_ >= length_ && fadeLeft_ == 0 ? calm_ + 1 : 0;
    }
}

void WidthMoves::process(dsp::StereoWidth& stage, std::size_t sample, const float* early, const float* mid, float* left, float* right,
                         std::size_t n) noexcept KM_REALTIME {
    std::size_t done = 0;
    if (!leading_) {
        const Values stands = goal();
        std::size_t still = 0;
        while (still < n && (read(sample + still), goal() == stands)) ++still;
        stage.process(early, mid, left, right, still);
        pass(still);
        done = still;
        if (still < n) {
            leading_ = true;
            Values v = stands;
            settleAt(v);
            const Values rest = faded();
            for (std::size_t c = 0; c < kValues; ++c) v[c] += rest[c];
            std::fill(ahead_.begin(), ahead_.end(), Point{stored(v), false});
            now_ = stored(v); // until the first move arrives there, the stage does what the last note said
            pieceLeft_ = 0;
            calm_ = 0;
        }
    }
    while (done < n) {
        const std::size_t k = std::min(n - done, maxChunk_);
        lead(sample + done, k);
        std::size_t i = 0;
        const auto run = [&](std::size_t m) noexcept KM_REALTIME {
            const std::size_t at = done + i;
            stage.process(early + at, mid + at, left + at, right + at, m);
            i += m;
        };
        while (i < k) {
            if (pieceLeft_ == 0) {
                std::size_t still = 0;
                while (i + still < k && same(ahead_[i + still].v, now_)) ++still;
                if (still > 0) {
                    run(still);
                    continue;
                }
                std::size_t m = 1;
                while (m < piece_ && !ahead_[i + m].cut) ++m;
                now_ = ahead_[i + m - 1].v;
                stage.schedule(settingsOf(now_), 0, m);
                pieceLeft_ = m;
            }
            const std::size_t m = std::min(pieceLeft_, k - i);
            pieceLeft_ -= m;
            run(m);
        }
        std::copy_n(ahead_.begin() + static_cast<std::ptrdiff_t>(k), delay_, ahead_.begin());
        done += k;
    }
}

} // namespace km::engine
