#include "dsp/ResonatorBank.h"

#include "dsp/Denormals.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <iterator>
#include <limits>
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

// Whole-bank tuning compensation (DECISIONS D-059). The TPT band-pass is an exact bilinear map, so
// the digital bank response at w equals the analog one at W = tan(w / 2):
//   H(W) = sum_j c_j t(W / G_j),  t(u) = j k_j u / (1 - u^2 + j k_j u),  c_j = tilt gain,
// with G_j the warped centre of resonator j. Its peaks are where d|H|^2/dW = 2 Re(conj(H) H') = 0
// with 2 (|H'|^2 + Re(conj(H) H'')) < 0. Each peak is found by Newton from its target and the
// centres move by the log error until every peak sits on its target.
constexpr int kMaxSolveIterations = 6;
constexpr int kMaxPeakSteps = 12;
constexpr double kConvergedCents = 0.01; // 100 times inside the 1 cent criterion
constexpr double kResolvedCents = 1.0;

struct BankSums {
    double hr = 0.0, hi = 0.0;   // H
    double h1r = 0.0, h1i = 0.0; // dH/dW
    double h2r = 0.0, h2i = 0.0; // d2H/dW2
};

/// H, H' and H'' of the bank at W, in plain doubles (no std::complex division helpers).
BankSums bankSums(double W, const double* G, const double* k, const double* c, std::size_t m) noexcept {
    BankSums s;
    for (std::size_t j = 0; j < m; ++j) {
        const double u = W / G[j];
        const double dr = 1.0 - u * u, di = k[j] * u; // D = 1 - u^2 + j k u
        const double dpr = -2.0 * u, dpi = k[j];      // D' = -2 u + j k
        const double den = dr * dr + di * di;
        const double ir = dr / den, ii = -di / den;                        // 1 / D
        const double i2r = ir * ir - ii * ii, i2i = 2.0 * ir * ii;         // 1 / D^2
        const double i3r = i2r * ir - i2i * ii, i3i = i2r * ii + i2i * ir; // 1 / D^3
        const double ck = c[j] * k[j]; // every numerator is j ck (...)
        // t = j ck u / D
        s.hr += -ck * u * ii;
        s.hi += ck * u * ir;
        // dt/du = j ck (1 + u^2) / D^2, over G for d/dW
        const double a1 = ck * (1.0 + u * u) / G[j];
        s.h1r += -a1 * i2i;
        s.h1i += a1 * i2r;
        // d2t/du2 = j ck 2 (u D - (1 + u^2) D') / D^3, over G^2
        const double nr = u * dr - (1.0 + u * u) * dpr, ni = u * di - (1.0 + u * u) * dpi;
        const double a2 = 2.0 * ck / (G[j] * G[j]);
        const double pr = nr * i3r - ni * i3i, pi = nr * i3i + ni * i3r;
        s.h2r += -a2 * pi;
        s.h2i += a2 * pr;
    }
    return s;
}

/// Peak of |H| near W0 by Newton on d|H|^2/dW, steps limited to a quarter of the bandwidth bw.
/// Returns a negative value when there is no maximum there (neighbouring peaks merged).
double peakNear(double W0, double bw, const double* G, const double* k, const double* c, std::size_t m) noexcept {
    double W = W0;
    for (int it = 0; it < kMaxPeakSteps; ++it) {
        const BankSums s = bankSums(W, G, k, c, m);
        const double d1 = 2.0 * (s.hr * s.h1r + s.hi * s.h1i);
        const double d2 = 2.0 * (s.h1r * s.h1r + s.h1i * s.h1i + s.hr * s.h2r + s.hi * s.h2i);
        if (!(d2 < 0.0)) return -1.0; // not at a maximum
        const double step = std::clamp(-d1 / d2, -0.25 * bw, 0.25 * bw);
        W += step;
        if (!(W > 0.0)) return -1.0;
        if (std::abs(step) <= 1e-9 * W) break; // 2e-6 cents
    }
    return W;
}

/// Tuned frequency of resonator i for settings s.
double tunedHz(const ResonatorSettings& s, int i) noexcept {
    const double f0 = static_cast<double>(s.noteHz);
    if (s.tuning == ResonatorTuning::Harmonic) return f0 * static_cast<double>(i + 1);
    const auto deg = degrees(s.scale);
    const int size = static_cast<int>(deg.size());
    const int semis = 12 * (i / size) + deg[static_cast<std::size_t>(i % size)];
    return f0 * std::exp2(static_cast<double>(semis) / 12.0);
}

std::atomic<std::uint64_t> gSolves{0};

} // namespace

void ResonatorBank::design(const ResonatorSettings& s, double sampleRate, ResonatorDesign& out, bool compensate) noexcept {
    const double sr = sampleRate;
    const double fMax = 0.45 * sr;
    const double fRef = std::max(tunedHz(s, 0), 1e-3);
    const double tiltExp = static_cast<double>(s.tilt) / (20.0 * std::log10(2.0));
    const auto n = static_cast<std::size_t>(s.count);
    out.settings = s;
    out.sampleRate = sr;
    out.padded = simd::padToGroup(n);

    // Targets: warped centre, damping k (from the ring time at the target) and tilt gain c.
    constexpr std::size_t kMax = simd::SvfBank::kMax;
    double target[kMax], k[kMax], c[kMax], centre[kMax], bestCentre[kMax], logErr[kMax];
    std::size_t audible = 0; // the tunings ascend, so the audible resonators are a prefix
    for (std::size_t i = 0; i < kMax; ++i) {
        double f = i < n ? tunedHz(s, static_cast<int>(i)) : 0.1 * sr;
        if (i < n && f > 0.0 && f < fMax && audible == i) audible = i + 1;
        f = std::clamp(f, 1.0, fMax);
        const double q = std::max(0.5, std::numbers::pi * f * static_cast<double>(s.decay) / kLn1000);
        target[i] = centre[i] = bestCentre[i] = std::tan(std::numbers::pi * f / sr);
        k[i] = 1.0 / q;
        c[i] = i < audible ? std::pow(f / fRef, tiltExp) : 0.0; // muted from 0.45 fs up
    }

    // Whole-bank compensation (D-059): move the centres so the composite peaks land on the
    // targets. Bounded: at most kMaxSolveIterations rounds of `audible` Newton peak searches.
    // Each centre moves by its peak's log error divided by the sensitivity s_i = dlog(p_i) /
    // dlog(G_i), estimated by a secant over the last two rounds (1 in the first round, clamped):
    // near the merge boundary s_i falls well below 1 and the plain fixed point would crawl.
    double best = std::numeric_limits<double>::infinity();
    if (compensate) {
        gSolves.fetch_add(1, std::memory_order_relaxed);
        double prevLogG[kMax], prevErr[kMax];
        for (int it = 0; it < kMaxSolveIterations && audible > 1; ++it) {
            double worst = 0.0;
            bool found = true;
            for (std::size_t i = 0; i < audible; ++i) {
                const double p = peakNear(target[i], target[i] * k[i], centre, k, c, audible);
                if (p <= 0.0) {
                    found = false;
                    break;
                }
                logErr[i] = std::log(p / target[i]);
                worst = std::max(worst, std::abs(1200.0 * std::log2(std::atan(p) / std::atan(target[i]))));
            }
            if (!found || !std::isfinite(worst)) break;
            if (worst < best) {
                best = worst;
                std::copy(centre, centre + audible, bestCentre);
            }
            if (worst < kConvergedCents) break;
            for (std::size_t i = 0; i < audible; ++i) {
                const double logG = std::log(centre[i]);
                double sens = 1.0;
                if (it > 0 && logG != prevLogG[i]) sens = std::clamp((logErr[i] - prevErr[i]) / (logG - prevLogG[i]), 0.1, 2.0);
                prevLogG[i] = logG;
                prevErr[i] = logErr[i];
                centre[i] = std::exp(logG - logErr[i] / sens);
            }
        }
    }
    // Unresolved: bestCentre holds the closest centres found, or the plain tuning when the
    // neighbouring peaks had already merged before any compensation (or no solve ran).
    out.compensated = compensate;
    out.resolved = audible <= 1 || (compensate && best <= kResolvedCents);
    out.peakErrorCents = audible <= 1 ? 0.0 : best;

    for (std::size_t i = 0; i < kMax; ++i) {
        const double g = bestCentre[i];
        const double a1 = 1.0 / (1.0 + g * (g + k[i]));
        out.a1[i] = static_cast<float>(a1);
        out.a2[i] = static_cast<float>(g * a1);
        out.a3[i] = static_cast<float>(g * g * a1);
        // k * v1 is the band-pass with unity gain at its centre.
        out.gain[i] = static_cast<float>(k[i] * c[i]);
    }
}

std::uint64_t ResonatorBank::solveCount() noexcept { return gSolves.load(std::memory_order_relaxed); }

void ResonatorBank::prepare(double sampleRate, int maxBlock) noexcept {
    sr_ = sampleRate;
    maxBlock_ = static_cast<std::size_t>(std::max(maxBlock, 1));
    acc_.assign(maxBlock_ * simd::kGroup, 0.0f);
    if (!pathSet_) path_ = simd::best();
    updateCoefficients();
    reset();
}

void ResonatorBank::reset() noexcept {
    applyPending();
    std::fill(std::begin(bank_.ic1), std::end(bank_.ic1), 0.0f);
    std::fill(std::begin(bank_.ic2), std::end(bank_.ic2), 0.0f);
    mix_.snap(mix_.target());
}

// Non-finite parameter values are ignored (D-058).
void ResonatorBank::setNoteHz(float f0) noexcept {
    if (std::isfinite(f0) && f0 != settings_.noteHz) {
        settings_.noteHz = f0;
        dirty_ = true;
    }
}

void ResonatorBank::setCount(int n) noexcept {
    n = std::clamp(n, 1, kMaxResonators);
    if (n != settings_.count) {
        settings_.count = n;
        dirty_ = true;
    }
}

void ResonatorBank::setTuning(ResonatorTuning t) noexcept {
    if (t != settings_.tuning) {
        settings_.tuning = t;
        dirty_ = true;
    }
}

void ResonatorBank::setScale(ResonatorScale s) noexcept {
    if (s != settings_.scale) {
        settings_.scale = s;
        dirty_ = true;
    }
}

void ResonatorBank::setDecay(float t60Seconds) noexcept {
    if (!std::isfinite(t60Seconds)) return;
    t60Seconds = std::clamp(t60Seconds, kMinDecay, kMaxDecay);
    if (t60Seconds != settings_.decay) {
        settings_.decay = t60Seconds;
        dirty_ = true;
    }
}

void ResonatorBank::setTilt(float dbPerOctave) noexcept {
    if (!std::isfinite(dbPerOctave)) return;
    dbPerOctave = std::clamp(dbPerOctave, -kMaxTilt, kMaxTilt);
    if (dbPerOctave != settings_.tilt) {
        settings_.tilt = dbPerOctave;
        dirty_ = true;
    }
}

void ResonatorBank::setMix(float wet) noexcept {
    if (std::isfinite(wet)) mix_.setTarget(std::clamp(wet, 0.0f, 1.0f));
}

void ResonatorBank::setSimdPath(simd::Path p) noexcept {
    path_ = simd::resolve(p);
    pathSet_ = true;
}

double ResonatorBank::resonatorHz(int i) const noexcept { return tunedHz(settings_, i); }

void ResonatorBank::updateCoefficients() noexcept {
    design(settings_, sr_, scratch_, true);
    apply(scratch_);
}

void ResonatorBank::publishDesign(const ResonatorDesign& d) noexcept {
    published_.back() = d;
    published_.publish();
}

void ResonatorBank::apply(const ResonatorDesign& d) noexcept {
    const auto n = static_cast<std::size_t>(d.settings.count);
    bank_.padded = d.padded;
    for (std::size_t i = 0; i < simd::SvfBank::kMax; ++i) {
        bank_.a1[i] = d.a1[i];
        bank_.a2[i] = d.a2[i];
        bank_.a3[i] = d.a3[i];
        bank_.gain[i] = d.gain[i];
        if (i >= n) bank_.ic1[i] = bank_.ic2[i] = 0.0f;
    }
    resolved_ = d.resolved;
    compensated_ = d.compensated;
    peakErrorCents_ = d.peakErrorCents;
    dirty_ = false;
}

// Audio thread (D-176): a published design for exactly the current settings and sample rate if
// there is one, else the plain tuning when the settings changed. Never the solve.
void ResonatorBank::applyPending() noexcept {
    const bool fresh = published_.fetch();
    if (fresh || dirty_) {
        const ResonatorDesign& d = published_.front();
        if (d.compensated && d.sampleRate == sr_ && d.settings == settings_) {
            apply(d);
            return;
        }
    }
    if (dirty_) {
        design(settings_, sr_, scratch_, false);
        apply(scratch_);
    }
}

void ResonatorBank::process(float* data, std::size_t n) noexcept {
    const ScopedNoDenormals noDenormals; // D-154: every block process() holds the guard
    if (maxBlock_ == 0) return; // not prepared
    applyPending();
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
