// STUB (P1-ENG-003): placeholders so that tests/unit/test_layer_graph.cpp compiles and fails for
// the right reason. The dsp-engineer replaces this file. See LayerGraph.h and
// docs/contracts/P1-ENG-003.md.
#include "engine/LayerGraph.h"

#include <algorithm>
#include <cstring>

namespace km::engine {

GraphDesc describeGraph(const ParamValues&, const CurveSet&) noexcept { return GraphDesc{}; }

GraphLoadResult loadGraphJson(std::string_view, Preset&, GraphDesc&) {
    GraphLoadResult r;
    r.error = "stub: loadGraphJson is not implemented";
    return r;
}

void LayerGraph::prepare(double, int maxBlock, dsp::RenderQuality) { maxBlock_ = maxBlock; }

void LayerGraph::reset() noexcept {}

void LayerGraph::configure(const ParamValues&, const CurveSet&, const GraphDesc&, int) noexcept {}

double LayerGraph::chainLatency(Route) const noexcept { return 0.0; }

double LayerGraph::latency() const noexcept { return 0.0; }

void LayerGraph::process(const std::array<const float*, kNumSources>& sources, float* out,
                         std::size_t n) noexcept {
    // Pass-through sum in the documented order, nothing else.
    std::fill(out, out + n, 0.0f);
    for (const float* s : sources)
        if (s)
            for (std::size_t i = 0; i < n; ++i) out[i] += s[i];
}

void LayerGraph::processChain(Route, const float* in, float* out, std::size_t n) noexcept {
    if (in != out) std::memmove(out, in, n * sizeof(float));
}

std::size_t LayerGraph::activeBlocks(Route) const noexcept { return 0; }

} // namespace km::engine
