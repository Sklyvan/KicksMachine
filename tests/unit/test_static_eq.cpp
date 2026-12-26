// P1-DSP-009: RBJ biquad static EQ (peak, low shelf, high shelf, low cut, high cut), up to 8 bands in
// series, coefficients recomputed off the audio path. Contract: docs/contracts/P1-DSP-009.md.
//
// Reference. The expected response is NOT computed from the cookbook coefficients. It evaluates the
// analog prototype H(s) of each type (the RBJ Audio EQ Cookbook prototypes) on the unit circle with the
// prewarped bilinear substitution s = j tan(w/2) / tan(w0/2), in double. The control filter of the
// measurement controls takes its coefficients from the same prototype through a generic bilinear
// transform (no cookbook formulas). The prototype table itself is pinned by its closed-form anchor
// values (centre gain A^2, shelf gain A at f0, cut gain Q at f0, DC and Nyquist limits).
//
// Measurement. Responses are measured through StaticEq::process() with a multisine on exact bins of an
// M-point frame (Schroeder phases). The filter first runs for a settling time derived from the slowest
// analytic pole radius (r^N <= 1e-10), then one frame is captured. In steady state the output is
// M-periodic, so Y[k] / X[k] on the tone bins equals H exactly (X is the DFT of the float samples that
// were fed in, so the input rounding cancels; only the output rounding, the settling residue and the
// FFT remain). The controls at the bottom prove the method's own error against an independent double
// precision filter (double I/O and float I/O) at the same corners, and prove that the 0.05 dB gate and
// the settling length can fail.

#include "dsp/Denormals.h"
#include "dsp/ParametricEq.h"
#include "dsp/RbjBiquad.h"
#include "dsp/StaticEq.h"
#include "AllocCounter.h"
#include "ResponseUtils.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <map>
#include <numbers>
#include <random>
#include <string>
#include <vector>

using namespace km::dsp;
using namespace km::test;

namespace {

using Cx = std::complex<double>;
constexpr double kPi = std::numbers::pi;
constexpr double kToleranceDb = 0.05; // acceptance gate of feature_list.json
constexpr double kSettleEps = 1e-10;  // r^N after which the settling residue is ignored
constexpr std::size_t kNpos = static_cast<std::size_t>(-1);

constexpr std::array<RbjType, 7> kTypes{RbjType::Peak,    RbjType::LowShelf, RbjType::HighShelf, RbjType::LowCut,
                                        RbjType::HighCut, RbjType::Notch,    RbjType::BandPass};

const char* typeName(RbjType t) {
    switch (t) {
    case RbjType::Peak: return "Peak";
    case RbjType::LowShelf: return "LowShelf";
    case RbjType::HighShelf: return "HighShelf";
    case RbjType::LowCut: return "LowCut";
    case RbjType::HighCut: return "HighCut";
    case RbjType::Notch: return "Notch";
    case RbjType::BandPass: return "BandPass";
    }
    return "?";
}

bool hasGain(RbjType t) { return t == RbjType::Peak || t == RbjType::LowShelf || t == RbjType::HighShelf; }

BandSettings band(RbjType t, double f, double g, double q, bool enabled = true) {
    BandSettings b;
    b.enabled = enabled;
    b.type = t;
    b.freqHz = static_cast<float>(f);
    b.gainDb = static_cast<float>(g);
    b.q = static_cast<float>(q);
    return b;
}

bool bitEqual(const std::vector<float>& a, const std::vector<float>& b) {
    return a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0;
}

// ---------------------------------------------------------------------------------------------
// Analytic reference (contract ranges: 10 Hz to 0.49 fs, Q 0.1 to 40, gain -36 to +36 dB)
// ---------------------------------------------------------------------------------------------

struct Legal {
    double f, g, q;
};

Legal clampLegal(double fs, double f, double g, double q) {
    const auto cl = [](double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); };
    return {cl(f, 10.0, 0.49 * fs), cl(g, -36.0, 36.0), cl(q, 0.1, 40.0)};
}

struct Poly {
    double c2, c1, c0; // c2 s^2 + c1 s + c0
};
struct Proto {
    Poly num, den;
};

/// Analog prototypes in the normalised variable s (w0 = 1), A = 10^(dB/40). The cookbook gives them as
/// H = (s^2 + s A/Q + 1) / (s^2 + s/(A Q) + 1) for the peak, A (s^2 + s sqrt(A)/Q + A) / (A s^2 +
/// s sqrt(A)/Q + 1) for the low shelf, A (A s^2 + s sqrt(A)/Q + 1) / (s^2 + s sqrt(A)/Q + A) for the
/// high shelf, 1 / (s^2 + s/Q + 1) for the low pass (high cut), s^2 / (s^2 + s/Q + 1) for the high pass
/// (low cut), (s^2 + 1) / (s^2 + s/Q + 1) for the notch and (s/Q) / (s^2 + s/Q + 1) for the band-pass
/// with 0 dB at the centre. Cuts, notch and band-pass ignore the gain.
Proto protoFor(RbjType t, double gainDb, double q) {
    const double A = std::pow(10.0, gainDb / 40.0);
    const double rA = std::sqrt(A);
    switch (t) {
    case RbjType::Peak: return {{1.0, A / q, 1.0}, {1.0, 1.0 / (A * q), 1.0}};
    case RbjType::LowShelf: return {{A, A * rA / q, A * A}, {A, rA / q, 1.0}};
    case RbjType::HighShelf: return {{A * A, A * rA / q, A}, {1.0, rA / q, A}};
    case RbjType::LowCut: return {{1.0, 0.0, 0.0}, {1.0, 1.0 / q, 1.0}};
    case RbjType::HighCut: return {{0.0, 0.0, 1.0}, {1.0, 1.0 / q, 1.0}};
    case RbjType::Notch: return {{1.0, 0.0, 1.0}, {1.0, 1.0 / q, 1.0}};
    case RbjType::BandPass: return {{0.0, 1.0 / q, 0.0}, {1.0, 1.0 / q, 1.0}};
    }
    return {};
}

Cx evalPoly(const Poly& p, Cx s) { return (p.c2 * s + p.c1) * s + p.c0; }

/// H of one band at f Hz, from the prototype. Disabled bands are 1.
Cx analyticBand(const BandSettings& b, double fs, double f) {
    if (!b.enabled) return Cx(1.0, 0.0);
    const Legal e = clampLegal(fs, b.freqHz, b.gainDb, b.q);
    const Proto p = protoFor(b.type, e.g, e.q);
    const double w0 = 2.0 * kPi * e.f / fs, w = 2.0 * kPi * f / fs;
    const Cx s(0.0, std::tan(0.5 * w) / std::tan(0.5 * w0));
    return evalPoly(p.num, s) / evalPoly(p.den, s);
}

Cx analyticSeries(const std::vector<BandSettings>& bands, double fs, double f) {
    Cx h(1.0, 0.0);
    for (const auto& b : bands) h *= analyticBand(b, fs, f);
    return h;
}

/// Largest digital pole radius of one band: the roots of the prototype denominator mapped with
/// z = (c + s) / (c - s), c = 1 / tan(w0 / 2). 0 for a disabled band.
double poleRadius(const BandSettings& b, double fs) {
    if (!b.enabled) return 0.0;
    const Legal e = clampLegal(fs, b.freqHz, b.gainDb, b.q);
    const Proto p = protoFor(b.type, e.g, e.q);
    const double c = 1.0 / std::tan(kPi * e.f / fs);
    const Cx disc = std::sqrt(Cx(p.den.c1 * p.den.c1 - 4.0 * p.den.c2 * p.den.c0, 0.0));
    double r = 0.0;
    for (const Cx s : {(-p.den.c1 + disc) / (2.0 * p.den.c2), (-p.den.c1 - disc) / (2.0 * p.den.c2)})
        r = std::max(r, std::abs((c + s) / (c - s)));
    return r;
}

double maxRadius(const std::vector<BandSettings>& bands, double fs) {
    double r = 0.0;
    for (const auto& b : bands) r = std::max(r, poleRadius(b, fs));
    return r;
}

/// Samples until r^n <= eps (the slowest pole sets the envelope of the impulse response).
std::size_t samplesToDecay(double r, double eps) {
    REQUIRE(r < 1.0);
    if (r <= 1e-12) return 1;
    return static_cast<std::size_t>(std::ceil(std::log(eps) / std::log(r)));
}

int enabledCount(const std::vector<BandSettings>& bands) {
    return static_cast<int>(std::count_if(bands.begin(), bands.end(), [](const BandSettings& b) { return b.enabled; }));
}

// ---------------------------------------------------------------------------------------------
// Independent control filter: coefficients by a generic bilinear transform of the prototype
// ---------------------------------------------------------------------------------------------

struct RefBiquad {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, s1 = 0, s2 = 0;
    double tick(double x) {
        const double y = b0 * x + s1;
        s1 = b1 * x - a1 * y + s2;
        s2 = b2 * x - a2 * y;
        return y;
    }
};

RefBiquad refFromProto(const Proto& p, double w0) {
    const double c = 1.0 / std::tan(0.5 * w0), c2 = c * c;
    const auto n = [&](const Poly& q, double& z0, double& z1, double& z2) {
        z0 = q.c2 * c2 + q.c1 * c + q.c0;
        z1 = 2.0 * (q.c0 - q.c2 * c2);
        z2 = q.c2 * c2 - q.c1 * c + q.c0;
    };
    double b0, b1, b2, a0, a1, a2;
    n(p.num, b0, b1, b2);
    n(p.den, a0, a1, a2);
    RefBiquad r;
    r.b0 = b0 / a0;
    r.b1 = b1 / a0;
    r.b2 = b2 / a0;
    r.a1 = a1 / a0;
    r.a2 = a2 / a0;
    return r;
}

std::vector<RefBiquad> refCascade(const std::vector<BandSettings>& bands, double fs) {
    std::vector<RefBiquad> v;
    for (const auto& b : bands) {
        if (!b.enabled) continue;
        const Legal e = clampLegal(fs, b.freqHz, b.gainDb, b.q);
        v.push_back(refFromProto(protoFor(b.type, e.g, e.q), 2.0 * kPi * e.f / fs));
    }
    return v;
}

// ---------------------------------------------------------------------------------------------
// Multisine measurement
// ---------------------------------------------------------------------------------------------

struct Stimulus {
    std::size_t M = 0;
    std::vector<std::size_t> bins;
    std::vector<double> xd; // one period, double
    std::vector<float> xf;  // the same, rounded to float (what the block receives)
    std::vector<Cx> Xd, Xf; // DFT of xd and xf at `bins`
};

std::vector<std::size_t> chooseBins(double fs, std::size_t M, double fLo, double fHi, std::size_t K,
                                    const std::vector<double>& extraHz) {
    const double binHz = fs / static_cast<double>(M);
    const auto top = static_cast<std::size_t>(0.49 * static_cast<double>(M));
    std::vector<std::size_t> bins;
    const auto add = [&](double f) {
        auto k = static_cast<std::size_t>(std::llround(f / binHz));
        k = std::clamp<std::size_t>(k, 1, top);
        bins.push_back(k);
    };
    for (std::size_t j = 0; j < K; ++j) add(fLo * std::pow(fHi / fLo, static_cast<double>(j) / static_cast<double>(K - 1)));
    for (const double f : extraHz) add(f);
    std::sort(bins.begin(), bins.end());
    bins.erase(std::unique(bins.begin(), bins.end()), bins.end());
    return bins;
}

Stimulus makeStimulus(std::size_t M, std::vector<std::size_t> bins) {
    Stimulus st;
    st.M = M;
    st.bins = std::move(bins);
    const std::size_t K = st.bins.size();
    std::vector<Cx> u(M, Cx(0.0, 0.0));
    for (std::size_t j = 0; j < K; ++j) { // Schroeder phases keep the crest factor low
        const Cx v = std::polar(1.0, kPi * static_cast<double>(j * j) / static_cast<double>(K));
        u[st.bins[j]] = std::conj(v); // conjugated: the forward FFT below then gives the inverse transform
        u[M - st.bins[j]] = v;
    }
    fftInPlace(u);
    st.xd.resize(M);
    double peak = 0.0;
    for (std::size_t n = 0; n < M; ++n) {
        st.xd[n] = u[n].real();
        peak = std::max(peak, std::abs(st.xd[n]));
    }
    st.xf.resize(M);
    for (std::size_t n = 0; n < M; ++n) {
        st.xd[n] *= 0.5 / peak;
        st.xf[n] = static_cast<float>(st.xd[n]);
    }
    const auto spectrum = [&](auto&& x) {
        std::vector<Cx> a(M);
        for (std::size_t n = 0; n < M; ++n) a[n] = static_cast<double>(x[n]);
        fftInPlace(a);
        std::vector<Cx> out;
        for (const std::size_t k : st.bins) out.push_back(a[k]);
        return out;
    };
    st.Xd = spectrum(st.xd);
    st.Xf = spectrum(st.xf);
    return st;
}

/// Rounding-noise model. A block with float buffers rounds to float after every band (at worst: the contract
/// allows double between bands, which is better). That adds noise of relative size 2^-24 / sqrt(12) of the
/// signal at that stage, white over the frame, and the bands after it filter it like any signal. The noise
/// in the bin of a tone, relative to the tone, is  2 sigma_s / (a_k |h_s(k)| sqrt(M))  for stage s (a_k the
/// tone amplitude, h_s the response up to stage s, sigma_s the rms noise at stage s); the stages add in
/// power. Tones whose predicted ratio exceeds kMaxNoiseRatio (0.0026 dB) are not compared: a deep stopband
/// next to a +36 dB resonance cannot be read through float output, whatever the block does. Computed from
/// the analytic response only, never from the block's output. The input rounding is not in the model:
/// the stimulus spectrum is measured from the float samples that were fed in, so it cancels.
constexpr double kMaxNoiseRatio = 3e-4;

std::vector<double> roundingNoiseRatio(const std::vector<BandSettings>& bands, double fs, std::size_t M, const Stimulus& st) {
    const std::size_t K = st.bins.size();
    std::vector<double> amp(K), f(K);
    for (std::size_t j = 0; j < K; ++j) {
        amp[j] = 2.0 * std::abs(st.Xf[j]) / static_cast<double>(M);
        f[j] = static_cast<double>(st.bins[j]) * fs / static_cast<double>(M);
    }
    std::vector<double> power(K, 0.0); // sum over stages of the squared relative noise
    std::vector<Cx> h(K, Cx(1.0, 0.0));
    for (const auto& b : bands) {
        if (!b.enabled) continue;
        double rms2 = 0.0;
        for (std::size_t j = 0; j < K; ++j) {
            h[j] *= analyticBand(b, fs, f[j]);
            rms2 += 0.5 * std::norm(amp[j] * h[j]);
        }
        const double sigma = 1.7e-8 * std::sqrt(rms2);
        for (std::size_t j = 0; j < K; ++j) {
            const double r = 2.0 * sigma / (amp[j] * std::max(std::abs(h[j]), 1e-300) * std::sqrt(static_cast<double>(M)));
            power[j] += r * r;
        }
    }
    for (double& p : power) p = std::sqrt(p);
    return power;
}

/// The stimulus depends only on the frame length and the tone bins, and many cases share them
/// (five types with the same band frequency): build each once.
const Stimulus& stimulusFor(std::size_t M, const std::vector<std::size_t>& bins) {
    static std::map<std::pair<std::size_t, std::vector<std::size_t>>, Stimulus> cache;
    auto it = cache.find({M, bins});
    if (it == cache.end()) it = cache.emplace(std::make_pair(M, bins), makeStimulus(M, bins)).first;
    return it->second;
}

enum class Engine { Dut, RefDouble, RefFloatIo };

struct Options {
    std::size_t M = 1u << 16;
    std::size_t K = 20;
    double fLo = 20.0;
    double fHiFrac = 0.45;
    bool extras = true;                          // add tones around every band frequency
    std::size_t block = 512;
    double eps = kSettleEps;
    double settleScale = 1.0;                    // < 1 shortens the settling on purpose (control)
    std::size_t sampleBudget = 6'000'000;        // fails the test instead of silently running for minutes
    const std::vector<BandSettings>* analytic = nullptr; // compare against these bands instead (controls)
    double prepareFirstAtFs = 0.0;  // > 0: configure at this rate first, then prepare() again at fs
    bool setBeforePrepare = false;  // setBand() calls come before the (only) prepare()
};

struct Result {
    double maxErrDb = 0.0;
    double worstHz = 0.0;
    std::size_t points = 0;
    std::size_t settle = 0;
};

Result measure(Engine engine, double fs, const std::vector<BandSettings>& bands, const Options& o = {}) {
    // Tones: log-spaced points plus points around every band frequency (the resonances).
    std::vector<double> extra;
    for (const auto& b : bands) {
        if (!b.enabled || !o.extras) continue;
        const Legal e = clampLegal(fs, b.freqHz, b.gainDb, b.q);
        for (const double m : {0.5, 0.8, 0.9, 0.97, 1.0, 1.03, 1.1, 1.25, 2.0}) extra.push_back(e.f * m);
    }
    const Stimulus& st = stimulusFor(o.M, chooseBins(fs, o.M, o.fLo, o.fHiFrac * fs, o.K, extra));

    const double r = maxRadius(bands, fs);
    auto settle = static_cast<std::size_t>(static_cast<double>(samplesToDecay(r, o.eps)) * o.settleScale);
    const std::size_t periods = settle / o.M + 2; // whole periods; the last one is captured
    REQUIRE(periods * o.M <= o.sampleBudget);

    std::vector<double> out(o.M);
    if (engine == Engine::Dut) {
        StaticEq eq;
        if (o.prepareFirstAtFs > 0.0) {
            eq.prepare(o.prepareFirstAtFs, static_cast<int>(o.block));
            for (std::size_t i = 0; i < bands.size(); ++i) eq.setBand(i, bands[i]);
            eq.prepare(fs, static_cast<int>(o.block)); // must recompute for the new rate
        } else if (o.setBeforePrepare) {
            for (std::size_t i = 0; i < bands.size(); ++i) eq.setBand(i, bands[i]);
            eq.prepare(fs, static_cast<int>(o.block));
        } else {
            eq.prepare(fs, static_cast<int>(o.block));
            for (std::size_t i = 0; i < bands.size(); ++i) eq.setBand(i, bands[i]);
        }
        std::vector<float> buf(o.M);
        for (std::size_t p = 0; p < periods; ++p) {
            buf = st.xf;
            for (std::size_t i = 0; i < o.M; i += o.block) eq.process(buf.data() + i, std::min(o.block, o.M - i));
            if (p + 1 == periods)
                for (std::size_t n = 0; n < o.M; ++n) out[n] = buf[n];
        }
    } else {
        auto ref = refCascade(bands, fs);
        const bool floatIo = engine == Engine::RefFloatIo;
        for (std::size_t p = 0; p < periods; ++p) {
            for (std::size_t n = 0; n < o.M; ++n) {
                double v = floatIo ? static_cast<double>(st.xf[n]) : st.xd[n];
                for (auto& f : ref) v = f.tick(v);
                if (floatIo) v = static_cast<double>(static_cast<float>(v));
                if (p + 1 == periods) out[n] = v;
            }
        }
    }

    std::vector<Cx> y(o.M);
    for (std::size_t n = 0; n < o.M; ++n) y[n] = out[n];
    fftInPlace(y);
    const auto& X = engine == Engine::RefDouble ? st.Xd : st.Xf;
    const auto& truth = o.analytic ? *o.analytic : bands;
    Result res;
    res.settle = settle;
    const std::vector<double> nsr = roundingNoiseRatio(truth, fs, o.M, st);
    for (std::size_t j = 0; j < st.bins.size(); ++j) {
        if (nsr[j] > kMaxNoiseRatio) continue;
        const double f = static_cast<double>(st.bins[j]) * fs / static_cast<double>(o.M);
        const double ana = toDb(std::abs(analyticSeries(truth, fs, f)));
        const double meas = toDb(std::abs(y[st.bins[j]] / X[j]));
        double err = std::abs(meas - ana);
        if (std::isnan(err)) err = std::numeric_limits<double>::infinity(); // a NaN output must not read as 0 dB error
        ++res.points;
        if (err > res.maxErrDb) {
            res.maxErrDb = err;
            res.worstHz = f;
        }
    }
    return res;
}

#define CHECK_RESPONSE(res, limit)                                                                          \
    do {                                                                                                     \
        INFO("max error " << (res).maxErrDb << " dB at " << (res).worstHz << " Hz, " << (res).points         \
                          << " points, settle " << (res).settle);                                            \
        CHECK((res).points >= 8);                                                                           \
        CHECK((res).maxErrDb < (limit));                                                                     \
    } while (0)

// ---------------------------------------------------------------------------------------------
// Settings used by several tests
// ---------------------------------------------------------------------------------------------

struct Preset {
    const char* name;
    double fHz;    // > 0: absolute
    double fFrac;  // else: fraction of fs
    double gainDb;
    double q;
    double freq(double fs) const { return fHz > 0.0 ? fHz : fFrac * fs; }
};

// Mid, low, the top of the range, extreme Q and gain, very low Q, a very low frequency, a high
// frequency, 0 dB, and out-of-range values on both ends (clamped).
constexpr std::array<Preset, 10> kPresets{{
    {"mid", 1000.0, 0.0, 9.0, 0.707},
    {"low 60 Hz", 60.0, 0.0, 12.0, 2.0},
    {"0.49 fs", 0.0, 0.49, 6.0, 1.0},
    {"Q 40, +36 dB", 2000.0, 0.0, 36.0, 40.0},
    {"Q 0.1, -36 dB", 500.0, 0.0, -36.0, 0.1},
    {"20 Hz", 20.0, 0.0, 18.0, 5.0},
    {"0.3 fs", 0.0, 0.3, -24.0, 10.0},
    {"0 dB", 3000.0, 0.0, 0.0, 3.0},
    {"clamped low", 1.0, 0.0, 100.0, 0.01},
    {"clamped high", 1.0e9, 0.0, -100.0, 1.0e6},
}};

std::vector<BandSettings> one(RbjType t, const Preset& p, double fs) {
    return {band(t, p.freq(fs), p.gainDb, p.q)};
}

/// Eight bands, every type, the Q 40 peak last (700 Hz, +36 dB); the same bands in any order give the same response.
std::vector<BandSettings> eightBands() {
    return {band(RbjType::LowCut, 30.0, 0.0, 0.707),   band(RbjType::LowShelf, 120.0, 4.0, 0.7),
            band(RbjType::Peak, 400.0, -6.0, 2.0),     band(RbjType::Peak, 1200.0, 9.0, 8.0),
            band(RbjType::Peak, 3500.0, -3.0, 0.5),    band(RbjType::HighShelf, 8000.0, 5.0, 0.8),
            band(RbjType::HighCut, 16000.0, 0.0, 0.707), band(RbjType::Peak, 700.0, 36.0, 40.0)};
}

/// Settling longer than this (samples) moves a case from the fast to the slow twin of its test: the
/// same checks, so nothing is dropped, but unoptimised builds do not wait for them.
constexpr std::size_t kFastSettle = 300'000;

bool isSlowCase(double fs, const std::vector<BandSettings>& bands) {
    return samplesToDecay(maxRadius(bands, fs), kSettleEps) > kFastSettle;
}

/// Applies the bands to an eq and prepares it. prepare() comes first.
void configure(StaticEq& eq, double fs, const std::vector<BandSettings>& bands, int maxBlock = 512) {
    eq.prepare(fs, maxBlock);
    for (std::size_t i = 0; i < bands.size(); ++i) eq.setBand(i, bands[i]);
}

std::vector<float> runBlocks(StaticEq& eq, std::vector<float> x, std::size_t block) {
    for (std::size_t i = 0; i < x.size(); i += block) eq.process(x.data() + i, std::min(block, x.size() - i));
    return x;
}

std::vector<float> runWhole(double fs, const std::vector<BandSettings>& bands, const std::vector<float>& x) {
    StaticEq eq;
    configure(eq, fs, bands);
    return runBlocks(eq, x, 256);
}

} // namespace

// =============================================================================================
// The reference itself
// =============================================================================================

TEST_CASE("analytic prototypes hit their closed-form anchors", "[p1-dsp-009][reference]") {
    // Pins the reference table before it judges anything: a typo in a prototype would otherwise be
    // shared by the controls and the checks.
    for (const double fs : {44100.0, 192000.0}) {
        for (const double q : {0.1, 0.707, 5.0, 40.0}) {
            for (const double g : {-36.0, -9.0, 0.0, 12.0, 36.0}) {
                const double qf = static_cast<float>(q); // the band stores floats
                const double f0 = 0.05 * fs, A2 = std::pow(10.0, g / 20.0), A = std::sqrt(A2);
                const auto at = [&](RbjType t, double f) {
                    return std::abs(analyticBand(band(t, f0, g, q), fs, f));
                };
                INFO("fs " << fs << " q " << q << " g " << g);
                CHECK(std::abs(at(RbjType::Peak, f0) - A2) < 1e-9 * A2);        // centre gain = gain
                CHECK(std::abs(at(RbjType::LowShelf, f0) - A) < 1e-9 * A);      // half the gain in dB at f0
                CHECK(std::abs(at(RbjType::HighShelf, f0) - A) < 1e-9 * A);
                CHECK(std::abs(at(RbjType::LowCut, f0) - qf) < 1e-9 * qf);      // |H| = Q at f0
                CHECK(std::abs(at(RbjType::HighCut, f0) - qf) < 1e-9 * qf);
                CHECK(std::abs(at(RbjType::LowShelf, 1e-6) - A2) < 1e-6 * A2);  // DC: shelf gain
                CHECK(std::abs(at(RbjType::HighShelf, 1e-6) - 1.0) < 1e-6);
                CHECK(std::abs(at(RbjType::Peak, 1e-6) - 1.0) < 1e-6);
                CHECK(at(RbjType::LowCut, 1e-6) < 1e-6);
                CHECK(std::abs(at(RbjType::HighCut, 1e-6) - 1.0) < 1e-6);
                CHECK(std::abs(at(RbjType::HighShelf, 0.4999 * fs) - A2) < 1e-3 * A2); // near Nyquist: full gain
                CHECK(at(RbjType::HighCut, 0.4999 * fs) < 1e-6);
                CHECK(std::abs(at(RbjType::LowCut, 0.4999 * fs) - 1.0) < 1e-6);
                CHECK(at(RbjType::Notch, f0) < 1e-9);                          // zero at f0, 1 far away
                CHECK(std::abs(at(RbjType::Notch, 1e-6) - 1.0) < 1e-6);
                CHECK(std::abs(at(RbjType::BandPass, f0) - 1.0) < 1e-9);       // 0 dB at f0, nothing far away
                CHECK(at(RbjType::BandPass, 1e-6) < 1e-6);
                CHECK(poleRadius(band(RbjType::Peak, f0, g, q), fs) < 1.0);
                CHECK(poleRadius(band(RbjType::HighShelf, f0, g, q), fs) < 1.0);
            }
        }
    }
}

TEST_CASE("rbjCoefs reproduces the analytic prototypes", "[p1-dsp-009][rbj]") {
    // The shared coefficient function, evaluated as a digital filter, against H(s) on the unit circle.
    // 1e-5 dB: far inside the 0.05 dB gate, and sensitive to a wrong sign or a missing sqrt(A).
    for (const double fs : {44100.0, 48000.0, 96000.0, 192000.0}) {
        for (const RbjType t : kTypes) {
            for (const auto& p : kPresets) {
                const Legal e = clampLegal(fs, p.freq(fs), p.gainDb, p.q);
                const RbjCoefs c = rbjCoefs(t, fs, e.f, e.g, e.q);
                const BandSettings b = band(t, e.f, e.g, e.q);
                double worst = 0.0;
                for (int j = 0; j < 40; ++j) {
                    const double f = 10.0 * std::pow(0.49 * fs / 10.0, j / 39.0);
                    const Cx z1 = std::polar(1.0, -2.0 * kPi * f / fs);
                    const Cx h = (c.b0 + (c.b1 + c.b2 * z1) * z1) / (1.0 + (c.a1 + c.a2 * z1) * z1);
                    const double ana = toDb(std::abs(analyticBand(b, fs, f)));
                    if (ana < -120.0) continue;
                    worst = std::max(worst, std::abs(toDb(std::abs(h)) - ana));
                }
                INFO(typeName(t) << " " << p.name << " fs " << fs << ": " << worst << " dB");
                CHECK(worst < 1e-5);
            }
        }
    }
}

// =============================================================================================
// Acceptance: frequency response at 20 log-spaced points within 0.05 dB
// =============================================================================================
TEST_CASE("StaticEq: response at 20 log-spaced points matches the analytic RBJ response within 0.05 dB",
          "[p1-dsp-009][response]") {
    struct S {
        double f, g, q;
    };
    for (const double fs : {44100.0, 48000.0, 96000.0, 192000.0}) {
        for (const RbjType t : kTypes) {
            for (const S s : {S{1000.0, 9.0, 1.4}, S{200.0, -12.0, 0.5}}) {
                Options o;
                o.K = 20;
                o.extras = false; // exactly the 20 log-spaced points, 20 Hz to 0.45 fs
                const Result r = measure(Engine::Dut, fs, {band(t, s.f, s.g, s.q)}, o);
                INFO(typeName(t) << " fs " << fs << " f0 " << s.f << " gain " << s.g << " Q " << s.q);
                INFO("max error " << r.maxErrDb << " dB at " << r.worstHz << " Hz");
                // 20 tones; those more than 100 dB down (the deep stopband of a cut near Nyquist) are not compared
                CHECK(r.points >= 16);
                CHECK(r.maxErrDb < kToleranceDb);
            }
        }
    }
}

namespace {

void responseMatrix(bool slowCases) {
    int ran = 0;
    for (const double fs : {44100.0, 48000.0, 96000.0, 192000.0}) {
        for (const RbjType t : kTypes) {
            for (const Preset& p : kPresets) {
                const auto bands = one(t, p, fs);
                if (isSlowCase(fs, bands) != slowCases) continue;
                INFO(typeName(t) << " " << p.name << " fs " << fs << " f0 " << p.freq(fs) << " gain " << p.gainDb << " Q "
                                 << p.q);
                CHECK_RESPONSE(measure(Engine::Dut, fs, bands), kToleranceDb);
                ++ran;
            }
        }
    }
    CHECK(ran > 0);
}

void seriesMatrix(bool slowCases) {
    const std::vector<double> rates{44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0};
    for (const double fs : rates) {
        auto bands = eightBands();
        const auto eight = eightBands();
        const BandSettings off = band(RbjType::Peak, 15.0, 36.0, 40.0, false);
        // Disabled bands between the active ones, with extreme settings that must not matter.
        const std::vector<BandSettings> gaps{off, eight[0], band(RbjType::HighShelf, 1e9, 99.0, 0.0, false), eight[3],
                                             off, eight[5], band(RbjType::LowCut, 10.0, 0.0, 40.0, false), eight[7]};
        std::vector<BandSettings> reversed = bands;
        std::reverse(reversed.begin(), reversed.end());
        const std::array<std::pair<const char*, const std::vector<BandSettings>*>, 3> sets{
            {{"eight bands", &bands}, {"reversed order", &reversed}, {"disabled bands between", &gaps}}};
        for (const auto& [what, set] : sets) {
            if (isSlowCase(fs, *set) != slowCases) continue;
            INFO("fs " << fs << ", " << what);
            CHECK_RESPONSE(measure(Engine::Dut, fs, *set), kToleranceDb);
        }
    }
    if (slowCases) return;
    // Eight identical low cuts: 96 dB per octave, a steep and long response in one chain.
    const std::vector<BandSettings> steep(8, band(RbjType::LowCut, 40.0, 0.0, 0.707));
    CHECK_RESPONSE(measure(Engine::Dut, 192000.0, steep), kToleranceDb);
    // +96 dB at the centre: tones more than 100 dB below the strongest are not compared (rounding floor).
    const std::vector<BandSettings> hot(8, band(RbjType::Peak, 3000.0, 12.0, 40.0));
    Options o;
    o.fHiFrac = 0.4;
    CHECK_RESPONSE(measure(Engine::Dut, 48000.0, hot, o), kToleranceDb);
}

} // namespace

TEST_CASE("StaticEq: every type matches the analytic response from 44.1 to 192 kHz at extreme settings",
          "[p1-dsp-009][response]") {
    responseMatrix(false);
}

TEST_CASE("StaticEq: the same matrix, cases that need over 300000 samples to settle (slow)",
          "[p1-dsp-009][response][slow]") {
    responseMatrix(true);
}

TEST_CASE("StaticEq: bands in series multiply, in any order, with disabled bands skipped", "[p1-dsp-009][response]") {
    seriesMatrix(false);
}

TEST_CASE("StaticEq: the same series cases that need over 300000 samples to settle (slow)",
          "[p1-dsp-009][response][slow]") {
    seriesMatrix(true);
}

TEST_CASE("StaticEq: the gain anchors of the cookbook hold through process()", "[p1-dsp-009][response]") {
    // Independent of the prototype table: peak gain at f0 equals the gain setting, a shelf is at half
    // its gain in dB at f0, a cut is at 20 log10(Q) at f0. f0 sits exactly on a bin.
    const double fs = 48000.0;
    const std::size_t M = 1u << 16;
    const double f0 = 3000.0 * static_cast<double>(M) / fs; // bin 4096 = 3000 Hz exactly
    REQUIRE(f0 == 4096.0);
    for (const double g : {-12.0, 6.0, 30.0}) {
        for (const double q : {0.5, 1.0, 7.0}) {
            const Stimulus st = makeStimulus(M, {4096});
            struct A {
                RbjType t;
                double dB;
            };
            for (const A a : {A{RbjType::Peak, g}, A{RbjType::LowShelf, g / 2}, A{RbjType::HighShelf, g / 2},
                              A{RbjType::LowCut, 20 * std::log10(q)}, A{RbjType::HighCut, 20 * std::log10(q)}}) {
                StaticEq eq;
                configure(eq, fs, {band(a.t, 3000.0, g, q)});
                std::vector<float> buf;
                for (int p = 0; p < 12; ++p) {
                    buf = st.xf;
                    eq.process(buf.data(), buf.size());
                }
                std::vector<Cx> y(buf.begin(), buf.end());
                fftInPlace(y);
                const double meas = toDb(std::abs(y[4096] / st.Xf[0]));
                INFO(typeName(a.t) << " gain " << g << " Q " << q << ": " << meas << " dB, expected " << a.dB);
                CHECK(std::abs(meas - a.dB) < kToleranceDb);
            }
        }
    }
}

// =============================================================================================
// Low-frequency corners, where precision is critical. Slow: the settling of a 10 Hz resonance at
// 192 kHz is tens of millions of samples (pole radius 1 - 5e-7).
// =============================================================================================

namespace {

struct Corner {
    RbjType type;
    double fs, f, g, q;
};

Options cornerOptions() {
    Options o;
    o.M = 1u << 18;
    o.fLo = 10.0;
    o.sampleBudget = 120'000'000;
    return o;
}

} // namespace

TEST_CASE("StaticEq: 10 Hz at 192 kHz, extreme Q and gain, peak and shelves (slow)", "[p1-dsp-009][response][slow]") {
    const Options o = cornerOptions();
    for (const Corner c : {Corner{RbjType::Peak, 192000.0, 10.0, 36.0, 40.0}, Corner{RbjType::LowShelf, 192000.0, 10.0, 36.0, 40.0},
                           Corner{RbjType::HighShelf, 192000.0, 10.0, 36.0, 40.0}, Corner{RbjType::Peak, 192000.0, 10.0, -36.0, 40.0},
                           Corner{RbjType::Peak, 192000.0, 14.0, 12.0, 25.0}, Corner{RbjType::LowShelf, 44100.0, 10.0, -24.0, 40.0}}) {
        INFO(typeName(c.type) << " fs " << c.fs << " f0 " << c.f << " gain " << c.g << " Q " << c.q);
        const Result r = measure(Engine::Dut, c.fs, {band(c.type, c.f, c.g, c.q)}, o);
        CHECK_RESPONSE(r, kToleranceDb);
    }
}

TEST_CASE("StaticEq: 10 Hz at 192 kHz, extreme Q, cuts, and the 0.49 fs corners (slow)", "[p1-dsp-009][response][slow]") {
    const Options o = cornerOptions();
    for (const Corner c : {Corner{RbjType::LowCut, 192000.0, 10.0, 0.0, 40.0}, Corner{RbjType::HighCut, 192000.0, 10.0, 0.0, 40.0},
                           Corner{RbjType::LowCut, 44100.0, 10.0, 0.0, 40.0}, Corner{RbjType::Peak, 44100.0, 10.0, 36.0, 40.0},
                           Corner{RbjType::HighShelf, 192000.0, 0.49 * 192000.0, 36.0, 40.0},
                           Corner{RbjType::Peak, 192000.0, 0.49 * 192000.0, -36.0, 40.0},
                           Corner{RbjType::HighCut, 192000.0, 0.49 * 192000.0, 0.0, 40.0}}) {
        INFO(typeName(c.type) << " fs " << c.fs << " f0 " << c.f << " gain " << c.g << " Q " << c.q);
        const Result r = measure(Engine::Dut, c.fs, {band(c.type, c.f, c.g, c.q)}, o);
        CHECK_RESPONSE(r, kToleranceDb);
    }
    // Three corner bands in series.
    const std::vector<BandSettings> chain{band(RbjType::Peak, 10.0, 36.0, 40.0), band(RbjType::LowCut, 12.0, 0.0, 10.0),
                                          band(RbjType::HighShelf, 0.49 * 192000.0, -20.0, 40.0)};
    const Result r = measure(Engine::Dut, 192000.0, chain, o);
    CHECK_RESPONSE(r, kToleranceDb);
}

TEST_CASE("StaticEq: random settings match the analytic response (seeded fuzz, slow)", "[p1-dsp-009][response][slow]") {
    constexpr std::uint32_t kSeed = 0x5EED0009u;
    std::mt19937 rng(kSeed);
    const auto uni = [&] { return static_cast<double>(rng() >> 8) / 16777216.0; };
    const std::array<double, 6> rates{44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0};
    int done = 0;
    while (done < 120) {
        const double fs = rates[rng() % rates.size()];
        const int nb = 1 + static_cast<int>(rng() % StaticEq::kMaxBands);
        std::vector<BandSettings> bands;
        for (int i = 0; i < nb; ++i) {
            const auto t = kTypes[rng() % kTypes.size()];
            const double f = 6.0 * std::pow(0.55 * fs / 6.0, uni()); // 6 Hz to 0.55 fs: both ends clamp
            const double g = -42.0 + 84.0 * uni();
            const double q = 0.07 * std::pow(45.0 / 0.07, uni());
            bands.push_back(band(t, f, g, q, uni() < 0.85));
        }
        const double r = maxRadius(bands, fs);
        if (r <= 0.0 || samplesToDecay(r, kSettleEps) > 3'000'000) continue; // slow corners have their own tests
        std::string desc = "seed " + std::to_string(kSeed) + ", case " + std::to_string(done) + ", fs " + std::to_string(fs);
        for (const auto& b : bands)
            desc += std::string("\n  ") + (b.enabled ? "on " : "off ") + typeName(b.type) + " f " + std::to_string(b.freqHz) +
                    " g " + std::to_string(b.gainDb) + " q " + std::to_string(b.q);
        const Result res = measure(Engine::Dut, fs, bands);
        // The independent double filter through the same method: if the method itself is off on this case
        // (settling, rounding floor), the case is reported as such and not blamed on the block.
        const Result ref = measure(Engine::RefDouble, fs, bands);
        INFO(desc);
        INFO("max error " << res.maxErrDb << " dB at " << res.worstHz << " Hz, " << res.points << " points");
        INFO("method error (independent double filter, same measurement): " << ref.maxErrDb << " dB at " << ref.worstHz << " Hz");
        CHECK(ref.maxErrDb < 0.005);
        CHECK(res.maxErrDb < kToleranceDb);
        ++done;
    }
}

// =============================================================================================
// Controls: how good is the measuring method, and can the checks fail?
// =============================================================================================

TEST_CASE("control: the measuring method's own error is far below 0.05 dB", "[p1-dsp-009][control]") {
    // An independent double precision filter (coefficients by a generic bilinear transform of the
    // prototype), driven through the same multisine, settling, capture and FFT. With double I/O the
    // error is the method alone; with float I/O it includes the rounding of input and output.
    double worstDouble = 0.0, worstFloat = 0.0;
    for (const double fs : {44100.0, 96000.0, 192000.0}) {
        for (const RbjType t : kTypes) {
            for (const std::size_t pi : {3u, 5u, 6u, 2u, 0u}) { // Q 40 +36 dB, 20 Hz, 0.3 fs, 0.49 fs, mid
                const auto bands = one(t, kPresets[pi], fs);
                if (isSlowCase(fs, bands)) continue; // the slowest corners have their own control below
                const Result d = measure(Engine::RefDouble, fs, bands);
                const Result f = measure(Engine::RefFloatIo, fs, bands);
                worstDouble = std::max(worstDouble, d.maxErrDb);
                worstFloat = std::max(worstFloat, f.maxErrDb);
                INFO(typeName(t) << " " << kPresets[pi].name << " fs " << fs << ": double " << d.maxErrDb << ", float "
                                 << f.maxErrDb << " dB");
                CHECK(d.points >= 12);
                CHECK(d.maxErrDb < 0.002);
                CHECK(f.maxErrDb < 0.01);
            }
        }
    }
    INFO("worst method error: double I/O " << worstDouble << " dB, float I/O " << worstFloat << " dB");
    CHECK(worstDouble < 0.002);
    CHECK(worstFloat < 0.01);
}

TEST_CASE("control: the method's error at the slowest corners (slow)", "[p1-dsp-009][control][slow]") {
    const Options o = cornerOptions();
    for (const Corner c : {Corner{RbjType::Peak, 192000.0, 10.0, 36.0, 40.0}, Corner{RbjType::LowCut, 192000.0, 10.0, 0.0, 40.0},
                           Corner{RbjType::HighShelf, 192000.0, 0.49 * 192000.0, 36.0, 40.0}}) {
        const auto bands = std::vector<BandSettings>{band(c.type, c.f, c.g, c.q)};
        const Result d = measure(Engine::RefDouble, c.fs, bands, o);
        const Result f = measure(Engine::RefFloatIo, c.fs, bands, o);
        INFO(typeName(c.type) << " fs " << c.fs << " f0 " << c.f << ": double I/O " << d.maxErrDb << " dB, float I/O "
                              << f.maxErrDb << " dB, settle " << d.settle << " samples");
        CHECK(d.points >= 12);
        CHECK(d.maxErrDb < 0.002);
        CHECK(f.maxErrDb < 0.01);
    }
}

TEST_CASE("control: the 0.05 dB gate and the settling length can fail", "[p1-dsp-009][control]") {
    // A filter whose frequency, gain or Q is slightly wrong must read as wrong against the nominal
    // analytic response, and a settling time cut to 1 percent must too.
    const double fs = 48000.0;
    for (const RbjType t : kTypes) {
        const BandSettings nominal = band(t, 1000.0, 9.0, 1.4);
        const std::vector<BandSettings> nom{nominal};
        Options o;
        o.analytic = &nom;
        struct Perturb {
            const char* what;
            BandSettings b;
            bool applies;
        };
        BandSettings f2 = nominal, g3 = nominal, q10 = nominal;
        f2.freqHz *= 1.02f;
        g3.gainDb += 0.3f;
        q10.q *= 1.1f;
        for (const Perturb& p : {Perturb{"frequency +2%", f2, true}, Perturb{"gain +0.3 dB", g3, hasGain(t)}, Perturb{"Q +10%", q10, true}}) {
            if (!p.applies) continue;
            const Result r = measure(Engine::RefDouble, fs, {p.b}, o);
            INFO(typeName(t) << ", " << p.what << ": " << r.maxErrDb << " dB");
            CHECK(r.maxErrDb > kToleranceDb);
        }
    }
    // 60 Hz, Q 40, +36 dB: pole radius 1 - 1.2e-5, about 1.9 million samples to settle (far more than a frame).
    const std::vector<BandSettings> sharp{band(RbjType::Peak, 60.0, 36.0, 40.0)};
    Options full, cut;
    cut.settleScale = 0.01;
    const Result ok = measure(Engine::RefDouble, fs, sharp, full);
    const Result bad = measure(Engine::RefDouble, fs, sharp, cut);
    INFO("full settling " << ok.maxErrDb << " dB, 1% of it " << bad.maxErrDb << " dB");
    CHECK(ok.maxErrDb < 0.002);
    CHECK(bad.maxErrDb > kToleranceDb);
}

// =============================================================================================
// Impulse response: below -120 dB, no NaN, then exact zero
// =============================================================================================

namespace {

struct IrReport {
    bool finite = true;
    double maxTail = 0.0;               // max |y| / amp from n120 on
    std::size_t firstNonzero = kNpos;   // first sample at or after nZero that is not exactly 0
};

template <class Proc>
IrReport impulseReport(Proc&& proc, double amp, std::size_t n120, std::size_t nZero, std::size_t total,
                       std::size_t block = 512) {
    IrReport rep;
    std::vector<float> buf(block);
    for (std::size_t i = 0; i < total; i += block) {
        const std::size_t n = std::min(block, total - i);
        std::fill(buf.begin(), buf.end(), 0.0f);
        if (i == 0) buf[0] = static_cast<float>(amp);
        proc(buf.data(), n);
        for (std::size_t k = 0; k < n; ++k) {
            const float y = buf[k];
            const std::size_t idx = i + k;
            if (!std::isfinite(y)) rep.finite = false;
            if (idx >= n120) rep.maxTail = std::max(rep.maxTail, std::abs(static_cast<double>(y)) / amp);
            if (idx >= nZero && y != 0.0f && rep.firstNonzero == kNpos) rep.firstNonzero = idx;
        }
    }
    return rep;
}

/// Lengths derived from the slowest analytic pole radius r. An impulse response of a band is bounded by
/// C r^n with C well below 1e4 (a band's residues are at most a few hundred for Q 40 and 36 dB; the
/// state variables are a few times the output), and C^nb for nb bands in series.
struct IrLengths {
    std::size_t n120, nZero, total;
};

IrLengths irLengths(double r, int nb, double amp) {
    const double c = std::pow(1e4, nb);
    IrLengths l;
    l.n120 = samplesToDecay(r, 1e-6 / c); // from here on: |y| < 1e-6 amp (-120 dB)
    // From here on the state is below 1e-24 and so, by the contract (flush level 1e-24 to 1e-16, decided
    // per sample), already flushed: the output is exactly 0. Two samples of slack: the sample on which
    // the state falls below the level still outputs the old state.
    l.nZero = samplesToDecay(r, 1e-24 / (amp * c)) + 2;
    l.total = l.nZero + 4096;
    return l;
}

/// The first 8192 samples of the impulse response against the independent double precision filter: a
/// block that merely decays (or does nothing) is not an equaliser.
void checkImpulseMatchesReference(double fs, const std::vector<BandSettings>& bands) {
    constexpr std::size_t n = 8192;
    StaticEq eq;
    configure(eq, fs, bands);
    std::vector<float> y(n, 0.0f);
    y[0] = 1.0f;
    eq.process(y.data(), n);
    auto ref = refCascade(bands, fs);
    double peak = 1.0, worst = 0.0;
    std::vector<double> h(n);
    for (std::size_t i = 0; i < n; ++i) {
        double v = i == 0 ? 1.0 : 0.0;
        for (auto& f : ref) v = f.tick(v);
        h[i] = v;
        peak = std::max(peak, std::abs(v));
    }
    for (std::size_t i = 0; i < n; ++i) worst = std::max(worst, std::abs(static_cast<double>(y[i]) - h[i]));
    INFO("first " << n << " samples: max difference " << worst << " against peak " << peak);
    CHECK(worst <= 2e-7 * peak);
}

void checkImpulse(double fs, const std::vector<BandSettings>& bands, double amp, std::size_t budget = 14'000'000) {
    if (amp == 1.0) checkImpulseMatchesReference(fs, bands);
    const double r = maxRadius(bands, fs);
    const IrLengths l = irLengths(r, enabledCount(bands), amp);
    REQUIRE(l.total <= budget);
    StaticEq eq;
    configure(eq, fs, bands);
    const IrReport rep = impulseReport([&](float* d, std::size_t n) { eq.process(d, n); }, amp, l.n120, l.nZero, l.total);
    INFO("fs " << fs << ", amp " << amp << ", pole radius 1 - " << (1.0 - r) << ", -120 dB from " << l.n120
               << ", exact zero from " << l.nZero << ", total " << l.total);
    CHECK(rep.finite);
    CHECK(rep.maxTail < 1e-6);
    CHECK(rep.firstNonzero == kNpos);
}

} // namespace

TEST_CASE("StaticEq: impulse response decays below -120 dB with no NaN, then is exactly zero", "[p1-dsp-009][impulse]") {
    for (const double fs : {44100.0, 48000.0, 96000.0, 192000.0}) {
        for (const RbjType t : kTypes) {
            for (const Preset& p : kPresets) {
                INFO(typeName(t) << " " << p.name << " f0 " << p.freq(fs) << " gain " << p.gainDb << " Q " << p.q);
                const auto bands = one(t, p, fs);
                checkImpulse(fs, bands, 1.0);
                if (fs == 48000.0) { // quiet and loud impulses: the tail is relative, the flush is absolute
                    checkImpulse(fs, bands, 1e-6);
                    checkImpulse(fs, bands, 1e6);
                }
            }
        }
    }
}

TEST_CASE("StaticEq: impulse response of bands in series decays below -120 dB, then is exactly zero",
          "[p1-dsp-009][impulse]") {
    const std::vector<BandSettings> three{band(RbjType::Peak, 100.0, 12.0, 8.0), band(RbjType::LowShelf, 400.0, 6.0, 1.0),
                                          band(RbjType::HighCut, 12000.0, 0.0, 0.707)};
    for (const double fs : {44100.0, 192000.0}) {
        checkImpulse(fs, three, 1.0);
        auto rev = three;
        std::reverse(rev.begin(), rev.end());
        checkImpulse(fs, rev, 1e3);
    }
    // All eight bands, 192 kHz: eight resonances at once, the slowest 700 Hz at Q 40 and +36 dB.
    const double r = maxRadius(eightBands(), 192000.0);
    const double c = std::pow(100.0, 8); // 1e4 per band is far too loose for 8 bands; 100 is ample here
    const std::size_t n120 = samplesToDecay(r, 1e-6 / c), nZero = samplesToDecay(r, 1e-24 / c);
    StaticEq eq;
    configure(eq, 192000.0, eightBands());
    const IrReport rep = impulseReport([&](float* d, std::size_t n) { eq.process(d, n); }, 1.0, n120, nZero, nZero + 4096);
    CHECK(rep.finite);
    CHECK(rep.maxTail < 1e-6);
    CHECK(rep.firstNonzero == kNpos);
}

TEST_CASE("StaticEq: 1 to 8 enabled bands match the independent double cascade, loud and quiet", "[p1-dsp-009][impulse]") {
    // Every chain length (one compiled path per count) against the independent double filter, sample by
    // sample over the first 8192 samples of the impulse response. The quiet impulse (1e-9) keeps the
    // states far below a flush level that is too high for the contract (1e-16 at most): such a flush
    // cuts the tail early and shows here, relative to the quiet peak.
    const auto eight = eightBands();
    for (const double fs : {48000.0, 192000.0}) {
        for (std::size_t nb = 1; nb <= StaticEq::kMaxBands; ++nb) {
            const std::vector<BandSettings> bands(eight.begin(), eight.begin() + static_cast<std::ptrdiff_t>(nb));
            for (const double amp : {1.0, 1e-9}) {
                constexpr std::size_t n = 8192;
                StaticEq eq;
                configure(eq, fs, bands);
                std::vector<float> y(n, 0.0f);
                y[0] = static_cast<float>(amp);
                eq.process(y.data(), n);
                auto ref = refCascade(bands, fs);
                double peak = 0.0, worst = 0.0;
                for (std::size_t i = 0; i < n; ++i) {
                    double v = i == 0 ? static_cast<double>(static_cast<float>(amp)) : 0.0;
                    for (auto& f : ref) v = f.tick(v);
                    peak = std::max(peak, std::abs(v));
                    worst = std::max(worst, std::abs(static_cast<double>(y[i]) - v));
                }
                INFO("fs " << fs << ", " << nb << " bands, amp " << amp << ": max difference " << worst << " against peak " << peak);
                CHECK(allFinite(y));
                CHECK(peak > 0.0);
                CHECK(worst <= 2e-7 * peak);
            }
        }
    }
}

TEST_CASE("StaticEq: the slowest legal settings decay and reach exact zero (slow)", "[p1-dsp-009][impulse][slow]") {
    // 10 Hz at 192 kHz, Q 40: the peak with +36 dB has the pole radius 1 - 5.2e-7, so about 130 million
    // samples to get below the flush level. The length comes from the analytic pole radius.
    const double fs = 192000.0;
    for (const Corner c : {Corner{RbjType::Peak, fs, 10.0, 36.0, 40.0}, Corner{RbjType::LowShelf, fs, 10.0, 36.0, 40.0},
                           Corner{RbjType::HighShelf, fs, 10.0, 36.0, 40.0}, Corner{RbjType::LowCut, fs, 10.0, 0.0, 40.0},
                           Corner{RbjType::HighCut, fs, 10.0, 0.0, 40.0}}) {
        INFO(typeName(c.type) << " f0 " << c.f << " gain " << c.g << " Q " << c.q);
        checkImpulse(fs, {band(c.type, c.f, c.g, c.q)}, 1.0, 400'000'000);
    }
}

TEST_CASE("control: the impulse checker can fail", "[p1-dsp-009][control]") {
    const double fs = 48000.0;
    const BandSettings b = band(RbjType::Peak, 1000.0, 6.0, 1.4);
    const double r = poleRadius(b, fs);
    const IrLengths l = irLengths(r, 1, 1.0);
    const auto bands = std::vector<BandSettings>{b};

    // A plain double precision biquad (no flush): fine until -120 dB, but the tail is only denormal
    // after ~700k samples, so at nZero it is still a tiny non-zero number. The exact-zero check fails.
    {
        auto ref = refCascade(bands, fs);
        const IrReport rep = impulseReport(
            [&](float* d, std::size_t n) {
                for (std::size_t i = 0; i < n; ++i) d[i] = static_cast<float>(ref[0].tick(d[i]));
            },
            1.0, l.n120, l.nZero, l.total);
        CHECK(rep.finite);
        CHECK(rep.maxTail < 1e-6);
        CHECK(rep.firstNonzero != kNpos);
    }
    // A length cut short (derived for a -20 dB tail instead of -120 dB): the -120 dB check fails.
    {
        auto ref = refCascade(bands, fs);
        const std::size_t shortN = samplesToDecay(r, 1e-1);
        const IrReport rep = impulseReport(
            [&](float* d, std::size_t n) {
                for (std::size_t i = 0; i < n; ++i) d[i] = static_cast<float>(ref[0].tick(d[i]));
            },
            1.0, shortN, l.nZero, l.total);
        CHECK(rep.maxTail > 1e-6);
    }
    // A block that emits NaN: reported.
    {
        const IrReport rep = impulseReport([&](float* d, std::size_t n) { d[n / 2] = std::numeric_limits<float>::quiet_NaN(); },
                                           1.0, l.n120, l.nZero, 2048);
        CHECK(!rep.finite);
    }
}

// =============================================================================================
// Limits and robustness
// =============================================================================================

namespace {

std::vector<float> outputFor(const BandSettings& b, double fs = 48000.0) {
    StaticEq eq;
    configure(eq, fs, {b});
    return runBlocks(eq, noise(4096, 0.5f, 3), 128);
}

constexpr float kFltNaN = std::numeric_limits<float>::quiet_NaN();
constexpr float kFltInf = std::numeric_limits<float>::infinity();

} // namespace

TEST_CASE("StaticEq: values outside the ranges are clamped to the range ends", "[p1-dsp-009][limits]") {
    const double fs = 48000.0;
    const float topHz = static_cast<float>(0.49 * fs); // 23520, exact
    for (const RbjType t : kTypes) {
        INFO(typeName(t));
        const BandSettings base = band(t, 1000.0, 6.0, 1.0);
        const auto withF = [&](double f) { auto b = base; b.freqHz = static_cast<float>(f); return b; };
        const auto withQ = [&](double q) { auto b = base; b.q = static_cast<float>(q); return b; };
        const auto withG = [&](double g) { auto b = base; b.gainDb = static_cast<float>(g); return b; };

        // Frequency: 10 Hz to 0.49 fs.
        const auto lowEnd = outputFor(withF(10.0));
        for (const double f : {-1000.0, -0.0, 0.0, 1.0, 9.0, 9.999}) CHECK(bitEqual(outputFor(withF(f)), lowEnd));
        const auto highEnd = outputFor(withF(topHz));
        for (const double f : {23530.0, 0.5 * fs, fs, 1e9, static_cast<double>(std::numeric_limits<float>::max())})
            CHECK(bitEqual(outputFor(withF(f)), highEnd));
        CHECK(!bitEqual(outputFor(withF(10.5)), lowEnd)); // just inside is not clamped
        CHECK(!bitEqual(outputFor(withF(23000.0)), highEnd));

        // Q: 0.1 to 40.
        const auto qLow = outputFor(withQ(0.1));
        const auto qLowClamped = outputFor(withQ(0.0));
        for (const double q : {-5.0, -0.0, 0.05, 0.0999}) CHECK(bitEqual(outputFor(withQ(q)), qLowClamped));
        CHECK(maxAbsDiff(qLow, qLowClamped) < 1e-5f); // the float 0.1 is 1.5e-8 above the clamp level
        const auto qHigh = outputFor(withQ(40.0));
        for (const double q : {40.0001, 41.0, 1000.0, 1e9}) CHECK(bitEqual(outputFor(withQ(q)), qHigh));
        CHECK(!bitEqual(outputFor(withQ(0.11)), qLowClamped));
        CHECK(!bitEqual(outputFor(withQ(39.9)), qHigh));

        // Gain: -36 to +36 dB (the cuts have no gain).
        if (hasGain(t)) {
            const auto gLow = outputFor(withG(-36.0));
            for (const double g : {-36.001, -37.0, -100.0, -1e9}) CHECK(bitEqual(outputFor(withG(g)), gLow));
            const auto gHigh = outputFor(withG(36.0));
            for (const double g : {36.001, 37.0, 100.0, 1e9}) CHECK(bitEqual(outputFor(withG(g)), gHigh));
            CHECK(!bitEqual(outputFor(withG(-35.9)), gLow));
            CHECK(!bitEqual(outputFor(withG(35.9)), gHigh));
        } else {
            CHECK(bitEqual(outputFor(withG(-30.0)), outputFor(withG(30.0)))); // gain does not matter
        }
    }
}

TEST_CASE("StaticEq: the clamping follows the sample rate", "[p1-dsp-009][limits]") {
    // The top of the range is 0.49 fs, not a fixed number: 20 kHz is legal at 96 kHz, clamped at 44.1.
    const BandSettings b = band(RbjType::Peak, 20000.0, 9.0, 2.0);
    BandSettings top = b;
    top.freqHz = static_cast<float>(0.49 * 44100.0);
    CHECK(bitEqual(outputFor(b, 44100.0), outputFor(top, 44100.0)) == false); // 20 kHz < 21609: inside
    BandSettings hi = b;
    hi.freqHz = 30000.0f;
    CHECK(bitEqual(outputFor(hi, 44100.0), outputFor(top, 44100.0)));
    CHECK(!bitEqual(outputFor(hi, 96000.0), outputFor(top, 96000.0)));
}

TEST_CASE("StaticEq: a non-finite field keeps the previous value of that field", "[p1-dsp-009][limits]") {
    for (const RbjType t : kTypes) {
        for (const float bad : {kFltNaN, kFltInf, -kFltInf}) {
            for (int field = 0; field < 3; ++field) {
                const BandSettings prev = band(t, 2000.0, 7.0, 3.0), next = band(t, 4000.0, -5.0, 1.5);
                BandSettings poisoned = next, expected = next;
                float* pf[3] = {&poisoned.freqHz, &poisoned.gainDb, &poisoned.q};
                const float keep[3] = {prev.freqHz, prev.gainDb, prev.q};
                float* ef[3] = {&expected.freqHz, &expected.gainDb, &expected.q};
                *pf[field] = bad;
                *ef[field] = keep[field];
                INFO(typeName(t) << ", field " << field << ", value " << bad);

                StaticEq a, b;
                configure(a, 48000.0, {prev});
                configure(b, 48000.0, {prev});
                a.setBand(0, poisoned);
                b.setBand(0, expected);
                const auto x = noise(2048, 0.5f, 9);
                const auto ya = runBlocks(a, x, 64), yb = runBlocks(b, x, 64);
                CHECK(!bitEqual(ya, x)); // the band does filter
                CHECK(allFinite(ya));
                CHECK(bitEqual(ya, yb));
                CHECK(a.coefficientUpdates() == b.coefficientUpdates());
            }
        }
        // All three fields non-finite at once: nothing changes.
        const BandSettings prev = band(t, 2000.0, 7.0, 3.0);
        BandSettings junk = prev;
        junk.freqHz = kFltNaN;
        junk.gainDb = kFltInf;
        junk.q = -kFltInf;
        StaticEq a, b;
        configure(a, 48000.0, {prev});
        configure(b, 48000.0, {prev});
        a.setBand(0, junk);
        const auto x = noise(1024, 0.5f, 10);
        const auto yj = runBlocks(a, x, 64);
        CHECK(!bitEqual(yj, x));
        CHECK(bitEqual(yj, runBlocks(b, x, 64)));
        CHECK(a.coefficientUpdates() == b.coefficientUpdates());

        // A band that has never been set: a non-finite field falls back to the default (1 kHz, 0 dB, Q 0.707).
        for (int field = 0; field < 3; ++field) {
            BandSettings first = band(t, 2500.0, 9.0, 2.0), expected = first;
            float* pf[3] = {&first.freqHz, &first.gainDb, &first.q};
            float* ef[3] = {&expected.freqHz, &expected.gainDb, &expected.q};
            const float def[3] = {1000.0f, 0.0f, 0.707f};
            *pf[field] = kFltNaN;
            *ef[field] = def[field];
            StaticEq c, d;
            configure(c, 48000.0, {first});
            configure(d, 48000.0, {expected});
            const auto yc = runBlocks(c, x, 64);
            INFO(typeName(t) << ", field " << field);
            if (field != 1 || !hasGain(t)) CHECK(!bitEqual(yc, x)); // gain 0 dB is transparent for peak and shelves
            CHECK(bitEqual(yc, runBlocks(d, x, 64)));
        }
    }
}

TEST_CASE("StaticEq: bands outside the table are ignored", "[p1-dsp-009][limits]") {
    StaticEq a, b;
    configure(a, 48000.0, {band(RbjType::Peak, 500.0, 6.0, 2.0)});
    configure(b, 48000.0, {band(RbjType::Peak, 500.0, 6.0, 2.0)});
    const auto c0 = a.coefficientUpdates();
    for (const std::size_t i : {StaticEq::kMaxBands, StaticEq::kMaxBands + 1, static_cast<std::size_t>(1000),
                                std::numeric_limits<std::size_t>::max()})
        a.setBand(i, band(RbjType::LowCut, 5000.0, 0.0, 5.0));
    CHECK(a.coefficientUpdates() == c0);
    const auto x = noise(1024, 0.5f, 11);
    const auto ya = runBlocks(a, x, 64);
    CHECK(!bitEqual(ya, x));
    CHECK(bitEqual(ya, runBlocks(b, x, 64)));
    CHECK(StaticEq::kMaxBands == 8);
}

TEST_CASE("StaticEq: disabled bands pass the signal through bit for bit", "[p1-dsp-009][limits]") {
    for (const double fs : {44100.0, 192000.0}) {
        const std::vector<float> inputs[2] = {noise(4096, 0.9f, 5), poisonedNoise(4096)}; // the second has NaN and Inf
        StaticEq eq;
        configure(eq, fs, {});
        // Every band disabled, with extreme settings.
        for (std::size_t i = 0; i < StaticEq::kMaxBands; ++i)
            eq.setBand(i, band(kTypes[i % kTypes.size()], 10.0, 36.0, 40.0, false));
        for (const auto& x : inputs) CHECK(bitEqual(runBlocks(eq, x, 100), x));
        // Enable a band on dirty input and disable it again: pass-through again, whatever its state.
        eq.setBand(2, band(RbjType::Peak, 80.0, 24.0, 30.0));
        auto dirty = runBlocks(eq, inputs[1], 64);
        (void)dirty;
        eq.setBand(2, band(RbjType::Peak, 80.0, 24.0, 30.0, false));
        for (const auto& x : inputs) CHECK(bitEqual(runBlocks(eq, x, 77), x));
        // Control: enabled, the same call changes the signal.
        eq.setBand(2, band(RbjType::Peak, 80.0, 24.0, 30.0));
        CHECK(!bitEqual(runBlocks(eq, inputs[0], 64), inputs[0]));
    }
}

TEST_CASE("StaticEq: a disabled band in the chain changes nothing", "[p1-dsp-009][limits]") {
    const auto x = noise(8192, 0.5f, 21);
    const auto eight = eightBands();
    std::vector<BandSettings> withGaps, without;
    for (std::size_t i = 0; i < eight.size(); ++i) {
        withGaps.push_back(eight[i]);
        withGaps.push_back(band(kTypes[i % kTypes.size()], 100.0 * static_cast<double>(i + 1), 30.0, 20.0, false));
    }
    withGaps.resize(StaticEq::kMaxBands);
    for (std::size_t i = 0; i < StaticEq::kMaxBands / 2; ++i) without.push_back(withGaps[2 * i]);
    const auto y = runWhole(48000.0, without, x);
    CHECK(!bitEqual(y, x));
    CHECK(bitEqual(runWhole(48000.0, withGaps, x), y));
}

TEST_CASE("StaticEq: a band that is enabled again starts from a clean state", "[p1-dsp-009][limits]") {
    for (const RbjType t : kTypes) {
        for (const bool nan : {false, true}) {
            for (const bool sameSettings : {true, false}) {
                const BandSettings on = band(t, 80.0, 18.0, 12.0);
                StaticEq eq;
                configure(eq, 48000.0, {on});
                std::vector<float> loud(4800);
                for (std::size_t i = 0; i < loud.size(); ++i)
                    loud[i] = static_cast<float>(0.9 * std::sin(2.0 * kPi * 80.0 * static_cast<double>(i) / 48000.0));
                if (nan) loud[4000] = kFltNaN;
                eq.process(loud.data(), loud.size()); // rings hard, or holds a NaN
                BandSettings off = on;
                off.enabled = false;
                eq.setBand(0, off);
                std::vector<float> gap(1000, 0.0f);
                eq.process(gap.data(), gap.size());
                BandSettings again = on;
                if (!sameSettings) again.freqHz = 120.0f;
                eq.setBand(0, again);
                StaticEq fresh;
                configure(fresh, 48000.0, {again});
                std::vector<float> x(2000, 0.0f), y(2000, 0.0f);
                x[500] = y[500] = 0.5f;
                eq.process(x.data(), x.size());
                fresh.process(y.data(), y.size());
                INFO(typeName(t) << ", NaN " << nan << ", same settings " << sameSettings);
                CHECK(allFinite(x));
                std::vector<float> plain(2000, 0.0f);
                plain[500] = 0.5f;
                CHECK(maxAbsDiff(x, plain) > 1e-5f); // the impulse is filtered, not passed through
                CHECK(bitEqual(x, y));
            }
        }
    }
}

TEST_CASE("StaticEq: a band disabled across prepare() is recomputed for the new rate when enabled again",
          "[p1-dsp-009][limits][updates]") {
    // Contract items 4 and 5: prepare() recomputes enabled bands only, and enabling a band counts one
    // computation even when its values did not change (evaluation of PR #31: re-enabling without a
    // recompute kept the old rate's coefficients and no other test saw it).
    for (const RbjType t : kTypes) {
        const BandSettings on = band(t, 1000.0, 9.0, 2.0);
        StaticEq eq;
        configure(eq, 48000.0, {on});
        BandSettings off = on;
        off.enabled = false;
        eq.setBand(0, off);
        eq.prepare(96000.0, 512);
        const auto before = eq.coefficientUpdates();
        eq.setBand(0, on);
        INFO(typeName(t));
        CHECK(eq.coefficientUpdates() - before == 1);
        StaticEq fresh;
        configure(fresh, 96000.0, {on});
        std::vector<float> x(4000, 0.0f), y(4000, 0.0f);
        x[100] = y[100] = 0.5f;
        eq.process(x.data(), x.size());
        fresh.process(y.data(), y.size());
        CHECK(bitEqual(x, y));
    }
}

TEST_CASE("StaticEq: values set while a band is disabled are kept for a later non-finite field",
          "[p1-dsp-009][limits][nonfinite]") {
    // Contract items 2 and 4: a change of a disabled band computes nothing but is stored; a non-finite
    // field later keeps that stored value (evaluation of PR #31: dropping the values of a disabled
    // band passed every other test).
    for (const RbjType t : kTypes) {
        StaticEq eq;
        eq.prepare(48000.0, 512);
        const auto before = eq.coefficientUpdates();
        eq.setBand(0, band(t, 500.0, -12.0, 4.0, false));
        CHECK(eq.coefficientUpdates() == before);
        BandSettings again = band(t, 500.0, -12.0, 4.0);
        again.freqHz = kFltNaN;
        again.gainDb = std::numeric_limits<float>::infinity();
        again.q = -std::numeric_limits<float>::infinity();
        eq.setBand(0, again);
        StaticEq fresh;
        configure(fresh, 48000.0, {band(t, 500.0, -12.0, 4.0)});
        std::vector<float> x(4000, 0.0f), y(4000, 0.0f);
        x[100] = y[100] = 0.5f;
        eq.process(x.data(), x.size());
        fresh.process(y.data(), y.size());
        INFO(typeName(t));
        CHECK(bitEqual(x, y));
    }
}

TEST_CASE("StaticEq: the chain stays in double between bands", "[p1-dsp-009][limits]") {
    // D-245 update: process() keeps the signal in double from band to band and rounds to float once,
    // at the output. A +36 dB, Q 40 peak followed by the -36 dB peak at the same frequency is the
    // identity analytically (the second band's poles are the first band's zeros, zero initial states).
    // A 1 kHz sine of 0.5 reaches 31.5 between the bands. In double the output equals the input up to
    // the one output rounding (measured 1e-11); rounding to float after the first band leaves that
    // rounding noise (float steps of 2e-6 at 31.5, white) in the output (measured 1.1e-6).
    for (const double fs : {48000.0, 192000.0}) {
        const std::vector<BandSettings> pair{band(RbjType::Peak, 1000.0, 36.0, 40.0), band(RbjType::Peak, 1000.0, -36.0, 40.0)};
        std::vector<float> x(static_cast<std::size_t>(fs));
        for (std::size_t i = 0; i < x.size(); ++i)
            x[i] = static_cast<float>(0.5 * std::sin(2.0 * kPi * 1000.0 * static_cast<double>(i) / fs));
        const auto y = runWhole(fs, pair, x);
        const float diff = maxAbsDiff(x, y);
        INFO("fs " << fs << ": max |y - x| " << diff);
        CHECK(diff < 1e-7f);
        CHECK(peakAbs(runWhole(fs, {pair[0]}, x)) > 10.0f); // control: the first band alone lifts the sine by 36 dB
    }
}

TEST_CASE("StaticEq: 0 dB peak and shelves are transparent", "[p1-dsp-009][limits]") {
    for (const double fs : {44100.0, 192000.0}) {
        for (const RbjType t : {RbjType::Peak, RbjType::LowShelf, RbjType::HighShelf}) {
            for (const Preset& p : kPresets) {
                if (p.gainDb != 0.0 && p.name[0] != 'c') continue;
                std::vector<BandSettings> bands{band(t, p.freq(fs), 0.0, p.q)};
                for (const auto fq : {10.0, 20.0, 5000.0}) bands.push_back(band(t, fq, 0.0, 40.0)); // four 0 dB bands in series
                const auto x = noise(16384, 0.9f, 13);
                const auto y = runWhole(fs, bands, x);
                INFO(typeName(t) << " " << p.name << " fs " << fs);
                CHECK(maxAbsDiff(x, y) < 1e-6f);
                bands[0].gainDb = 6.0f; // control: the same chain with +6 dB is not transparent
                CHECK(maxAbsDiff(x, runWhole(fs, bands, x)) > 1e-3f);
            }
        }
    }
}

TEST_CASE("StaticEq: recomputes coefficients only when an enabled band's effective values change", "[p1-dsp-009][updates]") {
    StaticEq eq;
    eq.prepare(48000.0, 64);
    std::uint64_t expected = eq.coefficientUpdates();
    const auto delta = [&](std::uint64_t n) {
        expected += n;
        return eq.coefficientUpdates() == expected;
    };
    BandSettings b = band(RbjType::Peak, 1000.0, 6.0, 1.0);
    eq.setBand(0, b);
    CHECK(delta(1)); // first values of an enabled band
    for (int i = 0; i < 10; ++i) eq.setBand(0, b);
    CHECK(delta(0)); // identical values
    std::vector<float> x(64, 0.1f);
    for (int i = 0; i < 100; ++i) eq.process(x.data(), x.size());
    CHECK(delta(0)); // process() never recomputes
    eq.reset();
    CHECK(delta(0));
    b.gainDb = 3.0f;
    eq.setBand(0, b);
    CHECK(delta(1));
    b.freqHz = 1001.0f;
    eq.setBand(0, b);
    CHECK(delta(1));
    b.q = 2.0f;
    eq.setBand(0, b);
    CHECK(delta(1));
    b.type = RbjType::HighShelf;
    eq.setBand(0, b);
    CHECK(delta(1));
    b.freqHz = 5.0f; // clamps to 10 Hz: a change
    eq.setBand(0, b);
    CHECK(delta(1));
    b.freqHz = 3.0f; // clamps to 10 Hz as well: no effective change
    eq.setBand(0, b);
    CHECK(delta(0));
    b.freqHz = kFltNaN; // keeps the previous value
    eq.setBand(0, b);
    CHECK(delta(0));
    b.freqHz = 1000.0f;
    eq.setBand(0, b);
    CHECK(delta(1));
    // Cuts have no gain: a gain change is no change.
    b.type = RbjType::LowCut;
    eq.setBand(0, b);
    CHECK(delta(1));
    b.gainDb = -20.0f;
    eq.setBand(0, b);
    CHECK(delta(0));
    // Disabled bands are not maintained: changing them costs nothing, enabling them costs one.
    b.enabled = false;
    eq.setBand(0, b);
    CHECK(delta(0));
    b.freqHz = 2000.0f;
    eq.setBand(0, b);
    CHECK(delta(0));
    b.enabled = true;
    eq.setBand(0, b);
    CHECK(delta(1));
    // A second band, and a band outside the table.
    eq.setBand(5, band(RbjType::Peak, 200.0, 6.0, 1.0));
    CHECK(delta(1));
    eq.setBand(8, band(RbjType::Peak, 200.0, 6.0, 1.0));
    CHECK(delta(0));
    // prepare() recomputes every enabled band for the new rate: one update each.
    eq.prepare(96000.0, 64);
    CHECK(delta(2));
    for (int i = 0; i < 100; ++i) eq.process(x.data(), x.size());
    CHECK(delta(0));
}

TEST_CASE("StaticEq: a non-positive or NaN sample rate means 48 kHz", "[p1-dsp-009][updates]") {
    // Contract item 5. Bands include 30 kHz, which the 48 kHz clamp (23520 Hz) changes.
    const std::vector<BandSettings> bands{band(RbjType::Peak, 3000.0, 12.0, 4.0), band(RbjType::HighShelf, 30000.0, -6.0, 0.7),
                                          band(RbjType::LowCut, 40.0, 0.0, 0.707)};
    const auto x = noise(4096, 0.5f, 91);
    StaticEq ref;
    configure(ref, 48000.0, bands);
    const auto yRef = runBlocks(ref, x, 64);
    CHECK(maxAbsDiff(yRef, x) > 1e-3f);
    for (const double fs : {0.0, -0.0, -1.0, -48000.0, std::numeric_limits<double>::quiet_NaN(),
                            -std::numeric_limits<double>::infinity()}) {
        INFO("prepare(" << fs << ")");
        StaticEq eq;
        configure(eq, fs, bands);
        const auto y = runBlocks(eq, x, 64);
        CHECK(allFinite(y));
        CHECK(bitEqual(y, yRef));
        // Also when the rate changes to an illegal one after a legal one.
        StaticEq again;
        configure(again, 96000.0, bands);
        again.prepare(fs, 64);
        CHECK(bitEqual(runBlocks(again, x, 64), yRef));
    }
}

TEST_CASE("StaticEq: before the first prepare() the block runs at 48 kHz", "[p1-dsp-009][updates]") {
    // Contract item 4: setBand() may come before prepare(), and the rate is 48 kHz until then; process()
    // without any prepare() filters at 48 kHz from a zero state.
    const std::vector<BandSettings> bands{band(RbjType::Peak, 1000.0, 9.0, 2.0), band(RbjType::HighShelf, 30000.0, 6.0, 0.7),
                                          band(RbjType::HighCut, 15000.0, 0.0, 0.707)};
    const auto x = noise(4096, 0.5f, 92);
    StaticEq ref;
    configure(ref, 48000.0, bands);
    const auto yRef = runBlocks(ref, x, 64);
    CHECK(maxAbsDiff(yRef, x) > 1e-3f);
    StaticEq unprepared;
    for (std::size_t i = 0; i < bands.size(); ++i) unprepared.setBand(i, bands[i]);
    CHECK(unprepared.coefficientUpdates() == bands.size());
    CHECK(bitEqual(runBlocks(unprepared, x, 64), yRef));
}

TEST_CASE("StaticEq: prepare() recomputes for the new sample rate, also when setBand() came first", "[p1-dsp-009][updates]") {
    const std::vector<BandSettings> bands{band(RbjType::Peak, 3000.0, 12.0, 4.0), band(RbjType::LowShelf, 90.0, -9.0, 0.7),
                                          band(RbjType::HighCut, 18000.0, 0.0, 1.0)};
    Options changed;
    changed.prepareFirstAtFs = 44100.0; // configured at 44.1 kHz, then prepared at 96 kHz
    CHECK_RESPONSE(measure(Engine::Dut, 96000.0, bands, changed), kToleranceDb);
    Options before;
    before.setBeforePrepare = true; // setBand() before the first prepare()
    CHECK_RESPONSE(measure(Engine::Dut, 96000.0, bands, before), kToleranceDb);
    CHECK_RESPONSE(measure(Engine::Dut, 44100.0, bands, before), kToleranceDb);
}

TEST_CASE("StaticEq: output is bit-identical for every block size, empty calls and a call larger than maxBlock",
          "[p1-dsp-009][blocks]") {
    // Noise, a long silence (the tails reach the flush level inside it for the fast bands), a quiet burst
    // and another silence: a flush that depends on the block boundary would show.
    std::vector<float> x = noise(3000, 1.0f, 31);
    x.resize(x.size() + 30000, 0.0f);
    const auto burst = noise(2000, 0.01f, 32);
    x.insert(x.end(), burst.begin(), burst.end());
    x.resize(x.size() + 30000, 0.0f);

    const std::vector<BandSettings> fast{band(RbjType::Peak, 1000.0, 6.0, 2.0), band(RbjType::HighShelf, 5000.0, -6.0, 0.7),
                                         band(RbjType::HighCut, 12000.0, 0.0, 0.707)};
    for (const double fs : {44100.0, 192000.0}) {
        for (const auto& bands : {fast, eightBands()}) {
            StaticEq refEq;
            configure(refEq, fs, bands, 64);
            const auto ref = runBlocks(refEq, x, 1);
            REQUIRE(allFinite(ref));
            CHECK(maxAbsDiff(ref, x) > 1e-3f); // the block filters
            if (&bands == &fast) { // the flush path was exercised: the silence ends in exact zeros
                bool zeros = true;
                for (std::size_t i = ref.size() - 1000; i < ref.size(); ++i) zeros = zeros && ref[i] == 0.0f;
                if (fs == 44100.0) CHECK(zeros);
            }
            for (const std::size_t block : {7u, 17u, 64u, 1031u, 100000u}) {
                StaticEq eq;
                configure(eq, fs, bands, 64); // maxBlock 64: larger calls must still work
                INFO("fs " << fs << ", block " << block);
                CHECK(bitEqual(runBlocks(eq, x, block), ref));
            }
            StaticEq eq;
            configure(eq, fs, bands, 64);
            std::vector<float> y = x;
            for (std::size_t i = 0; i < y.size(); i += 33) {
                eq.process(y.data() + i, 0); // empty calls in between, also with a null pointer
                eq.process(nullptr, 0);
                eq.process(y.data() + i, std::min<std::size_t>(33, y.size() - i));
            }
            CHECK(bitEqual(y, ref));
        }
    }
}

TEST_CASE("StaticEq: reset() clears the state and keeps the settings, a NaN does not latch after it",
          "[p1-dsp-009][reset]") {
    for (const double fs : {44100.0, 192000.0}) {
        const auto bands = eightBands();
        StaticEq eq, fresh;
        configure(eq, fs, bands);
        configure(fresh, fs, bands);
        const auto loud = noise(20000, 1.0f, 41);
        runBlocks(eq, loud, 128);
        const auto updates = eq.coefficientUpdates();
        eq.reset();
        CHECK(eq.coefficientUpdates() == updates);
        const auto probe = noise(8192, 0.5f, 42);
        const auto yp = runBlocks(eq, probe, 100);
        CHECK(maxAbsDiff(yp, probe) > 1e-3f);
        CHECK(bitEqual(yp, runBlocks(fresh, probe, 100)));

        // NaN and Inf in the audio: the output may carry them (the block does not scrub per sample),
        // but after reset() the block is as good as new.
        runBlocks(eq, poisonedNoise(4096), 64);
        eq.reset();
        StaticEq fresh2;
        configure(fresh2, fs, bands);
        const auto after = runBlocks(eq, probe, 64);
        CHECK(allFinite(after));
        CHECK(bitEqual(after, runBlocks(fresh2, probe, 64)));

        // prepare() also gives a clean block.
        runBlocks(eq, loud, 128);
        eq.prepare(fs, 128);
        StaticEq fresh3;
        configure(fresh3, fs, bands, 128);
        CHECK(bitEqual(runBlocks(eq, probe, 64), runBlocks(fresh3, probe, 64)));
    }
}

TEST_CASE("StaticEq: process() and setBand() allocate nothing", "[p1-dsp-009][rt]") {
    StaticEq eq;
    configure(eq, 192000.0, eightBands(), 64);
    std::vector<float> x = noise(64, 1.0f, 51), out, in(64);
    out.reserve(64 * 4000);
    bool filtered = false;
    const long before = audioThreadAllocations();
    {
        AudioThreadScope audio;
        for (int blk = 0; blk < 4000; ++blk) {
            if (blk % 100 == 0) {
                for (std::size_t i = 0; i < StaticEq::kMaxBands; ++i)
                    eq.setBand(i, band(kTypes[(i + static_cast<std::size_t>(blk)) % kTypes.size()], 200.0 + blk, 3.0 + static_cast<double>(i), 1.0 + static_cast<double>(i), i != 3));
                eq.setBand(2, band(RbjType::Peak, kFltNaN, 0.0, 1.0)); // the clamp and keep paths too
            }
            std::copy(x.begin(), x.end(), in.begin()); // no allocation: both have 64 elements
            eq.process(x.data(), x.size());
            filtered = filtered || x != in;
            out.insert(out.end(), x.begin(), x.end()); // capacity reserved
            for (std::size_t i = 0; i < x.size(); ++i) x[i] = (i % 2 ? 1.0f : -1.0f) * 0.5f;
        }
    }
    CHECK(allFinite(out));
    CHECK(filtered);
    if (!allocCounterActive())
        SKIP("allocation counter compiled out (sanitizer build: ASan, TSan or RTSan intercept allocation); RTSan covers this path");
    CHECK(audioThreadAllocations() - before == 0);
}

namespace {
void* volatile gStaticEqAllocSink = nullptr; // the control's allocation escapes through this store
} // namespace

TEST_CASE("control: the allocation counter sees an allocation in the audio scope", "[p1-dsp-009][control]") {
    if (!allocCounterActive()) SKIP("allocation counter compiled out");
    const long before = audioThreadAllocations();
    std::size_t sink = 0;
    {
        AudioThreadScope audio;
        // The pointer escapes through a volatile store: a new-expression whose result is only read and
        // deleted may be elided ([expr.new]/10), and Apple clang does elide it (the counter read 0 on
        // macOS CI). Same fix as the counter self-test in test_numerics_p3.cpp.
        auto* p = new std::vector<float>(1000, 1.0f);
        gStaticEqAllocSink = p;
        sink = p->size();
        delete p;
    }
    CHECK(sink == 1000);
    CHECK(audioThreadAllocations() - before >= 1);
}

TEST_CASE("StaticEq: process() holds the denormal guard itself and never outputs a subnormal", "[p1-dsp-009][denormals]") {
    // D-154: the caller holds no guard here (FTZ and DAZ cleared). A subnormal input must come out as 0 or
    // a normal number, and a decaying tail must never be subnormal.
    const fpenv::Word original = fpenv::read();
    fpenv::write(original & ~fpenv::kFlushBits);
    bool subnormalSeen = false;
    {
        StaticEq eq;
        configure(eq, 48000.0, eightBands());
        std::vector<float> x(256, 1.0e-40f); // subnormal as float
        eq.process(x.data(), x.size());
        subnormalSeen = subnormalSeen || anySubnormal(x);
        // A tail: kick the filters hard, then silence for a few seconds.
        std::vector<float> z(4096, 0.0f);
        z[0] = 1.0f;
        for (int blk = 0; blk < 60; ++blk) {
            eq.process(z.data(), z.size());
            subnormalSeen = subnormalSeen || anySubnormal(z);
            std::fill(z.begin(), z.end(), 0.0f);
        }
    }
    fpenv::write(original);
    CHECK(!subnormalSeen);
}

TEST_CASE("StaticEq: one setting change during a loud signal stays finite and bounded", "[p1-dsp-009][changes]") {
    // The coefficients change at the first sample of the next process() call, with no smoothing; the
    // band keeps its state, so the new filter reads the old state: a click, and some ringing. The contract
    // promises finite output and a measured bound, nothing finer (docs/contracts/P1-DSP-009.md, "Changes
    // during sound"). One band, any legal setting to any legal setting, full-scale noise: the worst peak
    // after the change seen on 1500 draws per rate was 8e4 (static worst case 420); the bound has 12x room.
    constexpr double kBound = 1.0e6;
    for (const double fs : {44100.0, 192000.0}) {
        std::mt19937 rng(0xC0FFEEu);
        const auto uni = [&] { return static_cast<double>(rng() >> 8) / 16777216.0; };
        const auto draw = [&] {
            return band(kTypes[rng() % kTypes.size()], 10.0 * std::pow(0.49 * fs / 10.0, uni()), -36.0 + 72.0 * uni(),
                        0.1 * std::pow(400.0, uni()));
        };
        double peak = 0.0;
        bool finite = true, changedSomething = false;
        for (int c = 0; c < 600; ++c) {
            StaticEq eq;
            configure(eq, fs, {draw()}, 512);
            std::vector<float> x(512), in;
            for (int k = 0; k < 40; ++k) { // 20 blocks to run in, then the change, then 20 blocks
                if (k == 20) eq.setBand(0, draw());
                for (auto& v : x) v = static_cast<float>(2.0 * uni() - 1.0);
                in = x;
                eq.process(x.data(), x.size());
                changedSomething = changedSomething || !bitEqual(x, in);
                finite = finite && allFinite(x);
                if (k >= 20) peak = std::max(peak, static_cast<double>(peakAbs(x)));
            }
        }
        INFO("fs " << fs << ", worst peak after a change " << peak);
        CHECK(changedSomething);
        CHECK(finite);
        CHECK(peak < kBound);
    }
}

TEST_CASE("StaticEq: after a storm of changes the block settles to the last settings and ends at exact zero",
          "[p1-dsp-009][changes]") {
    // All eight bands drawn anew every 64 samples over the whole legal range, with full-scale noise: this
    // pumps the filter states far (peaks beyond 1e15 are normal here, which is why callers must not do it),
    // but the output stays finite, and once the settings are fixed the block behaves as a stable filter
    // again: the tail decays at the new pole radius and ends at exact zero.
    for (const double fs : {44100.0, 192000.0}) {
        std::mt19937 rng(0xFEEDu);
        const auto uni = [&] { return static_cast<double>(rng() >> 8) / 16777216.0; };
        StaticEq eq;
        eq.prepare(fs, 64);
        std::vector<float> x(64);
        double peak = 1.0;
        bool finite = true;
        for (std::size_t k = 0; k < static_cast<std::size_t>(0.25 * fs) / 64; ++k) {
            for (std::size_t i = 0; i < StaticEq::kMaxBands; ++i)
                eq.setBand(i, band(kTypes[rng() % kTypes.size()], 10.0 * std::pow(0.49 * fs / 10.0, uni()), -36.0 + 72.0 * uni(),
                                   0.1 * std::pow(400.0, uni()), uni() < 0.9));
            for (auto& v : x) v = static_cast<float>(2.0 * uni() - 1.0);
            eq.process(x.data(), x.size());
            finite = finite && allFinite(x);
            for (const float v : x) peak = std::max(peak, std::abs(static_cast<double>(v)));
        }
        // REQUIRE, not CHECK: a non-finite storm peak would make the derived silence length below
        // infinite (log of 0), so a broken block would hang here instead of failing.
        REQUIRE(finite);
        const std::vector<BandSettings> fin{band(RbjType::Peak, 1000.0, 6.0, 2.0), band(RbjType::LowShelf, 200.0, -4.0, 1.0),
                                            band(RbjType::HighCut, 12000.0, 0.0, 0.707)};
        for (std::size_t i = 0; i < StaticEq::kMaxBands; ++i)
            eq.setBand(i, i < fin.size() ? fin[i] : band(RbjType::Peak, 1000.0, 0.0, 1.0, false));
        const std::size_t n = samplesToDecay(maxRadius(fin, fs), 1e-24 / (peak * 1e8)) + 4096;
        INFO("fs " << fs << ", storm peak " << peak << ", " << n << " samples of silence");
        bool silent = true;
        std::vector<float> z(4096);
        for (std::size_t done = 0; done < n; done += z.size()) {
            std::fill(z.begin(), z.end(), 0.0f);
            eq.process(z.data(), z.size());
            finite = finite && allFinite(z);
        }
        for (const float v : z) silent = silent && v == 0.0f;
        CHECK(finite);
        CHECK(silent);
        // Settled to the last settings: the states are exactly zero now, so the block filters a probe
        // bit for bit like a fresh block with the same settings (a pass-through block would not).
        StaticEq fresh;
        configure(fresh, fs, fin, 64);
        const auto probe = noise(8192, 0.5f, 33);
        const auto yp = runBlocks(eq, probe, 64);
        CHECK(maxAbsDiff(yp, probe) > 1e-3f);
        CHECK(bitEqual(yp, runBlocks(fresh, probe, 64)));
    }
}

TEST_CASE("StaticEq: DC settles to the analytic DC gain and a low cut ends below 1e-9 (numerical zero)", "[p1-dsp-009][dc][followup]") {
    const double fs = 48000.0;
    const std::array<BandSettings, 5> bands{band(RbjType::Peak, 100.0, 12.0, 5.0), band(RbjType::LowShelf, 80.0, 9.0, 0.7),
                                            band(RbjType::HighShelf, 6000.0, -9.0, 1.0), band(RbjType::LowCut, 20.0, 0.0, 0.707),
                                            band(RbjType::HighCut, 10000.0, 0.0, 4.0)};
    for (const BandSettings& b : bands) {
        const double r = poleRadius(b, fs);
        const std::size_t n = samplesToDecay(r, 1e-24 / 0.25 / 1e4) + 4096; // also past the exact-zero point
        StaticEq eq;
        configure(eq, fs, {b});
        std::vector<float> x(4096, 0.25f);
        for (std::size_t done = 0; done < n; done += x.size()) {
            std::fill(x.begin(), x.end(), 0.25f);
            eq.process(x.data(), x.size());
        }
        const double expected = 0.25 * std::abs(analyticBand(b, fs, 0.0));
        INFO(typeName(b.type) << ": output " << x.back() << ", expected " << expected);
        CHECK(std::abs(static_cast<double>(x.back()) - expected) < 2e-6 * std::max(1.0, expected));
        if (b.type == RbjType::LowCut) {
            // No DC drift: a constant input ends at (numerical) zero. Not exactly 0: the input keeps feeding
            // the states, which settle on rounding residue around 1e-14.
            CHECK(std::all_of(x.begin(), x.end(), [](float v) { return std::abs(v) < 1e-9f; }));
        }
    }
}

TEST_CASE("StaticEq: ten seconds of full-level noise stay inside the analytic bound", "[p1-dsp-009][dc]") {
    // |y| <= max|x| * sum |h| for any input; h from the independent double filter.
    const double fs = 48000.0;
    const std::array<BandSettings, 5> bands{band(RbjType::Peak, 100.0, 12.0, 5.0), band(RbjType::LowShelf, 80.0, 9.0, 0.7),
                                            band(RbjType::HighShelf, 6000.0, -9.0, 1.0), band(RbjType::LowCut, 20.0, 0.0, 0.707),
                                            band(RbjType::HighCut, 10000.0, 0.0, 4.0)};
    for (const BandSettings& b : bands) {
        auto ref = refCascade({b}, fs);
        double l1 = 0.0;
        const std::size_t len = samplesToDecay(poleRadius(b, fs), 1e-14);
        for (std::size_t i = 0; i < len; ++i) l1 += std::abs(ref[0].tick(i == 0 ? 1.0 : 0.0));
        StaticEq eq;
        configure(eq, fs, {b});
        float peak = 0.0f;
        bool finite = true;
        unsigned seed = 61;
        bool filtered = false;
        for (int sec = 0; sec < 10; ++sec) {
            const auto in = noise(48000, 1.0f, seed++);
            auto x = in;
            eq.process(x.data(), x.size());
            filtered = filtered || maxAbsDiff(in, x) > 1e-2f;
            finite = finite && allFinite(x);
            peak = std::max(peak, peakAbs(x));
        }
        CHECK(filtered);
        INFO(typeName(b.type) << ": peak " << peak << ", bound " << l1);
        CHECK(finite);
        CHECK(peak <= 1.0001 * l1);
    }
}

// =============================================================================================
// The shared coefficient function must leave ParametricEq's static bells bit-identical
// =============================================================================================

namespace {

/// The static bell exactly as ParametricEq computed it before P1-DSP-009 (frozen copy of the
/// cookbook peaking code and of processStatic), so a refactor onto rbjCoefs() cannot change a bit.
struct FrozenBell {
    double b0, b1, b2, a1, a2, s1 = 0.0, s2 = 0.0;
    FrozenBell(double fs, double hz, double gainDb, double q) {
        const auto clampQ = [](double v) { return v >= 0.1 ? (v <= 40.0 ? v : 40.0) : 0.1; };
        const auto clampGain = [](double g) { return g >= -36.0 ? (g <= 36.0 ? g : 36.0) : (g < 0.0 ? -36.0 : 0.0); };
        const auto clampFreq = [&](double f) { return f >= 10.0 ? (f <= 0.49 * fs ? f : 0.49 * fs) : 10.0; };
        const double A = std::exp(clampGain(gainDb) * (std::numbers::ln10 / 40.0));
        const double w0 = 2.0 * std::numbers::pi * clampFreq(hz) / fs;
        const double alpha = std::sin(w0) / (2.0 * clampQ(q));
        const double cw = std::cos(w0);
        const double a0 = 1.0 + alpha / A;
        b0 = (1.0 + alpha * A) / a0;
        b1 = -2.0 * cw / a0;
        b2 = (1.0 - alpha * A) / a0;
        a1 = b1;
        a2 = (1.0 - alpha / A) / a0;
    }
    void process(float* data, std::size_t n) {
        for (std::size_t i = 0; i < n; ++i) {
            const double x = data[i];
            const double y = b0 * x + s1;
            s1 = b1 * x - a1 * y + s2;
            s2 = b2 * x - a2 * y;
            data[i] = static_cast<float>(y);
        }
    }
};

} // namespace

TEST_CASE("ParametricEq static bells stay bit-identical to the pre-refactor RBJ peaking filter", "[p1-dsp-009][parametric-eq]") {
    for (const double fs : {44100.0, 48000.0, 96000.0, 192000.0}) {
        ParametricEq eq;
        eq.prepare(fs, 256);
        std::vector<FrozenBell> frozen;
        std::size_t idx = 0;
        for (const Preset& p : kPresets) { // includes both clamped presets
            BellSettings s;
            s.enabled = true;
            s.freqHz = static_cast<float>(p.freq(fs));
            s.gainDb = static_cast<float>(p.gainDb);
            s.q = static_cast<float>(p.q);
            eq.setBell(idx++, s);
            frozen.emplace_back(fs, s.freqHz, s.gainDb, s.q);
        }
        BellSettings odd; // an unusual float value on each field
        odd.enabled = true;
        odd.freqHz = 1234.5678f;
        odd.gainDb = -7.3f;
        odd.q = 0.8123f;
        eq.setBell(idx++, odd);
        frozen.emplace_back(fs, odd.freqHz, odd.gainDb, odd.q);

        auto x = noise(20000, 0.7f, 71);
        auto y = x;
        eq.process(x.data(), x.size());
        for (auto& f : frozen) f.process(y.data(), y.size());
        CHECK(bitEqual(x, y));
    }
}
