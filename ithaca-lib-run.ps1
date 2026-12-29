# @component wrappers
# @purpose Spoustec knihovny ithaca-lib na Windows: prostredi MSVC, konfigurace, preklad, testy, logy.
# @depends -
#
# Spoustec sdilene knihovny ithaca-lib na Windows (MSVC + CMake + Ninja, testy pres CTest).
# Protejsek skriptu ithaca-lib-run.sh (macOS, Linux).
#
# Pouziti: .\ithaca-lib-run.ps1 [prikaz] [volby CMake ...]
#   (bez prikazu)  zkontroluje nastroje, nakonfiguruje a prelozi (jen co je potreba) a pusti testy
#   build          jen konfigurace a preklad
#   test           preklad (jen co je potreba) a testy
#   gui            konfigurace, preklad a testy s GUI (Direct3D 11 gui_embedded + SDL3/OpenGL), zvukem, MIDI a 3D
#   clean          smaze slozku sestaveni a vse prelozi a otestuje znovu
#   help           tato napoveda
#
# Volby CMake (napr. -DITHACA_LIB_WITH_AP=ON nebo -DITHACA_LIB_WITH_GUI=ON) se predaji konfiguraci.
# Bez nich plati vychozi rychle sestaveni pro Windows bez okna, zvuku, MIDI a 3D; pro plne GUI
# sestaveni na Windows pouzij prikaz "gui" (protejsek z macOS/Linuxu: ./ithaca-lib-run.sh cross-windows).
# Volby se pouziji jen pri prvni konfiguraci slozky; zmena se projevi po "clean".
#
# Promenne prostredi (nepovinne):
#   ITHACA_JOBS               pocet vlaken prekladu a testu (vychozi: polovina jader stroje)
#   ITHACA_LIB_BUILD_TYPE     typ sestaveni CMake (vychozi Release); zmena se projevi po "clean"
#   ITHACA_LIB_BUILD_DIR      slozka sestaveni (vychozi .\build-win)
#   ITHACA_LIB_GUI_BUILD_DIR  slozka GUI sestaveni pro prikaz "gui" (vychozi .\build-win-gui)
#
# Prekladac MSVC se hleda pres vswhere (Visual Studio 2022 nebo Build Tools s C++); skript si
# prostredi vcvars64 nacte sam, neni treba "Developer PowerShell".
# Slozka sestaveni: .\build-win\ (neni v Gitu). Preklad nic nestahuje - cizi kod je v 3rd-party\.
# Logy: .\logs\ithaca-lib-build.log (konfigurace a preklad), .\logs\ithaca-lib-test.log (testy).
# Pozn.: skript musi bezet ve Windows PowerShell 5.1 (zadne &&, ?: ani ??).

$ErrorActionPreference = 'Stop'

$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
$Build = if ($env:ITHACA_LIB_BUILD_DIR) { $env:ITHACA_LIB_BUILD_DIR } else { Join-Path $Root 'build-win' }
$Logs = Join-Path $Root 'logs'
$BuildLog = Join-Path $Logs 'ithaca-lib-build.log'
$TestLog = Join-Path $Logs 'ithaca-lib-test.log'
$BuildType = if ($env:ITHACA_LIB_BUILD_TYPE) { $env:ITHACA_LIB_BUILD_TYPE } else { 'Release' }
$Jobs = if ($env:ITHACA_JOBS) { [int]$env:ITHACA_JOBS } else { [Math]::Max(1, [int]([Environment]::ProcessorCount / 2)) }
$DefaultOptions = @('-DITHACA_LIB_WITH_GUI=OFF', '-DITHACA_LIB_WITH_AUDIO=OFF',
                    '-DITHACA_LIB_WITH_MIDI=OFF', '-DITHACA_LIB_WITH_VIEW3D=OFF')

$Command = 'all'
$CmakeOptions = @()
foreach ($argument in $args) {
    if ($argument -like '-D*') { $CmakeOptions += $argument } else { $Command = $argument }
}

function Fail($message, $fix) {
    [Console]::Error.WriteLine("CHYBA: $message")
    if ($fix) { [Console]::Error.WriteLine("  Reseni: $fix") }
    exit 1
}

function Stamp { Get-Date -Format 'yyyy-MM-dd HH:mm:ss' }

function Write-Log($file, $text) { Add-Content -Path $file -Value $text -Encoding utf8 }

# Spusti program pres cmd.exe se stderr spojenym do stdout (PowerShell 5.1 by radky stderr
# balil do chybovych zaznamu). Vraci radky vystupu; navratovy kod je v $LASTEXITCODE.
function Invoke-Tool($commandLine) {
    cmd /d /c "$commandLine 2>&1"
}

# Nacte prostredi MSVC x64 (vcvars64.bat) do tohoto procesu, pokud uz v nem prekladac neni.
function Import-MsvcEnvironment {
    if (Get-Command cl.exe -ErrorAction SilentlyContinue) { return }
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path $vswhere)) {
        Fail 'chybi Visual Studio (vswhere.exe nenalezen)' 'nainstaluj Visual Studio 2022 nebo Build Tools se sadou "Desktop development with C++"'
    }
    $install = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $install) {
        Fail 'Visual Studio nema prekladac C++ (MSVC x64)' 'doinstaluj sadu "Desktop development with C++"'
    }
    $vcvars = Join-Path $install 'VC\Auxiliary\Build\vcvars64.bat'
    if (-not (Test-Path $vcvars)) { Fail "chybi $vcvars" 'oprav instalaci Visual Studia' }
    foreach ($line in (cmd /d /c "`"$vcvars`" >nul 2>&1 && set")) {
        if ($line -match '^([^=]+)=(.*)$') { Set-Item -Path "env:$($Matches[1])" -Value $Matches[2] }
    }
    if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) { Fail 'prostredi MSVC se nepodarilo nacist' "zkus rucne: `"$vcvars`"" }
}

# Kontrola nastroju potrebnych k prekladu.
function Test-Tools {
    New-Item -ItemType Directory -Force $Logs | Out-Null
    if (-not (Get-Command cmake.exe -ErrorAction SilentlyContinue)) { Fail 'chybi cmake' 'winget install Kitware.CMake' }
    if (-not (Get-Command ninja.exe -ErrorAction SilentlyContinue)) { Fail 'chybi ninja' 'winget install Ninja-build.Ninja' }
    if (-not (Test-Path (Join-Path $Root '3rd-party\doctest\doctest.h'))) {
        Fail 'chybi cizi kod v 3rd-party\' "git -C `"$Root`" checkout -- 3rd-party"
    }
    Import-MsvcEnvironment
}

# Konfigurace CMake - jen kdyz slozka sestaveni jeste neni nakonfigurovana.
# (Zmeny v CMakeLists.txt si pri prekladu ohlida sam CMake a prekonfiguruje se.)
function Invoke-ConfigureIfNeeded {
    if (Test-Path (Join-Path $Build 'CMakeCache.txt')) {
        if ($CmakeOptions.Count -gt 0) { Write-Host 'pozn.: slozka uz je nakonfigurovana, volby -D se pouziji az po "clean"' }
        return
    }
    $options = $DefaultOptions + $CmakeOptions
    Write-Host "konfiguruji (Ninja, MSVC, $BuildType, $($options -join ' ')) ..."
    Write-Log $BuildLog "$(Stamp) === konfigurace: Ninja, MSVC, $BuildType, $($options -join ' ') ==="
    $output = Invoke-Tool "cmake -S `"$Root`" -B `"$Build`" -G Ninja -DCMAKE_BUILD_TYPE=$BuildType $($options -join ' ')"
    $status = $LASTEXITCODE
    Write-Log $BuildLog $output
    if ($status -ne 0) {
        $output | Select-Object -Last 20 | ForEach-Object { [Console]::Error.WriteLine($_) }
        Fail 'konfigurace CMake selhala' "viz $BuildLog; pripadne .\ithaca-lib-run.ps1 clean"
    }
}

# Preklad. Co je aktualni, se znovu nepreklada - o tom rozhoduje ninja, ne tento skript.
function Invoke-Build {
    Test-Tools
    Invoke-ConfigureIfNeeded
    $watch = [Diagnostics.Stopwatch]::StartNew()
    Write-Log $BuildLog "$(Stamp) === preklad, $Jobs vlaken ==="
    $output = Invoke-Tool "cmake --build `"$Build`" -j $Jobs"
    $status = $LASTEXITCODE
    Write-Log $BuildLog $output
    if ($status -ne 0) {
        $output | Select-String -Pattern 'error|FAILED' | Select-Object -First 20 | ForEach-Object { [Console]::Error.WriteLine($_.Line) }
        Fail 'preklad selhal' "cely vypis je v $BuildLog; po oprave spust znovu, pripadne .\ithaca-lib-run.ps1 clean"
    }
    $elapsed = [int]$watch.Elapsed.TotalSeconds
    Write-Log $BuildLog "$(Stamp) preklad hotov za $elapsed s"
    if ($output | Select-String -Pattern 'Building |Linking ' -Quiet) {
        Write-Host "preklad: hotovo za $elapsed s (log: $BuildLog)"
    } else {
        Write-Host 'preklad: neni co prekladat, vse je aktualni'
    }
}

# Testy pres CTest; vypis jde na obrazovku i do logu.
function Invoke-Tests {
    Invoke-Build
    Write-Log $TestLog "$(Stamp) === testy ==="
    # Testy se skutecnym ulozistem OS (stitek os_keystore) jen na vyzadani: ITHACA_TEST_OS_KEYSTORE=1.
    $keystore = if ($env:ITHACA_TEST_OS_KEYSTORE -eq '1') { '' } else { ' -LE os_keystore' }
    $output = Invoke-Tool "ctest --test-dir `"$Build`" --output-on-failure -j $Jobs$keystore"
    $status = $LASTEXITCODE
    $output | ForEach-Object { Write-Host $_ }
    Write-Log $TestLog $output
    if ($status -ne 0) {
        Fail 'nektery test neprosel' "vypis je vyse a v $TestLog; jeden test: ctest --test-dir `"$Build`" -R <jmeno> --output-on-failure"
    }
    Write-Host "testy: v poradku (log: $TestLog)"
}

function Invoke-Clean {
    New-Item -ItemType Directory -Force $Logs | Out-Null
    Write-Host "mazu $Build"
    if (Test-Path $Build) { Remove-Item -Recurse -Force -Confirm:$false $Build }
    Set-Content -Path $BuildLog -Value $null -Encoding utf8
    Set-Content -Path $TestLog -Value $null -Encoding utf8
    Invoke-Tests
}

function Invoke-Gui {
    $script:Build = if ($env:ITHACA_LIB_GUI_BUILD_DIR) { $env:ITHACA_LIB_GUI_BUILD_DIR } else { Join-Path $Root 'build-win-gui' }
    $script:BuildLog = Join-Path $Logs 'ithaca-lib-gui-build.log'
    $script:TestLog = Join-Path $Logs 'ithaca-lib-gui-test.log'
    $script:DefaultOptions = @('-DITHACA_LIB_WITH_GUI=ON', '-DITHACA_LIB_WITH_AUDIO=ON',
                               '-DITHACA_LIB_WITH_MIDI=ON', '-DITHACA_LIB_WITH_VIEW3D=ON')
    Invoke-Tests
}

switch ($Command) {
    'all'   { Invoke-Tests }
    'build' { Invoke-Build }
    'test'  { Invoke-Tests }
    'gui'   { Invoke-Gui }
    'cross-windows' {
        Write-Host 'pozn.: na Windows bezi nativni MSVC sestaveni primo; pro GUI + Direct3D 11 spust .\ithaca-lib-run.ps1 gui'
        Invoke-Gui
    }
    'clean' { Invoke-Clean }
    { $_ -in 'help', '-h', '--help' } {
        # Napoveda = uvodni komentar skriptu (od 5. radku po prvni prazdny radek).
        foreach ($line in (Get-Content (Join-Path $Root 'ithaca-lib-run.ps1') | Select-Object -Skip 4)) {
            if ($line -notmatch '^#') { break }
            Write-Host ($line -replace '^# ?', '')
        }
    }
    default { Fail "neznamy prikaz: $Command" '.\ithaca-lib-run.ps1 help' }
}
