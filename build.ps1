# VicePresence 0.10.8 "Personalization & Compatibility Update" by b0by1178
# Compilacion limpia (Release) de dist/VicePresence.asi para ViceHook 0.35.0 con Zig 0.15.2.
#   powershell -ExecutionPolicy Bypass -File build.ps1
# Cada ejecucion usa una cache de Zig nueva y vacia (se borra al terminar): no se reutilizan objetos
# ni binarios anteriores. La primera fase (libc++ y CRT de MinGW) tarda unos minutos.
param([switch]$AllowOtherZig)
$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot

if (-not (Get-Command zig -ErrorAction SilentlyContinue)) { throw "Instala Zig 0.15.2 y anadelo al PATH." }
$zigVersion = (& zig version).Trim()
if ($zigVersion -ne "0.15.2") {
    if (-not $AllowOtherZig) { throw "VicePresence 0.10.8 se compila con Zig 0.15.2 (detectado: $zigVersion). Usa -AllowOtherZig para continuar igualmente." }
    Write-Warning "Zig $zigVersion detectado: el binario no sera identico al publicado."
}
foreach ($f in @("src/plugin.cpp", "third_party/vise.h", "third_party/json.hpp")) {
    if (-not (Test-Path $f)) { throw "Falta $f" }
}

$dist = Join-Path $PSScriptRoot "dist"
New-Item -ItemType Directory -Force -Path $dist | Out-Null
foreach ($old in @("VicePresence.asi", "VicePresence.pdb", "VicePresence.lib", "plugin.lib")) {
    Remove-Item -Force -ErrorAction SilentlyContinue (Join-Path $dist $old)
}

# Opciones (las mismas con las que se genero el ASI publicado):
#   -O2  optimizacion estandar de clang (Release).
#   -s   sin informacion de depuracion ni ruta de PDB en el binario.
#   Sin -O3 ni LTO: compilan, pero no aportan una mejora medida y el plugin es una sola unidad de compilacion.
$flags = @("c++", "-target", "x86_64-windows-gnu", "-std=c++17", "-shared", "-O2", "-s", "-Wall", "-Wextra", "-Werror",
           "-Ithird_party", "-Isrc", "src/plugin.cpp", "-o", "dist/VicePresence.asi")
$cache = Join-Path ([System.IO.Path]::GetTempPath()) ("vicepresence-zig-" + [guid]::NewGuid().ToString("N"))
$env:ZIG_GLOBAL_CACHE_DIR = Join-Path $cache "global"
$env:ZIG_LOCAL_CACHE_DIR = Join-Path $cache "local"
try {
    Write-Host ("zig " + ($flags -join " "))
    & zig @flags
    if ($LASTEXITCODE -ne 0) { throw "Error compilando VicePresence." }
} finally {
    Remove-Item -Recurse -Force -ErrorAction SilentlyContinue $cache
    Remove-Item Env:ZIG_GLOBAL_CACHE_DIR, Env:ZIG_LOCAL_CACHE_DIR -ErrorAction SilentlyContinue
}
# Zig deja una biblioteca de importacion que el ASI no necesita.
foreach ($extra in @("VicePresence.pdb", "VicePresence.lib", "plugin.lib")) {
    Remove-Item -Force -ErrorAction SilentlyContinue (Join-Path $dist $extra)
}
$asi = Get-Item (Join-Path $dist "VicePresence.asi")
$hash = (Get-FileHash -Algorithm SHA256 $asi.FullName).Hash.ToLower()
Write-Host "Compilacion completada: dist/VicePresence.asi ($($asi.Length) bytes)"
Write-Host "SHA-256: $hash"
