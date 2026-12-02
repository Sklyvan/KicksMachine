// Deterministic workload for the Cachegrind instruction-count regression gate (linux-quality.yml).
#include "engine/KickRenderer.h"

#include <cstdio>
#include <vector>

int main() {
    km::engine::KickRenderer k;
    k.prepare(48000.0, 512);
    std::vector<float> buf(96000);
    double sum = 0.0;
    for (int note : {26, 30, 33, 37}) {
        k.noteOn(note);
        k.process(buf.data(), buf.size());
        for (float v : buf) sum += v;
    }
    std::printf("%f\n", sum); // keep the work observable
    return 0;
}
