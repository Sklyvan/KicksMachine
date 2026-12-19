#pragma once
// Helpers shared by the render_cli tests of P1-ENG-009 (test_render_cli_wav.cpp and
// test_render_cli_batch.cpp): run the binary, pin the 44 byte WAV header from literals, list a
// directory. Tests only. No Catch2 macros in here except where a helper is meant to assert.

#include "ProcessRunner.h"
#include "TestScratch.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#ifndef KM_RENDER_CLI_PATH
#error "KM_RENDER_CLI_PATH is defined by tests/CMakeLists.txt"
#endif

namespace km::test::cli {

namespace fs = std::filesystem;

inline ProcessResult run(const std::vector<std::string>& args) { return runProcess(fs::path(KM_RENDER_CLI_PATH), args); }

/// The 44 bytes render_cli must write for `n` mono float32 samples at `rate`, built byte by byte
/// from literals (D-281). WavRead.h was written with the writer and would share its mistakes.
inline std::string expectedHeader(std::uint32_t n, std::uint32_t rate) {
    std::string h;
    auto u32 = [&](std::uint32_t v) {
        for (int i = 0; i < 4; ++i) h.push_back(static_cast<char>((v >> (8 * i)) & 0xFFu));
    };
    auto u16 = [&](std::uint16_t v) {
        h.push_back(static_cast<char>(v & 0xFFu));
        h.push_back(static_cast<char>((v >> 8) & 0xFFu));
    };
    h += "RIFF";
    u32(36u + 4u * n);
    h += "WAVE";
    h += "fmt ";
    u32(16);
    u16(3);        // IEEE float
    u16(1);        // mono
    u32(rate);
    u32(4u * rate); // byte rate
    u16(4);        // block align
    u16(32);       // bits per sample
    h += "data";
    u32(4u * n);
    return h;
}

/// The little-endian bytes of float samples (the payload after the header, on any host we run on).
inline std::string payloadBytes(const std::vector<float>& x) {
    std::string b(x.size() * sizeof(float), '\0');
    if (!x.empty()) std::memcpy(b.data(), x.data(), b.size());
    return b;
}

/// Expected file: header for x.size() samples at `rate`, then the float bytes.
inline std::string expectedFile(const std::vector<float>& x, std::uint32_t rate) {
    return expectedHeader(static_cast<std::uint32_t>(x.size()), rate) + payloadBytes(x);
}

/// True when every float of a WAV payload (after byte 44) is finite.
inline bool payloadFinite(const std::string& file) {
    if (file.size() < 44 || (file.size() - 44) % 4 != 0) return false;
    for (std::size_t o = 44; o + 4 <= file.size(); o += 4) {
        float f = 0.0f;
        std::memcpy(&f, file.data() + o, 4);
        if (!std::isfinite(f)) return false;
    }
    return true;
}

/// Reports where two byte strings first differ (or -1), for failure messages.
inline std::ptrdiff_t firstByteDifference(const std::string& a, const std::string& b) {
    const std::size_t n = std::min(a.size(), b.size());
    for (std::size_t i = 0; i < n; ++i)
        if (a[i] != b[i]) return static_cast<std::ptrdiff_t>(i);
    return a.size() == b.size() ? -1 : static_cast<std::ptrdiff_t>(n);
}

/// Names (and sizes) of everything under `dir`, recursively, as a sorted set: a "nothing was written"
/// check compares it before and after a run.
inline std::set<std::string> listing(const fs::path& dir) {
    std::set<std::string> s;
    std::error_code ec;
    for (fs::recursive_directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        const fs::path rel = fs::relative(it->path(), dir, ec);
        s.insert(rel.generic_string() + (it->is_regular_file() ? ":" + std::to_string(it->file_size()) : std::string(":dir")));
    }
    return s;
}

/// True when `<out>.part` (the temp file of the atomic write) exists.
inline bool partExists(const fs::path& out) {
    fs::path part = out;
    part += ".part";
    std::error_code ec;
    return fs::exists(part, ec);
}

/// The last non-empty line of the combined output.
inline std::string lastLine(const std::string& output) {
    std::istringstream in(output);
    std::string line, last;
    while (std::getline(in, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (!line.empty()) last = line;
    }
    return last;
}

} // namespace km::test::cli
