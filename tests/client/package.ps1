param([Parameter(Mandatory)][string]$Zip)
$ErrorActionPreference='Stop'
$zipFile=Get-Item -LiteralPath $Zip
$folder=Join-Path $zipFile.DirectoryName ("check-"+[Guid]::NewGuid().ToString('N').Substring(0,10))
$original=$env:APPDATA
Expand-Archive -LiteralPath $zipFile.FullName -DestinationPath $folder
$release=Join-Path $folder $zipFile.BaseName
foreach($required in 'Play.cmd','hearthstonelike.exe','hearthstonelike.pck','ember_server.exe','ember_sim.exe',
                     'data_hearthstonelike_windows_x86_64/hearthstonelike.dll','config/roster.json') {
    if(!(Test-Path -LiteralPath (Join-Path $release $required))){throw "No $required"}
}
function Start-Client([string]$scene,[string]$flags) {
    $log=Join-Path $folder "$scene.log"
    $options="--resolution 1600x900 --log-file `"$log`" -- --server=ws://127.0.0.1:$port $flags"
    $game=Start-Process -FilePath "$release/hearthstonelike.exe" -WorkingDirectory $release -ArgumentList $options -WindowStyle Hidden -PassThru
    if(!$game.WaitForExit(125000)) {
        Stop-Process -Id $game.Id
        throw "Game timed out: $log"
    }
    if($game.ExitCode -or (Select-String -LiteralPath $log -Pattern 'ERROR:')) {throw "Game failed: $log"}
    Write-Host "PASS $scene"
}
$probe=[Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback,0)
$probe.Start()
$port=$probe.LocalEndpoint.Port
$probe.Stop()
$server=Start-Process -FilePath "$release/ember_server.exe" -WorkingDirectory $release -WindowStyle Hidden -PassThru `
    -ArgumentList "--port $port --metrics 0 --replays replays" -RedirectStandardOutput "$folder/room.log" -RedirectStandardError "$folder/room.err"
try {
    $env:APPDATA=(New-Item -ItemType Directory -Path "$folder/profile").FullName
    foreach($scene in 'home','field') {
        $image=Join-Path $folder "$scene.png"
        Start-Client $scene "--scene=$scene `"--capture=$image`""
        if((Get-Item -LiteralPath $image).Length -lt 50000){throw "Empty game capture: $scene"}
    }
    $before=@(Get-ChildItem "$release/replays" -Filter '*.json' -File -ErrorAction SilentlyContinue).Name
    Start-Client 'match' '--autoplay --animate'
    $record=Get-ChildItem "$release/replays" -Filter '*.json' -File | Where-Object Name -NotIn $before | Sort-Object LastWriteTime -Descending | Select-Object -First 1
    if(!$record){throw "No new replay: $folder"}
    Push-Location $release
    try {
        & ./ember_sim.exe replay $record.FullName -1 "$folder/final.bin" . | Tee-Object -FilePath "$folder/replay.log"
        if($LASTEXITCODE){throw 'Replay failed'}
    } finally {Pop-Location}
    Write-Host "PASS extracted release: $folder"
    Get-FileHash -LiteralPath $zipFile.FullName
} finally {
    $env:APPDATA=$original
    if(!$server.HasExited){Stop-Process -Id $server.Id}
}
