param([string]$Blender=$env:BLENDER, [string[]]$Only=@())
$ErrorActionPreference='Stop'
if(!$Blender) {
    $Blender=(Get-ChildItem -Path "$env:ProgramFiles\Blender Foundation\Blender *\blender.exe" |
        Sort-Object { $_.VersionInfo.FileVersionRaw } -Descending | Select-Object -First 1).FullName
}
if(!$Blender) {throw 'Set BLENDER to blender.exe'}
if((Split-Path $Blender -Leaf) -eq 'blender-launcher.exe') { $Blender=Join-Path (Split-Path $Blender) 'blender.exe' }
& $Blender --background --factory-startup --python-exit-code 1 --python "$PSScriptRoot/forge.py" -- @Only
if($LASTEXITCODE) { throw 'Blender export failed' }
