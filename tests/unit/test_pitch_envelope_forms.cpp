// P1-DSP-008: the two kick pitch envelope preset forms of BRIEF 4, measured on the reference render
// (docs/contracts/P1-DSP-008.md, D-510 to D-512).
//
//   punch form  0.5 ms amplitude attack, 290 ms fall from +24, +36 or +48 st to the coarse pitch
//   tail form   start note C4 to C5 over hold note F1 to C2, 100 to 200 ms fall, hold on the key
//
// Guard tests: both forms are parameter settings of the existing layers, so every row is expected to
// pass as the product is. Rows 7 and 8 prove that the detectors are right and that the rows can fail.
//
// Every reading comes from one detector setting: the linearly interpolated zero crossings of the
// render with the voice's output DC blocker undone. The solo sine starts on phase 0, so the onset is
// crossing 0 and crossing k is at phase k / 2 cycles.
//
//   row 1  start frequency, model free: half-cycle frequencies, quadratic fit of their logarithm
//          against the half-cycle midpoint over crossings 0 to 8, extrapolated to t = 0
//   row 2  start frequency by phase fit: the start semitones for which the programmed time and
//          tension, integrated in double, put crossings 1 to 8 at their phases
//   row 3  end frequency: the first whole period that starts at or after pitchTime
//   row 4  fall time by phase fit (tension 0, closed form, no km::dsp in the model)
//   row 5  hold: three 100 ms windows, first to last rising crossing
//
// Why the DC blocker is undone: the voice always ends in a first order high-pass (out.dcHz, 7 Hz by
// default). It does not change the programmed pitch, but it leads the phase (9 degrees at 44 Hz) and
// adds a decaying offset at the onset, so crossings of the delivered signal are not where the pitch
// program puts them: with an exact pitch computed in double it alone moves the row 2 reading of the
// steepest falls by 1.8% and a half cycle of a flat 44 Hz note after the onset by 4.8%. The filter
// is linear and its cutoff is a parameter, so the reading inverts it exactly: x[n] = x[n-1] + y[n] -
// r y[n-1], r = exp(-2 pi dcHz / sr). Row 7 checks every detector behind such a filter too.
//
// The reference renderer's zero-phase subsonic removal (D-265) leaves a slow offset near the onset.
// It moves rising and falling crossings in opposite directions, so rows 1 and 2 use an even number
// of half-cycles or crossings, and rows 3 and 5 measure between crossings of one direction.
//
// Renders are shared between rows: the crossings of each form are kept for the life of the process.
#include "PresetCorpus.h"
#include "VoiceProbe.h"
#include "dsp/Envelope.h"
#include "engine/ReferenceRenderer.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <map>
#include <numbers>
#include <string>
#include <tuple>
#include <vector>

namespace {

namespace pid = km::engine::pid;
using km::engine::ParamValues;
using pid::Layer;
using pid::LayerSlot;

// ---- The one detector setting and the tolerances of the acceptance text ----

constexpr std::size_t kHalfCycles = 8;   ///< row 1: half-cycles fitted, from the onset (4 rising, 4 falling)
constexpr std::size_t kFitCrossings = 8; ///< row 2: crossings fitted
constexpr double kFrequencyTolerance = 0.02;
constexpr double kHoldToleranceCents = 1.0;
constexpr double kFallTolerance = 0.02;
constexpr double kWindowSeconds = 0.1;
constexpr int kWindows = 3;

constexpr double kAttackMs = 0.5;
constexpr double kHoldAfterFallMs = 500.0; ///< covers the fall plus one period plus three windows
constexpr double kDecayMs = 100.0;

double noteHz(double note) {
    return 440.0 * std::pow(2.0, (note - 69.0) / 12.0);
}
double centsBetween(double f, double ref) {
    return 1200.0 * std::log2(f / ref);
}

// ---- Zero crossings ----

struct Crossing {
    double t = 0.0; ///< seconds
    bool rising = false;
};

/// Crossing 0 is the onset; then every sign change from sample 2 on, up to `untilSeconds`. `dcHz`
/// above 0 first undoes a DC blocker y = x - x1 + r y1 of that cutoff (see the file header).
std::vector<Crossing> zeroCrossings(const std::vector<float>& y, double sr, double untilSeconds, double dcHz) {
    std::vector<Crossing> out{{0.0, true}}; // the phase 0 onset: sample 0 is exactly 0, the sine rises from it
    const double r = dcHz > 0.0 ? std::exp(-2.0 * std::numbers::pi * dcHz / sr) : 0.0;
    const auto end = std::min(y.size(), static_cast<std::size_t>(untilSeconds * sr));
    double a = 0.0, b = 0.0, previous = 0.0;
    for (std::size_t i = 0; i < end; ++i) {
        const double sample = y[i];
        a = b;
        b = dcHz > 0.0 ? b + sample - r * previous : sample;
        previous = sample;
        if (i < 2) continue;
        const bool rising = a < 0.0 && b >= 0.0;
        const bool falling = a >= 0.0 && b < 0.0;
        if (!rising && !falling) continue;
        out.push_back({(static_cast<double>(i - 1) + a / (a - b)) / sr, rising});
    }
    return out;
}

// ---- Detectors (rows 1 to 5) ----

struct HalfCycle {
    double mid = 0.0;
    double hz = 0.0;
};

std::vector<HalfCycle> halfCycles(const std::vector<Crossing>& c, std::size_t first, std::size_t count) {
    REQUIRE(c.size() > first + count);
    std::vector<HalfCycle> h;
    for (std::size_t i = first; i < first + count; ++i)
        h.push_back({0.5 * (c[i].t + c[i + 1].t), 0.5 / (c[i + 1].t - c[i].t)});
    return h;
}

/// Least squares of y = a + b t + c t^2; returns a.
double quadraticIntercept(const std::vector<double>& t, const std::vector<double>& y) {
    const double scale = t.back();
    std::array<std::array<double, 4>, 3> m{};
    for (std::size_t i = 0; i < t.size(); ++i) {
        const double u = t[i] / scale;
        const std::array<double, 3> phi{1.0, u, u * u};
        for (std::size_t r = 0; r < 3; ++r) {
            for (std::size_t c = 0; c < 3; ++c) m[r][c] += phi[r] * phi[c];
            m[r][3] += phi[r] * y[i];
        }
    }
    for (std::size_t p = 0; p < 3; ++p) // symmetric positive definite: no pivoting needed
        for (std::size_t r = 0; r < 3; ++r) {
            if (r == p) continue;
            const double f = m[r][p] / m[p][p];
            for (std::size_t c = p; c < 4; ++c) m[r][c] -= f * m[p][c];
        }
    return m[0][3] / m[0][0];
}

/// Row 1.
double startHzByExtrapolation(const std::vector<Crossing>& c) {
    std::vector<double> t, y;
    for (const auto& h : halfCycles(c, 0, kHalfCycles)) {
        t.push_back(h.mid);
        y.push_back(std::log(h.hz));
    }
    return std::exp(quadraticIntercept(t, y));
}

/// Row 2: Gauss-Newton on the one unknown, the start semitones, for the phase of the programmed time
/// and tension integrated in double (64 Simpson steps between two crossings). It starts above the
/// parameter range (the phase is convex and rising in the unknown), so the programmed start is not a
/// starting guess.
double startHzByPhaseFit(const std::vector<Crossing>& c, double holdHz, double fallSeconds, float tension) {
    REQUIRE(c.size() > kFitCrossings);
    constexpr int kSteps = 64;
    const double perSemitone = std::numbers::ln2 / 12.0;
    double semis = 80.0;
    for (int iteration = 0; iteration < 100; ++iteration) {
        double phase = 0.0, slope = 0.0, from = 0.0, jr = 0.0, jj = 0.0;
        for (std::size_t k = 1; k <= kFitCrossings; ++k) {
            const double step = (c[k].t - from) / kSteps;
            for (int i = 0; i <= kSteps; ++i) {
                const double left = 1.0 - km::dsp::Envelope::shape((from + step * i) / fallSeconds, tension);
                const double f = holdHz * std::exp(perSemitone * semis * left);
                const double w = step / 3.0 * (i == 0 || i == kSteps ? 1.0 : (i % 2 == 1 ? 4.0 : 2.0));
                phase += w * f;
                slope += w * f * perSemitone * left;
            }
            from = c[k].t;
            jr += slope * (phase - 0.5 * static_cast<double>(k));
            jj += slope * slope;
        }
        const double delta = jr / jj;
        semis -= delta;
        if (std::abs(delta) < 1e-9) break;
    }
    return holdHz * std::exp(perSemitone * semis);
}

/// Row 3: 1 / period of the first pair of rising crossings at or after the programmed end of the fall.
double endHz(const std::vector<Crossing>& c, double fallSeconds) {
    double first = -1.0;
    for (const auto& z : c) {
        if (!z.rising || z.t < fallSeconds) continue;
        if (first >= 0.0) return 1.0 / (z.t - first);
        first = z.t;
    }
    return 0.0;
}

/// Phase in cycles of a fall linear in semitones, from startSemis above holdHz to holdHz.
double linearFallPhase(double t, double holdHz, double startSemis, double fallSeconds) {
    const double a = startSemis * std::numbers::ln2 / 12.0;
    const double inFall =
        holdHz * fallSeconds / a * (std::exp(a) - std::exp(a * (1.0 - std::min(t, fallSeconds) / fallSeconds)));
    return inFall + holdHz * std::max(0.0, t - fallSeconds);
}

/// Row 4: the fall time whose closed-form phase matches the crossings between 25% and 100% of the
/// programmed fall (the summed phase residual rises with the fall time: bisection).
double fallSecondsByPhaseFit(const std::vector<Crossing>& c, double holdHz, double startSemis, double programmed) {
    std::size_t used = 0;
    for (const auto& z : c) used += (z.t >= 0.25 * programmed && z.t <= programmed) ? 1 : 0;
    REQUIRE(used >= 4);
    const auto residual = [&](double fall) {
        double sum = 0.0;
        for (std::size_t k = 0; k < c.size(); ++k)
            if (c[k].t >= 0.25 * programmed && c[k].t <= programmed)
                sum += linearFallPhase(c[k].t, holdHz, startSemis, fall) - 0.5 * static_cast<double>(k);
        return sum;
    };
    double lo = 0.25 * programmed, hi = 4.0 * programmed;
    for (int i = 0; i < 60; ++i) {
        const double mid = 0.5 * (lo + hi);
        (residual(mid) > 0.0 ? hi : lo) = mid;
    }
    return 0.5 * (lo + hi);
}

/// Row 5: the reading of each window from `from` on, in cents against the hold.
std::array<double, kWindows> holdCents(const std::vector<Crossing>& c, double holdHz, double from) {
    std::array<double, kWindows> out{};
    for (int w = 0; w < kWindows; ++w) {
        const double a = from + w * kWindowSeconds, b = a + kWindowSeconds;
        double first = -1.0, last = -1.0;
        int count = 0;
        for (const auto& z : c) {
            if (!z.rising || z.t < a || z.t >= b) continue;
            if (count++ == 0) first = z.t;
            last = z.t;
        }
        REQUIRE(count >= 2); // one whole period or more: at 21.8 Hz a window has two or three
        out[static_cast<std::size_t>(w)] = centsBetween((count - 1) / (last - first), holdHz);
    }
    return out;
}

double worstCents(const std::array<double, kWindows>& c) {
    double w = 0.0;
    for (const double v : c) w = std::max(w, std::abs(v));
    return w;
}

// ---- Renders ----

/// One solo sine layer and the note played on it. The defaults are those of the matrix: the layer
/// tracks the key, so the played note is the hold note.
struct Form {
    Layer layer = Layer::Tail;
    double sr = 48000.0;
    int note = 29;
    float pitchStart = 36.0f;
    float pitchMs = 100.0f;
    float tension = 0.0f;
    bool repitch = false;
    float keyTrack = 1.0f;
    int fixedNote = 41;
    int octave = 0;
    int coarse = 0;
    float fine = 0.0f;
    double dcHz = 7.0; ///< out.dcHz of the patch (its default); 0 for a synthetic signal without it

    auto tie() const {
        return std::tie(layer, sr, note, pitchStart, pitchMs, tension, repitch, keyTrack, fixedNote, octave, coarse,
                        fine, dcHz);
    }
    bool operator<(const Form& o) const { return tie() < o.tie(); }

    double holdNote() const {
        return fixedNote + static_cast<double>(keyTrack) * (note - fixedNote) + 12.0 * octave + coarse +
               static_cast<double>(fine) / 100.0;
    }
    double holdHz() const { return noteHz(holdNote()); }
    double startHz() const { return noteHz(holdNote() + static_cast<double>(pitchStart)); }
    double fallSeconds() const { return 0.001 * static_cast<double>(pitchMs); }

    std::string name() const {
        return std::string(layer == Layer::Punch ? "punch" : "tail") + " sr " + std::to_string(static_cast<int>(sr)) +
               " note " + std::to_string(note) + " hold " + std::to_string(holdNote()) + " start +" +
               std::to_string(pitchStart) + " st, " + std::to_string(pitchMs) + " ms, tension " +
               std::to_string(tension) + (repitch ? ", repitch" : "");
    }
};

ParamValues patchFor(const Form& f) {
    ParamValues v = km::test::probe::silentPatch();
    km::test::probe::setClip(v, false, 0.0f);
    v.set(pid::fx(pid::Fx::MonoBelow, pid::kFxEnabled), 0.0f);
    v.set(pid::fx(pid::Fx::Output, pid::kFxEnabled), 0.0f);
    v.set(pid::kTuneCents, 0.0f);
    v.set(pid::fx(pid::Fx::Output, pid::kOutDcHz), static_cast<float>(f.dcHz));
    const auto set = [&](LayerSlot s, float value) { v.set(pid::layer(f.layer, s), value); };
    const float holdMs = f.pitchMs + static_cast<float>(kHoldAfterFallMs);
    set(LayerSlot::Enabled, 1.0f);
    set(LayerSlot::Waveform, 0.0f);
    set(LayerSlot::StartPhase, 0.0f);
    set(LayerSlot::Level, -12.0f);
    set(LayerSlot::AmpAttack, static_cast<float>(kAttackMs));
    set(LayerSlot::AmpHold, holdMs);
    set(LayerSlot::LengthMode, 0.0f);
    set(LayerSlot::AmpDecay, static_cast<float>(kDecayMs));
    set(LayerSlot::KeyTrack, f.keyTrack);
    set(LayerSlot::FixedNote, static_cast<float>(f.fixedNote));
    set(LayerSlot::Octave, static_cast<float>(f.octave));
    set(LayerSlot::Coarse, static_cast<float>(f.coarse));
    set(LayerSlot::Fine, f.fine);
    set(LayerSlot::PitchStart, f.pitchStart);
    set(LayerSlot::PitchTime, f.pitchMs);
    set(LayerSlot::PitchTension, f.tension);
    set(LayerSlot::Repitch, f.repitch ? 1.0f : 0.0f);
    v.set(pid::kVoiceLengthSec, static_cast<float>(0.001 * (kAttackMs + holdMs + kDecayMs) + 0.05));
    return v;
}

struct Measured {
    bool ok = false;
    double maxGainReductionDb = -1.0;
    int dcPasses = -1;
    std::vector<Crossing> crossings; ///< up to the end of the amplitude hold
};

/// Renders a form once per process; every use asserts that the limiter and the DC passes were idle.
const Measured& measure(const Form& f) {
    static std::map<Form, Measured> cache;
    static km::engine::ReferenceRenderer renderer;
    auto it = cache.find(f);
    if (it == cache.end()) {
        km::engine::RenderRequest rq;
        rq.note = f.note;
        rq.sampleRate = f.sr;
        std::vector<float> x;
        km::engine::RenderReport report;
        Measured m;
        m.ok = renderer.render(patchFor(f), rq, x, &report);
        m.maxGainReductionDb = report.maxGainReductionDb;
        m.dcPasses = report.dcPasses;
        const double holdEnd = 0.001 * (kAttackMs + static_cast<double>(f.pitchMs) + kHoldAfterFallMs);
        m.crossings = zeroCrossings(x, f.sr, holdEnd, f.dcHz);
        it = cache.emplace(f, std::move(m)).first;
    }
    const Measured& m = it->second;
    INFO(f.name());
    REQUIRE(m.ok);
    REQUIRE(m.maxGainReductionDb == 0.0);
    REQUIRE(m.dcPasses == 0);
    REQUIRE(m.crossings.size() > std::max(kHalfCycles, kFitCrossings));
    REQUIRE_FALSE(m.crossings[1].rising); // the first half cycle ends falling: nothing was missed
    return m;
}

// ---- The matrix ----

constexpr std::array<int, 3> kHoldNotes{29, 33, 36};  // F1, A1, C2
constexpr std::array<int, 3> kStartNotes{60, 66, 72}; // C4, F#4, C5
constexpr std::array<float, 3> kPunchStarts{24.0f, 36.0f, 48.0f};
constexpr float kPunchMs = 290.0f;

std::vector<Form> tailForms(double sr, const std::vector<float>& falls, const std::vector<float>& tensions) {
    std::vector<Form> forms;
    for (const int hold : kHoldNotes)
        for (const int start : kStartNotes)
            for (const float fall : falls)
                for (const float tension : tensions)
                    for (const bool repitch : {false, true}) {
                        Form f;
                        f.sr = sr;
                        f.note = hold;
                        f.pitchStart = static_cast<float>(start - hold);
                        f.pitchMs = fall;
                        f.tension = tension;
                        f.repitch = repitch;
                        forms.push_back(f);
                    }
    return forms;
}

std::vector<Form> punchForms() {
    std::vector<Form> forms;
    for (const double sr : {44100.0, 48000.0, 96000.0})
        for (const int note : {29, 36})
            for (const float start : kPunchStarts)
                for (const float tension : {0.0f, 0.8f, 1.0f}) {
                    Form f;
                    f.layer = Layer::Punch;
                    f.sr = sr;
                    f.note = note;
                    f.pitchStart = start;
                    f.pitchMs = kPunchMs;
                    f.tension = tension;
                    forms.push_back(f);
                }
    return forms;
}

const std::vector<Form>& matrix() {
    static const std::vector<Form> all = [] {
        std::vector<Form> v = tailForms(48000.0, {100.0f, 150.0f, 200.0f}, {-0.5f, 0.0f, 0.4f, 1.0f});
        for (const double sr : {44100.0, 96000.0}) {
            const auto more = tailForms(sr, {100.0f, 200.0f}, {0.0f, 1.0f});
            v.insert(v.end(), more.begin(), more.end());
        }
        const auto punch = punchForms();
        v.insert(v.end(), punch.begin(), punch.end());
        return v;
    }();
    return all;
}

constexpr std::size_t kMatrixSize = 216 + 72 + 72 + 54;

// ---- Predicates, shared by the rows and by the rejection row ----

struct Worst {
    double value = 0.0;
    std::string where;
    void add(double v, const std::string& at) {
        if (!(std::abs(v) <= std::abs(value))) { // each reading is also checked on its own
            value = v;
            where = at;
        }
    }
};

/// Signed relative error; a NaN reading fails every within().
double relative(double reading, double programmed) {
    return reading / programmed - 1.0;
}
bool within(double error, double limit) {
    return std::abs(error) <= limit;
}

double row1Error(const std::vector<Crossing>& c, const Form& target) {
    return relative(startHzByExtrapolation(c), target.startHz());
}
double row2Error(const std::vector<Crossing>& c, const Form& target) {
    return relative(startHzByPhaseFit(c, target.holdHz(), target.fallSeconds(), target.tension), target.startHz());
}
double row3Error(const std::vector<Crossing>& c, const Form& target) {
    return relative(endHz(c, target.fallSeconds()), target.holdHz());
}
double row4Error(const std::vector<Crossing>& c, const Form& target) {
    return relative(
        fallSecondsByPhaseFit(c, target.holdHz(), static_cast<double>(target.pitchStart), target.fallSeconds()),
        target.fallSeconds());
}
double row5Cents(const std::vector<Crossing>& c, const Form& target) {
    return worstCents(holdCents(c, target.holdHz(), target.fallSeconds() + 1.0 / target.holdHz()));
}

// ---- Synthetic falls (rows 7 and 8), without km::dsp ----

struct Synthetic {
    double startHz = 523.25;
    double endHz = 43.65;
    double fallSeconds = 0.1;
    double curve = 0.0; ///< 0: linear in semitones; else exponential approach, shape (e^{kx}-1)/(e^k-1)
    double sr = 44100.0;
    double dcHz = 0.0; ///< above 0: with the 0.5 ms attack and a first order DC blocker, like the voice

    /// Phase in cycles at t, closed form. Exponential approach: ln f = ln end + L e^k / (e^k - 1)
    /// - B e^{kx} with L = ln(start / end) and B = L / (e^k - 1), whose integral is the Ei series.
    double phase(double t) const {
        const double semis = 12.0 * std::log2(startHz / endHz);
        if (curve == 0.0) return linearFallPhase(t, endHz, semis, fallSeconds);
        const double x = std::min(t, fallSeconds) / fallSeconds;
        const double l = std::log(startHz / endHz);
        const double b = l / std::expm1(curve);
        const double z0 = -b, z1 = -b * std::exp(curve * x);
        double series = 0.0, p0 = 1.0, p1 = 1.0;
        for (int n = 1; n <= 60; ++n) {
            p0 *= z0 / n;
            p1 *= z1 / n;
            series += (p1 - p0) / n;
        }
        const double integral = x + series / curve;
        return endHz * std::exp(l * std::exp(curve) / std::expm1(curve)) * fallSeconds * integral +
               endHz * std::max(0.0, t - fallSeconds);
    }

    std::vector<Crossing> crossings() const {
        const double seconds = fallSeconds + 0.001 * kHoldAfterFallMs;
        std::vector<float> x(static_cast<std::size_t>(seconds * sr));
        const double r = std::exp(-2.0 * std::numbers::pi * dcHz / sr);
        double x1 = 0.0, y1 = 0.0;
        for (std::size_t i = 0; i < x.size(); ++i) {
            const double t = static_cast<double>(i) / sr;
            double v = 0.25 * std::sin(2.0 * std::numbers::pi * phase(t));
            if (dcHz > 0.0) {
                v *= std::min(1.0, t / (0.001 * kAttackMs));
                y1 = v - x1 + r * y1;
                x1 = v;
                v = y1;
            }
            x[i] = static_cast<float>(v);
        }
        return zeroCrossings(x, sr, seconds, dcHz);
    }

    /// The same pitch targets as a Form (a tracked tail on a fractional note), for the predicates.
    Form target() const {
        Form f;
        const double endNote = 69.0 + 12.0 * std::log2(endHz / 440.0);
        f.note = static_cast<int>(std::lround(endNote));
        f.fine = static_cast<float>((endNote - f.note) * 100.0);
        f.pitchStart = static_cast<float>(12.0 * std::log2(startHz / endHz));
        f.pitchMs = static_cast<float>(1000.0 * fallSeconds);
        f.tension = static_cast<float>(-curve / 10.0); // Envelope: curvature k = -10 tension
        f.sr = sr;
        f.dcHz = dcHz;
        return f;
    }
};

std::vector<Synthetic> syntheticFalls() {
    std::vector<Synthetic> v;
    for (const double sr : {44100.0, 96000.0})
        for (const double curve : {0.0, -4.0}) // linear, and the exponential approach of tension 0.4
            for (const auto& [from, to, fall] : {std::tuple{523.25, 43.65, 0.1}, std::tuple{261.63, 65.41, 0.2}})
                v.push_back({from, to, fall, curve, sr});
    return v;
}

std::string describe(const Synthetic& s) {
    return "synthetic " + std::to_string(s.startHz) + " to " + std::to_string(s.endHz) + " Hz in " +
           std::to_string(s.fallSeconds) + " s, curve " + std::to_string(s.curve) + ", sr " + std::to_string(s.sr) +
           ", dc " + std::to_string(s.dcHz);
}

} // namespace

// ---- Row 1 ----

TEST_CASE("pitch envelope form: start frequency by extrapolation, tension 0 and 0.4", "[p1-dsp-008]") {
    Worst worst;
    std::size_t forms = 0;
    for (const Form& f : matrix()) {
        if (f.tension != 0.0f && f.tension != 0.4f) continue;
        ++forms;
        const double error = row1Error(measure(f).crossings, f);
        INFO(f.name() << ", error " << error);
        CHECK(within(error, kFrequencyTolerance));
        worst.add(error, f.name());
    }
    INFO("forms " << forms << ", worst " << worst.value << " at " << worst.where);
    CHECK(forms == 108 + 36 + 36 + 18);
    CHECK(within(worst.value, kFrequencyTolerance));
}

// ---- Row 2 ----

TEST_CASE("pitch envelope form: start frequency by phase fit, every form", "[p1-dsp-008]") {
    REQUIRE(matrix().size() == kMatrixSize);
    Worst worst;
    for (const Form& f : matrix()) {
        const double error = row2Error(measure(f).crossings, f);
        INFO(f.name() << ", error " << error);
        CHECK(within(error, kFrequencyTolerance));
        worst.add(error, f.name());
    }
    INFO("worst " << worst.value << " at " << worst.where);
    CHECK(within(worst.value, kFrequencyTolerance));
}

// ---- Row 3 ----

TEST_CASE("pitch envelope form: end frequency at the programmed end of the fall", "[p1-dsp-008]") {
    REQUIRE(matrix().size() == kMatrixSize);
    Worst worst;
    for (const Form& f : matrix()) {
        const double error = row3Error(measure(f).crossings, f);
        INFO(f.name() << ", error " << error);
        CHECK(within(error, kFrequencyTolerance));
        worst.add(error, f.name());
    }
    INFO("worst " << worst.value << " at " << worst.where);
    CHECK(within(worst.value, kFrequencyTolerance));
}

// ---- Row 4 ----

TEST_CASE("pitch envelope form: fall time by phase fit, tension 0", "[p1-dsp-008]") {
    Worst worst;
    std::size_t forms = 0;
    for (const Form& f : matrix()) {
        if (f.tension != 0.0f) continue;
        ++forms;
        const double error = row4Error(measure(f).crossings, f);
        INFO(f.name() << ", error " << error);
        CHECK(within(error, kFallTolerance));
        worst.add(error, f.name());
    }
    INFO("forms " << forms << ", worst " << worst.value << " at " << worst.where);
    CHECK(forms == 54 + 36 + 36 + 18);
    CHECK(within(worst.value, kFallTolerance));
}

// ---- Row 5 ----

TEST_CASE("pitch envelope form: hold stays within 1 cent after the fall", "[p1-dsp-008]") {
    REQUIRE(matrix().size() == kMatrixSize);
    Worst worst;
    for (const Form& f : matrix()) {
        const double cents = row5Cents(measure(f).crossings, f);
        INFO(f.name() << ", worst window " << cents << " cents");
        CHECK(within(cents, kHoldToleranceCents));
        worst.add(cents, f.name());
    }
    INFO("worst " << worst.value << " cents at " << worst.where);
    CHECK(within(worst.value, kHoldToleranceCents));
}

// ---- Row 6 ----

TEST_CASE("pitch envelope form: pitch settings of every shipped preset", "[p1-dsp-008]") {
    const auto files = km::test::listJson(km::test::pluginPresetDir());
    REQUIRE(files.size() >= 6);
    Worst start, end, hold, flatStart, flatHold;
    for (const auto& file : files) {
        const auto entry = km::test::loadCorpusEntry(file, false);
        INFO(entry.name << ": " << entry.load.error);
        REQUIRE(entry.load.ok);
        CHECK(entry.load.warnings.empty());
        const ParamValues p = entry.effective.quantised();
        for (const Layer layer : {Layer::Punch, Layer::Tail}) {
            for (const int note : {29, 36, 41}) {
                const auto get = [&](LayerSlot s) { return p.get(pid::layer(layer, s)); };
                Form f;
                f.layer = layer;
                f.note = note;
                f.keyTrack = get(LayerSlot::KeyTrack);
                f.fixedNote = p.getInt(pid::layer(layer, LayerSlot::FixedNote));
                f.octave = p.getInt(pid::layer(layer, LayerSlot::Octave));
                f.coarse = p.getInt(pid::layer(layer, LayerSlot::Coarse));
                f.fine = get(LayerSlot::Fine);
                f.pitchStart = get(LayerSlot::PitchStart);
                f.pitchMs = get(LayerSlot::PitchTime);
                f.tension = get(LayerSlot::PitchTension);
                f.repitch = p.getBool(pid::layer(layer, LayerSlot::Repitch));
                const std::string at = entry.name + ": " + f.name();
                INFO(at);
                const auto& c = measure(f).crossings;
                if (f.pitchStart == 0.0f) {
                    // No fall: every whole period within crossings 1 to 8 is the note. Periods run between
                    // crossings of one direction, which the slow offset of D-265 moves alike; a half cycle
                    // reads it as pitch, more so the lower the note.
                    for (std::size_t k = 1; k + 2 <= kFitCrossings; ++k) {
                        const double error = relative(1.0 / (c[k + 2].t - c[k].t), f.holdHz());
                        CHECK(within(error, kFrequencyTolerance));
                        flatStart.add(error, at);
                    }
                    const double cents = worstCents(holdCents(c, f.holdHz(), 0.05));
                    CHECK(within(cents, kHoldToleranceCents));
                    flatHold.add(cents, at);
                    continue;
                }
                const double e2 = row2Error(c, f), e3 = row3Error(c, f), cents = row5Cents(c, f);
                CHECK(within(e2, kFrequencyTolerance));
                CHECK(within(e3, kFrequencyTolerance));
                CHECK(within(cents, kHoldToleranceCents));
                start.add(e2, at);
                end.add(e3, at);
                hold.add(cents, at);
            }
        }
    }
    INFO("presets " << files.size());
    INFO("worst start " << start.value << " at " << start.where);
    INFO("worst end " << end.value << " at " << end.where);
    INFO("worst hold " << hold.value << " cents at " << hold.where);
    INFO("worst pitchStart 0 start " << flatStart.value << " at " << flatStart.where);
    INFO("worst pitchStart 0 hold " << flatHold.value << " cents at " << flatHold.where);
    CHECK(within(start.value, kFrequencyTolerance));
    CHECK(within(end.value, kFrequencyTolerance));
    CHECK(within(hold.value, kHoldToleranceCents));
}

// ---- Supporting (D-516): the inversion matches the product's filter ----

TEST_CASE("pitch envelope form: readings do not depend on the DC blocker cutoff", "[p1-dsp-008]") {
    // If the test undid anything but the voice's own blocker, the readings would move with out.dcHz: on
    // the delivered signal the worst of these forms moves by 1.3 points between 5 and 10 Hz.
    constexpr double kSameReading = 0.0005;
    for (Form f : tailForms(44100.0, {100.0f}, {0.0f, 1.0f})) {
        f.dcHz = 7.0;
        const double start = row2Error(measure(f).crossings, f);
        for (const double cutoff : {5.0, 10.0}) {
            f.dcHz = cutoff;
            INFO(f.name() << ", out.dcHz " << cutoff);
            const double moved = row2Error(measure(f).crossings, f) - start;
            CHECK(within(moved, kSameReading));
        }
    }
}

// ---- Row 7 ----

TEST_CASE("pitch envelope form: detector self-check on a synthetic fall", "[p1-dsp-008]") {
    constexpr double kSelfRelative = 0.002;
    constexpr double kSelfCents = 0.1;
    Worst row1, row2, row3, row4, row5;
    std::vector<Synthetic> falls = syntheticFalls();
    for (Synthetic s : syntheticFalls()) { // and behind a DC blocker that the reading undoes
        s.dcHz = 7.0;
        falls.push_back(s);
    }
    for (const Synthetic& s : falls) {
        const std::string at = describe(s);
        INFO(at);
        const Form target = s.target();
        const auto c = s.crossings();
        REQUIRE(c.size() > kHalfCycles);
        const double e1 = row1Error(c, target), e2 = row2Error(c, target), e3 = row3Error(c, target);
        const double cents = row5Cents(c, target);
        CHECK(within(e1, kSelfRelative));
        CHECK(within(e2, kSelfRelative));
        CHECK(within(e3, kSelfRelative));
        CHECK(within(cents, kSelfCents));
        row1.add(e1, at);
        row2.add(e2, at);
        row3.add(e3, at);
        row5.add(cents, at);
        if (s.curve == 0.0) { // row 4 models a fall linear in semitones
            const double e4 = row4Error(c, target);
            CHECK(within(e4, kSelfRelative));
            row4.add(e4, at);
        }
    }
    INFO("worst row 1 " << row1.value << " at " << row1.where);
    INFO("worst row 2 " << row2.value << " at " << row2.where);
    INFO("worst row 3 " << row3.value << " at " << row3.where);
    INFO("worst row 4 " << row4.value << " at " << row4.where);
    INFO("worst row 5 " << row5.value << " cents at " << row5.where);
    CHECK(within(row1.value, kSelfRelative));
    CHECK(within(row2.value, kSelfRelative));
    CHECK(within(row3.value, kSelfRelative));
    CHECK(within(row4.value, kSelfRelative));
    CHECK(within(row5.value, kSelfCents));
}

// ---- Row 8 ----

TEST_CASE("pitch envelope form: a 3% wrong start, a 2 cent wrong hold and a "
          "10% wrong fall time are rejected",
          "[p1-dsp-008]") {
    // The margin over the limit of the wrong value that came closest to passing.
    Worst start1, start2;
    Worst hold, fall;
    const auto closest = [](Worst& w, double error, double limit, const std::string& at) {
        const double margin = std::abs(error) - limit;
        if (w.where.empty() || margin < w.value) {
            w.value = margin;
            w.where = at;
        }
    };

    for (const Synthetic& s : syntheticFalls()) {
        const std::string at = describe(s);
        INFO(at);
        const Form target = s.target();
        for (const double semis : {-0.52, 0.52}) {
            Synthetic wrong = s;
            wrong.startHz = s.startHz * std::pow(2.0, semis / 12.0);
            const auto c = wrong.crossings();
            const double e1 = row1Error(c, target), e2 = row2Error(c, target);
            CHECK_FALSE(within(e1, kFrequencyTolerance));
            CHECK_FALSE(within(e2, kFrequencyTolerance));
            closest(start1, e1, kFrequencyTolerance, at);
            closest(start2, e2, kFrequencyTolerance, at);
        }
        for (const double cents : {-2.0, 2.0}) {
            Synthetic wrong = s;
            wrong.endHz = s.endHz * std::pow(2.0, cents / 1200.0);
            const double got = row5Cents(wrong.crossings(), target);
            CHECK_FALSE(within(got, kHoldToleranceCents));
            closest(hold, got, kHoldToleranceCents, at);
        }
        if (s.curve != 0.0) continue;
        for (const double factor : {0.9, 1.1}) {
            Synthetic wrong = s;
            wrong.fallSeconds = s.fallSeconds * factor;
            const double e4 = row4Error(wrong.crossings(), target);
            CHECK_FALSE(within(e4, kFallTolerance));
            closest(fall, e4, kFallTolerance, at);
        }
    }

    // Real renders: the parameters are changed, the targets are not. The corners of the matrix at
    // 48 kHz, tension 0 and 0.4 (row 4: tension 0), and the two ends of the punch form.
    std::vector<Form> targets;
    for (const Form& f : tailForms(48000.0, {100.0f, 200.0f}, {0.0f, 0.4f})) {
        const int startNote = f.note + static_cast<int>(f.pitchStart);
        if (f.note != 33 && startNote != 66) targets.push_back(f);
    }
    for (const Form& f : punchForms())
        if (f.sr == 48000.0 && f.tension == 0.0f && f.pitchStart != 36.0f) targets.push_back(f);
    REQUIRE(targets.size() == 32 + 4);

    for (const Form& target : targets) {
        const std::string at = target.name();
        INFO(at);
        for (const float semis : {-0.52f, 0.52f}) {
            Form wrong = target;
            wrong.pitchStart += semis;
            const auto& c = measure(wrong).crossings;
            const double e1 = row1Error(c, target), e2 = row2Error(c, target);
            CHECK_FALSE(within(e1, kFrequencyTolerance));
            CHECK_FALSE(within(e2, kFrequencyTolerance));
            closest(start1, e1, kFrequencyTolerance, at);
            closest(start2, e2, kFrequencyTolerance, at);
        }
        for (const float cents : {-2.0f, 2.0f}) {
            Form wrong = target;
            wrong.fine = cents;
            const double got = row5Cents(measure(wrong).crossings, target);
            CHECK_FALSE(within(got, kHoldToleranceCents));
            closest(hold, got, kHoldToleranceCents, at);
        }
        if (target.tension != 0.0f) continue;
        for (const float factor : {0.9f, 1.1f}) {
            Form wrong = target;
            wrong.pitchMs *= factor;
            const double e4 = row4Error(measure(wrong).crossings, target);
            CHECK_FALSE(within(e4, kFallTolerance));
            closest(fall, e4, kFallTolerance, at);
        }
    }
    INFO("smallest margin over the limit: row 1 " << start1.value << " at " << start1.where);
    INFO("row 2 " << start2.value << " at " << start2.where);
    INFO("row 5 " << hold.value << " cents at " << hold.where);
    INFO("row 4 " << fall.value << " at " << fall.where);
    CHECK(start1.value > 0.0);
    CHECK(start2.value > 0.0);
    CHECK(hold.value > 0.0);
    CHECK(fall.value > 0.0);
}
