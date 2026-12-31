# Build Windows and PortMaster with the same release tag (CMake: -DD2_RELEASE_VERSION=v...).
# Upload the resulting Windows ZIP under its generated name so the updater can discover it.
param(
    [Parameter(Mandatory)][string]$Version,
    [Parameter(Mandatory)][string]$Executable,
    [Parameter(Mandatory)][string]$SdlDll,
    [Parameter(Mandatory)][string]$OutputDirectory
)

$ErrorActionPreference = 'Stop'
if ($Version -notmatch '^v\d{1,4}\.\d{1,4}(?:\.\d{1,4})?(?:[-.](?:test|beta|rc)[.-]?\d{1,4})?$') {
    throw 'Use the exact GitHub release tag, such as v0.600 or v0.600-test1.'
}
$repo = (Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
$output = (Resolve-Path -LiteralPath $OutputDirectory).Path
$archive = Join-Path $output "Sanctuary-Unbound-$Version-Windows.zip"
if (Test-Path -LiteralPath $archive) { throw "Package already exists: $archive" }

Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
$files = [ordered]@{
    'Sanctuary Unbound.exe' = $Executable
    'SDL2.dll' = $SdlDll
    'Update.ps1' = Join-Path $PSScriptRoot 'Update.ps1'
    'UpdateMessages.json' = Join-Path $PSScriptRoot 'UpdateMessages.json'
    'INSTALL-LINUX.md' = Join-Path $repo 'docs/install/INSTALL-LINUX.md'
    'CLASSIC.md' = Join-Path $repo 'docs/install/CLASSIC.md'
    'INSTALL.md' = Join-Path $repo 'docs/install/INSTALL.md'
    'LICENSE' = Join-Path $repo 'LICENSE'
    'THIRD-PARTY-NOTICES.md' = Join-Path $repo 'THIRD-PARTY-NOTICES.md'
    'pack-game-data.ps1' = Join-Path $repo 'tools/pack-game-data.ps1'
}
foreach ($image in Get-ChildItem (Join-Path $repo 'assets/windows/Steam Artwork') -Filter '*.png') {
    $files['Steam Artwork/' + $image.Name] = $image.FullName
}
foreach ($image in Get-ChildItem (Join-Path $repo 'docs/install') -File | Where-Object Extension -in '.png','.svg') {
    $files[$image.Name] = $image.FullName
}
$pending = Join-Path $output ('.package-' + [guid]::NewGuid().ToString('N'))
try {
    $zip = [IO.Compression.ZipFile]::Open($pending, [IO.Compression.ZipArchiveMode]::Create)
    try {
        foreach ($name in $files.Keys) {
            $source = (Resolve-Path -LiteralPath $files[$name]).Path
            [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $source, $name)
        }
    } finally { $zip.Dispose() }
    [IO.File]::Move($pending, $archive)
} finally {
    if ([IO.File]::Exists($pending)) { [IO.File]::Delete($pending) }
}
Get-Item -LiteralPath $archive
