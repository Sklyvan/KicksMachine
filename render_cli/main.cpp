// render_cli: offline renderer.
// Target interface (BRIEF 6.4):
//   render_cli --preset presets/zaag_01.json --note F#1 --bpm 160 --quality reference --out renders/x.wav
//   render_cli --batch list.json
// With --preset (or --voice) it renders the registry-driven KickVoice (macros applied, tempo and
// velocity honoured); without, the P0 skeleton kick. --quality reference (the default) renders through
// the ReferenceRenderer (P1-ENG-004, D-255): the delivered kick, playback gain applied, true-peak
// limited at --ceiling dBTP (default -0.1), the kick's own length unless --seconds pads or truncates.
// The live qualities render the voice directly. --param-schema writes the parameter schema JSON
// (IDs, keys, ranges, flags) for the preset fitter and the frozen snapshot; --param-attrs writes the
// attribute pin (scale, since, step) of the parameters up to --attrs-since (default: current schema).
//
// P1-ENG-009 (docs/contracts/P1-ENG-009.md):
// - D-281: the output is a 44 byte header mono float32 WAV, written to <out>.part and renamed over
//   <out>, so a failed run leaves <out> as it was. An --out inside KICKLAB_LIBRARY_ROOT (the read-only
//   reference library) or equal to the input preset is refused. At most 2^27 samples.
// - D-332: every path the run writes (--out, <out>.part, --param-schema, --param-attrs) is checked the
//   same way: not inside the library root, not an input (preset, batch list), not another written path.
//   Every refusal runs before the first write of any kind.
// - D-333: paths are compared by identity (volume and file index) of the path when it exists, else of
//   its nearest existing ancestor plus the rest of the name, so another spelling of one folder (a
//   loopback share \\localhost\C$\..., a junction, a subst drive, an 8.3 name) is the same folder.
// - D-282: numbers are parsed whole and refused outside their range, never clamped.
// - D-283: --batch list.json renders a list ({"format":"kicksmachine.render_batch","version":1,
//   "defaults":{...},"entries":[...]}): the whole list is validated first (exit 2, nothing written),
//   then the entries render in order with one reused renderer; a failed entry is reported as
//   "entries[i]: reason" and the others still render (exit 1). Last stdout line:
//   "render_cli: batch rendered K of N".
// --stereo ("stereo": true in a batch) writes two channels, the kick with its width as the plugin plays it
// (docs/contracts/stereo-width.md). Without it the file is the mono kick, whatever the preset's width is.
// --dsp-version prints KM_DSP_VERSION of this build and exits (P1-ENG-011, docs/DSP_VERSION.md).
// Exit codes: 0 done, 1 runtime failure (unreadable preset, cannot write), 2 usage or invalid input.

#include "engine/Json.h"
#include "engine/KickRenderer.h"
#include "engine/KickVoice.h"
#include "engine/Preset.h"
#include "engine/ReferenceRenderer.h"
#include "engine/RenderKey.h"
#include "engine/StereoSettings.h"
#include "engine/WavWriter.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <climits>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cwctype>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <new>
#include <optional>
#include <map>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <sys/stat.h>
#endif

namespace fs = std::filesystem;
namespace json = km::engine::json;

namespace {

constexpr std::size_t kMaxSamples = std::size_t{1} << 27; // 512 MB of float32
constexpr std::size_t kMaxBatchBytes = std::size_t{1} << 20;
constexpr std::size_t kMaxBatchEntries = 10000;
constexpr const char* kBatchFormat = "kicksmachine.render_batch";

enum Exit { kOk = 0, kRuntime = 1, kUsage = 2 };

// ------------------------------------------------------------------------------- strict parsing

/// A decimal number, whole text: optional sign, digits with an optional fraction, optional exponent.
/// No spaces, no "nan" or "inf", no hex, no locale separators; finite after conversion.
std::optional<double> parseNumber(std::string_view s) {
    std::size_t i = 0;
    auto digits = [&] {
        const std::size_t from = i;
        while (i < s.size() && s[i] >= '0' && s[i] <= '9') ++i;
        return i - from;
    };
    if (i < s.size() && (s[i] == '+' || s[i] == '-')) ++i;
    std::size_t mantissa = digits();
    if (i < s.size() && s[i] == '.') {
        ++i;
        mantissa += digits();
    }
    if (mantissa == 0) return std::nullopt;
    if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
        ++i;
        if (i < s.size() && (s[i] == '+' || s[i] == '-')) ++i;
        if (digits() == 0) return std::nullopt;
    }
    if (i != s.size()) return std::nullopt;
    const std::string text(s);
    char* end = nullptr;
    const double d = std::strtod(text.c_str(), &end); // the C locale: no setlocale call in this program
    if (end != text.c_str() + text.size() || !std::isfinite(d)) return std::nullopt;
    return d;
}

/// A whole number: optional minus sign and at most 9 digits, inside [lo, hi]. No leading zero and no
/// "-0", as for notes (D-334): "048000" is not the spelling of a sample rate.
std::optional<int> parseInt(std::string_view s, int lo, int hi) {
    std::size_t i = 0;
    const bool negative = !s.empty() && s[0] == '-';
    if (negative) ++i;
    if (i == s.size() || s.size() - i > 9) return std::nullopt;
    if (s[i] == '0' && (s.size() - i > 1 || negative)) return std::nullopt;
    long long v = 0;
    for (; i < s.size(); ++i) {
        if (s[i] < '0' || s[i] > '9') return std::nullopt;
        v = v * 10 + (s[i] - '0');
    }
    if (negative) v = -v;
    if (v < lo || v > hi) return std::nullopt;
    return static_cast<int>(v);
}

std::optional<double> parseInRange(std::string_view s, double lo, double hi) {
    const auto d = parseNumber(s);
    if (!d || *d < lo || *d > hi) return std::nullopt;
    return d;
}

/// A MIDI number 0 to 127, or a letter A to G (either case), an optional '#', 's' (sharp) or 'b'
/// (flat), then a whole octave -1 to 9 and nothing else; the note must land in 0 to 127. C4 = 60.
std::optional<int> parseNote(std::string_view s) {
    if (s.empty()) return std::nullopt;
    // No leading zero and no sign: "030", "-0" and "F#01" are not the spellings of a note (D-330).
    auto plain = [](std::string_view t) { return !t.empty() && t[0] != '-' && !(t.size() > 1 && t[0] == '0'); };
    if ((s[0] >= '0' && s[0] <= '9') || s[0] == '-') return plain(s) ? parseInt(s, 0, 127) : std::nullopt;
    static constexpr int kSemis[] = {9, 11, 0, 2, 4, 5, 7}; // A B C D E F G
    const char letter = static_cast<char>(std::toupper(static_cast<unsigned char>(s[0])));
    if (letter < 'A' || letter > 'G') return std::nullopt;
    int semi = kSemis[letter - 'A'];
    std::size_t i = 1;
    if (i < s.size() && (s[i] == '#' || s[i] == 's')) {
        ++semi;
        ++i;
    } else if (i < s.size() && s[i] == 'b') {
        --semi;
        ++i;
    }
    const std::string_view octaveText = s.substr(i);
    if (octaveText != "-1" && !plain(octaveText)) return std::nullopt;
    const auto octave = parseInt(octaveText, -1, 9);
    if (!octave) return std::nullopt;
    const int note = (*octave + 1) * 12 + semi;
    if (note < 0 || note > 127) return std::nullopt;
    return note;
}

std::optional<km::dsp::RenderQuality> parseQuality(std::string_view q) {
    if (q == "reference") return km::dsp::RenderQuality::Reference;
    if (q == "live") return km::dsp::RenderQuality::Live;
    if (q == "livehq") return km::dsp::RenderQuality::LiveHq;
    if (q == "eco") return km::dsp::RenderQuality::Eco;
    return std::nullopt;
}

void usage() {
    std::fprintf(stderr,
                 "usage: render_cli [--preset file.json | --voice] --note F#1 [--bpm 150] [--velocity 127]\n"
                 "                  [--seconds 2] [--sr 48000] [--quality reference|live|livehq|eco] [--ceiling -0.1]\n"
                 "                  [--stereo] --out file.wav\n"
                 "       (reference: --seconds defaults to the kick's own length, --ceiling is in dBTP)\n"
                 "       ranges: --bpm 20 to 999, --velocity 1 to 127, --sr 44100 to 384000, --seconds over 0 to 600,\n"
                 "               --ceiling -12 to 0, --note 0 to 127 or C-1 to G9; at most 2^27 samples\n"
                 "       render_cli --batch list.json\n"
                 "       render_cli --param-schema schema.json\n"
                 "       render_cli --param-attrs attrs.json [--attrs-since 1]\n"
                 "       render_cli --dsp-version\n");
}

int refuse(const std::string& why) {
    std::fprintf(stderr, "render_cli: %s\n", why.c_str());
    usage();
    return kUsage;
}

// ----------------------------------------------------------------------------- paths and safety

/// Lexically normal, without a trailing separator.
fs::path tidyNormal(fs::path w) {
    w = w.lexically_normal();
    if (!w.has_filename() && w.has_parent_path() && w != w.root_path()) w = w.parent_path();
    return w;
}

/// Absolute, with the existing part resolved (links, case on Windows) and the rest normalised
/// lexically, so "lib/sub/../x.wav" is inside "lib" and "lib/../x.wav" is not.
fs::path normalFull(const fs::path& p) {
    std::error_code ec;
    fs::path a = fs::absolute(p, ec);
    if (ec) a = p;
    fs::path w = fs::weakly_canonical(a, ec);
    if (ec) w = a;
    return tidyNormal(std::move(w));
}

/// One path element for comparison: case folded on Windows (NTFS ignores case).
fs::path::string_type foldElement(const fs::path& e) {
    fs::path::string_type s = e.native();
#if defined(_WIN32)
    for (auto& c : s) c = static_cast<wchar_t>(std::towlower(static_cast<wint_t>(c)));
    // Win32 drops trailing dots and spaces from a name, so "a.wav." and "a.wav " open "a.wav" (D-330).
    if (s != L"." && s != L"..")
        while (s.size() > 1 && (s.back() == L'.' || s.back() == L' ')) s.pop_back();
#endif
    return s;
}

/// The folded elements of a path that normalFull already returned.
std::vector<fs::path::string_type> foldedElements(const fs::path& normal) {
    std::vector<fs::path::string_type> out;
    for (const auto& e : normal)
        if (!e.empty()) out.push_back(foldElement(e));
    return out;
}

/// A path for a message (UTF-8, never throws on characters outside the ANSI code page).
std::string show(const fs::path& p) {
    const auto u = p.u8string();
    return {u.begin(), u.end()};
}

#if !defined(_WIN32) && !defined(PATH_MAX)
#define PATH_MAX 4096
#endif
/// The longest spelling of a path the system opens or creates: 32767 UTF-16 units on Windows, PATH_MAX
/// bytes less the terminating NUL elsewhere (4095 on Linux, 1023 on macOS). A longer spelling fails in
/// the OS whatever it names, so the checks never resolve it folder by folder (D-335).
#if defined(_WIN32)
constexpr std::size_t kMaxPathLength = 32767;
#else
constexpr std::size_t kMaxPathLength = PATH_MAX - 1;
#endif

bool overPathLimit(const fs::path& p) { return p.native().size() > kMaxPathLength; }

/// The identity of an existing file or folder: its volume and file index, as fs::equivalent compares
/// them. "" when it does not exist, cannot be opened or reports no file index (some network file
/// systems answer 0 for every file, which would make every path the same). Two spellings of one folder
/// (a loopback share \\localhost\C$\..., a junction or link, an 8.3 name, a subst drive) have the same
/// identity (D-333).
std::string fileIdentity(const fs::path& p) {
#if defined(_WIN32)
    const HANDLE h = ::CreateFileW(p.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                   FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (h == INVALID_HANDLE_VALUE) return {};
    BY_HANDLE_FILE_INFORMATION info{};
    const BOOL ok = ::GetFileInformationByHandle(h, &info);
    ::CloseHandle(h);
    if (!ok || (info.nFileIndexHigh == 0 && info.nFileIndexLow == 0)) return {};
    char b[48];
    std::snprintf(b, sizeof b, "%08lx:%08lx%08lx", static_cast<unsigned long>(info.dwVolumeSerialNumber),
                  static_cast<unsigned long>(info.nFileIndexHigh), static_cast<unsigned long>(info.nFileIndexLow));
    return b;
#else
    struct stat st {};
    if (::stat(p.c_str(), &st) != 0 || st.st_ino == 0) return {};
    return std::to_string(static_cast<unsigned long long>(st.st_dev)) + ":" + std::to_string(static_cast<unsigned long long>(st.st_ino));
#endif
}

/// True when nothing exists at `p`: not found, or a name too long for the system (nothing can exist
/// there). Another error (access denied, a share that does not answer) counts as existing, so a walk
/// goes on past it, as it did before (D-335).
bool missing(const fs::path& p) {
    std::error_code ec;
    const auto type = fs::status(p, ec).type();
    return type == fs::file_type::not_found || ec == std::errc::filename_too_long;
}

/// Compares paths by what they name. The key of a path is the identity of the path itself when it
/// exists (a hard link or another spelling of an input is the input), else the key of its parent folder
/// followed by its name, case folded on Windows; the root of a path with no identity keeps its normalised
/// name. Both spellings of one path exist or do not, so their keys take the same form.
///
/// No walk recurses or asks the OS about every level of a path (D-335). A path and its parent folder are
/// looked at directly; the parent folder is resolved once (folder(), levels()) and cached: the outs of a
/// 10000 entry list in one folder resolve that folder once. A path of 15000 missing folders costs a
/// bounded number of calls to the OS beyond its existing part, and memory linear in its length.
class PathIndex {
public:
    using Key = fs::path::string_type;

    /// normalFull(p), cached by spelling. A path that does not exist is the normal form of its folder
    /// plus its name. A path that exists is resolved whole (a link is followed).
    const fs::path& normal(const fs::path& p) {
        if (const auto it = normals_.find(p.native()); it != normals_.end()) return it->second;
        std::error_code ec;
        const fs::path parent = p.parent_path();
        fs::path n;
        if (fs::exists(p, ec) || !p.has_filename() || parent.empty() || parent == p) n = normalFull(p);
        else n = tidyNormal(folder(parent) / p.filename());
        return normals_.emplace(p.native(), std::move(n)).first->second;
    }

    /// fileIdentity(p), cached by spelling: the folders of many outs are opened once.
    const std::string& identity(const fs::path& p) {
        const auto [it, added] = identities_.try_emplace(p.native());
        if (added) it->second = fileIdentity(p);
        return it->second;
    }

    /// The identities of the levels of `n` (normalised) from its root down, as far as the OS is asked:
    /// the root first, then one per element of n.relative_path(). The walk stops after a missing level
    /// whose parent exists, since nothing exists below a missing name in a normalised path (it holds no
    /// ".."), or after a missing level deeper than the server and share prefix of a network path
    /// (\\?\UNC\server\share), whose top levels can answer "not found" while the share exists. The
    /// pointers stay valid as long as the index.
    std::vector<const std::string*> levels(const fs::path& n) {
        constexpr std::size_t kPrefixLevels = 3;
        std::vector<const std::string*> ids;
        fs::path at = n.root_path();
        ids.push_back(&identity(at));
        bool aboveExists = !ids.back()->empty() || !missing(at);
        for (const auto& e : n.relative_path()) {
            if (e.empty()) continue;
            at /= e;
            const std::string& id = identity(at);
            ids.push_back(&id);
            if (!id.empty()) {
                aboveExists = true;
                continue;
            }
            const bool exists = !missing(at);
            if (!exists && (aboveExists || ids.size() - 1 > kPrefixLevels)) break;
            aboveExists = exists;
        }
        return ids;
    }

    /// The key of a path that normal() returned, cached.
    const Key& key(const fs::path& n) {
        if (const auto it = keys_.find(n.native()); it != keys_.end()) return it->second;
        Key k;
        if (const std::string& id = identity(n); !id.empty()) {
            k.assign(id.begin(), id.end());
        } else if (const fs::path up = n.parent_path(); up == n || !n.has_filename()) {
            k = rootKey(n);
        } else {
            auto it = keys_.find(up.native());
            if (it == keys_.end()) it = keys_.emplace(up.native(), keyFromTop(up)).first;
            k = it->second;
            k += sep();
            k += foldElement(n.filename());
        }
        return keys_.emplace(n.native(), std::move(k)).first->second;
    }

private:
    static fs::path::value_type sep() { return static_cast<fs::path::value_type>(0x1f); }

    /// normalFull(d) for the folder of a path that does not exist, cached: the folder of 10000 new outs
    /// is resolved once. A loop walks up at most kUpLevels levels to a cached or existing ancestor,
    /// resolves it once, appends the names below it and normalises once; past that, weakly_canonical
    /// resolves the folder from the root down. So the OS is asked a bounded number of times about the
    /// missing levels, however deep the path (D-335).
    const fs::path& folder(const fs::path& d) {
        if (const auto it = normals_.find(d.native()); it != normals_.end()) return it->second;
        constexpr std::size_t kUpLevels = 8;
        std::vector<fs::path> names; // the names below the ancestor that ends the walk, d's own first
        fs::path at = d;
        std::optional<fs::path> base;
        std::error_code ec;
        while (names.size() < kUpLevels) {
            if (!names.empty())
                if (const auto it = normals_.find(at.native()); it != normals_.end()) {
                    base = it->second;
                    break;
                }
            fs::path up = at.parent_path();
            if (fs::exists(at, ec) || !at.has_filename() || up.empty() || up == at) {
                base = normalFull(at);
                if (!names.empty()) normals_.emplace(at.native(), *base);
                break;
            }
            names.push_back(at.filename());
            at = std::move(up);
        }
        fs::path n;
        if (base) {
            for (auto it = names.rbegin(); it != names.rend(); ++it) *base /= *it;
            n = tidyNormal(std::move(*base));
        } else {
            n = normalFull(d);
        }
        return normals_.emplace(d.native(), std::move(n)).first->second;
    }

    /// The key of a root (or of a path with no parent), which has no identity: its normalised name.
    static Key rootKey(const fs::path& n) {
        Key k;
        for (const auto& e : foldedElements(n)) {
            k += e;
            k += sep();
        }
        return k;
    }

    /// key(n) built from the root of `n` down: the key of each level is its identity, or the key of the
    /// level above plus its name. Below the levels the OS was asked about, the rest are names.
    Key keyFromTop(const fs::path& n) {
        const auto ids = levels(n);
        Key k = ids.front()->empty() ? rootKey(n.root_path()) : Key(ids.front()->begin(), ids.front()->end());
        std::size_t i = 0;
        for (const auto& e : n.relative_path()) {
            if (e.empty()) continue;
            if (++i < ids.size() && !ids[i]->empty()) {
                k.assign(ids[i]->begin(), ids[i]->end());
                continue;
            }
            k += sep();
            k += foldElement(e);
        }
        return k;
    }

    std::map<Key, fs::path> normals_;
    std::map<Key, std::string> identities_;
    std::map<Key, Key> keys_;
};

/// The reference library root (KICKLAB_LIBRARY_ROOT), if set and not blank.
std::optional<fs::path> libraryRoot() {
    const char* v = std::getenv("KICKLAB_LIBRARY_ROOT");
    if (!v) return std::nullopt;
    std::string s(v);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.pop_back();
    std::size_t first = 0;
    while (first < s.size() && std::isspace(static_cast<unsigned char>(s[first]))) ++first;
    s.erase(0, first);
    if (s.empty()) return std::nullopt;
    return fs::path(s);
}

/// <out>.part: the staging file of the atomic write (D-281), a path the run writes too (D-332).
fs::path stagingPath(const fs::path& out) {
    fs::path part = out;
    part += ".part";
    return part;
}

/// The checks of every path a run writes, before the first write (D-332): not inside the library root,
/// not an input (the preset of a single run, the presets and the list of a batch), not a path another
/// write of the same run names. Each written path is registered with a label for the messages.
class WriteChecks {
public:
    explicit WriteChecks(PathIndex& index) : index_(index) {
        if (const auto root = libraryRoot()) {
            const fs::path& n = index_.normal(*root);
            rootElements_ = foldedElements(n);
            rootId_ = index_.identity(n);
            hasRoot_ = true;
        }
    }

    /// Registers an input. A spelling over kMaxPathLength opens nothing, so it can be no written file:
    /// it is left out, and loading it fails with a message as before.
    void addInput(const fs::path& p, const std::string& what) {
        if (overPathLimit(p)) return;
        inputs_.try_emplace(index_.key(index_.normal(p)), what);
    }

    /// "" or why `p` (`what` in messages, written by `who` in a batch) may not be written.
    std::string addWrite(const fs::path& p, const std::string& what, const std::string& who = {}) {
        if (overPathLimit(p))
            // No excerpt of the path: a cut can split a surrogate pair, and converting half a pair to
            // UTF-8 throws (review round 3 of PR #49). The label and the length name the entry.
            return what + " has " + std::to_string(p.native().size()) + " characters, more than the " + std::to_string(kMaxPathLength) +
                   " of a path on this system";
        const fs::path& n = index_.normal(p);
        if (hasRoot_ && insideRoot(n))
            return what + " " + show(p) + " is inside KICKLAB_LIBRARY_ROOT (the reference library is read-only)";
        const auto& k = index_.key(n);
        if (const auto in = inputs_.find(k); in != inputs_.end()) return what + " " + show(p) + " is " + in->second;
        const auto [it, added] = writes_.try_emplace(k, who + what + " " + show(p));
        if (!added) return what + " " + show(p) + " is also written as " + it->second;
        return {};
    }

private:
    /// True when the path `n` (from normal()) is the root folder or lies under it: by name (the folded
    /// elements of the root, so a root that does not exist yet still counts) or by the identity of any
    /// existing ancestor (another spelling of the root).
    bool insideRoot(const fs::path& n) {
        const auto o = foldedElements(n);
        const auto& r = rootElements_;
        if (!r.empty() && o.size() >= r.size() && std::equal(r.begin(), r.end(), o.begin())) return true;
        if (rootId_.empty()) return false;
        return insideRootById(n);
    }

    /// The identity half of insideRoot: the path itself, then its parent folder, whose answer is cached
    /// and found from the root down, stopping at the first missing folder (D-335).
    bool insideRootById(const fs::path& n) {
        if (const auto it = insideById_.find(n.native()); it != insideById_.end()) return it->second;
        bool inside = index_.identity(n) == rootId_;
        if (const fs::path up = n.parent_path(); !inside && up != n && n.has_filename()) {
            auto it = insideById_.find(up.native());
            if (it == insideById_.end()) it = insideById_.emplace(up.native(), insideFromTop(up)).first;
            inside = it->second;
        }
        return insideById_.emplace(n.native(), inside).first->second;
    }

    /// True when the root of `n` or a level below it that the OS was asked about has the identity of the
    /// library root.
    bool insideFromTop(const fs::path& n) {
        const auto ids = index_.levels(n);
        return std::any_of(ids.begin(), ids.end(), [&](const std::string* id) { return *id == rootId_; });
    }

    PathIndex& index_;
    bool hasRoot_ = false;
    std::vector<PathIndex::Key> rootElements_; ///< the folded elements of the normalised root
    std::string rootId_;                       ///< its identity ("" when it does not exist)
    std::map<PathIndex::Key, bool> insideById_;    ///< normal form -> under the root by identity
    std::map<PathIndex::Key, std::string> inputs_; ///< key -> what the input is, for the message
    std::map<PathIndex::Key, std::string> writes_; ///< key -> the first write that names it
};

/// Writes the WAV to <out>.part and renames it over <out>. "" or the reason it failed; on failure
/// <out> is untouched and no .part is left.
std::string writeAtomically(const fs::path& out, const std::vector<float>& samples, int channels, int sr) {
    std::error_code ec;
    if (fs::is_directory(out, ec)) return show(out) + " is a directory";
    const fs::path part = stagingPath(out);
    if (fs::is_directory(part, ec)) return show(part) + " is a directory";
    if (!km::engine::writeWavFloat(part, samples, channels, sr)) {
        fs::remove(part, ec);
        return "cannot write " + show(part);
    }
    fs::rename(part, out, ec);
    if (ec) {
        std::error_code ignored;
        fs::remove(part, ignored);
        return "cannot replace " + show(out) + ": " + ec.message();
    }
    return {};
}

// ---------------------------------------------------------------------------------- one render

struct Job {
    fs::path preset;      ///< empty: --voice defaults (voiceMode) or the skeleton
    bool voiceMode = false;
    int note = 30;        // F#1
    int velocity = 127;
    double bpm = 150.0;
    int sr = 48000;
    km::dsp::RenderQuality quality = km::dsp::RenderQuality::Reference;
    double seconds = 2.0;
    bool secondsGiven = false;
    double ceilingDb = km::dsp::TruePeakLimiter::kDefaultCeilingDb;
    bool stereo = false;
    fs::path out;

    [[nodiscard]] int channels() const { return stereo ? 2 : 1; }
};

bool reference(const Job& j) { return j.voiceMode && j.quality == km::dsp::RenderQuality::Reference; }

/// The input checks that need no file: the sample count of an explicit or live length.
std::string lengthRefusal(const Job& j) {
    if (reference(j) && !j.secondsGiven) return {}; // the kick's own length, bounded by the voice
    const double n = std::floor(j.seconds * static_cast<double>(j.sr));
    if (n < 1.0) return "--seconds gives no sample at this rate";
    if (n > static_cast<double>(kMaxSamples)) return "--seconds times --sr is more than 2^27 samples";
    return {};
}

/// Left and right of the mono kick in `buf`, interleaved. The lookahead is that of the engine.
void widen(const Job& j, const km::engine::ParamValues& effective, std::vector<float>& buf) {
    km::dsp::TruePeakLimiter limiter;
    limiter.prepare(j.sr, 512);
    // The side rings on after the kick. A length nobody gave ends when it is below -100 dBFS (2 s are enough at 20 Hz).
    const std::size_t kick = buf.size();
    const bool ownLength = reference(j) && !j.secondsGiven;
    if (ownLength) buf.resize(kick + 2 * static_cast<std::size_t>(j.sr), 0.0f);
    buf = km::engine::widened(buf, effective, j.sr, limiter.verificationLatencySamples(),
                              static_cast<float>(std::pow(10.0, j.ceilingDb / 20.0)));
    if (!ownLength) return;
    std::size_t frames = buf.size() / 2;
    while (frames > kick && std::abs(buf[2 * frames - 1]) <= 1e-5f) --frames;
    buf.resize(2 * frames);
}

/// Renders one job into `buf`. Returns "" or the runtime reason (exit 1).
std::string renderJob(const Job& j, km::engine::ReferenceRenderer& renderer, std::vector<float>& buf, const std::string& warnPrefix) {
    buf.clear();
    if (!reference(j)) buf.assign(static_cast<std::size_t>(j.seconds * j.sr), 0.0f);
    if (!j.voiceMode) {
        km::engine::KickRenderer kick;
        kick.prepare(j.sr, 512);
        kick.noteOn(j.note);
        kick.process(buf.data(), buf.size());
        if (j.stereo) widen(j, {}, buf);
        return {};
    }
    km::engine::Preset preset;
    if (!j.preset.empty()) {
        const auto r = km::engine::loadPresetFile(j.preset, preset);
        for (const auto& w : r.warnings) std::fprintf(stderr, "render_cli: warning: %s%s\n", warnPrefix.c_str(), w.c_str());
        if (!r.ok) return "cannot load preset " + show(j.preset) + ": " + r.error;
    }
    km::engine::ParamValues effective;
    km::engine::applyMacros(preset.macros, preset.values, effective);
    if (reference(j)) {
        km::engine::RenderOptions options;
        options.applyPlaybackGain = true; // the delivered kick: velocity and master gain applied
        options.ceilingDb = j.ceilingDb;
        if (!renderer.render(effective, km::engine::RenderRequest{j.note, j.velocity, j.bpm, static_cast<double>(j.sr)}, buf, nullptr,
                             options))
            return "the reference renderer refused sample rate " + std::to_string(j.sr);
        // An explicit --seconds pads with zeros or truncates, as before.
        if (j.secondsGiven) buf.resize(static_cast<std::size_t>(j.seconds * j.sr), 0.0f);
        if (buf.size() > kMaxSamples) return "the kick is longer than 2^27 samples";
        if (j.stereo) widen(j, effective, buf);
        return {};
    }
    auto voice = std::make_unique<km::engine::KickVoice>();
    voice->prepare(j.sr, 512, j.quality);
    voice->setParams(effective);
    voice->setTempo(j.bpm);
    voice->noteOn(j.note, j.velocity);
    voice->process(buf.data(), buf.size());
    if (j.stereo) widen(j, effective, buf);
    return {};
}

bool writeText(const std::string& path, const std::string& text) {
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (f && f.write(text.data(), static_cast<std::streamsize>(text.size()))) return true;
    std::fprintf(stderr, "render_cli: cannot write %s\n", path.c_str());
    return false;
}

// --------------------------------------------------------------------------------------- batch

bool isOption(const std::string& k) {
    return k == "bpm" || k == "velocity" || k == "quality" || k == "sample_rate" || k == "ceiling_db" || k == "seconds" || k == "stereo";
}

/// Applies one optional key of a batch entry or of "defaults" to `j`; "" or the reason it is invalid.
std::string applyOption(Job& j, const std::string& key, const json::Value& v) {
    if (key == "quality") {
        const auto q = v.isString() ? parseQuality(v.asString()) : std::nullopt;
        if (!q) return "\"quality\" must be reference, live, livehq or eco";
        j.quality = *q;
        return {};
    }
    if (key == "stereo") {
        if (!v.isBool()) return "\"stereo\" must be true or false";
        j.stereo = v.asBool();
        return {};
    }
    if (!v.isNumber()) return "\"" + key + "\" must be a number";
    const double d = v.asNumber();
    if (key == "bpm") {
        if (!(d >= 20.0 && d <= 999.0)) return "\"bpm\" must be 20 to 999";
        j.bpm = d;
    } else if (key == "velocity") {
        if (!(d >= 1.0 && d <= 127.0) || d != std::floor(d)) return "\"velocity\" must be a whole number 1 to 127";
        j.velocity = static_cast<int>(d);
    } else if (key == "sample_rate") {
        if (!(d >= 44100.0 && d <= 384000.0) || d != std::floor(d)) return "\"sample_rate\" must be a whole number 44100 to 384000";
        j.sr = static_cast<int>(d);
    } else if (key == "ceiling_db") {
        if (!(d >= -12.0 && d <= 0.0)) return "\"ceiling_db\" must be -12 to 0";
        j.ceilingDb = d == 0.0 ? 0.0 : d;
    } else if (key == "seconds") {
        if (!(d > 0.0 && d <= 600.0)) return "\"seconds\" must be over 0 and at most 600";
        j.seconds = d;
        j.secondsGiven = true;
    }
    return {};
}

int runBatch(const fs::path& listPath) {
    auto invalid = [](const std::string& why) {
        std::fprintf(stderr, "render_cli: invalid batch list: %s\n", why.c_str());
        return kUsage;
    };
    std::error_code ec;
    if (!fs::is_regular_file(listPath, ec)) return invalid("cannot read " + show(listPath));
    if (fs::file_size(listPath, ec) > kMaxBatchBytes || ec) return invalid("the list is larger than 1 MiB");
    std::string text;
    {
        std::ifstream f(listPath, std::ios::binary);
        if (!f) return invalid("cannot read " + show(listPath));
        text.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    }
    if (text.size() > kMaxBatchBytes) return invalid("the list is larger than 1 MiB");
    if (text.size() >= 3 && text.compare(0, 3, "\xEF\xBB\xBF") == 0) return invalid("the list starts with a byte order mark");
    json::Value root;
    json::ParseOptions strict;
    strict.rejectDuplicateKeys = true; // a key given twice is a typo nobody sees; refuse it
    if (const auto r = json::parse(text, root, strict); !r.ok)
        return invalid("not JSON at byte " + std::to_string(r.offset) + ": " + r.error);
    if (!root.isObject()) return invalid("the list is not a JSON object");
    for (std::size_t i = 0; i < root.size(); ++i) {
        const auto& k = root.keyAt(i);
        if (k != "format" && k != "version" && k != "defaults" && k != "entries") return invalid("unknown key \"" + k + "\"");
    }
    const auto* format = root.get("format");
    if (!format || !format->isString() || format->asString() != kBatchFormat)
        return invalid(std::string("\"format\" must be \"") + kBatchFormat + "\"");
    const auto* version = root.get("version");
    if (!version || !version->isNumber() || version->asNumber() != 1.0) return invalid("\"version\" must be 1");
    const auto* entries = root.get("entries");
    if (!entries || !entries->isArray() || entries->size() == 0) return invalid("\"entries\" must be a non-empty array");
    if (entries->size() > kMaxBatchEntries) return invalid("more than 10000 entries");

    Job defaults;
    defaults.voiceMode = true;
    if (const auto* d = root.get("defaults")) {
        if (!d->isObject()) return invalid("\"defaults\" must be an object");
        for (std::size_t i = 0; i < d->size(); ++i) {
            const auto& k = d->keyAt(i);
            if (!isOption(k)) return invalid("defaults: unknown key \"" + k + "\"");
            if (auto e = applyOption(defaults, k, d->valueAt(i)); !e.empty()) return invalid("defaults: " + e);
        }
    }

    // Validate every entry before anything renders.
    const fs::path base = normalFull(listPath).parent_path();
    // The list is UTF-8: a path is built from UTF-8, not from the narrow (ANSI code page on Windows)
    // string, so a non-ASCII name lands where the list says. A NUL or other control character would cut
    // or bend the name the OS sees (past the duplicate checks), so it is refused, as is a name the
    // platform cannot convert (D-330).
    auto resolve = [&](const std::string& p) -> std::optional<fs::path> {
        if (p.empty()) return std::nullopt;
        for (const char c : p)
            if (static_cast<unsigned char>(c) < 0x20 || c == 0x7f) return std::nullopt;
        try {
            const fs::path path(std::u8string(p.begin(), p.end()));
            return path.is_absolute() ? path : base / path;
        } catch (const std::exception&) {
            return std::nullopt;
        }
    };
    std::vector<Job> jobs;
    jobs.reserve(entries->size());
    for (std::size_t i = 0; i < entries->size(); ++i) {
        const std::string at = "entries[" + std::to_string(i) + "]: ";
        const json::Value& e = entries->at(i);
        if (!e.isObject()) return invalid(at + "not an object");
        Job j = defaults;
        for (std::size_t k = 0; k < e.size(); ++k) {
            const auto& key = e.keyAt(k);
            const json::Value& v = e.valueAt(k);
            if (key == "preset") {
                const auto path = v.isString() ? resolve(v.asString()) : std::nullopt;
                if (!path) return invalid(at + "\"preset\" must be a non-empty path without control characters");
                j.preset = *path;
            } else if (key == "out") {
                const auto path = v.isString() ? resolve(v.asString()) : std::nullopt;
                if (!path) return invalid(at + "\"out\" must be a non-empty path without control characters");
                j.out = *path;
            } else if (key == "note") {
                std::optional<int> n;
                if (v.isString()) n = parseNote(v.asString());
                else if (v.isNumber() && v.asNumber() >= 0.0 && v.asNumber() <= 127.0 && v.asNumber() == std::floor(v.asNumber()))
                    n = static_cast<int>(v.asNumber());
                if (!n) return invalid(at + "\"note\" must be a MIDI note 0 to 127 or a name C-1 to G9");
                j.note = *n;
            } else if (isOption(key)) {
                if (auto err = applyOption(j, key, v); !err.empty()) return invalid(at + err);
            } else {
                return invalid(at + "unknown key \"" + key + "\"");
            }
        }
        if (!e.get("preset") || !e.get("note") || !e.get("out")) return invalid(at + "\"preset\", \"note\" and \"out\" are required");
        if (auto err = lengthRefusal(j); !err.empty()) return invalid(at + err);
        jobs.push_back(std::move(j));
    }
    // Every entry writes <out>.part, then <out> (D-332). Neither may be inside the library root, the
    // list, a listed preset, or a path another entry writes. Keys compare what the paths name (D-333);
    // maps keep a 10000 entry list linear.
    PathIndex index;
    WriteChecks checks(index);
    checks.addInput(listPath, "the batch list itself");
    for (const Job& j : jobs) checks.addInput(j.preset, "a preset of the list");
    for (std::size_t i = 0; i < jobs.size(); ++i) {
        const std::string who = "entries[" + std::to_string(i) + "]";
        const std::pair<fs::path, const char*> writes[] = {{jobs[i].out, "\"out\""}, {stagingPath(jobs[i].out), "the staging file"}};
        for (const auto& [path, what] : writes)
            if (auto err = checks.addWrite(path, what, who + " "); !err.empty()) return invalid(who + ": " + err);
    }

    // Render in order, with one renderer; a failed entry does not stop the others.
    km::engine::ReferenceRenderer renderer;
    std::vector<float> buf;
    std::size_t rendered = 0;
    for (std::size_t i = 0; i < jobs.size(); ++i) {
        const std::string at = "entries[" + std::to_string(i) + "]: ";
        std::string err = renderJob(jobs[i], renderer, buf, show(jobs[i].preset) + ": ");
        if (err.empty()) err = writeAtomically(jobs[i].out, buf, jobs[i].channels(), jobs[i].sr);
        if (err.empty()) ++rendered;
        else std::fprintf(stderr, "render_cli: %s%s\n", at.c_str(), err.c_str());
    }
    std::fflush(stderr);
    std::fprintf(stdout, "render_cli: batch rendered %zu of %zu\n", rendered, jobs.size());
    std::fflush(stdout);
    return rendered == jobs.size() ? kOk : kRuntime;
}

} // namespace

// Known limit (D-334): Windows builds `argv` in the system ANSI code page (not the console code page),
// with best-fit mapping, so a character outside that code page becomes '?' or a lookalike and a
// non-ASCII --out or --preset can silently name another, existing file. Batch lists are UTF-8 and do
// not have this limit. `wmain` or a UTF-8 active code page manifest would remove it.
static int runMain(int argc, char** argv) {
    Job job;
    std::string schemaPath, attrsPath, batchPath;
    bool outGiven = false;
    bool attrsSinceGiven = false;
    int attrsSince = km::engine::kParamSchemaVersion;
    int renderFlags = 0; // flags that only make sense for a single render (not with --batch)
    for (int i = 1; i < argc; ++i) {
        const std::string_view a = argv[i];
        if (a == "--dsp-version") {
            std::printf("%lld\n", static_cast<long long>(km::engine::kDspVersion));
            return 0;
        }
        const bool takesValue = a == "--out" || a == "--note" || a == "--seconds" || a == "--ceiling" || a == "--sr" || a == "--bpm" ||
                                a == "--velocity" || a == "--preset" || a == "--param-schema" || a == "--param-attrs" ||
                                a == "--attrs-since" || a == "--quality" || a == "--batch";
        if (!takesValue && a != "--voice" && a != "--stereo") return refuse("unknown argument '" + std::string(a) + "'");
        if (takesValue && i + 1 >= argc) return refuse(std::string(a) + " needs a value");
        const std::string_view v = takesValue ? std::string_view(argv[++i]) : std::string_view{};
        const std::string bad = std::string(a) + " '" + std::string(v) + "' is not valid";
        if (a == "--out") {
            if (v.empty()) return refuse("--out needs a path");
            job.out = fs::path(std::string(v));
            outGiven = true;
        } else if (a == "--note") {
            const auto n = parseNote(v);
            if (!n) return refuse(bad + " (0 to 127, or a letter A to G, optional #, s or b, octave -1 to 9)");
            job.note = *n;
            ++renderFlags;
        } else if (a == "--seconds") {
            const auto d = parseNumber(v);
            if (!d || !(*d > 0.0) || *d > 600.0) return refuse(bad + " (over 0 to 600)");
            job.seconds = *d;
            job.secondsGiven = true;
            ++renderFlags;
        } else if (a == "--ceiling") {
            const auto d = parseInRange(v, -12.0, 0.0);
            if (!d) return refuse(bad + " (-12 to 0 dBTP)");
            job.ceilingDb = *d == 0.0 ? 0.0 : *d;
            ++renderFlags;
        } else if (a == "--sr") {
            const auto n = parseInt(v, 44100, 384000);
            if (!n) return refuse(bad + " (a whole number 44100 to 384000)");
            job.sr = *n;
            ++renderFlags;
        } else if (a == "--bpm") {
            const auto d = parseInRange(v, 20.0, 999.0);
            if (!d) return refuse(bad + " (20 to 999)");
            job.bpm = *d;
            ++renderFlags;
        } else if (a == "--velocity") {
            const auto n = parseInt(v, 1, 127);
            if (!n) return refuse(bad + " (a whole number 1 to 127)");
            job.velocity = *n;
            ++renderFlags;
        } else if (a == "--preset") {
            if (v.empty()) return refuse("--preset needs a path");
            job.preset = fs::path(std::string(v));
            job.voiceMode = true;
            ++renderFlags;
        } else if (a == "--voice") {
            job.voiceMode = true;
            ++renderFlags;
        } else if (a == "--stereo") {
            job.stereo = true;
            ++renderFlags;
        } else if (a == "--param-schema") {
            schemaPath = std::string(v);
        } else if (a == "--param-attrs") {
            attrsPath = std::string(v);
        } else if (a == "--attrs-since") {
            const auto n = parseInt(v, 1, km::engine::kParamSchemaVersion);
            if (!n) return refuse(bad);
            attrsSince = *n;
            attrsSinceGiven = true;
        } else if (a == "--quality") {
            const auto q = parseQuality(v);
            if (!q) return refuse(bad + " (reference, live, livehq or eco)");
            job.quality = *q;
            ++renderFlags;
        } else if (a == "--batch") {
            if (v.empty()) return refuse("--batch needs a path");
            batchPath = std::string(v);
        }
    }

    if (!batchPath.empty()) {
        if (renderFlags > 0 || outGiven || !schemaPath.empty() || !attrsPath.empty() || attrsSinceGiven)
            return refuse("--batch takes no other argument: the list holds the renders");
        return runBatch(fs::path(batchPath));
    }

    // Every refusal before the first write of any kind (D-332).
    const bool render = outGiven;
    if (!render && schemaPath.empty() && attrsPath.empty()) return refuse("--out is required");
    if (render) {
        if (auto err = lengthRefusal(job); !err.empty()) return refuse(err);
    }
    {
        PathIndex index;
        WriteChecks checks(index);
        if (!job.preset.empty()) checks.addInput(job.preset, "the input preset");
        std::vector<std::pair<fs::path, std::string>> writes;
        if (!schemaPath.empty()) writes.emplace_back(fs::path(schemaPath), "--param-schema");
        if (!attrsPath.empty()) writes.emplace_back(fs::path(attrsPath), "--param-attrs");
        if (render) {
            writes.emplace_back(job.out, "--out");
            writes.emplace_back(stagingPath(job.out), "the staging file of --out");
        }
        for (const auto& [path, what] : writes)
            if (auto err = checks.addWrite(path, what); !err.empty()) {
                std::fprintf(stderr, "render_cli: %s\n", err.c_str());
                return kUsage;
            }
    }

    const auto& registry = km::engine::ParamRegistry::instance();
    if (!schemaPath.empty() && !writeText(schemaPath, km::engine::schemaSnapshotJson(registry))) return kRuntime;
    if (!attrsPath.empty() &&
        !writeText(attrsPath, km::engine::schemaAttributesJson(registry, static_cast<std::uint16_t>(attrsSince))))
        return kRuntime;
    if (!render) return kOk;

    km::engine::ReferenceRenderer renderer;
    std::vector<float> buf;
    std::string err = renderJob(job, renderer, buf, "");
    if (err.empty()) err = writeAtomically(job.out, buf, job.channels(), job.sr);
    if (!err.empty()) {
        std::fprintf(stderr, "render_cli: %s\n", err.c_str());
        return kRuntime;
    }
    return kOk;
}

// Every exit is 0, 1 or 2 with a message: an exception nothing else caught ends the run with exit 1
// instead of terminate (0xC0000409 on Windows, no message). The text names no path: what() of a
// filesystem error carries the paths, which may be private, and the conversion of a path is what threw
// in review round 3 of PR #49.
int main(int argc, char** argv) {
    try {
        return runMain(argc, argv);
    } catch (const std::bad_alloc&) {
        std::fprintf(stderr, "render_cli: stopped by an unexpected error (out of memory)\n");
    } catch (...) {
        std::fprintf(stderr, "render_cli: stopped by an unexpected error\n");
    }
    return kRuntime;
}
