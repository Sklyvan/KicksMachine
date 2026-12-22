#pragma once
// Helpers shared by the render_cli tests of P1-ENG-009 (test_render_cli_wav.cpp and
// test_render_cli_batch.cpp): run the binary, pin the 44 byte WAV header from literals, list a
// directory. Tests only. No Catch2 macros in here except where a helper is meant to assert.

#include "ProcessRunner.h"
#include "TestScratch.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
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

/// The loopback administrative share spelling of a local absolute path: the drive letter X and its
/// colon become \\localhost\X$ (or \\127.0.0.1\X$), the rest of the path stays. Empty off Windows
/// or for a path without a drive letter. The share needs the Server service and an administrator
/// account, so a caller checks that the alias reaches the folder.
inline fs::path loopbackShare(const fs::path& p, const std::string& host = "localhost") {
#if defined(_WIN32)
    const std::string s = fs::absolute(p).string();
    if (s.size() < 3 || s[1] != ':' || (s[2] != '\\' && s[2] != '/')) return {};
    return fs::path("\\\\" + host + "\\" + s.substr(0, 1) + "$" + s.substr(2));
#else
    (void)p;
    (void)host;
    return {};
#endif
}

/// `s` as a JSON string literal (quotes, backslashes and control characters escaped).
inline std::string jsonString(const std::string& s) {
    std::string o = "\"";
    for (const char c : s) {
        if (c == '"' || c == '\\') {
            o += '\\';
            o += c;
        } else if (static_cast<unsigned char>(c) < 0x20) {
            char b[8];
            std::snprintf(b, sizeof b, "\\u%04x", static_cast<unsigned>(static_cast<unsigned char>(c)));
            o += b;
        } else {
            o += c;
        }
    }
    return o + "\"";
}

/// `n` nested folders named "d", then `leaf`: "d/d/.../leaf", a path far deeper than any real tree.
inline std::string deepPath(std::size_t n, const std::string& leaf) {
    std::string s;
    s.reserve(2 * n + leaf.size());
    for (std::size_t i = 0; i < n; ++i) s += "d/";
    return s + leaf;
}

/// Seconds a deep path case may take (review round 2 of PR #49, D-335). The fixed render_cli answers
/// each one in under 0.1 s on the development machine; 3 s leaves 30 times that for a slow runner or a
/// Debug build, and still fails a walk that asks the OS about every level of the path (4.9 s at 15000
/// levels there).
inline constexpr double kDeepPathSeconds = 3.0;

/// True on a GitHub Actions runner, where a case that cannot run must fail rather than warn: a runner
/// image change must not silently turn a test off.
inline bool onCiRunner() {
    const char* v = std::getenv("GITHUB_ACTIONS");
    return v != nullptr && std::string(v) == "true";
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
