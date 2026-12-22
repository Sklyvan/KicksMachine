#pragma once
// Reads back the 32-bit float WAV files that render_cli writes (engine/WavWriter.h), for the CLI tests.
// Strict on purpose: it finds the "fmt " and "data" chunks and reports what the header says, so a
// wrong header (format tag, channels, rate, sizes) fails a test instead of being skipped.

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace km::test {

struct WavFile {
    bool ok = false;
    std::string error;
    std::uint16_t formatTag = 0;      ///< 3 is IEEE float
    std::uint16_t channels = 0;
    std::uint32_t sampleRate = 0;
    std::uint16_t bitsPerSample = 0;
    std::uint32_t riffSize = 0;       ///< the RIFF chunk size field
    std::uint32_t dataBytes = 0;      ///< the data chunk size field
    std::size_t fileBytes = 0;
    std::vector<std::uint8_t> data;   ///< the data chunk bytes, exactly dataBytes of them

    [[nodiscard]] std::vector<float> samples() const {
        std::vector<float> x(data.size() / sizeof(float));
        if (!x.empty()) std::memcpy(x.data(), data.data(), x.size() * sizeof(float));
        return x;
    }
};

inline WavFile readWav(const std::filesystem::path& path) {
    WavFile w;
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        w.error = "cannot open " + path.string();
        return w;
    }
    const std::vector<std::uint8_t> b((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    w.fileBytes = b.size();
    auto u16 = [&](std::size_t o) { return static_cast<std::uint16_t>(b[o] | (b[o + 1] << 8)); };
    auto u32 = [&](std::size_t o) {
        return static_cast<std::uint32_t>(b[o]) | (static_cast<std::uint32_t>(b[o + 1]) << 8) |
               (static_cast<std::uint32_t>(b[o + 2]) << 16) | (static_cast<std::uint32_t>(b[o + 3]) << 24);
    };
    if (b.size() < 12 || std::memcmp(b.data(), "RIFF", 4) != 0 || std::memcmp(b.data() + 8, "WAVE", 4) != 0) {
        w.error = "not a RIFF/WAVE file";
        return w;
    }
    w.riffSize = u32(4);
    bool haveFmt = false, haveData = false;
    for (std::size_t o = 12; o + 8 <= b.size();) {
        const std::uint32_t size = u32(o + 4);
        const std::size_t body = o + 8;
        if (std::memcmp(b.data() + o, "fmt ", 4) == 0 && body + 16 <= b.size()) {
            w.formatTag = u16(body);
            w.channels = u16(body + 2);
            w.sampleRate = u32(body + 4);
            w.bitsPerSample = u16(body + 14);
            haveFmt = true;
        } else if (std::memcmp(b.data() + o, "data", 4) == 0) {
            w.dataBytes = size;
            if (body + size > b.size()) {
                w.error = "data chunk runs past the end of the file";
                return w;
            }
            w.data.assign(b.begin() + static_cast<std::ptrdiff_t>(body), b.begin() + static_cast<std::ptrdiff_t>(body + size));
            haveData = true;
            break;
        }
        o = body + size + (size & 1u);
    }
    if (!haveFmt || !haveData) {
        w.error = "missing fmt or data chunk";
        return w;
    }
    w.ok = true;
    return w;
}

} // namespace km::test
