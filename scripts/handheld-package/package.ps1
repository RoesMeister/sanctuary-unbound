param(
    [Parameter(Mandatory)][string]$Binary,
    [Parameter(Mandatory)][string]$OutputDirectory,
    [string]$Python = 'python'
)
$ErrorActionPreference = 'Stop'
$out = (Resolve-Path -LiteralPath $OutputDirectory).Path
$stage = Join-Path $out ([guid]::NewGuid().ToString() + '.zip')
$target = Join-Path $out 'sanctuaryunbound.zip'
if (Test-Path -LiteralPath $target) { throw "Package exists: $target" }
Add-Type -AssemblyName System.IO.Compression.FileSystem
$files = [ordered]@{
    'Diablo II - Sanctuary Unbound.sh' = Join-Path $PSScriptRoot 'Diablo II - Sanctuary Unbound.sh'
    'sanctuaryunbound/sanctuaryunbound.aarch64' = (Resolve-Path -LiteralPath $Binary).Path
}
foreach ($name in 'cover.png','screenshot.jpg','README.md','gameinfo.xml','port.json','migrate-saves',
                  'licenses/LICENSE-D2MOO.txt','licenses/LICENSE-SDL2.txt','licenses/LICENSE-pl_mpeg.txt','licenses/LICENSE.txt') {
    $files["sanctuaryunbound/$name"] = Join-Path $PSScriptRoot $name
}
try {
    $zip = [IO.Compression.ZipFile]::Open($stage,'Create')
    try {
        foreach ($entry in $files.GetEnumerator()) {
            [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip,$entry.Value,$entry.Key)
        }
    } finally { $zip.Dispose() }
    & $Python (Join-Path $PSScriptRoot 'bundle-guide.py') $stage $target
    if ($LASTEXITCODE) { throw 'Guide packaging failed' }
} finally { [IO.File]::Delete($stage) }
