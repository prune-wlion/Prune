# Optional real-provider probe for the Windows x64 desktop build.
$ErrorActionPreference='Stop'
Push-Location (Join-Path $PSScriptRoot '..')
try {
    New-Item -ItemType Directory -Path build -Force | Out-Null
    & "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /target:winexe /platform:x64 /out:build\interior_forms_worker.exe /reference:System.Windows.Forms.dll /reference:System.Drawing.dll tests\interior_forms.cs
    if($LASTEXITCODE){throw 'Forms fixture build failed'}
    & g++.exe -std=c++17 -O2 -Wall -Wextra -DNOMINMAX -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 -Isrc -static tests/interior_forms.cpp src/interior_sensor.cpp src/shell_geometry.cpp src/interior_terrain.cpp src/terrain_graph.cpp src/terrain_win.cpp -o build/interior_forms.exe -lgdi32 -luser32 -lshell32 -lole32 -loleacc -loleaut32 -luuid -ladvapi32 -lcomctl32 -lshcore -ldwmapi
    if($LASTEXITCODE){throw 'Forms probe build failed'}
    & .\build\interior_forms.exe
    if($LASTEXITCODE){throw 'Forms probe failed'}
} finally {
    Pop-Location
}
