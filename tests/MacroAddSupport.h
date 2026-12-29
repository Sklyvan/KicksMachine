#pragma once
// P5-PAR-006 (docs/contracts/P5-PAR-006.md): the rule of the contract, written
// out. Nothing here calls applyMacros(), macroTargetValue() or dsp::Envelope:
// an implementation cannot agree with itself.

#include "engine/Macros.h"
#include "engine/ParamRegistry.h"
#include "engine/ParamValues.h"
#include "engine/Preset.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace km::test::macroadd {

using km::engine::Macro;
using km::engine::MacroMode;
using km::engine::MacroSet;
using km::engine::MacroTarget;
using km::engine::ParamId;
using km::engine::ParamValues;

inline const km::engine::ParamRegistry &registry() {
  return km::engine::ParamRegistry::instance();
}

inline std::size_t indexOf(std::string_view key) {
  const auto i = registry().indexOf(key);
  if (!i)
    throw std::runtime_error("unknown parameter: " + std::string(key));
  return *i;
}
inline ParamId idOf(std::string_view key) {
  return registry()[indexOf(key)].id;
}

inline MacroTarget setting(std::string_view key, float from, float to,
                           float curve = 0.0f) {
  MacroTarget t;
  t.param = idOf(key);
  t.from = from;
  t.to = to;
  t.curve = curve;
  return t;
}
inline MacroTarget adding(std::string_view key, float from, float to,
                          float curve = 0.0f) {
  MacroTarget t = setting(key, from, to, curve);
  t.mode = MacroMode::Add;
  return t;
}

/// One macro per list, in the order of the knobs. Written into the arrays, so
/// that NaN and infinity get in.
inline MacroSet setOf(const std::vector<std::vector<MacroTarget>> &knobs) {
  MacroSet set;
  for (std::size_t m = 0; m < knobs.size(); ++m) {
    Macro macro("Knob " + std::to_string(m + 1));
    if (knobs[m].size() > km::engine::kMaxMacroTargets)
      throw std::runtime_error("too many targets");
    for (const MacroTarget &t : knobs[m])
      macro.targets[macro.targetCount++] = t;
    if (!set.add(macro))
      throw std::runtime_error("too many macros");
  }
  return set;
}

inline ParamValues
valuesOf(std::initializer_list<std::pair<std::string_view, float>> list) {
  ParamValues v;
  for (const auto &[key, value] : list)
    v.setAt(indexOf(key), value);
  return v;
}

inline bool sameBits(float a, float b) {
  return std::bit_cast<std::uint32_t>(a) == std::bit_cast<std::uint32_t>(b);
}

inline bool sameMappings(const MacroSet &a, const MacroSet &b) {
  if (a.count != b.count)
    return false;
  for (std::size_t m = 0; m < a.count; ++m) {
    const Macro &x = a.macros[m], &y = b.macros[m];
    if (x.name() != y.name() || x.targetCount != y.targetCount)
      return false;
    for (std::size_t t = 0; t < x.targetCount; ++t) {
      const MacroTarget &p = x.targets[t], &q = y.targets[t];
      if (p.param != q.param || p.from != q.from || p.to != q.to ||
          p.curve != q.curve || p.mode != q.mode)
        return false;
    }
  }
  return true;
}

// ---- The rule of today (main 7e8de7e, D-035) ----

/// The knob curve: tension in -1..1, 0 linear, 0 to 0 and 1 to 1.
inline double shapeOf(double x, double tension) {
  x = std::clamp(x, 0.0, 1.0);
  const double k =
      std::isnan(tension) ? 0.0 : -10.0 * std::clamp(tension, -1.0, 1.0);
  if (std::abs(k) < 1e-6)
    return x;
  return std::expm1(k * x) / std::expm1(k);
}

/// What ParamValues keeps of a number.
inline float sanitised(const km::engine::ParamSpec &spec, float value) {
  if (!(value == value))
    value = spec.def;
  value = std::clamp(value, spec.min, spec.max);
  if (spec.type != km::engine::ParamType::Float)
    value = std::round(value);
  return value == 0.0f ? 0.0f : value;
}

/// from to to at knob position m, before clamping and stacking.
inline float mapped(const MacroTarget &t, float m) {
  constexpr double limit =
      static_cast<double>(std::numeric_limits<float>::max());
  const double s =
      shapeOf(static_cast<double>(std::clamp(m, 0.0f, 1.0f)), t.curve);
  return static_cast<float>(std::clamp(
      static_cast<double>(t.from) + static_cast<double>(t.to - t.from) * s,
      -limit, limit));
}

/// A mapping that does anything: a known parameter that is not a knob, and
/// three finite numbers.
inline bool counts(const MacroTarget &t) {
  return registry().indexOf(t.param).has_value() &&
         !(t.param >= km::engine::pid::macro(0) &&
           t.param < km::engine::pid::macro(km::engine::pid::kNumMacros)) &&
         std::isfinite(t.from) && std::isfinite(t.to) && std::isfinite(t.curve);
}

/// Today's applyMacros(), which knows no mode: the first mapping of a parameter
/// sets it, further ones add their offset, and the range is applied after each
/// step.
inline ParamValues todaysRule(const MacroSet &set, const ParamValues &base) {
  ParamValues out = base;
  std::vector<ParamId> seen;
  for (std::size_t m = 0; m < set.count; ++m) {
    const float knob =
        base.get(km::engine::pid::macro(static_cast<std::uint32_t>(m)));
    for (std::size_t n = 0; n < set.macros[m].targetCount; ++n) {
      const MacroTarget &t = set.macros[m].targets[n];
      if (!counts(t))
        continue;
      const std::size_t i = *registry().indexOf(t.param);
      const bool first =
          std::find(seen.begin(), seen.end(), t.param) == seen.end();
      if (first)
        seen.push_back(t.param);
      const float value =
          first ? mapped(t, knob) : out.at(i) + (mapped(t, knob) - t.from);
      out.setAt(i, sanitised(registry()[i], value));
    }
  }
  return out;
}

// ---- The rule of P5-PAR-006 ----

struct Wanted {
  float value = 0.0f;
  float tolerance =
      0.0f; ///< one float step at the largest number that goes into the sum
  bool exact = true; ///< no adding mapping moves it
};

/// Per registry index: what the setting mappings give as today (or the own
/// value without any), plus (to - from) * shape(knob, curve) of every adding
/// one, clamped once at the end.
inline std::vector<Wanted> wanted(const MacroSet &set,
                                  const ParamValues &base) {
  MacroSet settingOnly = set;
  for (std::size_t m = 0; m < settingOnly.count; ++m) {
    Macro &macro = settingOnly.macros[m];
    for (std::size_t n = 0; n < macro.targetCount; ++n)
      if (macro.targets[n].mode == MacroMode::Add)
        macro.targets[n].param = idOf("macro1"); // counts() skips it
  }
  const ParamValues start = todaysRule(settingOnly, base);
  const std::size_t size = registry().size();
  std::vector<double> sum(size, 0.0), largest(size, 0.0);
  std::vector<bool> moved(size, false);
  for (std::size_t m = 0; m < set.count; ++m) {
    const float knob =
        base.get(km::engine::pid::macro(static_cast<std::uint32_t>(m)));
    for (std::size_t n = 0; n < set.macros[m].targetCount; ++n) {
      const MacroTarget &t = set.macros[m].targets[n];
      if (t.mode != MacroMode::Add || !counts(t))
        continue;
      const std::size_t i = *registry().indexOf(t.param);
      const double s =
          shapeOf(static_cast<double>(std::clamp(knob, 0.0f, 1.0f)), t.curve);
      if (s == 0.0)
        continue;
      moved[i] = true;
      sum[i] += (static_cast<double>(t.to) - static_cast<double>(t.from)) * s;
      largest[i] = std::max({largest[i], std::abs(static_cast<double>(t.from)),
                             std::abs(static_cast<double>(t.to))});
    }
  }
  std::vector<Wanted> out(size);
  for (std::size_t i = 0; i < size; ++i) {
    out[i].value = start.at(i);
    if (!moved[i])
      continue;
    const auto &spec = registry()[i];
    const double total = static_cast<double>(start.at(i)) + sum[i];
    out[i].value = sanitised(spec, static_cast<float>(std::clamp(
                                       total, static_cast<double>(spec.min),
                                       static_cast<double>(spec.max))));
    const float big = static_cast<float>(std::min(
        std::max({largest[i], std::abs(static_cast<double>(start.at(i))),
                  std::abs(static_cast<double>(out[i].value))}),
        static_cast<double>(spec.max) - static_cast<double>(spec.min)));
    out[i].tolerance =
        std::nextafter(big, std::numeric_limits<float>::infinity()) - big;
    out[i].exact = false;
  }
  return out;
}

/// Empty when `got` is the rule's result for every parameter; else the first
/// parameter that is not.
inline std::string offRule(const MacroSet &set, const ParamValues &base,
                           const ParamValues &got) {
  const auto want = wanted(set, base);
  for (std::size_t i = 0; i < want.size(); ++i) {
    const float x = got.at(i);
    const bool ok = want[i].exact
                        ? sameBits(x, want[i].value)
                        : std::abs(x - want[i].value) <= want[i].tolerance;
    if (!ok)
      return registry()[i].key + ": " + std::to_string(x) +
             " where the rule gives " + std::to_string(want[i].value) +
             " (own value " + std::to_string(base.at(i)) + ")";
  }
  return {};
}

// ---- Init (D-689) ----

struct InitKnob {
  const char *name;
  const char *key;
  float from, to;
};
inline constexpr InitKnob kInitKnobs[] = {
    {"Punch", "punch.pitchStart", 36.0f, 60.0f},
    {"Tail", "tail.level", -3.0f, 6.0f},
    {"Drive", "busClip.drive", 6.0f, 24.0f},
    {"Length", "tail.ampHold", 150.0f, 900.0f}};

/// A preset whose two knobs both add, with one setting mapping beside them.
inline km::engine::Preset addingPreset() {
  km::engine::Preset p;
  p.meta.name = "Adds";
  p.values = valuesOf({{"tail.level", -12.0f},
                       {"punch.pitchStart", 20.0f},
                       {"busClip.drive", 3.0f}});
  Macro tail("Tail"), drive("Drive");
  tail.addTarget(adding("tail.level", -3.0f, 6.0f));
  tail.addTarget(setting("punch.pitchStart", 30.0f, 40.0f));
  drive.addTarget(adding("busClip.drive", 6.0f, 24.0f, 0.5f));
  p.macros.add(tail);
  p.macros.add(drive);
  return p;
}

} // namespace km::test::macroadd
