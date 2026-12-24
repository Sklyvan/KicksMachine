<#
.SYNOPSIS
  Run the test suites. Default: fast suite (< 90 s): ctest -L fast, pytest, privacy scan.
.EXAMPLE
  .\scripts\test.ps1
  .\scripts\test.ps1 -Full
#>
param([switch]$Full, [switch]$SkipCpp)
. "$PSScriptRoot\_common.ps1"
Disable-ErrorDialogs
Initialize-Venv
# This script collects failures by exit code; stderr output from the tools must not abort it.
$ErrorActionPreference = 'Continue'
$failed = @()

Write-Step 'Privacy scan'
& $VenvPython (Join-Path $RepoRoot 'scripts\privacy_scan.py') --all
if ($LASTEXITCODE -ne 0) { $failed += 'privacy' }

Write-Step 'Feature list schema'
& $VenvPython (Join-Path $RepoRoot 'scripts\check_feature_list.py')
if ($LASTEXITCODE -ne 0) { $failed += 'feature_list' }

& git -C $RepoRoot rev-parse --verify --quiet origin/main *> $null
if ($LASTEXITCODE -eq 0) {
    Write-Step 'PROGRESS.md updated in flip commits'
    & $VenvPython (Join-Path $RepoRoot 'scripts\check_progress_updated.py') --repo $RepoRoot 'origin/main..HEAD'
    if ($LASTEXITCODE -ne 0) { $failed += 'progress' }

    # P1-ENG-011: a changed golden value needs a higher KM_DSP_VERSION (docs/DSP_VERSION.md).
    Write-Step 'DSP version bumped with every golden change'
    & $VenvPython (Join-Path $RepoRoot 'scripts\check_dsp_version.py') --repo $RepoRoot --base origin/main
    if ($LASTEXITCODE -ne 0) { $failed += 'dsp_version' }
}

Write-Step 'Plugin glue'
& $VenvPython (Join-Path $RepoRoot 'scripts\check_audio_callgraph.py')
if ($LASTEXITCODE -ne 0) { $failed += 'audio_callgraph' }
& $VenvPython (Join-Path $RepoRoot 'scripts\check_plugin_glue.py')
if ($LASTEXITCODE -ne 0) { $failed += 'plugin_glue' }

Write-Step 'No network in plugin sources'
& $VenvPython (Join-Path $RepoRoot 'scripts\check_no_network.py') --sources
if ($LASTEXITCODE -ne 0) { $failed += 'no_network' }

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
