param([switch]$Studio, [switch]$Tests, [switch]$AssetsOnly, [string]$Output='dist/Prune.exe')
$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    function Invoke-PruneBuild([string]$Program, [string[]]$Arguments) {
        & $Program @Arguments
        if ($LASTEXITCODE -ne 0) { throw "$Program failed ($LASTEXITCODE)" }
    }
    foreach ($d in 'build','dist','verification','verification/bean') {
        New-Item -Force -ItemType Directory -Path $d | Out-Null
    }
    $kit = Join-Path ${env:ProgramFiles(x86)} 'Windows Kits\10\bin'
    $fxc = (Get-Command fxc.exe -ErrorAction SilentlyContinue).Source
    if (!$fxc) {
        $fxc = (Get-ChildItem "$kit\*\x64\fxc.exe" | Sort-Object FullName -Descending | Select-Object -First 1).FullName
    }
    if (!$fxc) { throw 'Install the x64 Windows 10 or 11 SDK (fxc.exe).' }
    Invoke-PruneBuild $fxc @('/nologo','/O3','/T','vs_4_0','/E','vsMain','/Fh','build/vs.h','/Vn','PruneVS','assets/prune.hlsl')
    Invoke-PruneBuild $fxc @('/nologo','/O3','/T','ps_4_0','/E','psMain','/Fh','build/ps.h','/Vn','PrunePS','assets/prune.hlsl')
    foreach ($entry in 'propVS','propPS','receiverPS','casterPS') {
        $stage = if ($entry -like '*PS') {'ps_4_0'} else {'vs_4_0'}
        Invoke-PruneBuild $fxc @('/nologo','/O3','/T',$stage,'/E',$entry,'/Fh',"build/$entry.h",'/Vn',$entry,'assets/props.hlsl')
    }
    $flags = @('-std=c++17','-O2','-Wall','-Wextra','-DNOMINMAX','-DUNICODE','-D_UNICODE','-D_WIN32_WINNT=0x0A00','-Isrc','-Ibuild','-static')
    $libs = @('-ld3d11','-lgdi32','-luser32','-lshell32','-lole32','-loleacc','-loleaut32','-luuid','-lgdiplus','-ladvapi32','-lcomctl32','-lshcore','-ldwmapi')
    $core = @()
    foreach ($unit in 'model','motion','renderer','expression_score','sketch_director','placement','octopus','focus','dial','menu','startup','dust','effect','secret','nature','tricks','ink','ripple','nightcap','cushion','life','life_lab','signals','life_props','shell_geometry','mark_rail','interior_sensor','interior_terrain','terrain_win','terrain_graph','terrain_view','playground','exploration','side_nest','world_travel','world_life','world_memory','room','nest_menu','little_world','platform_play','platform_models') {
        $obj = "build/$unit.o"
        Invoke-PruneBuild 'g++.exe' ($flags + @('-c',"src/$unit.cpp",'-o',$obj))
        $core += $obj
    }
    if ($Studio -or $AssetsOnly -or !(Test-Path 'assets/Prune.ico')) {
        Invoke-PruneBuild 'g++.exe' ($flags + @('-DTEST_MOTION','tools/studio.cpp') + $core + @('-o','build/studio.exe','-lwindowscodecs') + $libs)
        Invoke-PruneBuild '.\build\studio.exe' @()
        Invoke-PruneBuild '.\build\studio.exe' @('--warp')
        Invoke-PruneBuild 'python.exe' @('tools/export.py')
        Invoke-PruneBuild 'g++.exe' ($flags + @('tools/sculpt_studio.cpp') + $core + @('-o','build/sculpt_studio.exe') + $libs)
        Invoke-PruneBuild '.\build\sculpt_studio.exe' @()
    }
    if ($Tests) {
        foreach ($unit in 'motion','placement','octopus') {
            $target = "build/${unit}_test.exe"
            Invoke-PruneBuild 'g++.exe' ($flags + @("tests/${unit}_test.cpp","build/$unit.o",'-o',$target))
            Invoke-PruneBuild ".\$target" @()
        }
        Invoke-PruneBuild 'g++.exe' ($flags + @('tests/friends_test.cpp','build/motion.o','build/placement.o','-o','build/friends_test.exe'))
        Invoke-PruneBuild '.\build\friends_test.exe' @()
        foreach ($unit in 'dust','secret_pair','secret','ripple','beat','solo_moves','pair_moves','moods','pointer_path','nightcap','cushion','stopwatch','startup','signals','life_props','continuity','territory','toy_play','desktop_flair','sketch','pet_independence','gait_styles','sleep_styles','expressions','life_audit','experience_input','neighbor_tap') {
            $target = "build/${unit}_test.exe"
            Invoke-PruneBuild 'g++.exe' ($flags + @("tests/${unit}_test.cpp") + $core + @('-o',$target) + $libs)
            Invoke-PruneBuild ".\$target" @()
        }
        foreach ($unit in 'terrain_graph_test','game_presence_test','terrain_win_test','terrain_view_test','terrain_menu_test','rail_moves_test','playground_test','exploration_test','living_desktop_test','living_panels_test','interior_sensor_test','mark_rail_test','shell_geometry_test','interior_terrain_test','interior_desktop_test','interior_auto_test','contrast_edges_test','grid_cards_test','interior_motion_test','card_play_test','interior_popup_test','platform_play_test','terrain_rework_test') {
            $target = "build/$unit.exe"
            Invoke-PruneBuild 'g++.exe' ($flags + @("tests/$unit.cpp",'src/config.cpp') + $core + @('-o',$target) + $libs)
            Invoke-PruneBuild ".\$target" @()
        }
        # Optional anonymous Edge fixtures. Compile the native half only.
        # No browser or network access is needed for the normal test run.
        foreach ($unit in 'grid_probe','grid_scroll') {
            Invoke-PruneBuild 'g++.exe' ($flags + @("tests/$unit.cpp") + $core + @('-o',"build/$unit.exe") + $libs)
        }
        # Companion for tests/reset_memory_live.py, which starts an isolated app.
        Invoke-PruneBuild 'g++.exe' ($flags + @('-UNDEBUG','-municode','tests/reset_memory_probe.cpp','src/config.cpp') + $core + @('-o','build/reset_memory_probe.exe') + $libs)
        foreach ($unit in 'life_scenarios','life_day') {
            $target = "build/$unit.exe"
            Invoke-PruneBuild 'g++.exe' ($flags + @("tests/$unit.cpp") + $core + @('-o',$target) + $libs)
            Invoke-PruneBuild ".\$target" @()
        }
        # Use console entry points with assertions on. Drawer and transit cloak
        # their own test HWNDs. No test needs the running desktop application.
        $worldTests = @('world_clock_test','drawer_test','world_transit_test','door_motion_test','world_memory_test',
                        'world_life_test','home_experience_test','world_agency_test','window_portal_test','weather_life_test','weather_detail_test','room_weather_test','room_space_test','home_7_test','room_test','nest_render_test','door_gestures_test','vine_contact_test','nest_plays_test','animation_audit')
        $testRoot = Join-Path $PSScriptRoot 'build/world-test-output'
        New-Item -ItemType Directory -Force -Path $testRoot | Out-Null
        foreach ($unit in $worldTests) {
            $target = "build/$unit.exe"
            $sources = @("tests/$unit.cpp")
            if ($unit -eq 'world_memory_test') { $sources += 'src/config.cpp' }
            Invoke-PruneBuild 'g++.exe' ($flags + @('-UNDEBUG') + $sources + $core + @('-o',$target) + $libs)
            # Keep room renders and the private migration fixtures under build.
            Push-Location -LiteralPath $testRoot
            try {
                Write-Output "Testing $unit"
                Invoke-PruneBuild (Join-Path $PSScriptRoot $target) @()
            } finally {
                Pop-Location
            }
        }
    }
    if (!$AssetsOnly) {
        Invoke-PruneBuild 'windres.exe' @('--codepage=65001','src/prune.rc','-O','coff','-o','build/prune.res')
        Invoke-PruneBuild 'g++.exe' ($flags + @('-mwindows','-municode','-s','src/app.cpp','src/config.cpp','build/prune.res') + $core + @('-o',$Output) + $libs)
        Write-Output "Built $Output"
    }
} finally {
    Pop-Location
}
