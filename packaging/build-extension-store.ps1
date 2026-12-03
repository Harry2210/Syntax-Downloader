# Builds the Microsoft Edge Add-ons submission package.
#
# The store forbids the "key" manifest field, so this strips it from the
# development manifest. The store assigns the extension ID itself
# (jaklgbecoeeeapglckfcidkenmmfhhpk), which the native host already allows.
param(
    [string]$ExtensionDir = (Join-Path $PSScriptRoot '..\extension'),
    [string]$Output       = (Join-Path $PSScriptRoot '..\assets\syntax-downloader-extension-store.zip')
)

$ErrorActionPreference = "Stop"

$ExtensionDir = (Resolve-Path $ExtensionDir).Path
$staging = Join-Path $env:TEMP ("sdl-ext-store-" + [Guid]::NewGuid().ToString('N'))

New-Item -ItemType Directory -Path $staging -Force | Out-Null
try {
    Copy-Item (Join-Path $ExtensionDir '*') $staging -Recurse -Force

    $manifestPath = Join-Path $staging 'manifest.json'
    $manifest = Get-Content $manifestPath -Raw | ConvertFrom-Json
    $manifest.PSObject.Properties.Remove('key')
    $json = $manifest | ConvertTo-Json -Depth 32
    $utf8NoBom = New-Object System.Text.UTF8Encoding($false)
    [System.IO.File]::WriteAllText($manifestPath, $json, $utf8NoBom)

    if (Test-Path $Output) { Remove-Item $Output -Force }
    Compress-Archive -Path (Join-Path $staging '*') -DestinationPath $Output -CompressionLevel Optimal

    Write-Output "STORE_PACKAGE=$Output"
    Write-Output ("VERSION=" + $manifest.version)
    Write-Output ("HAS_KEY=" + [bool](Get-Content $manifestPath -Raw | ConvertFrom-Json).key)
}
finally {
    Remove-Item $staging -Recurse -Force -ErrorAction SilentlyContinue
}
