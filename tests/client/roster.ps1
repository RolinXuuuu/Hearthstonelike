param([int[]]$Heroes=(1..11),[switch]$Record,[switch]$Animate,[string]$Resolution='1600x900',
      [string]$Bin='out/win',[string]$Report='', [switch]$Headless)
$ErrorActionPreference='Stop'
Set-Location (Join-Path $PSScriptRoot '../..')
. ./tools/env.ps1
$run=if($Report){$Report}else{"out/desktop-"+[Guid]::NewGuid().ToString('N').Substring(0,10)}
$binary=(Resolve-Path -LiteralPath $Bin).Path
if($Headless -and $Record){throw 'Recording requires a renderer'}
$dir=(New-Item -ItemType Directory -Path $run).FullName
$original=$env:APPDATA
$probe=[Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback,0)
$probe.Start()
$port=$probe.LocalEndpoint.Port
$probe.Stop()
$server=Start-Process -FilePath "$binary/ember_server.exe" -WindowStyle Hidden -PassThru `
    -ArgumentList "--port $port --metrics 0 --replays `"$dir/replays`"" -RedirectStandardOutput "$dir/room.log" -RedirectStandardError "$dir/room.err"
try {
    $env:APPDATA=(New-Item -ItemType Directory -Path "$dir/profile").FullName
    Write-Host "Desktop run: $dir"
    foreach($hero in $Heroes) {
        $log="$dir/class-$hero.log"
        $argsList=@('--path','client','--resolution',$Resolution,'--log-file',"`"$log`"")
        if($Headless){$argsList+='--headless'}
        if($Record){$argsList+=@('--write-movie',"`"$dir/class-$hero.avi`"",'--fixed-fps','30')}
        $argsList+=@('--','--autoplay',"--hero=$hero","--server=ws://127.0.0.1:$port")
        if($Animate -or $Record){$argsList+='--animate'}
        $before=@(Get-ChildItem "$dir/replays" -Filter '*.json' -File -ErrorAction SilentlyContinue).Name
        $game=Start-Process -FilePath $godot -WindowStyle Hidden -PassThru -ArgumentList $argsList
        if(!$game.WaitForExit(360000)) {
            Stop-Process -Id $game.Id
            throw "Timed out: $log"
        }
        $output=Get-Content -Raw -LiteralPath $log
        if($game.ExitCode -or $output -match 'ERROR:' -or $output -notmatch "match complete (\d+) steps hero=$hero opponent=(\d+) winner=(\d+)") {
            throw "Client failed for class $hero, see $log"
        }
        $steps,$opponent,$winner=$Matches[1],$Matches[2],$Matches[3]
        $new=@(Get-ChildItem "$dir/replays" -Filter '*.json' -File | Where-Object { $_.Name -notin $before })
        if($new.Count -ne 1){throw "Expected one replay for class $hero"}
        $data=Get-Content -Raw -LiteralPath $new[0].FullName | ConvertFrom-Json
        if($data.factions[0] -ne $hero -or $data.factions[1] -ne $opponent -or $data.steps.Count -ne $steps){throw "Unexpected match for class $hero"}
        $result=& "$binary/ember_sim.exe" replay $new[0].FullName
        if($LASTEXITCODE -or $result[-1] -notmatch "verified steps=$steps winner=$winner "){throw "Replay mismatch for class $hero"}
        "PASS hero=$hero opponent=$opponent $($result[-1])" | Tee-Object -FilePath "$dir/results.log" -Append
    }
} finally {
    $env:APPDATA=$original
    if(!$server.HasExited){Stop-Process -Id $server.Id}
}
