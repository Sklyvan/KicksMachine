<#
.SYNOPSIS
  Configure and build KicksMachine with CMake + Ninja (MSVC).
.EXAMPLE
  .\scripts\build.ps1 -Config Release
  .\scripts\build.ps1 -DspOnly          # DSP core, tests and render_cli only (no JUCE)
  .\scripts\build.ps1 -Bench            # also build the benchmark suite
#>
param(
    [ValidateSet('Debug', 'Release', 'RelWithDebInfo')][string]$Config = 'Release',
    [switch]$DspOnly,
    [switch]$Bench,
    [switch]$Python
)
. "$PSScriptRoot\_common.ps1"
Initialize-Venv

if (-not (Import-MsvcEnv)) {
    Write-Warning 'No MSVC toolchain found. Install Build Tools 2022 (see docs/FOR_JOAN.md item 1). C++ is verified in CI meanwhile.'
    exit 3
}

$pluginFlag = if ($DspOnly) { 'OFF' } else { 'ON' }
$benchFlag = if ($Bench) { 'ON' } else { 'OFF' }
$pyFlag = if ($Python) { 'ON' } else { 'OFF' }
Write-Step "Configuring ($Config, plugin=$pluginFlag, bench=$benchFlag, python=$pyFlag)"
Invoke-Native 'CMake configure' { & cmake -S $RepoRoot -B $BuildDir -G Ninja "-DCMAKE_BUILD_TYPE=$Config" "-DKM_BUILD_PLUGIN=$pluginFlag" "-DKM_BUILD_BENCH=$benchFlag" "-DKM_BUILD_PYTHON=$pyFlag" -DCMAKE_C_COMPILER=cl -DCMAKE_CXX_COMPILER=cl }
Write-Step 'Building'
Invoke-Native 'Build' { & cmake --build $BuildDir --parallel }
