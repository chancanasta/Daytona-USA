# Makes the files to install on a Series S in Developer Mode, in build-uwp\xbox\:
#   DaytonaUSA.msix (signed), DaytonaUSA.cer (the certificate to upload with it), Microsoft.VCLibs.x64.14.00.appx (dependency).
# The signing certificate is a self-signed one for this app only, kept in your user certificate store (CurrentUser\My).
# It is not added to any trust store on this PC. Run scripts\build-uwp.ps1 -Store first.
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$out = "$root\build-uwp\xbox"
$msix = Get-ChildItem "$root\build-uwp\AppPackages\DaytonaUSA" -Recurse -Filter *.msix | Select-Object -First 1
if (-not $msix) { throw "No .msix found: run scripts\build-uwp.ps1 -Store first." }
$sdk = "${env:ProgramFiles(x86)}\Windows Kits\10"
$signtool = Get-ChildItem "$sdk\bin\10.0.22621.0\x64\signtool.exe" | Select-Object -First 1
$vclibs = Get-ChildItem "${env:ProgramFiles(x86)}\Microsoft SDKs\Windows Kits\10\ExtensionSDKs\Microsoft.VCLibs\14.0\Appx\Retail\x64\Microsoft.VCLibs.x64.14.00.appx" | Select-Object -First 1
New-Item -ItemType Directory -Force $out | Out-Null

$subject = 'CN=Daytona USA Personal'   # must equal Publisher in Package.appxmanifest
$cert = Get-ChildItem Cert:\CurrentUser\My | Where-Object { $_.Subject -eq $subject -and $_.NotAfter -gt (Get-Date).AddDays(30) } | Select-Object -First 1
if (-not $cert) {
  $cert = New-SelfSignedCertificate -Type Custom -Subject $subject -KeyUsage DigitalSignature -FriendlyName 'Daytona USA (personal)' `
    -CertStoreLocation 'Cert:\CurrentUser\My' -NotAfter (Get-Date).AddYears(3) `
    -TextExtension @('2.5.29.37={text}1.3.6.1.5.5.7.3.3', '2.5.29.19={text}')
}
Export-Certificate -Cert $cert -FilePath "$out\DaytonaUSA.cer" | Out-Null

Copy-Item $msix.FullName "$out\DaytonaUSA.msix" -Force
& $signtool.FullName sign /fd SHA256 /sha1 $cert.Thumbprint "$out\DaytonaUSA.msix"
if ($LASTEXITCODE -ne 0) { throw "signtool failed" }
if ($vclibs) { Copy-Item $vclibs.FullName $out -Force } else { Write-Warning "VCLibs x64 appx not found in the SDK; download Microsoft.VCLibs.x64.14.00.appx separately." }
Get-ChildItem $out | Select-Object Name, Length
