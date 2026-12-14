# Recompiles Daytona (MAME set "daytona", Revision A) from the user's own ROM using the pinned upstream project.
# Copies (never moves) daytona.zip; uses the already-installed MSVC toolchain (no installs).
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$up   = Join-Path $root 'external\daytona-recomp'
$zip  = Join-Path $root 'daytona.zip'
if (-not (Test-Path $zip)) { throw "daytona.zip not found at $zip" }
New-Item -ItemType Directory -Force (Join-Path $up 'roms') | Out-Null
Copy-Item $zip (Join-Path $up 'roms\daytona.zip') -Force
$env:M2_COMPILER = 'msvc'
$env:CMAKE_BUILD_PARALLEL_LEVEL = '1'   # the generated game sources are huge; more jobs ran this 15 GB PC out of memory
Push-Location $up
try {
  & python scripts/setup.py
  if ($LASTEXITCODE -ne 0) { throw "upstream setup.py failed ($LASTEXITCODE)" }
} finally { Pop-Location }
Write-Host "Generated sources / builds under: $up\build-daytona"
Get-ChildItem (Join-Path $up 'build-daytona') -Directory | Select-Object -Expand Name
