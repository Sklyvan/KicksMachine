#pragma once
// Scratch directory and environment helpers for tests that touch files or start child processes
// (P1-ENG-009, P1-HAR-001). Tests only.

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#if defined(_WIN32)
#include <process.h>
#else
#include <unistd.h>
#endif

namespace km::test {

/// A fresh directory under the temp folder, removed (with everything in it) on scope exit.
class ScratchDir {
public:
    explicit ScratchDir(const std::string& tag = "scratch") {
        static int counter = 0;
#if defined(_WIN32)
        const unsigned long pid = static_cast<unsigned long>(::_getpid());
#else
        const unsigned long pid = static_cast<unsigned long>(::getpid());
#endif
        dir_ = std::filesystem::temp_directory_path() / ("km_" + tag + "_" + std::to_string(pid) + "_" + std::to_string(counter++));
        std::error_code ec;
        std::filesystem::remove_all(dir_, ec);
        std::filesystem::create_directories(dir_);
    }
    ~ScratchDir() {
        std::error_code ec;
        std::filesystem::remove_all(dir_, ec);
    }
    ScratchDir(const ScratchDir&) = delete;
    ScratchDir& operator=(const ScratchDir&) = delete;
    [[nodiscard]] std::filesystem::path operator/(const std::string& name) const { return dir_ / name; }
    [[nodiscard]] const std::filesystem::path& path() const { return dir_; }

private:
    std::filesystem::path dir_;
};

/// Sets (or, with nullptr, removes) an environment variable for one scope and restores the previous
/// state. Child processes started in the scope inherit it.
class EnvGuard {
public:
    EnvGuard(const char* name, const char* value) : name_(name) {
        if (const char* old = std::getenv(name)) {
            had_ = true;
            old_ = old;
        }
        set(value);
    }
    ~EnvGuard() { set(had_ ? old_.c_str() : nullptr); }
    EnvGuard(const EnvGuard&) = delete;
    EnvGuard& operator=(const EnvGuard&) = delete;

private:
    void set(const char* v) const {
#if defined(_WIN32)
        _putenv_s(name_.c_str(), v ? v : "");
#else
        if (v) setenv(name_.c_str(), v, 1);
        else unsetenv(name_.c_str());
#endif
    }
    std::string name_, old_;
    bool had_ = false;
};

inline std::string readFileBytes(const std::filesystem::path& p) {
    std::ifstream f(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}

inline void writeFileBytes(const std::filesystem::path& p, const std::string& bytes) {
    std::ofstream f(p, std::ios::binary | std::ios::trunc);
    f.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

} // namespace km::test
