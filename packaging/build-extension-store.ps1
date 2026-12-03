# Builds the Microsoft Edge Add-ons submission package.
#
# The store forbids the "key" manifest field, so this strips it from a COPY of
# the development manifest. The store assigns the extension ID itself
# (jaklgbecoeeeapglckfcidkenmmfhhpk), which the native host already allows.
#
# The source `extension/manifest.json` is never modified.
param(
    [string]$ExtensionDir = (Join-Path $PSScriptRoot '..\extension'),
    [string]$Output       = (Join-Path $PSScriptRoot '..\assets\syntax-downloader-extension-store.zip')
)

$ErrorActionPreference = "Stop"

$ExtensionDir = (Resolve-Path $ExtensionDir).Path
$Output       = [System.IO.Path]::GetFullPath($Output)
$devZip       = [System.IO.Path]::GetFullPath((Join-Path $ExtensionDir '..\assets\syntax-downloader-extension.zip'))

if ($Output -eq $devZip) {
    throw "Store output must not overwrite the development ZIP: $Output"
}

$root = Join-Path $env:TEMP ("sdl-ext-store-" + [Guid]::NewGuid().ToString('N'))
$staging = Join-Path $root 'extension'

try {
    New-Item -ItemType Directory -Path $staging -Force | Out-Null
    Copy-Item (Join-Path $ExtensionDir '*') $staging -Recurse -Force

    $manifestPath = Join-Path $staging 'manifest.json'
    if (-not $manifestPath.StartsWith($staging, [StringComparison]::OrdinalIgnoreCase)) {
        throw "Refusing to edit manifest outside the staging folder: $manifestPath"
    }

    $manifest = Get-Content $manifestPath -Raw | ConvertFrom-Json
    $manifest.PSObject.Properties.Remove('key')
    $json = $manifest | ConvertTo-Json -Depth 32
    $utf8NoBom = New-Object System.Text.UTF8Encoding($false)
    [System.IO.File]::WriteAllText($manifestPath, $json, $utf8NoBom)

    $outDir = Split-Path $Output -Parent
    if (-not (Test-Path $outDir)) { New-Item -ItemType Directory -Path $outDir -Force | Out-Null }
    if (Test-Path $Output) { Remove-Item $Output -Force }
    Compress-Archive -Path (Join-Path $staging '*') -DestinationPath $Output -CompressionLevel Optimal

    $check = Get-Content $manifestPath -Raw | ConvertFrom-Json
    Write-Output "STORE_PACKAGE=$Output"
    Write-Output ("VERSION=" + $check.version)
    Write-Output ("HAS_KEY=" + [bool]$check.key)
}
finally {
    Remove-Item $root -Recurse -Force -ErrorAction SilentlyContinue
}
