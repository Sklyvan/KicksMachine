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
// with 2 (|H'|^2 + Re(conj(H) H'')) < 0. Resonator i's peak is the local maximum of |H|^2 inside
// its own window, half-way to each neighbouring target, bracketed by a sign change of d|H|^2/dW
// and refined by safeguarded Newton (D-176 amended). The centres then move by a damped share of
// the log error, round after round, until every peak sits on its target.
constexpr int kMaxSolveRounds = 80;      // damped rounds; resolvable settings need at most about 30
constexpr int kGiveUpRounds = 16;        // stop once 16 rounds bring no 10% gain (or no full peak set)
constexpr int kMaxMarchSteps = 64;       // bracketing steps of at most a quarter bandwidth
constexpr int kMaxRefineSteps = 60;      // safeguarded Newton inside the bracket
constexpr double kConvergedCents = 0.01; // 100 times inside the 1 cent criterion
constexpr double kResolvedCents = 1.0;
constexpr double kStepCap = 0.5;         // centre move per round: at most half a bandwidth (log, times k)
constexpr double kEdgeStepCap = 0.1;     // ... a tenth while its peak is missing (rises to the window edge)
constexpr double kMinStepScale = 0.125;  // per-resonator damping: halved on overshoot, down to 1/8
constexpr double kStepGrowth = 1.2;      // ... and grown by 1.2 (up to 1) while the error keeps its sign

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

struct Slope {
    double d1, d2; // d|H|^2/dW and d2|H|^2/dW2
};

Slope slope(double W, const double* G, const double* k, const double* c, std::size_t m) noexcept {
    const BankSums s = bankSums(W, G, k, c, m);
    return {2.0 * (s.hr * s.h1r + s.hi * s.h1i), 2.0 * (s.h1r * s.h1r + s.h1i * s.h1i + s.hr * s.h2r + s.hi * s.h2i)};
}

/// d|H|^2/dW alone, for the bracketing march, which needs no curvature: the H and H' sums of
/// bankSums with the same expressions in the same order, so the value is bit-identical to
/// slope().d1 at about half the cost (no third power of 1 / D, no second-derivative numerator).
double slopeD1(double W, const double* G, const double* k, const double* c, std::size_t m) noexcept {
    double hr = 0.0, hi = 0.0, h1r = 0.0, h1i = 0.0;
    for (std::size_t j = 0; j < m; ++j) {
        const double u = W / G[j];
        const double dr = 1.0 - u * u, di = k[j] * u;
        const double den = dr * dr + di * di;
        const double ir = dr / den, ii = -di / den;
        const double i2r = ir * ir - ii * ii, i2i = 2.0 * ir * ii;
        const double ck = c[j] * k[j];
        hr += -ck * u * ii;
        hi += ck * u * ir;
        const double a1 = ck * (1.0 + u * u) / G[j];
        h1r += -a1 * i2i;
        h1i += a1 * i2r;
    }
    return 2.0 * (hr * h1r + hi * h1i);
}

/// Peak of resonator i: the local maximum of |H|^2 in its window [lo, hi] (half-way to each
/// neighbouring target) reached uphill from W0. Bracket: march uphill in steps of at most a
/// quarter of the bandwidth bw until d|H|^2/dW changes sign; refine: Newton kept inside the
/// bracket, bisection when Newton leaves it. When |H|^2 rises all the way to the window edge the
/// resonator has no peak of its own (merged into a neighbour's): `interior` is false and the edge
/// is returned, so the caller can still move the centre (by a capped step) towards a peak.
double peakIn(double W0, double lo, double hi, double bw, const double* G, const double* k, const double* c,
              std::size_t m, bool& interior) noexcept {
    interior = true;
    const double x0 = std::clamp(W0, lo, hi);
    const Slope e = slope(x0, G, k, c, m);
    if (e.d1 == 0.0 && e.d2 < 0.0) return x0;
    const double dir = e.d1 >= 0.0 ? 1.0 : -1.0;
    double h = e.d2 < 0.0 ? std::min(2.0 * std::abs(e.d1 / e.d2), 0.25 * bw) : 0.05 * bw;
    h = std::max(h, 1e-9 * x0);
    double a = x0, b = x0;
    bool bracketed = false;
    for (int it = 0; it < kMaxMarchSteps; ++it) {
        b = std::clamp(a + dir * h, lo, hi);
        if (slopeD1(b, G, k, c, m) * dir <= 0.0) {
            bracketed = true;
            break;
        }
        if (b == lo || b == hi) break;
        a = b;
        h = std::min(2.0 * h, 0.25 * bw);
    }
    if (!bracketed) {
        interior = false;
        return b;
    }
    double left = std::min(a, b), right = std::max(a, b); // d1(left) > 0 >= d1(right)
    double x = 0.5 * (left + right);
    if (e.d2 < 0.0) {
        const double newton = x0 - e.d1 / e.d2;
        if (newton > left && newton < right) x = newton;
    }
    for (int it = 0; it < kMaxRefineSteps; ++it) {
        const Slope f = slope(x, G, k, c, m);
        if (f.d1 > 0.0) left = x;
        else if (f.d1 < 0.0) right = x;
        else return x;
        double next = f.d2 < 0.0 ? x - f.d1 / f.d2 : 0.5 * (left + right);
        if (!(next > left && next < right)) next = 0.5 * (left + right);
        const double step = std::abs(next - x);
        x = next;
        if (step <= 1e-12 * x || right - left <= 1e-12 * x) break; // 2e-9 cents
    }
    return x;
}

/// Worst whole-bank peak error (cents) of a design as published, from its float coefficients, or
/// infinity when a resonator has no interior peak (D-176 amended). The kernel's state update
/// gives, for any a1, a2, a3 (rounding breaks a2^2 = a1 a3, so not only for a consistent set),
///   H(z) = gain a2 (1 - z^-2) / (1 - tr z^-1 + det z^-2),  tr = 2 a1 - 2 a3,
///   det = (2 a1 - 1)(1 - 2 a3) + 4 a2^2,
/// the bilinear image (s = jW, W = tan(w / 2)) of 4 a2 gain s / (alpha s^2 + beta s + gamma) with
/// alpha = 1 + tr + det, beta = 2 (1 - det), gamma = 1 - tr + det. That is the solver's band-pass
/// c k G s / (s^2 + k G s + G^2) with G = sqrt(gamma / alpha), k G = beta / alpha and
/// c = 4 a2 gain / beta, so the same peak search runs on the float model exactly.
double publishedWorstCents(const ResonatorDesign& d, const double* target, const double* lo, const double* hi,
                           const double* bw, std::size_t m) noexcept {
    constexpr std::size_t kMax = simd::SvfBank::kMax;
    double G[kMax], k[kMax], c[kMax];
    for (std::size_t j = 0; j < m; ++j) {
        const double a1 = d.a1[j], a2 = d.a2[j], a3 = d.a3[j], gain = d.gain[j];
        const double tr = 2.0 * a1 - 2.0 * a3;
        const double det = (2.0 * a1 - 1.0) * (1.0 - 2.0 * a3) + 4.0 * a2 * a2;
        const double alpha = 1.0 + tr + det, beta = 2.0 * (1.0 - det), gamma = 1.0 - tr + det;
        // A stable band-pass has all three positive; anything else has no peak to report.
        if (!(alpha > 0.0 && beta > 0.0 && gamma > 0.0) || !std::isfinite(alpha * beta * gamma * gain))
            return std::numeric_limits<double>::infinity();
        G[j] = std::sqrt(gamma / alpha);
        k[j] = beta / alpha / G[j];
        c[j] = 4.0 * a2 * gain / beta;
    }
    double worst = 0.0;
    for (std::size_t i = 0; i < m; ++i) {
        bool interior = false;
        const double p = peakIn(target[i], lo[i], hi[i], bw[i], G, k, c, m, interior);
        if (!interior) return std::numeric_limits<double>::infinity();
        worst = std::max(worst, std::abs(1200.0 * std::log2(std::atan(p) / std::atan(target[i]))));
    }
    return std::isfinite(worst) ? worst : std::numeric_limits<double>::infinity();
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
    double target[kMax], k[kMax], c[kMax], centre[kMax], bestCentre[kMax], logErr[kMax], lo[kMax], hi[kMax];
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

    // Peak windows: half-way to each neighbouring target (the outer ones mirrored, and never below
    // half the lowest target).
    for (std::size_t i = 0; i < audible; ++i) {
        const double below = i > 0 ? target[i] - target[i - 1] : (audible > 1 ? target[1] - target[0] : target[0]);
        const double above = i + 1 < audible ? target[i + 1] - target[i] : below;
        lo[i] = std::max(target[i] - 0.5 * below, 0.5 * target[i]);
        hi[i] = target[i] + 0.5 * above;
    }

    // Whole-bank compensation (D-059, D-176 amended): move the centres so the composite peaks land
    // on the targets. A damped fixed point: each round finds every peak in its window, then moves
    // each centre by lambda_i times its log error, capped at kStepCap bandwidths (kEdgeStepCap
    // while its peak is missing) and kept inside its window. lambda_i starts at 1, halves when the
    // error changes sign (overshoot: neighbours pull back) and grows again while it does not.
    // Bounded: at most kMaxSolveRounds rounds of `audible` bracketed searches, stopped early on
    // convergence or after kGiveUpRounds rounds without a 10% gain. Non-real-time (D-176).
    double best = std::numeric_limits<double>::infinity();
    if (compensate) {
        gSolves.fetch_add(1, std::memory_order_relaxed);
        double scale[kMax], prevErr[kMax];
        for (std::size_t i = 0; i < kMax; ++i) {
            scale[i] = 1.0;
            prevErr[i] = 0.0;
        }
        int lastGain = 0;
        for (int it = 0; it < kMaxSolveRounds && audible > 1; ++it) {
            double worst = 0.0;
            bool allFound = true;
            bool found[kMax];
            for (std::size_t i = 0; i < audible; ++i) {
                const double p = peakIn(target[i], lo[i], hi[i], target[i] * k[i], centre, k, c, audible, found[i]);
                allFound = allFound && found[i];
                logErr[i] = std::log(p / target[i]);
                worst = std::max(worst, std::abs(1200.0 * std::log2(std::atan(p) / std::atan(target[i]))));
            }
            if (!std::isfinite(worst)) break;
            if (allFound && worst < best) {
                if (worst < 0.9 * best) lastGain = it;
                best = worst;
                std::copy(centre, centre + audible, bestCentre);
            }
            if (allFound && worst < kConvergedCents) break;
            if (it - lastGain >= kGiveUpRounds) break;
            for (std::size_t i = 0; i < audible; ++i) {
                if (it > 0) {
                    if ((logErr[i] > 0.0) != (prevErr[i] > 0.0)) scale[i] = std::max(0.5 * scale[i], kMinStepScale);
                    else scale[i] = std::min(1.0, kStepGrowth * scale[i]);
                }
                prevErr[i] = logErr[i];
                const double cap = (found[i] ? kStepCap : kEdgeStepCap) * k[i];
                const double step = std::clamp(scale[i] * logErr[i], -cap, cap);
                centre[i] = std::clamp(centre[i] * std::exp(-step), lo[i], hi[i]);
            }
        }
    }
    // Unresolved: bestCentre holds the closest centres found, or the plain tuning when the
    // neighbouring peaks had already merged before any compensation (or no solve ran).
    for (std::size_t i = 0; i < kMax; ++i) {
        const double g = bestCentre[i];
        const double a1 = 1.0 / (1.0 + g * (g + k[i]));
        out.a1[i] = static_cast<float>(a1);
        out.a2[i] = static_cast<float>(g * a1);
        out.a3[i] = static_cast<float>(g * g * a1);
        // k * v1 is the band-pass with unity gain at its centre.
        out.gain[i] = static_cast<float>(k[i] * c[i]);
    }

    // The flag and the error describe the coefficients that are published (D-176 amended, PR #6
    // review 3): the solve converges in double (`best`), but rounding a1, a2 and a3 to float can
    // move a peak by more than 1 cent near spacing 0.5 bandwidths. One more peak search, on the
    // float model, decides. The plain tuning (no solve) is not checked: resolved only for a
    // single audible resonator, as before.
    out.compensated = compensate;
    out.resolved = audible <= 1;
    out.peakErrorCents = audible <= 1 ? 0.0 : best;
    if (compensate && audible > 1) {
        double bw[kMax];
        for (std::size_t i = 0; i < audible; ++i) bw[i] = target[i] * k[i];
        out.peakErrorCents = publishedWorstCents(out, target, lo, hi, bw, audible);
        out.resolved = out.peakErrorCents <= kResolvedCents;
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
// there is one, else the plain tuning when the settings changed. Never the solve. A new design counts
// also when it is the plain one: prepare() has solved for the settings of the last kick, and a note must
// not depend on that (D-553).
void ResonatorBank::applyPending() noexcept {
    const bool fresh = published_.fetch();
    if (fresh || dirty_) {
        const ResonatorDesign& d = published_.front();
        if ((fresh || d.compensated) && d.sampleRate == sr_ && d.settings == settings_) {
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
