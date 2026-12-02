# Shared helpers for the PowerShell scripts. Dot-source: . "$PSScriptRoot\_common.ps1"
$ErrorActionPreference = 'Stop'
$script:RepoRoot = Split-Path -Parent $PSScriptRoot
$script:VenvDir = Join-Path $RepoRoot 'tools\.venv'
$script:VenvPython = Join-Path $VenvDir 'Scripts\python.exe'
$script:BuildDir = Join-Path $RepoRoot 'build'

function Write-Step([string]$Message) { Write-Host "==> $Message" -ForegroundColor Cyan }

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
        & $VenvPython -m pip install --quiet --upgrade pip
        foreach ($r in $reqs) { & $VenvPython -m pip install --quiet -r $r; if ($LASTEXITCODE -ne 0) { throw "pip install -r $r failed" } }
        & $VenvPython -m pip install --quiet -e (Join-Path $RepoRoot 'tools')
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
    $envDump = & cmd.exe /c "`"$vcvars`" >nul && set"
    foreach ($line in $envDump) {
        if ($line -match '^([^=]+)=(.*)$') { Set-Item -Path "env:$($Matches[1])" -Value $Matches[2] }
    }
    return [bool](Get-Command cl.exe -ErrorAction SilentlyContinue)
}
