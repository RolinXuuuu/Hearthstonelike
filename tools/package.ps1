param([switch]$SkipExport, [string]$Name='hearthstonelike-win-x64', [switch]$IncludeShowcase)
$ErrorActionPreference='Stop'
Set-Location (Split-Path $PSScriptRoot)
. "$PSScriptRoot/env.ps1"
if($Name -notmatch '^[A-Za-z0-9][A-Za-z0-9._-]+$') {throw 'Invalid release name'}
$dest="$root/out/$Name"
if((Test-Path $dest) -or (Test-Path "$dest.zip")) {throw 'Release already exists. Choose a new -Name.'}
if(!$SkipExport) {
    New-Item out/game -ItemType Directory -Force | Out-Null
    $start=Get-Date
    $editor=$godot.Replace('_console.exe','.exe')
    $p=Start-Process $editor -WindowStyle Hidden -PassThru -ArgumentList '--headless --recovery-mode --path client --export-release "Windows Desktop" ../out/game/hearthstonelike.exe' -RedirectStandardOutput out/export.log -RedirectStandardError out/export.err
    if(!$p.WaitForExit(240000)) {throw 'Godot export timed out. Check out/export.log and out/export.err.'}
    if($p.ExitCode) {throw 'Godot export failed; see out/export.err'}
    foreach($artifact in 'hearthstonelike.pck','data_hearthstonelike_windows_x86_64/hearthstonelike.dll') {
        if((Get-Item "out/game/$artifact").LastWriteTime -lt $start) {throw "Stale game export: $artifact"}
    }
}
New-Item -Type Directory "$dest/config","$dest/licenses" | Out-Null
Copy-Item out/game/hearthstonelike.exe,out/game/hearthstonelike.pck,out/game/data_hearthstonelike_windows_x86_64 $dest -Recurse
Copy-Item out/win/ember_server.exe,out/win/ember_player.exe,out/win/ember_sim.exe,deploy/Play.cmd $dest
if($IncludeShowcase) {
    Copy-Item deploy/Showcase.cmd,docs_agent/Play.md $dest
} else {
    Get-Content -Encoding utf8 docs_agent/Play.md | Where-Object {$_ -notmatch 'Showcase\.cmd'} |
        Set-Content -Encoding utf8 -LiteralPath "$dest/Play.md"
}
Copy-Item content/config/*.json "$dest/config"
Copy-Item content/scripts $dest -Recurse
$vs=& "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -version '[17.0,18.0)' -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -latest -property installationPath
$crt=Get-Item "$vs/VC/Redist/MSVC/14.44*/x64/Microsoft.VC143.CRT" | Sort-Object FullName | Select-Object -Last 1
if(!$crt) {throw 'VC143 redistributable not found'}
foreach($dll in 'msvcp140','msvcp140_atomic_wait','vcruntime140','vcruntime140_1') {
    Copy-Item "$($crt.FullName)/$dll.dll" $dest
}
Copy-Item .tools/godot-*.txt,.tools/dotnet/ThirdPartyNotices.txt "$dest/licenses"
Copy-Item client/Media/Licenses/*.txt "$dest/licenses"
Copy-Item .tools/dotnet/LICENSE.txt "$dest/licenses/dotnet.txt"
Copy-Item "$(go env GOROOT)/LICENSE" "$dest/licenses/go.txt"
foreach($module in 'go.etcd.io/bbolt','golang.org/x/sys') {
    $modulePath=go -C server/player list -m -f '{{.Dir}}' $module
    if($LASTEXITCODE) {throw "Missing Go module: $module"}
    Copy-Item "$modulePath/LICENSE" "$dest/licenses/$($module.Replace('/','-')).txt"
}
foreach($dep in 'opt','cereal','search') {
    $source=if(Test-Path ".tools/$dep/LICENSE"){".tools/$dep"}else{"out/win/_deps/${dep}_src-src"}
    Copy-Item "$source/LICENSE" "$dest/licenses/$dep.txt"
}
Get-ChildItem out/deps/x64-ember/share -Filter copyright -File -Recurse | ForEach-Object {
    Copy-Item -LiteralPath $_.FullName -Destination "$dest/licenses/$($_.Directory.Name).txt"
}
Push-Location $dest
try {
    & ./ember_sim.exe fuzz 100 2
    if($LASTEXITCODE) {throw 'Runtime bundle test failed'}
} finally {Pop-Location}
$base=(Get-Item -LiteralPath $dest).FullName
Get-ChildItem -LiteralPath $base -File -Recurse | Sort-Object FullName | ForEach-Object {
    $relative=$_.FullName.Substring($base.Length+1).Replace('\','/')
    $hash=(Get-FileHash -Algorithm SHA256 -LiteralPath $_.FullName).Hash.ToLowerInvariant()
    "$hash  $relative"
} | Set-Content -Encoding utf8 -LiteralPath "$base/SHA256SUMS"
tar.exe -acf "$dest.zip" -C out $Name
if($LASTEXITCODE) {throw 'Packaging failed'}
Get-FileHash "$dest.zip"
