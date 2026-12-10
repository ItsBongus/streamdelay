param(
    [Parameter(Mandatory)][string] $ObsBin,
    [Parameter(Mandatory)][string] $Destination
)

$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory -Force -Path $Destination | Out-Null

foreach ($name in 'obs', 'obs-frontend-api') {
    $dll = Join-Path $ObsBin "$name.dll"
    $exports = & dumpbin.exe /nologo /exports $dll
    if ($LASTEXITCODE -ne 0) { throw "Could not read the exports in $name.dll." }

    $symbols = foreach ($line in $exports) {
        if ($line -match '^\s+\d+\s+[0-9A-F]+\s+[0-9A-F]+\s+([A-Za-z_]\w*)(?:\s|$)') {
            $Matches[1]
        }
    }
    if (-not $symbols) { throw "No named exports found in $name.dll." }
    $definition = Join-Path $Destination "$name.def"
    @("LIBRARY $name.dll", 'EXPORTS') + $symbols | Set-Content -LiteralPath $definition -Encoding ascii

    $library = Join-Path $Destination "$name.lib"
    & lib.exe /nologo /machine:x64 "/def:$definition" "/out:$library"
    if ($LASTEXITCODE -ne 0) { throw "Could not generate $name.lib." }
}
