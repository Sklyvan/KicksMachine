#include "dsp/StaticEq.h"

#include "dsp/Denormals.h"

#include <cmath>

namespace km::dsp {

namespace {
constexpr double kMinHz = 10.0, kMaxFreqFrac = 0.49, kMinQ = 0.1, kMaxQ = 40.0, kMaxGainDb = 36.0;

double clampTo(double v, double lo, double hi) noexcept { return v < lo ? lo : (v > hi ? hi : v); }

bool hasGain(RbjType t) noexcept { return t == RbjType::Peak || t == RbjType::LowShelf || t == RbjType::HighShelf; }

float keepIfNonFinite(float next, float previous) noexcept { return std::isfinite(next) ? next : previous; }

/// One band of the chain, copied into locals so the per-sample loop keeps everything in registers.
struct Stage {
    double b0, b1, b2, a1, a2, s1, s2;
};

/// N bands in series, per sample over the bands, in double between bands (D-245). TDF2 with the
/// per-sample flush of both states (contract item 7). N is a compile-time constant so the states stay
/// in registers and successive samples of different bands overlap in the pipeline.
template <std::size_t N>
void runChain(Stage* st, float* data, std::size_t n) noexcept KM_REALTIME {
    std::array<Stage, N> s;
    for (std::size_t k = 0; k < N; ++k) s[k] = st[k];
    constexpr double T = StaticEq::kFlushLevel;
    for (std::size_t i = 0; i < n; ++i) {
        double x = data[i];
        for (std::size_t k = 0; k < N; ++k) {
            Stage& b = s[k];
            const double y = b.b0 * x + b.s1;
            double n1 = (b.b1 * x + b.s2) - b.a1 * y; // the state term first: shorter dependency on y
            double n2 = b.b2 * x - b.a2 * y;
            if (std::abs(n1) < T && std::abs(n2) < T) { // predictable: off the state's dependency chain
                n1 = 0.0;
                n2 = 0.0;
            }
            b.s1 = n1;
            b.s2 = n2;
            x = y;
        }
        data[i] = static_cast<float>(x);
    }
    for (std::size_t k = 0; k < N; ++k) {
        st[k].s1 = s[k].s1;
        st[k].s2 = s[k].s2;
    }
}
} // namespace

StaticEq::Effective StaticEq::effective(const BandSettings& raw) const noexcept {
    Effective e;
    e.type = raw.type;
    e.freqHz = clampTo(raw.freqHz, kMinHz, kMaxFreqFrac * sampleRate_);
    e.q = clampTo(raw.q, kMinQ, kMaxQ);
    e.gainDb = hasGain(raw.type) ? clampTo(raw.gainDb, -kMaxGainDb, kMaxGainDb) : 0.0; // the others have none
    return e;
}

void StaticEq::recompute(Band& b) noexcept {
    b.eff = effective(b.raw);
    b.c = rbjCoefs(b.eff.type, sampleRate_, b.eff.freqHz, b.eff.gainDb, b.eff.q);
    ++updates_;
}

void StaticEq::prepare(double sampleRate, int /*maxBlock*/) noexcept {
    sampleRate_ = sampleRate > 0.0 ? sampleRate : 48000.0;
    for (Band& b : bands_)
        if (b.raw.enabled) recompute(b);
    reset();
}

void StaticEq::reset() noexcept {
    for (Band& b : bands_) {
        b.s1 = 0.0;
        b.s2 = 0.0;
    }
}

void StaticEq::setBand(std::size_t index, const BandSettings& settings) noexcept {
    if (index >= kMaxBands) return;
    Band& b = bands_[index];
    const bool wasEnabled = b.raw.enabled;
    b.raw.enabled = settings.enabled;
    b.raw.type = settings.type;
    b.raw.freqHz = keepIfNonFinite(settings.freqHz, b.raw.freqHz);
    b.raw.gainDb = keepIfNonFinite(settings.gainDb, b.raw.gainDb);
    b.raw.q = keepIfNonFinite(settings.q, b.raw.q);
    if (!settings.enabled) return; // disabled bands are not maintained; enabling recomputes
    if (!wasEnabled) {
        b.s1 = 0.0; // a bypassed band's state is stale: start clean
        b.s2 = 0.0;
        recompute(b);
        return;
    }
    if (!(effective(b.raw) == b.eff)) recompute(b);
}

void StaticEq::process(float* data, std::size_t n) noexcept KM_REALTIME {
    if (n == 0) return;
    const ScopedNoDenormals noDenormals;
    std::array<Stage, kMaxBands> st;
    std::array<Band*, kMaxBands> src;
    std::size_t count = 0;
    for (Band& b : bands_) {
        if (!b.raw.enabled) continue;
        st[count] = {b.c.b0, b.c.b1, b.c.b2, b.c.a1, b.c.a2, b.s1, b.s2};
        src[count++] = &b;
    }
    switch (count) {
    case 0: return; // every band disabled: the input passes bit for bit
    case 1: runChain<1>(st.data(), data, n); break;
    case 2: runChain<2>(st.data(), data, n); break;
    case 3: runChain<3>(st.data(), data, n); break;
    case 4: runChain<4>(st.data(), data, n); break;
    case 5: runChain<5>(st.data(), data, n); break;
    case 6: runChain<6>(st.data(), data, n); break;
    case 7: runChain<7>(st.data(), data, n); break;
    default: runChain<8>(st.data(), data, n); break;
    }
    for (std::size_t k = 0; k < count; ++k) {
        src[k]->s1 = st[k].s1;
        src[k]->s2 = st[k].s2;
    }
}

} // namespace km::dsp
