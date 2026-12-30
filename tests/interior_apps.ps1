# Optional blank-profile compatibility lab. Never pass an existing user-data
# directory to a test browser. The launcher does not switch to its new desktop.
param([ValidateSet('code','edge','both')][string]$Application='both')
$ErrorActionPreference='Stop'
Push-Location (Join-Path $PSScriptRoot '..')
try {
    $lab = [IO.Path]::GetFullPath((Join-Path (Get-Location) 'build\apps_lab'))
    $reports = Join-Path (Get-Location) 'verification\interior4\apps'
    New-Item -ItemType Directory -Path $lab,$reports -Force | Out-Null
    if((Get-Item -LiteralPath $lab).Attributes -band [IO.FileAttributes]::ReparsePoint){throw 'Unsafe lab root'}
    $exe = Join-Path $lab 'probe.exe'
    & g++.exe -std=c++17 -O2 -Wall -Wextra -DNOMINMAX -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 -Isrc -static -municode tests/interior_apps.cpp src/interior_sensor.cpp src/shell_geometry.cpp src/interior_terrain.cpp src/terrain_graph.cpp src/playground.cpp src/placement.cpp -o build/apps_lab/probe.exe -luser32 -lgdi32 -luuid -lole32 -loleacc -loleaut32 -lcomctl32 -ldwmapi
    if($LASTEXITCODE){throw 'App probe build failed'}
    foreach($name in 'edge','code'){
        if($Application -ne 'both' -and $Application -ne $name){continue}
        if($name -eq 'edge'){
            $app=@("${env:ProgramFiles(x86)}\Microsoft\Edge\Application\msedge.exe",
                    "$env:ProgramFiles\Microsoft\Edge\Application\msedge.exe") |
                Where-Object {Test-Path -LiteralPath $_} | Select-Object -First 1
        }else{
            $app=(Get-Command Code.exe -ErrorAction SilentlyContinue).Source
            if(!$app){
                $cmd=(Get-Command code.cmd -ErrorAction SilentlyContinue).Source
                if($cmd){$app=Join-Path (Split-Path (Split-Path $cmd)) 'Code.exe'}
            }
            if($app -and (Test-Path -LiteralPath (Join-Path (Split-Path $app) 'data'))){
                Write-Warning 'Portable profile present. Skipping Code.';continue
            }
        }
        if(!$app -or !(Test-Path -LiteralPath $app)){Write-Warning "$name unavailable";continue}
        $version=(Get-Item -LiteralPath $app).VersionInfo.FileVersion
        $session=Join-Path $lab ($name+'-'+[Guid]::NewGuid().ToString('N'))
        try {
            & $exe $app $session $name
            $status=$LASTEXITCODE
            $result=Join-Path $session 'result.txt'
            $lines=@("$name $version, fixture exit $status")
            if(Test-Path -LiteralPath $result){$lines+=Get-Content -LiteralPath $result}
            $stem=if($name -eq 'edge'){'edge-motion'}else{'code'}
            $lines | Set-Content -Encoding UTF8 -LiteralPath (Join-Path $reports "$stem.txt")
            $frames=Join-Path $session 'frames.csv'
            if(Test-Path -LiteralPath $frames){
                Copy-Item -LiteralPath $frames -Destination (Join-Path $reports "$stem.csv")
            }
            $lines
            if($status){throw "Fixture failed ($status)"}
        } finally {
            if(Test-Path -LiteralPath $session){
                $check=Get-Item -LiteralPath $session
                if($check.Parent.FullName -ne $lab -or $check.Name -notmatch '^(code|edge)-[a-f0-9]{32}$' -or
                    ($check.Attributes -band [IO.FileAttributes]::ReparsePoint)){throw 'Unsafe temporary path'}
                Start-Sleep -Milliseconds 500
                Remove-Item -LiteralPath $check.FullName -Recurse
            }
        }
    }
} finally {Pop-Location}
