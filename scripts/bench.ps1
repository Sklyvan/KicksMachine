<#
.SYNOPSIS
  Build and run the Google Benchmark suite; writes build\bench.json.
  Exits nonzero when the build fails or when km_bench does: km_bench has its own main() and exits 1
  when a gated benchmark (BM_KickVoiceWorstCase) is over budget. SkipWithError alone would not
  change the exit status, and with --benchmark_report_aggregates_only bench.json does not list the
  errored repetitions, so the exit status is the signal to check.
#>
. "$PSScriptRoot\_common.ps1"
& "$PSScriptRoot\build.ps1" -Config Release -DspOnly -Bench
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
$exe = Join-Path $BuildDir 'bench\km_bench.exe'
& $exe --benchmark_repetitions=5 --benchmark_report_aggregates_only=true --benchmark_out=(Join-Path $BuildDir 'bench.json') --benchmark_out_format=json
if ($LASTEXITCODE -ne 0) { Write-Host "km_bench failed (exit $LASTEXITCODE): a gated benchmark is over budget" }
exit $LASTEXITCODE
