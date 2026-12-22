// D-400: the test binary turns the Windows error dialogs off by itself. Each case runs this binary
// again with CREATE_DEFAULT_ERROR_MODE, so the child inherits nothing from ctest, a hook or a script.
// The "[.child]" cases are the bodies those children run; no suite selects them.

#include <catch2/catch_test_macros.hpp>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstdlib>
#include <string>

namespace {

constexpr UINT kNoDialogs = SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX;

/// Runs one "[.child]" case of this binary in a fresh error mode and returns its exit code. A child
/// still alive after the timeout is taken to be blocked on a dialog: it is ended and fails the test.
DWORD runChildCase(const std::wstring& name) {
    std::wstring exe(32768, L'\0');
    exe.resize(GetModuleFileNameW(nullptr, exe.data(), static_cast<DWORD>(exe.size())));
    std::wstring cmd = L"\"" + exe + L"\" \"" + name + L"\"";
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    REQUIRE(CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE,
                           CREATE_NO_WINDOW | CREATE_DEFAULT_ERROR_MODE, nullptr, nullptr, &si, &pi));
    CloseHandle(pi.hThread);
    const DWORD waited = WaitForSingleObject(pi.hProcess, 60000);
    DWORD code = 0;
    if (waited != WAIT_OBJECT_0) TerminateProcess(pi.hProcess, 1);
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    REQUIRE(waited == WAIT_OBJECT_0);
    return code;
}

} // namespace

TEST_CASE("child: error mode and abort behaviour", "[.child]") {
    CHECK((GetErrorMode() & kNoDialogs) == kNoDialogs);
    // With an empty mask _set_abort_behavior changes nothing and returns the current flags.
    CHECK((_set_abort_behavior(0, 0) & (_WRITE_ABORT_MSG | _CALL_REPORTFAULT)) == 0u);
}

TEST_CASE("child: access violation", "[.child]") {
    RaiseException(EXCEPTION_ACCESS_VIOLATION, EXCEPTION_NONCONTINUABLE, 0, nullptr);
}

TEST_CASE("child: abort", "[.child]") {
    std::abort();
}

TEST_CASE("a test process has the Windows error dialogs off", "[d-400][fast]") {
    CHECK((GetErrorMode() & kNoDialogs) == kNoDialogs);
    CHECK(runChildCase(L"child: error mode and abort behaviour") == 0u);
}

TEST_CASE("a crashing or aborting test process exits with a failure code", "[d-400][fast]") {
    // The exact codes, so a child that ran no case (a misspelt name also exits nonzero) does not pass.
    CHECK(runChildCase(L"child: access violation") == static_cast<DWORD>(EXCEPTION_ACCESS_VIOLATION));
    CHECK(runChildCase(L"child: abort") == 3u); // abort() without the fault report
}
#endif
