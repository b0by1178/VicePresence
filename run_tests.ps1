# VicePresence 0.10.8: requires g++ and Python 3 in the local environment; Linux/WSL recommended.
param([string]$Dll="", [switch]$Sanitizers)
$ErrorActionPreference="Stop"
Set-Location $PSScriptRoot
$py = Get-Command python3 -ErrorAction SilentlyContinue
if (-not $py) { $py=Get-Command python }
$argsList=@("tools/audit/run_tests.py")
if ($Dll) { $argsList+=@("--dll",$Dll) }
if ($Sanitizers) { $argsList+="--sanitizers" }
& $py.Source @argsList
if ($LASTEXITCODE -ne 0) { throw "Pruebas fallidas. Consulta audit/rerun." }
