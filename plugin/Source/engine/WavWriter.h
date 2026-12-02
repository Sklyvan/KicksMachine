#pragma once
// Minimal 32-bit float WAV writer for render_cli and tests (offline only, never on the audio thread).

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <span>

namespace km::engine {

/// Writes interleaved float samples. Returns false on I/O failure.
inline bool writeWavFloat(const std::filesystem::path& path, std::span<const float> interleaved,
                          int channels, int sampleRate) {
    std::ofstream f(path, std::ios::binary);
    if (!f) return false;
    const auto dataBytes = static_cast<std::uint32_t>(interleaved.size() * sizeof(float));
    auto u32 = [&](std::uint32_t v) { f.write(reinterpret_cast<const char*>(&v), 4); };
    auto u16 = [&](std::uint16_t v) { f.write(reinterpret_cast<const char*>(&v), 2); };
    f.write("RIFF", 4);
    u32(36u + dataBytes);
    f.write("WAVE", 4);
    f.write("fmt ", 4);
    u32(16);
    u16(3); // IEEE float
    u16(static_cast<std::uint16_t>(channels));
    u32(static_cast<std::uint32_t>(sampleRate));
    u32(static_cast<std::uint32_t>(sampleRate * channels * 4));
    u16(static_cast<std::uint16_t>(channels * 4));
    u16(32);
    f.write("data", 4);
    u32(dataBytes);
    f.write(reinterpret_cast<const char*>(interleaved.data()), static_cast<std::streamsize>(dataBytes));
    return static_cast<bool>(f);
}

} // namespace km::engine
