#include "dsp/AutomationLane.h"

#include <algorithm>
#include <cmath>

namespace km::dsp {

namespace {
double clampFinite(double x, double lo, double hi) noexcept { return x >= lo ? (x <= hi ? x : hi) : lo; } // NaN -> lo
} // namespace

void AutomationLane::prepare(double sampleRate, int maxBlock) noexcept {
    sampleRate_ = sampleRate > 0.0 ? sampleRate : 48000.0;
    env_.prepare(sampleRate_, maxBlock);
    rebuild();
    reset();
}

void AutomationLane::reset() noexcept {
    running_ = false;
    env_.reset();
    value_ = bps_[0].value;
}

bool AutomationLane::setBreakpoints(std::span<const LaneBreakpoint> bps) noexcept {
    if (bps.size() < kMinBreakpoints || bps.size() > kMaxBreakpoints) return false;
    float prev = 0.0f;
    for (const LaneBreakpoint& b : bps) {
        if (!std::isfinite(b.time) || !std::isfinite(b.value) || !std::isfinite(b.tension)) return false;
        if (b.time < 0.0f || b.time > 1.0f || b.time < prev) return false;
        if (b.tension < -1.0f || b.tension > 1.0f) return false;
        prev = b.time;
    }
    count_ = bps.size();
    std::copy(bps.begin(), bps.end(), bps_.begin());
    rebuild();
    if (!running_) value_ = bps_[0].value;
    return true;
}

void AutomationLane::setLengthSeconds(double seconds) noexcept {
    lengthSeconds_ = clampFinite(seconds, 0.0, kMaxSeconds);
    tempoSynced_ = false;
    rebuild();
}

void AutomationLane::setLengthBeats(double beats, double bpm) noexcept {
    const double b = clampFinite(beats, 0.0, kMaxBeats);
    const double t = clampFinite(bpm, 20.0, 999.0);
    lengthSeconds_ = b * 60.0 / t;
    tempoSynced_ = true;
    rebuild();
}

std::size_t AutomationLane::lengthSamples() const noexcept {
    return static_cast<std::size_t>(std::llround(lengthSeconds_ * sampleRate_));
}

std::size_t AutomationLane::breakpointSample(std::size_t k) const noexcept { return pos_[std::min(k, count_ - 1)]; }

void AutomationLane::rebuild() noexcept {
    // Breakpoint positions from the exact (unrounded) length, so each lands on its own nearest sample.
    const double len = lengthSeconds_ * sampleRate_;
    for (std::size_t k = 0; k < count_; ++k)
        pos_[k] = static_cast<std::size_t>(std::llround(static_cast<double>(bps_[k].time) * len));

    // Only the configured copy changes here; env_ keeps the running note until the next noteOn().
    std::size_t m = 0;
    if (pos_[0] > 0) segs_[m++] = {static_cast<double>(pos_[0]) / sampleRate_, bps_[0].value, 0.0f}; // hold
    for (std::size_t k = 1; k < count_; ++k)
        segs_[m++] = {static_cast<double>(pos_[k] - pos_[k - 1]) / sampleRate_, bps_[k].value, bps_[k - 1].tension};
    segCount_ = m;
}

void AutomationLane::noteOn() noexcept {
    if (!enabled_) {
        running_ = false;
        return;
    }
    env_.setStart(bps_[0].value); // latch the configured shape for this note
    env_.setSegments(segs_.data(), segCount_);
    env_.noteOn();
    running_ = !env_.finished();
    value_ = env_.value();
}

bool AutomationLane::processActive(float* out, std::size_t n) noexcept KM_REALTIME {
    if (n == 0) return true;
    env_.process(out, n);
    value_ = out[n - 1];
    if (env_.finished()) {
        running_ = false;
        value_ = env_.value();
    }
    return true;
}

double AutomationLane::valueAt(double seconds) const noexcept {
    const double s = seconds * sampleRate_;
    if (!(s >= static_cast<double>(pos_[0]))) return bps_[0].value;
    for (std::size_t k = 1; k < count_; ++k) {
        const auto a = static_cast<double>(pos_[k - 1]);
        const auto b = static_cast<double>(pos_[k]);
        if (s < b) {
            const double x = (s - a) / (b - a);
            return bps_[k - 1].value + (static_cast<double>(bps_[k].value) - bps_[k - 1].value) *
                                           Envelope::shape(x, bps_[k - 1].tension);
        }
    }
    return bps_[count_ - 1].value;
}

} // namespace km::dsp
