# Build all targets from the same source and stop before packaging if startup fails.
param(
    [Parameter(Mandatory)][string]$Zig,
    [Parameter(Mandatory)][string]$Python,
    [Parameter(Mandatory)][string]$DataRoot,
    [Parameter(Mandatory)][string]$SdlDll,
    [Parameter(Mandatory)][string]$Version
)
$ErrorActionPreference = 'Stop'
foreach ($target in 'windows','portmaster','linux') {
    $response = "$target.rsp"
    if (!(Get-Content $response | Where-Object { $_ -like '-DD2_VERSION=*' -and $_.Replace('\','') -eq ('-DD2_VERSION="' + $Version + '"') })) {
        throw "$target version mismatch"
    }
    if ($target -eq 'portmaster') {
        $flags = Get-Content $response
        if ($flags -notcontains '-DD2_PORTMASTER=1' -or ($flags -match 'steamui\.c')) {
            throw 'PortMaster must be built without the Steam importer.'
        }
    }
    & $Zig cc "@$response" -s
    if ($LASTEXITCODE) { throw "$target build failed" }
    if ($target -eq 'windows') {
        & $Python "$PSScriptRoot/check-startup.py" 'Diablo II Reimagined.exe' $DataRoot --dll $SdlDll
        if ($LASTEXITCODE) { throw 'Startup regression. Do not distribute any target.' }
    }
}
