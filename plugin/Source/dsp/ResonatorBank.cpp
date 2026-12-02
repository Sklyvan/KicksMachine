#include "dsp/ResonatorBank.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <numbers>
#include <span>

namespace km::dsp {

namespace {

constexpr std::array<int, 12> kChromatic{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
constexpr std::array<int, 7> kMajor{0, 2, 4, 5, 7, 9, 11};
constexpr std::array<int, 7> kNaturalMinor{0, 2, 3, 5, 7, 8, 10};
constexpr std::array<int, 7> kHarmonicMinor{0, 2, 3, 5, 7, 8, 11};
constexpr std::array<int, 7> kPhrygian{0, 1, 3, 5, 7, 8, 10};
constexpr std::array<int, 5> kMinorPentatonic{0, 3, 5, 7, 10};
constexpr std::array<int, 5> kMajorPentatonic{0, 2, 4, 7, 9};
constexpr std::array<int, 6> kWholeTone{0, 2, 4, 6, 8, 10};

std::span<const int> degrees(ResonatorScale s) noexcept {
    switch (s) {
    case ResonatorScale::Chromatic: return kChromatic;
    case ResonatorScale::Major: return kMajor;
    case ResonatorScale::NaturalMinor: return kNaturalMinor;
    case ResonatorScale::HarmonicMinor: return kHarmonicMinor;
    case ResonatorScale::Phrygian: return kPhrygian;
    case ResonatorScale::MinorPentatonic: return kMinorPentatonic;
    case ResonatorScale::MajorPentatonic: return kMajorPentatonic;
    case ResonatorScale::WholeTone: return kWholeTone;
    }
    return kChromatic;
}

constexpr double kLn1000 = 6.907755278982137; // T60: amplitude falls by 1000

} // namespace

void ResonatorBank::prepare(double sampleRate, int maxBlock) noexcept {
    sr_ = sampleRate;
    maxBlock_ = static_cast<std::size_t>(std::max(maxBlock, 1));
    acc_.assign(maxBlock_ * simd::kGroup, 0.0f);
    if (!pathSet_) path_ = simd::best();
    dirty_ = true;
    updateCoefficients();
    reset();
}

void ResonatorBank::reset() noexcept {
    std::fill(std::begin(bank_.ic1), std::end(bank_.ic1), 0.0f);
    std::fill(std::begin(bank_.ic2), std::end(bank_.ic2), 0.0f);
    mix_.snap(mix_.target());
}

void ResonatorBank::setNoteHz(float f0) noexcept {
    if (f0 != f0_) {
        f0_ = f0;
        dirty_ = true;
    }
}

void ResonatorBank::setCount(int n) noexcept {
    n = std::clamp(n, 1, kMaxResonators);
    if (n != count_) {
        count_ = n;
        dirty_ = true;
    }
}

void ResonatorBank::setTuning(ResonatorTuning t) noexcept {
    if (t != tuning_) {
        tuning_ = t;
        dirty_ = true;
    }
}

void ResonatorBank::setScale(ResonatorScale s) noexcept {
    if (s != scale_) {
        scale_ = s;
        dirty_ = true;
    }
}

void ResonatorBank::setDecay(float t60Seconds) noexcept {
    t60Seconds = std::clamp(t60Seconds, kMinDecay, kMaxDecay);
    if (t60Seconds != decay_) {
        decay_ = t60Seconds;
        dirty_ = true;
    }
}

void ResonatorBank::setTilt(float dbPerOctave) noexcept {
    if (dbPerOctave != tilt_) {
        tilt_ = dbPerOctave;
        dirty_ = true;
    }
}

void ResonatorBank::setMix(float wet) noexcept { mix_.setTarget(std::clamp(wet, 0.0f, 1.0f)); }

void ResonatorBank::setSimdPath(simd::Path p) noexcept {
    path_ = simd::resolve(p);
    pathSet_ = true;
}

double ResonatorBank::resonatorHz(int i) const noexcept {
    const double f0 = static_cast<double>(f0_);
    if (tuning_ == ResonatorTuning::Harmonic) return f0 * static_cast<double>(i + 1);
    const auto deg = degrees(scale_);
    const int size = static_cast<int>(deg.size());
    const int semis = 12 * (i / size) + deg[static_cast<std::size_t>(i % size)];
    return f0 * std::exp2(static_cast<double>(semis) / 12.0);
}

void ResonatorBank::updateCoefficients() noexcept {
    if (!dirty_) return;
    dirty_ = false;
    const double fMax = 0.45 * sr_;
    const double fRef = std::max(resonatorHz(0), 1e-3);
    const double tiltExp = static_cast<double>(tilt_) / (20.0 * std::log10(2.0));
    const auto n = static_cast<std::size_t>(count_);
    bank_.padded = simd::padToGroup(n);
    for (std::size_t i = 0; i < simd::SvfBank::kMax; ++i) {
        double f = i < n ? resonatorHz(static_cast<int>(i)) : 0.1 * sr_;
        const bool audible = i < n && f > 0.0 && f < fMax;
        f = std::clamp(f, 1.0, fMax);
        const double q = std::max(0.5, std::numbers::pi * f * static_cast<double>(decay_) / kLn1000);
        const double g = std::tan(std::numbers::pi * f / sr_), k = 1.0 / q;
        const double a1 = 1.0 / (1.0 + g * (g + k));
        bank_.a1[i] = static_cast<float>(a1);
        bank_.a2[i] = static_cast<float>(g * a1);
        bank_.a3[i] = static_cast<float>(g * g * a1);
        // k * v1 is the band-pass with unity gain at its centre.
        bank_.gain[i] = audible ? static_cast<float>(k * std::pow(f / fRef, tiltExp)) : 0.0f;
        if (i >= n) bank_.ic1[i] = bank_.ic2[i] = 0.0f;
    }
}

void ResonatorBank::process(float* data, std::size_t n) noexcept {
    if (maxBlock_ == 0) return; // not prepared
    updateCoefficients();
    while (n > 0) {
        const std::size_t m = std::min(n, maxBlock_);
        simd::processSvfBank(path_, bank_, data, m, acc_.data());
        const float* acc = acc_.data();
        for (std::size_t i = 0; i < m; ++i, acc += simd::kGroup) {
            const float wet = simd::reduceGroup(acc);
            const float mix = mix_.next();
            data[i] = (1.0f - mix) * data[i] + mix * wet;
        }
        data += m;
        n -= m;
    }
}

} // namespace km::dsp
