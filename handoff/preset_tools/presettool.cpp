// Scratch tool (not committed): load a preset, print load warnings, graph issues and warnings,
// macro validation, and optionally save the canonical JSON.
#include "engine/LayerGraph.h"
#include "engine/Macros.h"
#include "engine/Preset.h"

#include <cstdio>
#include <string>

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    km::engine::Preset p;
    const auto r = km::engine::loadPresetFile(argv[1], p);
    std::printf("load ok=%d err=%s warnings=%zu\n", r.ok ? 1 : 0, r.error.c_str(), r.warnings.size());
    for (const auto& w : r.warnings) std::printf("  warning: %s\n", w.c_str());
    if (!r.ok) return 1;
    for (const auto& e : km::engine::validateMacros(p.macros)) std::printf("  macro: %s\n", e.c_str());
    km::engine::ParamValues eff;
    km::engine::applyMacros(p.macros, p.values, eff);
    const auto d = km::engine::describeGraph(eff.quantised(), p.curves);
    std::printf("issues=%u warnings=%u\n", d.issues, d.warnings);
    static const char* kRoute[] = {"tok", "tick", "punch", "tail", "rumble", "noise", "bus"};
    static const char* kKind[] = {"shp", "eq", "flanger", "ring", "disperser", "phaser", "resonator",
                                  "vocoder", "formant", "revA", "revB", "mb", "transient"};
    for (std::size_t r = 0; r < km::engine::kNumRoutes; ++r) {
        if (d.count[r] == 0) continue;
        std::printf("  %s:", kRoute[r]);
        for (std::size_t i = 0; i < d.count[r]; ++i) {
            const auto& b = d.blocks[r][i];
            std::printf(" %s%u(%.4f%s)", kKind[static_cast<int>(b.kind)], static_cast<unsigned>(b.index) + 1u,
                        static_cast<double>(b.bound), b.active ? "" : ",off");
        }
        std::printf("\n");
    }
    if (argc >= 3) {
        std::string err;
        if (!km::engine::savePresetFile(argv[2], p, &err)) {
            std::printf("save failed: %s\n", err.c_str());
            return 1;
        }
    }
    return (d.issues == 0 && d.warnings == 0 && r.warnings.empty()) ? 0 : 3;
}
