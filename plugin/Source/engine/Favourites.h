#pragma once
// Favourite presets, kept in the user's settings and never in a preset or a plugin state (feature
// P5-PRE-001, D-482). The file is <directory>/favourites.json:
//   {"format": "kicksmachine.favourites", "version": 1, "ids": ["raw_01", "zaag_01"]}
// ids sorted, nothing else. Off the audio thread only; one thread at a time per object.
//
// Constructing touches no file; the first call of any other function reads it. A missing file is an empty
// set. A file that is broken, foreign, over 256 KiB or over 4096 ids gives an empty set, malformed ids in
// a good file are skipped; both set warning(). Ids of presets this build does not know are kept.

#include <filesystem>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace km::engine {

class Favourites {
public:
    static constexpr std::size_t kMaxIds = 4096;
    static constexpr std::size_t kMaxBytes = 256 * 1024;

    explicit Favourites(std::filesystem::path directory);

    [[nodiscard]] bool contains(std::string_view id);
    /// Sorted.
    [[nodiscard]] std::vector<std::string> ids();
    /// Reads the file again, changes one id and replaces the file (temporary file, then rename), so two
    /// instances do not lose each other's changes. False, with the set as it was, for a malformed id,
    /// a full set or a file that cannot be written.
    bool toggle(std::string_view id);
    /// Why the last read skipped something; empty when nothing was wrong. Holds no path.
    [[nodiscard]] const std::string& warning() const noexcept { return warning_; }

private:
    void ensureRead();
    void read();
    [[nodiscard]] bool write(const std::set<std::string, std::less<>>& ids) const;

    std::filesystem::path directory_;
    std::set<std::string, std::less<>> ids_;
    std::string warning_;
    bool wasRead_ = false;
};

} // namespace km::engine
