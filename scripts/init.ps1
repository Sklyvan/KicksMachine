<#
.SYNOPSIS
  Session bootstrap: venv, configure, build (if MSVC exists), fast test suite. Target < 90 s warm.
#>
. "$PSScriptRoot\_common.ps1"
$sw = [Diagnostics.Stopwatch]::StartNew()
Set-Location -LiteralPath $RepoRoot
Initialize-Venv

if (Import-MsvcEnv) {
    & "$PSScriptRoot\build.ps1" -Config Release -DspOnly
    & "$PSScriptRoot\test.ps1"
} else {
    Write-Warning 'No MSVC: skipping the local C++ build (CI covers it). Running Python and privacy checks.'
    & "$PSScriptRoot\test.ps1" -SkipCpp
}
$code = $LASTEXITCODE
Write-Step ("init finished in {0:N1} s" -f $sw.Elapsed.TotalSeconds)
exit $code
