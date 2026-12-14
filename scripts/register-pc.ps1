# Registers the built app on this PC (Developer Mode) from a loose layout unpacked from the build's .msix,
# so it can be launched and tested without signing. Re-run after each build.
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$msix = Get-ChildItem "$root\build-uwp\AppPackages\DaytonaUSA" -Recurse -Filter *.msix | Select-Object -First 1
if (-not $msix) { throw "No .msix found: run scripts\build-uwp.ps1 -Store first." }
$makeappx = Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\bin\10.0.22621.0\x64\makeappx.exe" | Select-Object -First 1
$layout = "$root\build-uwp\layout"
# Removing the registration also removes the app's LocalState (saves, settings): a fresh install each time.
Get-AppxPackage DaytonaUSA.Personal | Remove-AppxPackage
if (Test-Path $layout) { Remove-Item -Recurse -Force $layout }
& $makeappx.FullName unpack /p $msix.FullName /d $layout /o | Out-Null
Add-AppxPackage -Register "$layout\AppxManifest.xml"
Get-AppxPackage DaytonaUSA.Personal | Select-Object PackageFamilyName, InstallLocation | Format-List
