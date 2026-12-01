param(
    [string]$CertThumbprint = "",
    [string]$TimestampUrl = "http://timestamp.digicert.com",
    [string]$InstallerPath = "installer\Syntax-Downloader-Setup-2.0.0.exe",
    [string]$PortablePath = "portable\SyntaxDownloader-Portable.exe"
)

$ErrorActionPreference = "Stop"

if ($CertThumbprint) {
    $signtool = Get-Command signtool.exe -ErrorAction SilentlyContinue
    if (-not $signtool) {
        $sdk = Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\bin" -Filter 'signtool.exe' -Recurse -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($sdk) { $signtool = $sdk.FullName }
    } else {
        $signtool = $signtool.Source
    }
    if (-not $signtool) { throw "signtool.exe not found. Install Windows 10/11 SDK." }

    foreach ($bin in @($PortablePath, $InstallerPath)) {
        if (Test-Path $bin) {
            Write-Host "Signing $bin ..."
            & $signtool sign /sha1 $CertThumbprint /fd SHA256 /tr $TimestampUrl /td SHA256 $bin
        }
    }
}

foreach ($f in @($InstallerPath, $PortablePath)) {
    if (Test-Path $f) {
        $h = (Get-FileHash -Path $f -Algorithm SHA256).Hash.ToLowerInvariant()
        Write-Host "$f SHA256 = $h"
    }
}
