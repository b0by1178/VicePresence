param([string]$Dll="",[switch]$Sanitizers)
$ErrorActionPreference="Stop"
Set-Location $PSScriptRoot
& ./build.ps1
& ./run_tests.ps1 -Dll $Dll -Sanitizers:$Sanitizers
