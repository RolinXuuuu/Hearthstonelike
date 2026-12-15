$ErrorActionPreference='Stop'
Set-Location (Split-Path $PSScriptRoot)
New-Item .tools,out -ItemType Directory -Force | Out-Null
function Get-Verified($Name,$Url,$Hash) {
    $file=".tools/$Name"
    if(!(Test-Path $file)) {
        curl.exe -fsSL --retry 3 $Url -o "$file.part"
        if ($LASTEXITCODE) {throw "Download failed: $Name"}
        Move-Item -LiteralPath "$file.part" -Destination $file
    }
    $algo=if($Hash.Length -eq 128){'SHA512'}else{'SHA256'}
    if((Get-FileHash $file -Algorithm $algo).Hash -ne $Hash) {throw "Integrity check failed: $Name"}
}
function Unpack($Archive,$Folder) {
    New-Item $Folder -ItemType Directory -Force | Out-Null
    tar.exe -xf ".tools/$Archive" -C $Folder
    if ($LASTEXITCODE) {throw "Unpack failed: $Archive"}
}
$base='https://github.com/godotengine/godot-builds/releases/download/4.8-stable/Godot_v4.8-stable_mono'
if(!(Test-Path .tools/dotnet/dotnet.exe)) {
    Get-Verified sdk.zip 'https://builds.dotnet.microsoft.com/dotnet/Sdk/10.0.405/dotnet-sdk-10.0.405-win-x64.zip' 'D88229E853E254122027AF63A802D62BBC70E3E83779B1A7ADFEBB00DEF9C794'
    Unpack sdk.zip .tools/dotnet
}
if(!(Test-Path .tools/luban/Luban/Luban.dll)) {
    Get-Verified Luban.7z 'https://github.com/focus-creative-games/luban/releases/download/v5.2.0/Luban.7z' '7C03DE9736C52BC5603B6E6ABEDB06C5BFAE839BDCBAC6710867A343E0096B95'
    Unpack Luban.7z .tools/luban
}
if(!(Test-Path .tools/templates/windows_release_x86_64.exe)) {
    Get-Verified templates.tpz "${base}_export_templates.tpz" 'F2C760514F465D963BD50A213E3F13C8EAC1DD225CD2ED1985F854E80FF79CFD'
    tar.exe -xf .tools/templates.tpz -C .tools templates/version.txt templates/windows_release_x86_64.exe templates/windows_release_x86_64_console.exe
    if($LASTEXITCODE) {throw 'Template extraction failed'}
}
if(!(Test-Path .tools/editor/Godot_v4.8-stable_mono_win64_console.exe)) {
    Get-Verified godot.zip "${base}_win64.zip" '949d5e8cb5c6e59d6c62ba925e41eb944500a11f5bf3f1959bfc6adf7b416b61229814de9a9ab6f834f40db6324c7a7dd76c16bdd631a7829d1e128c234fca79'
    New-Item .tools/editor -ItemType Directory -Force | Out-Null
    tar.exe -xf .tools/godot.zip -C .tools/editor --strip-components 1
    if($LASTEXITCODE) {throw 'Editor extraction failed'}
    New-Item .tools/editor/_sc_ -ItemType File -Force | Out-Null
}
Get-Verified godot-license.txt 'https://raw.githubusercontent.com/godotengine/godot/4.8-stable/LICENSE.txt' 'B0435E3B3E4E55238F05F4B306F30524A1B2E20147810D436EAA554FA6855C80'
Get-Verified godot-copyright.txt 'https://raw.githubusercontent.com/godotengine/godot/4.8-stable/COPYRIGHT.txt' '6ACD88CFABBCDCA0E435CB90B2F90145E06BDD84231B63A420A9EE3585F1A07A'
. "$PSScriptRoot/env.ps1"
dotnet restore client/hearthstonelike.csproj -p:Configuration=ExportRelease -r win-x64 --locked-mode
if($LASTEXITCODE) {throw 'Export restore failed'}
dotnet restore client/hearthstonelike.csproj --locked-mode
if($LASTEXITCODE) {throw 'Client restore failed'}
dotnet restore tests/client/ClientTests.csproj --locked-mode
if($LASTEXITCODE) {throw 'Test restore failed'}
