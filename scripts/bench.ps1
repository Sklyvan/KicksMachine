<#
.SYNOPSIS
  Build and run the Google Benchmark suite; writes build\bench.json.
  Exits nonzero when the build fails or when km_bench does: km_bench has its own main() and exits 1
  when a gated benchmark (BM_KickVoiceWorstCase) is over budget. SkipWithError alone would not
  change the exit status, and with --benchmark_report_aggregates_only bench.json does not list the
  errored repetitions, so the exit status is the signal to check.
.EXAMPLE
  .\scripts\bench.ps1
  .\scripts\bench.ps1 -HostSimulator   # only the host simulator (P4-PRF-001), and its table
#>
param([switch]$HostSimulator)
. "$PSScriptRoot\_common.ps1"
& "$PSScriptRoot\build.ps1" -Config Release -DspOnly -Bench
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
$exe = Join-Path $BuildDir 'bench\km_bench.exe'
if ($HostSimulator) {
    $json = Join-Path $BuildDir 'bench.json'
    Write-Step 'Playing every bundled preset for a few minutes. Please leave the machine alone meanwhile.'
    $ErrorActionPreference = 'Continue' # its header goes to stderr, see Invoke-Native
    & $exe '--benchmark_filter=^BM_HostSim/' --benchmark_repetitions=5 --benchmark_report_aggregates_only=true "--benchmark_out=$json" --benchmark_out_format=json | Out-Null
    if ($LASTEXITCODE -ne 0) { Write-Host "km_bench failed (exit $LASTEXITCODE)"; exit $LASTEXITCODE }
    & $VenvPython (Join-Path $RepoRoot 'bench\host_report.py') $json
    exit $LASTEXITCODE
}
& $exe --benchmark_repetitions=5 --benchmark_report_aggregates_only=true --benchmark_out=(Join-Path $BuildDir 'bench.json') --benchmark_out_format=json
if ($LASTEXITCODE -ne 0) { Write-Host "km_bench failed (exit $LASTEXITCODE): a gated benchmark is over budget" }
exit $LASTEXITCODE
