param([switch]$SkipExport, [string]$Name='hearthstonelike-win-x64', [switch]$IncludeShowcase, [switch]$Online)
$ErrorActionPreference='Stop'
Set-Location (Split-Path $PSScriptRoot)
. "$PSScriptRoot/env.ps1"
if($Online) {
    if($SkipExport -or $IncludeShowcase) {throw 'Online builds require a new export and use a single executable.'}
    if(!$PSBoundParameters.ContainsKey('Name')) {$Name='Emberfall-online-win-x64'}
}
if($Name -notmatch '^[A-Za-z0-9][A-Za-z0-9._-]+$') {throw 'Invalid release name'}
$dest="$root/out/$Name"
if((Test-Path $dest) -or (Test-Path "$dest.zip")) {throw 'Release already exists. Choose a new -Name.'}
$releaseOptions=@()
if($Online){$releaseOptions+='--online'}
python -B -X utf8 tools/export.py --check
if($LASTEXITCODE){throw 'Stale generated content'}
$sourceId=python -B -X utf8 tools/release.py identity
if($LASTEXITCODE){throw 'Cannot identify release inputs'}
python -B -X utf8 tools/release.py check @releaseOptions
if($LASTEXITCODE){throw 'Release inputs differ from the last successful build'}

function Export-Game($preset,$output,$artifacts) {
    New-Item (Split-Path $output) -ItemType Directory -Force | Out-Null
    $start=Get-Date
    $editor=$godot.Replace('_console.exe','.exe')
    $p=Start-Process $editor -WindowStyle Hidden -PassThru -ArgumentList "--headless --recovery-mode --single-threaded-scene --path client --export-release `"$preset`" ../$output" -RedirectStandardOutput out/export.log -RedirectStandardError out/export.err
    if(!$p.WaitForExit(240000)) {throw 'Godot export timed out. Check out/export.log and out/export.err.'}
    if($p.ExitCode) {throw 'Godot export failed; see out/export.err'}
    foreach($artifact in $artifacts) {
        if((Get-Item -LiteralPath $artifact).LastWriteTime -lt $start) {throw "Stale game export: $artifact"}
    }
}
function Complete-Package {
    python -B -X utf8 tools/release.py package --expect $sourceId --dest $dest @releaseOptions
    if($LASTEXITCODE){throw 'Cannot package stale binaries, desktop export or rules'}
    New-Item -Type Directory "$dest/licenses" | Out-Null
    Copy-Item .tools/godot-*.txt,.tools/dotnet/ThirdPartyNotices.txt "$dest/licenses"
    Copy-Item client/Media/Licenses/*.txt "$dest/licenses"
    Copy-Item .tools/dotnet/LICENSE.txt "$dest/licenses/dotnet.txt"
    if($Online) {Copy-Item out/deps/x64-ember/share/protobuf/copyright "$dest/licenses/protobuf.txt"}
    else {Add-ServerLicenses}
    $base=(Get-Item -LiteralPath $dest).FullName
    Get-ChildItem -LiteralPath $base -File -Recurse | Sort-Object FullName | ForEach-Object {
        $relative=$_.FullName.Substring($base.Length+1).Replace('\','/')
        $hash=(Get-FileHash -Algorithm SHA256 -LiteralPath $_.FullName).Hash.ToLowerInvariant()
        "$hash  $relative"
    } | Set-Content -Encoding utf8 -LiteralPath "$base/SHA256SUMS"
    [IO.Compression.ZipFile]::CreateFromDirectory($base,"$base.zip",[IO.Compression.CompressionLevel]::Optimal,$true,[Text.Encoding]::UTF8)
    Get-FileHash "$dest.zip"
}
function Add-ServerLicenses {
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
}
if($Online) {
    $exe="out/$Name/Emberfall.exe"
    Export-Game 'Windows Online' $exe @($exe)
    if((Get-ChildItem $dest -Force).Count -ne 1) {throw 'Expected a self-contained online executable'}
    Copy-Item docs_agent/联机说明.txt $dest
    Complete-Package
    return
}
if(!$SkipExport) {
    Export-Game 'Windows Desktop' 'out/game/hearthstonelike.exe' @('out/game/hearthstonelike.pck','out/game/data_hearthstonelike_windows_x86_64/hearthstonelike.dll')
    python -B -X utf8 tools/release.py export --expect $sourceId
    if($LASTEXITCODE){throw 'Cannot verify the desktop export'}
}
New-Item -Type Directory "$dest/config" | Out-Null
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
Push-Location $dest
try {
    & ./ember_sim.exe fuzz 100 2
    if($LASTEXITCODE) {throw 'Runtime bundle test failed'}
} finally {Pop-Location}
Complete-Package
