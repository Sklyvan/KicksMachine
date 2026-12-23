#include "engine/Favourites.h"

#include "engine/Json.h"
#include "engine/PresetCatalog.h"

#include <fstream>
#include <mutex>
#include <random>
#include <system_error>
#include <utility>

namespace km::engine {

namespace {

namespace fs = std::filesystem;

constexpr const char* kFileName = "favourites.json";
constexpr const char* kFormat = "kicksmachine.favourites";
constexpr const char* kUnreadable = "the favourites file cannot be read";

/// One read, change and replace at a time in this process.
std::mutex& fileMutex() {
    static std::mutex mutex;
    return mutex;
}

/// A name nobody can have prepared as a link that leads out of the directory.
fs::path temporaryFile(const fs::path& directory) {
    std::random_device random;
    return directory / ("favourites-" + std::to_string(random()) + "-" + std::to_string(random()) + ".tmp");
}

} // namespace

Favourites::Favourites(fs::path directory) : directory_(std::move(directory)) {}

bool Favourites::contains(std::string_view id) {
    ensureRead();
    return ids_.contains(id);
}

std::vector<std::string> Favourites::ids() {
    ensureRead();
    return {ids_.begin(), ids_.end()};
}

bool Favourites::toggle(std::string_view id) {
    ensureRead();
    if (!isPresetId(id)) return false;
    const std::lock_guard<std::mutex> lock(fileMutex());
    const auto before = ids_;
    read();
    auto changed = ids_;
    if (const auto it = changed.find(id); it != changed.end()) changed.erase(it);
    else changed.emplace(id);
    // A file that is there but cannot be read may hold favourites: not replaced.
    const bool done = warning_ != kUnreadable && changed.size() <= kMaxIds && write(changed);
    ids_ = done ? std::move(changed) : before;
    return done;
}

void Favourites::ensureRead() {
    if (!wasRead_) read();
}

void Favourites::read() {
    wasRead_ = true;
    ids_.clear();
    warning_.clear();
    const fs::path file = directory_ / kFileName;
    std::error_code error;
    const fs::file_status status = fs::status(file, error);
    if (status.type() == fs::file_type::not_found) return;
    // Anything else than a file (a pipe, a device) could block the read.
    std::ifstream in;
    if (fs::is_regular_file(status)) in.open(file, std::ios::binary);
    if (!in.is_open()) {
        warning_ = kUnreadable;
        return;
    }
    std::string text(kMaxBytes + 1, '\0');
    in.read(text.data(), static_cast<std::streamsize>(text.size()));
    if (in.bad()) {
        warning_ = kUnreadable;
        return;
    }
    text.resize(static_cast<std::size_t>(in.gcount()));
    if (text.size() > kMaxBytes) {
        warning_ = "the favourites file is too large; ignored";
        return;
    }
    json::Value root;
    if (!json::parse(text, root).ok || !root.isObject()) {
        warning_ = "the favourites file is broken; ignored";
        return;
    }
    const json::Value* format = root.get("format");
    const json::Value* version = root.get("version");
    const json::Value* list = root.get("ids");
    if (format == nullptr || !format->isString() || format->asString() != kFormat || version == nullptr ||
        !version->isNumber() || version->asNumber() != 1.0 || list == nullptr || !list->isArray()) {
        warning_ = "the favourites file has an unknown format; ignored";
        return;
    }
    if (list->size() > kMaxIds) {
        warning_ = "the favourites file holds too many ids; ignored";
        return;
    }
    for (std::size_t i = 0; i < list->size(); ++i) {
        const json::Value& id = list->at(i);
        if (id.isString() && isPresetId(id.asString())) ids_.insert(id.asString());
        else warning_ = "the favourites file holds malformed ids; skipped";
    }
}

bool Favourites::write(const std::set<std::string, std::less<>>& ids) const {
    if (directory_.empty()) return false; // would be the current directory
    json::Value list = json::Value::array();
    for (const std::string& id : ids) list.push(id);
    json::Value root = json::Value::object();
    root.set("format", kFormat);
    root.set("version", 1);
    root.set("ids", std::move(list));
    const std::string text = json::write(root);
    if (text.size() > kMaxBytes) return false; // could not be read back

    std::error_code error;
    fs::create_directories(directory_, error); // a failure shows below
    const fs::path temporary = temporaryFile(directory_);
    std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) return false;
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    out.close();
    if (!out.fail()) {
        fs::rename(temporary, directory_ / kFileName, error);
        if (!error) return true;
    }
    fs::remove(temporary, error);
    return false;
}

} // namespace km::engine
