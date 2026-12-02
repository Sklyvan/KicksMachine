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

$plugin = if ($DspOnly) { 'OFF' } else { 'ON' }
$bench = if ($Bench) { 'ON' } else { 'OFF' }
$py = if ($Python) { 'ON' } else { 'OFF' }
Write-Step "Configuring ($Config, plugin=$plugin, bench=$bench, python=$py)"
& cmake -S $RepoRoot -B $BuildDir -G Ninja "-DCMAKE_BUILD_TYPE=$Config" "-DKM_BUILD_PLUGIN=$plugin" "-DKM_BUILD_BENCH=$bench" "-DKM_BUILD_PYTHON=$py" -DCMAKE_C_COMPILER=cl -DCMAKE_CXX_COMPILER=cl
if ($LASTEXITCODE -ne 0) { throw 'CMake configure failed' }
Write-Step 'Building'
& cmake --build $BuildDir --parallel
if ($LASTEXITCODE -ne 0) { throw 'Build failed' }
