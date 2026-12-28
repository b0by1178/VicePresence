# Sampler only; synthetic native delays, not actual game performance.
$ErrorActionPreference="Stop"
Set-Location $PSScriptRoot
$exe=Join-Path ([System.IO.Path]::GetTempPath()) ("vp8-bench-"+[guid]::NewGuid()+".exe")
New-Item -ItemType Directory -Force audit | Out-Null
try {
    & g++ -std=c++17 -O2 -Ithird_party -Isrc tests/bench_light.cpp -o $exe
    if ($LASTEXITCODE -ne 0) { throw "Error compilando benchmark." }
    & $exe | Set-Content -Encoding utf8 audit/bench_light.csv
    if ($LASTEXITCODE -ne 0) { throw "Error en benchmark." }
} finally { Remove-Item -Force -ErrorAction SilentlyContinue $exe }
