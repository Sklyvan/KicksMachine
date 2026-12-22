<#
.SYNOPSIS
  Copy the built KicksMachine.vst3 into the system VST3 folder. Run as administrator.
.DESCRIPTION
  After installing, open Ableton Live: Preferences, Plug-Ins, enable "Use VST3 Plug-in System Folders"
  and click "Rescan". Live only sees new builds after a rescan.
  Windows blocks local scripts by default; run it with a one-off bypass from an elevated PowerShell:
    powershell -ExecutionPolicy Bypass -File .\scripts\install_vst3.ps1
    powershell -ExecutionPolicy Bypass -File .\scripts\install_vst3.ps1 -Source "$HOME\Downloads\KicksMachine-vst3-windows.zip"
.PARAMETER Source
  Path to the .vst3 bundle, or to a .zip containing it (the CI artifact or the release zip).
  Defaults to the local Release build output.
#>
param([string]$Source)
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot

# KM_INSTALL_ASSUME_NOT_ADMIN=1 is for tests on elevated CI runners: it can only take rights away.
$isAdmin = $false
if ($env:KM_INSTALL_ASSUME_NOT_ADMIN -ne '1') {
    $principal = New-Object Security.Principal.WindowsPrincipal([Security.Principal.WindowsIdentity]::GetCurrent())
    $isAdmin = $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
}
if (-not $isAdmin) {
    # An elevated shell starts in another folder, so print absolute, single-quoted paths.
    # PowerShell also ends a single-quoted string at typographic apostrophes (U+2018 to U+201B).
    $escape = { param($text) [System.Management.Automation.Language.CodeGeneration]::EscapeSingleQuotedStringContent($text) }
    $command = "powershell -ExecutionPolicy Bypass -File '$(& $escape $PSCommandPath)'"
    if ($Source) {
        $full = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Source)
        $command += " -Source '$(& $escape $full)'"
    }
    Write-Host 'Nothing was copied: installing into the system VST3 folder needs administrator rights.'
    Write-Host 'Open PowerShell with "Run as administrator" and run:'
    Write-Host ''
    Write-Host "  $command"
    exit 1
}

if (-not $Source) {
    $Source = Get-ChildItem -LiteralPath (Join-Path $repo 'build') -Recurse -Directory -Filter 'KicksMachine.vst3' -ErrorAction SilentlyContinue |
        Where-Object { $_.FullName -match 'VST3' } | Select-Object -First 1 -ExpandProperty FullName
}
if (-not $Source -or -not (Test-Path -LiteralPath $Source)) {
    Write-Error 'KicksMachine.vst3 not found. Build first (.\scripts\build.ps1), or download the CI artifact / release zip and pass it with -Source.'
    exit 1
}

if ((Get-Item -LiteralPath $Source).Extension -eq '.zip') {
    $tmp = Join-Path ([IO.Path]::GetTempPath()) ("km_vst3_" + [Guid]::NewGuid().ToString('N'))
    Expand-Archive -LiteralPath $Source -DestinationPath $tmp
    $bundle = Get-ChildItem -LiteralPath $tmp -Recurse -Directory -Filter 'KicksMachine.vst3' | Select-Object -First 1
    if ($bundle) {
        $Source = $bundle.FullName
    } elseif (Test-Path -LiteralPath (Join-Path $tmp 'Contents')) {
        $Source = $tmp # CI artifacts store the bundle's contents at the zip root
    } else {
        Write-Error 'The zip does not contain a KicksMachine.vst3 bundle.'
        exit 1
    }
}

$destRoot = Join-Path $env:CommonProgramFiles 'VST3'
$dest = Join-Path $destRoot 'KicksMachine.vst3'
New-Item -ItemType Directory -Force -Path $destRoot | Out-Null
if (Test-Path -LiteralPath $dest) { Remove-Item -LiteralPath $dest -Recurse -Force }
Copy-Item -LiteralPath $Source -Destination $dest -Recurse
Write-Host "Installed to $dest"
Write-Host 'Now rescan plug-ins in Ableton Live (Preferences, Plug-Ins, Rescan).'
