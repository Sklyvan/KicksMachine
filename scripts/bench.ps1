<#
.SYNOPSIS
  Build and run the Google Benchmark suite; writes build\bench.json.
#>
. "$PSScriptRoot\_common.ps1"
& "$PSScriptRoot\build.ps1" -Config Release -DspOnly -Bench
$exe = Join-Path $BuildDir 'bench\km_bench.exe'
& $exe --benchmark_repetitions=5 --benchmark_report_aggregates_only=true --benchmark_out=(Join-Path $BuildDir 'bench.json') --benchmark_out_format=json
exit $LASTEXITCODE
