param([int]$Jobs=5, [switch]$ConfigureOnly, [switch]$Clean)
$ErrorActionPreference='Stop'
Set-Location (Split-Path $PSScriptRoot)
$root=(Get-Location).Path
$env:VCPKG_ROOT="$root\.tools\vcpkg"
$env:VCPKG_MAX_CONCURRENCY="$Jobs"
if (!(Test-Path "$env:VCPKG_ROOT\vcpkg.exe")) {
    if (!(Test-Path "$env:VCPKG_ROOT\.git")) {
        git clone --depth 1 --branch 2025.06.13 https://github.com/microsoft/vcpkg.git $env:VCPKG_ROOT
        if($LASTEXITCODE) {throw 'git clone failed'}
    }
    & "$env:VCPKG_ROOT\bootstrap-vcpkg.bat" -disableMetrics
    if($LASTEXITCODE) {throw 'vcpkg bootstrap failed'}
}
$vs=& "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -version '[17.0,18.0)' -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -latest -property installationPath
if(!$vs) { throw 'Install Visual Studio 2022 C++ tools (v143 14.44)' }
Import-Module "$vs\Common7\Tools\Microsoft.VisualStudio.DevShell.dll"
Enter-VsDevShell -VsInstallPath $vs -SkipAutomaticLocation -DevCmdArguments '-arch=x64 -host_arch=x64 -vcvars_ver=14.44'
$env:VCPKG_ROOT="$root\.tools\vcpkg"
$extra=@("-DCMAKE_MAKE_PROGRAM=$vs/Common7/IDE/CommonExtensions/Microsoft/CMake/Ninja/ninja.exe")
if(Test-Path out/win/CMakeCache.txt) {
    $cache=Get-Content -LiteralPath out/win/CMakeCache.txt
    if($cache -notcontains "Z_VCPKG_ROOT_DIR:INTERNAL=$($env:VCPKG_ROOT.Replace('\','/'))" -or
       $cache -notcontains "CMAKE_HOME_DIRECTORY:INTERNAL=$($root.Replace('\','/'))/server") { $extra+='--fresh' }
}
foreach($p in @('search','opt','cereal')) {
    if(Test-Path ".tools/$p/include") {$extra+="-DFETCHCONTENT_SOURCE_DIR_$($p.ToUpper())_SRC=$root/.tools/$p"}
}
cmake -S server -B out/win -G Ninja -DCMAKE_BUILD_TYPE=Release -DVCPKG_APPLOCAL_DEPS=OFF `
    "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" `
    "-DVCPKG_OVERLAY_TRIPLETS=$root/server/cmake/triplets" '-DVCPKG_TARGET_TRIPLET=x64-ember' `
    '-DVCPKG_HOST_TRIPLET=x64-ember' "-DVCPKG_INSTALLED_DIR=$root/out/deps" @extra
if($LASTEXITCODE) { throw 'Configuration failed' }
if(!$ConfigureOnly) {
    python -B -X utf8 tools/export.py --check
    if($LASTEXITCODE) {throw 'Stale content. Run tools/export.py and review the changes first.'}
    $sourceId=python -B -X utf8 tools/release.py identity
    if($LASTEXITCODE) {throw 'Cannot identify release inputs'}
    $flags=@()
    if($Clean) { $flags+='--clean-first' }
    cmake --build out/win -j $Jobs @flags
    if($LASTEXITCODE) { throw 'Build failed' }
    $deps=& "$vs\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe" -C out/win -t deps
    if(!($deps -match 'battle[\\/]engine\.hpp')) {throw 'Ninja did not track engine.hpp. Check the localized /showIncludes prefix.'}
    ctest --test-dir out/win --output-on-failure
    if($LASTEXITCODE) { throw 'Tests failed' }
    go -C server/player test ./...
    if($LASTEXITCODE) { throw 'Player tests failed' }
    go -C server/player build -trimpath -o ../../out/win/ember_player.exe .
    if($LASTEXITCODE) { throw 'Player build failed' }
    python -B -X utf8 tools/release.py build --expect $sourceId
    if($LASTEXITCODE) {throw 'Cannot verify the completed build'}
}
