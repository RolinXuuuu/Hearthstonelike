param([Parameter(Mandatory)][string]$Zip,[ValidateRange(1,100)][int]$FieldRuns=1)
$ErrorActionPreference='Stop'
$zipFile=Get-Item -LiteralPath $Zip
$folder=Join-Path $zipFile.DirectoryName ("check-"+[Guid]::NewGuid().ToString('N').Substring(0,10))
$original=$env:APPDATA
Expand-Archive -LiteralPath $zipFile.FullName -DestinationPath $folder
$release=Join-Path $folder $zipFile.BaseName
foreach($required in 'Play.cmd','Play.md','release.json','SHA256SUMS','hearthstonelike.exe','hearthstonelike.pck','ember_server.exe','ember_player.exe','ember_sim.exe',
                     'data_hearthstonelike_windows_x86_64/hearthstonelike.dll','config/roster.json') {
    if(!(Test-Path -LiteralPath (Join-Path $release $required))){throw "No $required"}
}
if((Test-Path "$release/Showcase.cmd") -or (Select-String -LiteralPath "$release/Play.md" -Pattern 'Showcase\.cmd')) {
    throw 'Development launcher included in the player package'
}
$expected=@{}
foreach($line in Get-Content -LiteralPath "$release/SHA256SUMS" -Encoding utf8) {
    if($line -notmatch '^([0-9a-f]{64})  (.+)$' -or $expected.ContainsKey($Matches[2])) {throw "Invalid checksum entry: $line"}
    $expected.Add($Matches[2],$Matches[1])
}
$files=Get-ChildItem -LiteralPath $release -Recurse -File | Where-Object FullName -ne (Join-Path $release 'SHA256SUMS')
foreach($item in $files) {
    $relative=$item.FullName.Substring($release.Length+1).Replace('\','/')
    if($expected[$relative] -ne (Get-FileHash -LiteralPath $item.FullName -Algorithm SHA256).Hash) {throw "Invalid file: $relative"}
    $expected.Remove($relative)
}
if($expected.Count){throw "Missing files: $($expected.Keys -join ', ')"}
$stamp=Get-Content -Encoding utf8 -LiteralPath "$release/release.json" -Raw | ConvertFrom-Json
if($stamp.mode -ne 'local' -or $stamp.source -notmatch '^[0-9a-f]{64}$') {throw 'Missing local build identity'}
foreach($section in 'services','runtime','client') {
    if(!$stamp.$section){throw "Missing release group: $section"}
    foreach($entry in $stamp.$section.PSObject.Properties) {
        $file=Join-Path $release $entry.Name
        if($entry.Value -ne (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash){throw "Release mismatch: $($entry.Name)"}
    }
}
$roster=Get-Content -Encoding utf8 -LiteralPath "$release/config/roster.json" -Raw | ConvertFrom-Json
if($roster.cards.Count -ne 673 -or $roster.classes.Count -ne 11 -or ($roster.classes.id | Sort-Object -Unique).Count -ne 11 -or
    ($roster.classes | Where-Object {$_.deck.Count -ne 30})) {throw 'Invalid starter content'}
Write-Host "PASS $($files.Count) file digests, 11 classes, 11 decks, 673 card definitions"
function Start-Client([string]$scene,[string]$flags) {
    $log=Join-Path $folder "$scene.log"
    $options="--verbose --resolution 1600x900 --log-file `"$log`" -- --server=ws://127.0.0.1:$port $flags"
    $game=Start-Process -FilePath "$release/hearthstonelike.exe" -WorkingDirectory $release -ArgumentList $options -WindowStyle Hidden -PassThru `
        -RedirectStandardError "$folder/$scene.err" -RedirectStandardOutput "$folder/$scene.stdout"
    if(!$game.WaitForExit(125000)) {
        Stop-Process -Id $game.Id
        throw "Game timed out: $log"
    }
    $game.WaitForExit()
    if($game.ExitCode -or (Select-String -LiteralPath $log,"$folder/$scene.err" -Pattern 'ERROR:|leaked at exit')) {
        throw "Game failed, exit=$($game.ExitCode): $log"
    }
    Write-Host "PASS $scene exit=$($game.ExitCode) pid=$($game.Id)"
}
$probe=[Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback,0)
$probe.Start()
$port=$probe.LocalEndpoint.Port
$probe.Stop()
$server=Start-Process -FilePath "$release/ember_server.exe" -WorkingDirectory $release -WindowStyle Hidden -PassThru `
    -ArgumentList "--port $port --metrics 0 --replays replays" -RedirectStandardOutput "$folder/room.log" -RedirectStandardError "$folder/room.err"
try {
    $env:APPDATA=(New-Item -ItemType Directory -Path "$folder/profile").FullName
    # A field capture disconnects mid-match. Its room can archive up to 90 s later.
    # Verify autoplay before opening any such rooms, never by file modification time.
    $before=@(Get-ChildItem "$release/replays" -Filter '*.json' -File -ErrorAction SilentlyContinue).Name
    Start-Client 'match' '--autoplay --animate'
    $summary=Get-Content -Raw -LiteralPath "$folder/match.log"
    if($summary -notmatch 'match complete (\d+) steps hero=(\d+) opponent=(\d+) winner=([012])\b') {
        throw "No completed client match: $folder"
    }
    $steps,$hero,$opponent,$winner=$Matches[1],$Matches[2],$Matches[3],$Matches[4]
    $records=@(Get-ChildItem "$release/replays" -Filter '*.json' -File | Where-Object Name -NotIn $before)
    if($records.Count -ne 1){throw "Expected exactly one practice replay: $folder"}
    $record=$records[0]
    $data=Get-Content -Raw -LiteralPath $record.FullName | ConvertFrom-Json
    foreach($key in 'engine','protocol','snapshot','content','rosterVersion') {
        if($data.$key -ne $stamp.versions.$key){throw "Replay contract mismatch: $key"}
    }
    if(!$data.steps.Count -or $data.steps.Count -ne $steps -or $data.factions[0] -ne $hero -or $data.factions[1] -ne $opponent) {
        throw "Replay and client disagree: $record"
    }
    foreach($step in $data.steps) {
        if($step[7] -notin 'beam','human' -or $step[1] -eq 7){throw "Unexpected fallback or concession in $record"}
    }
    # Field 8 is the post-command state hash. Field 9 is the event hash.
    $hash=$data.steps[-1][8]
    Push-Location $release
    try {
        $result=& ./ember_sim.exe replay $record.FullName -1 "$folder/final.bin" . | Tee-Object -FilePath "$folder/replay.log"
        if($LASTEXITCODE -or $hash -notmatch '^[0-9a-f]{64}$' -or $result[-1] -ne "verified steps=$steps winner=$winner hash=$hash") {
            throw "Replay verification failed: $folder"
        }
        Write-Host "PASS $($record.Name) hero=$hero opponent=$opponent $($result[-1])"
    } finally {Pop-Location}
    for($run=0;$run -le $FieldRuns;$run++) {
        $scene=if($run -eq 0){'home'}else{'field'}
        $sample=if($run -le 1){$scene}else{"field-$run"}
        $image=Join-Path $folder "$sample.png"
        Start-Client $sample "--scene=$scene `"--capture=$image`""
        if((Get-Item -LiteralPath $image).Length -lt 50000){throw "Empty game capture: $scene"}
    }
    Write-Host "PASS extracted release: $folder"
    Get-FileHash -LiteralPath $zipFile.FullName
} finally {
    $env:APPDATA=$original
    if(!$server.HasExited){Stop-Process -Id $server.Id}
}
