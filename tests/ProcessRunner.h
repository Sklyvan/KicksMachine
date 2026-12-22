#pragma once
// Runs a child process from the tests (P1-ENG-005): CreateProcessW on Windows, posix_spawnp elsewhere.
// The argument list is a vector, never a shell string, so a path with a space or a quote cannot be
// mis-parsed. The child's stdout and stderr go to a file the caller can read back, its exit code is
// returned. Tests only; nothing here is real-time.
//
// Windows: the test process turns off the "System Error" and crash dialogs (SetErrorMode), which the
// child inherits, so a missing runtime DLL or a crash fails the test instead of opening a modal box
// on the desktop of whoever runs the suite.

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <utility>
#include <string>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#endif

namespace km::test {

struct ProcessResult {
    int exitCode = -1;   ///< the child's exit code; -1 when it could not be started or was killed
    bool started = false;
    std::string output;  ///< stdout and stderr, interleaved as the child wrote them
};

/// A started child. wait() collects the exit code and the captured output.
class Process {
public:
    Process() = default;
    Process(const Process&) = delete;
    Process& operator=(const Process&) = delete;
    Process(Process&& o) noexcept { *this = std::move(o); }
    Process& operator=(Process&& o) noexcept {
        if (this != &o) {
            started_ = o.started_;
            log_ = std::move(o.log_);
#if defined(_WIN32)
            handle_ = o.handle_;
            o.handle_ = nullptr;
#else
            pid_ = o.pid_;
            o.pid_ = -1;
#endif
            o.started_ = false;
        }
        return *this;
    }

    /// Starts `exe` with `args` (argv[1..]). Never throws; check started().
    static Process spawn(const std::filesystem::path& exe, const std::vector<std::string>& args) {
        Process p;
        p.log_ = uniqueLogPath();
#if defined(_WIN32)
        // Dialogs off for this process and every child (inherited).
        SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
        std::wstring cmd = quoteArg(exe.wstring());
        for (const auto& a : args) cmd += L" " + quoteArg(widen(a));
        SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
        HANDLE log = CreateFileW(p.log_.wstring().c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
                                 CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (log == INVALID_HANDLE_VALUE) return p;
        HANDLE nul = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING,
                                 FILE_ATTRIBUTE_NORMAL, nullptr);
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdInput = nul;
        si.hStdOutput = log;
        si.hStdError = log;
        PROCESS_INFORMATION pi{};
        // bInheritHandles must be TRUE for the redirected handles; the other inheritable handles of the
        // test process are the same two, closed below, so concurrent spawns can leak a log handle into
        // another child but never keep a file open past the test.
        const BOOL ok = CreateProcessW(exe.wstring().c_str(), cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
                                       nullptr, nullptr, &si, &pi);
        CloseHandle(log);
        if (nul != INVALID_HANDLE_VALUE) CloseHandle(nul);
        if (!ok) return p;
        CloseHandle(pi.hThread);
        p.handle_ = pi.hProcess;
        p.started_ = true;
#else
        std::vector<std::string> store;
        store.push_back(exe.string());
        for (const auto& a : args) store.push_back(a);
        std::vector<char*> argv;
        for (auto& s : store) argv.push_back(s.data());
        argv.push_back(nullptr);
        posix_spawn_file_actions_t fa;
        posix_spawn_file_actions_init(&fa);
        posix_spawn_file_actions_addopen(&fa, 0, "/dev/null", O_RDONLY, 0);
        posix_spawn_file_actions_addopen(&fa, 1, p.log_.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
        posix_spawn_file_actions_adddup2(&fa, 1, 2);
        pid_t pid = -1;
        const int rc = posix_spawnp(&pid, exe.c_str(), &fa, nullptr, argv.data(), environ);
        posix_spawn_file_actions_destroy(&fa);
        if (rc != 0) return p;
        p.pid_ = pid;
        p.started_ = true;
#endif
        return p;
    }

    [[nodiscard]] bool started() const noexcept { return started_; }

    /// Waits for the child; returns its exit code and output. Idempotent after the first call only in
    /// that a second call reports "not started".
    ProcessResult wait() {
        ProcessResult r;
        if (started_) {
#if defined(_WIN32)
            WaitForSingleObject(handle_, INFINITE);
            DWORD code = 0;
            r.exitCode = GetExitCodeProcess(handle_, &code) ? static_cast<int>(code) : -1;
            CloseHandle(handle_);
            handle_ = nullptr;
#else
            int status = 0;
            if (waitpid(pid_, &status, 0) == pid_) r.exitCode = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
            pid_ = -1;
#endif
            r.started = true;
            started_ = false;
        }
        std::ifstream in(log_, std::ios::binary);
        if (in) r.output.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
        std::error_code ec;
        std::filesystem::remove(log_, ec);
        return r;
    }

    ~Process() {
        if (started_) (void)wait();
    }

private:
    static std::filesystem::path uniqueLogPath() {
        static int counter = 0;
#if defined(_WIN32)
        const unsigned long pid = GetCurrentProcessId();
#else
        const unsigned long pid = static_cast<unsigned long>(getpid());
#endif
        return std::filesystem::temp_directory_path() /
               ("km_proc_" + std::to_string(pid) + "_" + std::to_string(counter++) + ".log");
    }

#if defined(_WIN32)
    static std::wstring widen(const std::string& s) {
        if (s.empty()) return {};
        const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
        std::wstring w(static_cast<std::size_t>(n), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
        return w;
    }
    /// CommandLineToArgvW quoting: backslashes before a quote are doubled, the quote is escaped.
    static std::wstring quoteArg(const std::wstring& a) {
        if (!a.empty() && a.find_first_of(L" \t\n\v\"") == std::wstring::npos) return a;
        std::wstring out = L"\"";
        std::size_t backslashes = 0;
        for (const wchar_t c : a) {
            if (c == L'\\') {
                ++backslashes;
            } else if (c == L'"') {
                out.append(backslashes * 2 + 1, L'\\');
                out.push_back(L'"');
                backslashes = 0;
            } else {
                out.append(backslashes, L'\\');
                out.push_back(c);
                backslashes = 0;
            }
        }
        out.append(backslashes * 2, L'\\');
        out.push_back(L'"');
        return out;
    }
    void* handle_ = nullptr;
#else
    pid_t pid_ = -1;
#endif
    bool started_ = false;
    std::filesystem::path log_;
};

/// Runs `exe` to completion.
inline ProcessResult runProcess(const std::filesystem::path& exe, const std::vector<std::string>& args) {
    Process p = Process::spawn(exe, args);
    return p.wait();
}

} // namespace km::test
