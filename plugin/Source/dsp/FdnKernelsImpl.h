#pragma once
// FDN kernel body, written once for every path (DECISIONS D-050, D-070). Include ONLY from
// FdnSimd.cpp (scalar and baseline) and FdnAvx2.cpp (AVX2). Everything here is a template, so each
// translation unit emits its own symbols for its own instruction set (see SimdAvx2.cpp's ODR note).
//
// The kernel is generic over an Ops policy: ScalarOps (8 vectors of 1 float, in FdnSimd.cpp) or
// BatchOps<A> (8 / L xsimd batches of L floats). The same expressions run on every path, so the
// scalar reference and the SIMD paths perform identical float operations in identical order.

#include "dsp/FdnKernels.h"
#include "dsp/FeedbackShaper.h"
#include "dsp/SimdExact.h"

#include <xsimd/xsimd.hpp>

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace km::dsp::simd::fdnimpl {

template <std::size_t S>
struct XorIndex {
    static constexpr std::uint32_t get(std::size_t i, std::size_t) { return static_cast<std::uint32_t>(i ^ S); }
};

template <class A>
struct BatchOps {
    using B = xsimd::batch<float, A>;
    static constexpr std::size_t kLanes = B::size;
    static B load(const float* p) noexcept { return B::load_aligned(p); }
    static void store(float* p, const B& v) noexcept { v.store_aligned(p); }
    static B floor(const B& v) noexcept { return xsimd::floor(v); }
    static void storeInt(std::int32_t* p, const B& v) noexcept { xsimd::to_int(v).store_aligned(p); }
    /// Fixed-order sum of 8 floats, the same tree as simd::reduceGroup. Kept a member of this
    /// arch-templated class so the AVX2 unit never emits a shared non-template inline function.
    static float reduce8(const float* p) noexcept {
        return ((p[0] + p[4]) + (p[2] + p[6])) + ((p[1] + p[5]) + (p[3] + p[7]));
    }
    /// Lane i takes lane i ^ S (S < kLanes).
    template <std::size_t S>
    static B partner(const B& v) noexcept {
        return xsimd::swizzle(v, xsimd::make_batch_constant<std::uint32_t, XorIndex<S>, A>());
    }
};

/// Hadamard butterfly of stride S over the 8 logical lanes: lane i becomes x_i * sgn_i + x_(i ^ S)
/// with sgn_i = -1 when bit S of i is set, i.e. lower + upper and lower - upper.
template <std::size_t S, class Ops, class B, std::size_t NV>
inline void butterfly(B (&x)[NV], const B (&sgn)[NV]) noexcept {
    constexpr std::size_t L = Ops::kLanes;
    B p[NV];
    for (std::size_t v = 0; v < NV; ++v) {
        if constexpr (S >= L) {
            p[v] = x[v ^ (S / L)];
        } else {
            p[v] = Ops::template partner<S>(x[v]);
        }
    }
    for (std::size_t v = 0; v < NV; ++v) x[v] = x[v] * sgn[v] + p[v];
}

/// Loop shaper picked at run time, for the ramp instantiation (shape crossfade, D-087). The same
/// expressions as the compile-time branch in kernel(), so the end of a ramp leaves no seam.
template <class B>
inline B shapeAt(LoopShape shape, const B& u, const B& drive, const B& invDrive) noexcept {
    switch (shape) {
    case LoopShape::Tanh: return FeedbackShaper<loopshape::Tanh>::process(flushTiny(u), drive, invDrive);
    case LoopShape::HardClip: return FeedbackShaper<loopshape::HardClip>::process(flushTiny(u), drive, invDrive);
    case LoopShape::Linear: break;
    }
    return u;
}

/// Ramp = false: fixed coefficients and a compile-time Shape. Ramp = true (D-087): b0, b1, a1,
/// depth and drive move by their per-sample steps and the shaper crossfades from s.prevShape to
/// s.shape at run time (Shape is unused).
template <class Ops, FdnMatrix M, class Shape, bool Ramp = false>
inline void kernel(FdnState& s, FdnFrame* const ring, const float* in, float* out, std::size_t n) noexcept {
    using B = typename Ops::B;
    constexpr std::size_t L = Ops::kLanes;
    constexpr std::size_t NV = FdnState::kLines / L;
    static_assert(NV * L == FdnState::kLines, "8 lines must be a whole number of vectors");

    alignas(32) static constexpr float kSgn4[8] = {1, 1, 1, 1, -1, -1, -1, -1};
    alignas(32) static constexpr float kSgn2[8] = {1, 1, -1, -1, 1, 1, -1, -1};
    alignas(32) static constexpr float kSgn1[8] = {1, -1, 1, -1, 1, -1, 1, -1};

    B delay[NV], depth[NV], lc[NV], ls[NV], rc[NV], rs[NV], b0[NV], b1[NV], a1[NV], z[NV], ap[NV], ig[NV], og[NV];
    B sg4[NV], sg2[NV], sg1[NV];
    for (std::size_t v = 0; v < NV; ++v) {
        const std::size_t o = v * L;
        delay[v] = Ops::load(s.delay + o);
        depth[v] = Ops::load(s.depth + o);
        lc[v] = Ops::load(s.lfoCos + o);
        ls[v] = Ops::load(s.lfoSin + o);
        rc[v] = Ops::load(s.rotCos + o);
        rs[v] = Ops::load(s.rotSin + o);
        b0[v] = Ops::load(s.b0 + o);
        b1[v] = Ops::load(s.b1 + o);
        a1[v] = Ops::load(s.a1 + o);
        z[v] = Ops::load(s.z + o);
        ap[v] = Ops::load(s.ap + o);
        ig[v] = Ops::load(s.inGain + o);
        og[v] = Ops::load(s.outGain + o);
        sg4[v] = Ops::load(kSgn4 + o);
        sg2[v] = Ops::load(kSgn2 + o);
        sg1[v] = Ops::load(kSgn1 + o);
    }
    const B one(1.0f), half(0.5f), threeHalves(1.5f);
    const B invSqrt8(0.35355339059327373f);
    [[maybe_unused]] const B drive(s.drive), invDrive(s.invDrive);

    // Ramp state (Ramp = true only).
    [[maybe_unused]] B b0s[NV], b1s[NV], a1s[NV], dps[NV];
    [[maybe_unused]] float drv = s.drive, invDrv = s.invDrive, w = s.prevWeight;
    [[maybe_unused]] const float drvStep = s.driveStep, wStep = s.prevWeightStep;
    [[maybe_unused]] const LoopShape shapeNow = s.shape, shapePrev = s.prevShape;
    if constexpr (Ramp) {
        for (std::size_t v = 0; v < NV; ++v) {
            const std::size_t o = v * L;
            b0s[v] = Ops::load(s.b0Step + o);
            b1s[v] = Ops::load(s.b1Step + o);
            a1s[v] = Ops::load(s.a1Step + o);
            dps[v] = Ops::load(s.depthStep + o);
        }
    }

    alignas(32) float t0[8], t1[8], tmp[8];
    alignas(32) std::int32_t idx[8];
    const std::size_t mask = s.mask;
    std::size_t pos = s.pos;
    std::uint32_t tick = s.tick;

    for (std::size_t t = 0; t < n; ++t) {
        const B x(in[t]);
        if constexpr (Ramp) {
            for (std::size_t v = 0; v < NV; ++v) {
                b0[v] = b0[v] + b0s[v];
                b1[v] = b1[v] + b1s[v];
                a1[v] = a1[v] + a1s[v];
                depth[v] = depth[v] + dps[v];
            }
            drv += drvStep;
            invDrv = 1.0f / drv; // exact inverse every sample: the shaper stays passive
            w += wStep;
        }

        // Modulated read positions: integer part m0 = floor(d - 1/2) and fraction in [0.5, 1.5),
        // which keeps the Thiran pole a = (1 - frac) / (1 + frac) in (-0.2, 0.34].
        B a[NV];
        for (std::size_t v = 0; v < NV; ++v) {
            const B d = delay[v] + depth[v] * ls[v];
            const B fl = Ops::floor(d - half);
            const B frac = d - fl;
            a[v] = divExact(one - frac, one + frac); // correctly rounded on NEON too (D-131)
            Ops::storeInt(idx + v * L, fl);
        }
        // Gather the 2 taps of every line (delays m0 and m0 + 1; m0 >= 2).
        for (std::size_t i = 0; i < FdnState::kLines; ++i) {
            const auto m0 = static_cast<std::size_t>(idx[i]);
            t0[i] = ring[(pos - m0) & mask].v[i];
            t1[i] = ring[(pos - m0 - 1) & mask].v[i];
        }

        B sv[NV];
        for (std::size_t v = 0; v < NV; ++v) {
            const std::size_t o = v * L;
            const B r = flushDenormal(a[v] * (Ops::load(t0 + o) - ap[v]) + Ops::load(t1 + o));
            ap[v] = r;
            Ops::store(tmp + o, og[v] * r);
            const B u = b0[v] * r + z[v];
            z[v] = flushDenormal(b1[v] * r + a1[v] * u);
            if constexpr (Ramp) {
                const B dv(drv), iv(invDrv);
                B y = shapeAt(shapeNow, u, dv, iv);
                if (w > 0.0f) y = y + B(w) * (shapeAt(shapePrev, u, dv, iv) - y); // convex blend: passive
                sv[v] = y;
            } else if constexpr (std::is_same_v<Shape, loopshape::Linear>) {
                sv[v] = u;
            } else {
                // Dead zone first (D-078): the shaper polynomials would square tiny values into
                // subnormals (a CPU spike on the decaying tail when FTZ is off).
                sv[v] = FeedbackShaper<Shape>::process(flushTiny(u), drive, invDrive);
            }
        }
        out[t] = Ops::reduce8(tmp);

        if constexpr (M == FdnMatrix::Hadamard) {
            butterfly<4, Ops>(sv, sg4);
            butterfly<2, Ops>(sv, sg2);
            butterfly<1, Ops>(sv, sg1);
            for (std::size_t v = 0; v < NV; ++v) sv[v] = sv[v] * invSqrt8;
        } else {
            // Householder I - (2 / 8) 1 1^T: subtract a quarter of the sum from every line.
            for (std::size_t v = 0; v < NV; ++v) Ops::store(tmp + v * L, sv[v]);
            const B k(0.25f * Ops::reduce8(tmp));
            for (std::size_t v = 0; v < NV; ++v) sv[v] = sv[v] - k;
        }

        float* dst = ring[pos].v;
        // Dead zone on the line input (D-078, D-230): the add-subtract flush alone leaves a limit
        // cycle of one grid step (about 8e-28) in the damping filters at long decays; a value below
        // -300 dBFS is written as an exact zero, so a decayed tail ends in exact silence.
        for (std::size_t v = 0; v < NV; ++v) Ops::store(dst + v * L, flushTiny(sv[v] + ig[v] * x));
        pos = (pos + 1) & mask;

        // LFO: rotate the phasors; renormalise every 32 samples on a fixed grid.
        for (std::size_t v = 0; v < NV; ++v) {
            const B nsin = ls[v] * rc[v] + lc[v] * rs[v];
            const B ncos = lc[v] * rc[v] - ls[v] * rs[v];
            ls[v] = nsin;
            lc[v] = ncos;
        }
        if ((++tick & 31u) == 0u) {
            for (std::size_t v = 0; v < NV; ++v) {
                const B k = threeHalves - half * (lc[v] * lc[v] + ls[v] * ls[v]);
                lc[v] = lc[v] * k;
                ls[v] = ls[v] * k;
            }
        }
    }

    for (std::size_t v = 0; v < NV; ++v) {
        const std::size_t o = v * L;
        Ops::store(s.z + o, z[v]);
        Ops::store(s.ap + o, ap[v]);
        Ops::store(s.lfoCos + o, lc[v]);
        Ops::store(s.lfoSin + o, ls[v]);
        if constexpr (Ramp) {
            Ops::store(s.b0 + o, b0[v]);
            Ops::store(s.b1 + o, b1[v]);
            Ops::store(s.a1 + o, a1[v]);
            Ops::store(s.depth + o, depth[v]);
        }
    }
    if constexpr (Ramp) {
        s.drive = drv;
        s.invDrive = invDrv;
        s.prevWeight = w;
    }
    s.pos = pos;
    s.tick = tick;
}

/// End of a parameter ramp: every value exactly at its target, the shape crossfade over. A
/// template on Ops like everything in this file, so the AVX2 unit emits its own copy (D-050).
template <class Ops>
inline void endRamp(FdnState& s) noexcept {
    for (std::size_t i = 0; i < FdnState::kLines; ++i) {
        s.b0[i] = s.b0Target[i];
        s.b1[i] = s.b1Target[i];
        s.a1[i] = s.a1Target[i];
        s.depth[i] = s.depthTarget[i];
    }
    s.drive = s.driveTarget;
    s.invDrive = 1.0f / s.driveTarget;
    s.prevShape = s.shape;
    s.prevWeight = 0.0f;
    s.prevWeightStep = 0.0f;
}

/// Picks the matrix and loop-shape instantiation once per call; the ramp instantiation runs first
/// while a parameter ramp is in progress (D-087).
template <class Ops>
inline void run(FdnState& s, FdnFrame* ring, const float* in, float* out, std::size_t n) noexcept {
    const bool had = s.matrix == FdnMatrix::Hadamard;
    if (s.rampLeft > 0) {
        const std::size_t k = n < s.rampLeft ? n : static_cast<std::size_t>(s.rampLeft);
        if (had) kernel<Ops, FdnMatrix::Hadamard, loopshape::Linear, true>(s, ring, in, out, k);
        else kernel<Ops, FdnMatrix::Householder, loopshape::Linear, true>(s, ring, in, out, k);
        s.rampLeft -= static_cast<std::uint32_t>(k);
        if (s.rampLeft == 0) endRamp<Ops>(s);
        in += k;
        out += k;
        n -= k;
        if (n == 0) return;
    }
    switch (s.shape) {
    case LoopShape::Linear:
        return had ? kernel<Ops, FdnMatrix::Hadamard, loopshape::Linear>(s, ring, in, out, n)
                   : kernel<Ops, FdnMatrix::Householder, loopshape::Linear>(s, ring, in, out, n);
    case LoopShape::Tanh:
        return had ? kernel<Ops, FdnMatrix::Hadamard, loopshape::Tanh>(s, ring, in, out, n)
                   : kernel<Ops, FdnMatrix::Householder, loopshape::Tanh>(s, ring, in, out, n);
    case LoopShape::HardClip:
        return had ? kernel<Ops, FdnMatrix::Hadamard, loopshape::HardClip>(s, ring, in, out, n)
                   : kernel<Ops, FdnMatrix::Householder, loopshape::HardClip>(s, ring, in, out, n);
    }
}

} // namespace km::dsp::simd::fdnimpl
