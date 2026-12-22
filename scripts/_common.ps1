# Shared helpers for the PowerShell scripts. Dot-source: . "$PSScriptRoot\_common.ps1"
$ErrorActionPreference = 'Stop'
$script:RepoRoot = Split-Path -Parent $PSScriptRoot
$script:VenvDir = Join-Path $RepoRoot 'tools\.venv'
$script:VenvPython = Join-Path $VenvDir 'Scripts\python.exe'
$script:BuildDir = Join-Path $RepoRoot 'build'

function Write-Step([string]$Message) { Write-Host "==> $Message" -ForegroundColor Cyan }

# Runs a native command and fails only on a non-zero exit code. Windows PowerShell 5.1 turns any
# stderr line of a native command into a terminating error under ErrorActionPreference 'Stop',
# even when the tool only printed a warning.
function Invoke-Native([string]$What, [scriptblock]$Command) {
    $saved = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try { & $Command 2>&1 | ForEach-Object { "$_" } | Out-Host } finally { $ErrorActionPreference = $saved }
    if ($LASTEXITCODE -ne 0) { throw "$What failed (exit $LASTEXITCODE)" }
}

# A crashing test, or one that cannot load a DLL, must end with an exit code and not a modal box
# (D-400). Sets the Windows error mode of this PowerShell process; ctest and the test binaries
# inherit it.
function Disable-ErrorDialogs {
    if ($env:OS -ne 'Windows_NT') { return }
    if (-not ('Km.ErrorMode' -as [type])) {
        Add-Type -Namespace Km -Name ErrorMode -MemberDefinition @'
[DllImport("kernel32.dll")] public static extern uint SetErrorMode(uint mode);
[DllImport("kernel32.dll")] public static extern uint GetErrorMode();
'@
    }
    # SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX
    [void][Km.ErrorMode]::SetErrorMode([Km.ErrorMode]::GetErrorMode() -bor 0x8003)
}

function Initialize-Venv {
    if (-not (Test-Path -LiteralPath $VenvPython)) {
        Write-Step 'Creating Python 3.12 venv in tools\.venv'
        & py -3.12 -m venv $VenvDir
        if ($LASTEXITCODE -ne 0) { throw 'py -3.12 not found. Install Python 3.12 (winget install Python.Python.3.12 --scope user).' }
    }
    $stamp = Join-Path $VenvDir '.requirements.stamp'
    $reqs = @('tools\requirements-build.txt', 'tools\requirements.txt') | ForEach-Object { Join-Path $RepoRoot $_ }
    $hash = ($reqs | ForEach-Object { (Get-FileHash -LiteralPath $_ -Algorithm SHA256).Hash }) -join ''
    if (-not (Test-Path -LiteralPath $stamp) -or (Get-Content -LiteralPath $stamp -Raw).Trim() -ne $hash) {
        Write-Step 'Installing pinned Python requirements'
        Invoke-Native 'pip upgrade' { & $VenvPython -m pip install --quiet --upgrade pip }
        foreach ($r in $reqs) { Invoke-Native "pip install -r $r" { & $VenvPython -m pip install --quiet -r $r } }
        Invoke-Native 'pip install -e tools' { & $VenvPython -m pip install --quiet -e (Join-Path $RepoRoot 'tools') }
        Set-Content -LiteralPath $stamp -Value $hash -Encoding ascii
    }
    $env:Path = (Join-Path $VenvDir 'Scripts') + ';' + $env:Path
}

# Returns $true when an MSVC toolchain is usable, importing its environment into this session.
function Import-MsvcEnv {
    if (Get-Command cl.exe -ErrorAction SilentlyContinue) { return $true }
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path -LiteralPath $vswhere)) { return $false }
    $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $vs) { return $false }
    $vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
    # vcvars prints harmless messages on stderr (for example when vswhere is not on PATH).
    $saved = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try { $envDump = & cmd.exe /c "`"$vcvars`" >nul 2>nul && set" } finally { $ErrorActionPreference = $saved }
    foreach ($line in $envDump) {
        if ($line -match '^([^=]+)=(.*)$') { Set-Item -Path "env:$($Matches[1])" -Value $Matches[2] }
    }
    return [bool](Get-Command cl.exe -ErrorAction SilentlyContinue)
}
