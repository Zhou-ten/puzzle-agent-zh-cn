param([string]$Zig = 'zig', [switch]$Smoke)
$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    New-Item -ItemType Directory -Path build -Force | Out-Null
    & $Zig cc -target x86-windows-gnu -shared -O2 -s src/exports.def src/release.c -luser32 -lgdi32 -lcomctl32 -o build/d3d9.dll
    if ($LASTEXITCODE -ne 0) { throw 'Could not build the renderer' }
    if ($Smoke) {
        & $Zig cc -target x86-windows-gnu -O2 src/layout_test.c -luser32 -lgdi32 -lcomctl32 -o build/layout_test.exe
        if ($LASTEXITCODE -ne 0) { throw 'Could not build the layout tests' }
        & .\build\layout_test.exe
        if ($LASTEXITCODE -ne 0) { throw 'Layout tests failed' }
        & $Zig cc -target x86-windows-gnu -O2 src/smoke.c -luser32 -o build/Grickle101.exe
        if ($LASTEXITCODE -ne 0) { throw 'Could not build the test harness' }
        Push-Location build
        try {
            & .\Grickle101.exe
            if ($LASTEXITCODE -ne 0) { throw 'Smoke test failed' }
        } finally { Pop-Location }
    }
} finally { Pop-Location }
