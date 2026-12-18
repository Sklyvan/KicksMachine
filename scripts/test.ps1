<#
.SYNOPSIS
  Run the test suites. Default: fast suite (< 90 s): ctest -L fast, pytest, privacy scan.
.EXAMPLE
  .\scripts\test.ps1
  .\scripts\test.ps1 -Full
#>
param([switch]$Full, [switch]$SkipCpp)
. "$PSScriptRoot\_common.ps1"
Initialize-Venv
# This script collects failures by exit code; stderr output from the tools must not abort it.
$ErrorActionPreference = 'Continue'
$failed = @()

Write-Step 'Privacy scan'
& $VenvPython (Join-Path $RepoRoot 'scripts\privacy_scan.py') --all
if ($LASTEXITCODE -ne 0) { $failed += 'privacy' }

Write-Step 'pytest'
& $VenvPython -m pytest -q (Join-Path $RepoRoot 'tools\kicklab\tests') (Join-Path $RepoRoot 'tests\scripts')
if ($LASTEXITCODE -ne 0) { $failed += 'pytest' }

$ctestExe = Join-Path $BuildDir 'CTestTestfile.cmake'
if (-not $SkipCpp -and (Test-Path -LiteralPath $ctestExe)) {
    Write-Step 'ctest'
    $label = if ($Full) { @() } else { @('-L', 'fast') }
    $jobs = [Environment]::ProcessorCount
    & ctest --test-dir $BuildDir --output-on-failure --timeout 300 -j $jobs @label
    if ($LASTEXITCODE -ne 0) { $failed += 'ctest' }
} elseif (-not $SkipCpp) {
    Write-Warning 'No C++ build found; C++ tests run in CI. Build with .\scripts\build.ps1 once MSVC is installed.'
}

if ($failed.Count -gt 0) { Write-Error "FAILED: $($failed -join ', ')"; exit 1 }
Write-Step 'All selected tests passed'
