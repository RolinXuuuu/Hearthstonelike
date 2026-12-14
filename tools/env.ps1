$root=Split-Path $PSScriptRoot
if(Test-Path "$root\.tools\dotnet\dotnet.exe") {
    $env:DOTNET_ROOT="$root\.tools\dotnet"
    $env:PATH="$env:DOTNET_ROOT;$env:PATH"
}
$godot="$root\Godot_v4.8-stable_mono_win64\Godot_v4.8-stable_mono_win64_console.exe"
if(Test-Path "$root/.tools/editor/Godot_v4.8-stable_mono_win64_console.exe") {
    $godot="$root/.tools/editor/Godot_v4.8-stable_mono_win64_console.exe"
}
$env:DOTNET_CLI_TELEMETRY_OPTOUT='1'
