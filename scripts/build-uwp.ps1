# Configures and builds the uwp/ project: desktop x64 (smoke/tests) and WindowsStore x64 (the app).
# One compile job at a time: the generated game sources need a lot of memory per compile.
param([switch]$Desktop, [switch]$Store)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$env:CMAKE_BUILD_PARALLEL_LEVEL = '1'
if ($Desktop -or -not $Store) {
  cmake -S "$root\uwp" -B "$root\build-desktop" -G "Visual Studio 17 2022" -A x64 -DDAYTONA_GEN_FAST_COMPILE=ON
  cmake --build "$root\build-desktop" --config Release --parallel 1
}
if ($Store -or -not $Desktop) {
  cmake -S "$root\uwp" -B "$root\build-uwp" -G "Visual Studio 17 2022" -A x64 -DCMAKE_SYSTEM_NAME=WindowsStore -DCMAKE_SYSTEM_VERSION=10.0.22621.0
  cmake --build "$root\build-uwp" --config Release --parallel 1
}
