// D-400: on Windows a crash, an abort() or a CRT assert in a test process must end it with an exit
// code, never a modal box on the desktop of whoever runs the suite. Linked into the test binaries
// only; a static initialiser, so Catch2's own main (command line, exit codes) is unchanged.
// A missing DLL is reported before any of this runs: the parent's error mode covers that
// (.claude/hooks/policy.py, scripts/_common.ps1).

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstdlib>
#if defined(_MSC_VER) && defined(_DEBUG)
#include <crtdbg.h>
#endif

namespace {

const bool kErrorDialogsOff = [] {
    SetErrorMode(GetErrorMode() | SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    _set_error_mode(_OUT_TO_STDERR); // assert()
#if defined(_MSC_VER) && defined(_DEBUG)
    for (const int report : {_CRT_WARN, _CRT_ERROR, _CRT_ASSERT}) {
        _CrtSetReportMode(report, _CRTDBG_MODE_FILE);
        _CrtSetReportFile(report, _CRTDBG_FILE_STDERR);
    }
#endif
    return true;
}();

} // namespace
#endif
