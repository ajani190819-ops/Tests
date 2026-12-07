# Execute actual PS5.1 options/source lifecycle with only device/session factories
# replaced. No camera, microphone, playback, input hooks, UI or owner files.
param([string]$Root = (Split-Path -Parent $PSScriptRoot))
$ErrorActionPreference='Stop'
function Check-Alive([bool]$condition,[string]$message) { if (-not $condition) { throw ('Alive PS: ' + $message) } }
$tokens=$null;$errors=$null
$ast=[Management.Automation.Language.Parser]::ParseFile((Join-Path $Root 'keyboard-lighting/Aura-Background.ps1'),[ref]$tokens,[ref]$errors)
Check-Alive (-not $errors) 'source parse'
foreach ($name in 'Set-AliveOptions','Load-AlivePreferences','Apply-LiveTheme','Need-Audio','Need-Screen','Sync-AliveSources','Stop-AliveSources') {
    $match=@($ast.FindAll({param($n) $n -is [Management.Automation.Language.FunctionDefinitionAst] -and $n.Name -eq $name}.GetNewClosure(),$true))
    Check-Alive ($match.Count -eq 1) ('missing function ' + $name)
    $text=$match[0].Extent.Text.Replace('function '+$name,'function script:'+$name)
    if ($name -eq 'Sync-AliveSources') {
        $text=$text.Replace('New-Object RoomCamera','New-TestRoomCamera').Replace('New-Object AudioCap -ArgumentList $true','New-TestMicrophone').Replace('New-Object HeadWorker','New-TestHeadWorker')
        $text=$text.Replace('[SensorSession]::Allowed()','$script:TestSessionAllowed').Replace('[AuraPowerWatch]::SensorsPaused','$script:TestSessionPaused')
    }
    . ([scriptblock]::Create($text))
}
$trayAst=[Management.Automation.Language.Parser]::ParseFile((Join-Path $Root 'keyboard-lighting/Tray.ps1'),[ref]$tokens,[ref]$errors)
Check-Alive (-not $errors) 'legacy source parse'
$reader=@($trayAst.FindAll({param($n) $n -is [Management.Automation.Language.FunctionDefinitionAst] -and $n.Name -eq 'Get-AliveStatus'},$true))
Check-Alive ($reader.Count -eq 1) 'missing legacy numeric status reader'
. ([scriptblock]::Create($reader[0].Extent.Text))
function New-TestRoomCamera {
    $o=[pscustomobject]@{Stopped=$false;Status='opening';Latest=$null;Tracker=$null}
    $o | Add-Member ScriptMethod Start {
        $script:CameraStarts++
        if ($script:FailCamera) { $this.Stopped=$true;$this.Status='unavailable';return }
        $this.Status='active';$this.Latest=New-Object RoomSample -ArgumentList 0.4,0.5,0,0,0,([RoomCamera]::Clock())
    }
    $o | Add-Member ScriptMethod Stop {
        $script:CameraStops++;$this.Latest=$null;$this.Stopped=-not $script:SlowCameraClose;$this.Status='stopping'
    }
    return $o
}
function New-TestHeadWorker {
    $o=[pscustomobject]@{Stopped=$false;Closing=$false;State=1;Latest=$null}
    $o | Add-Member ScriptMethod Start {$script:HeadStarts++;$this.State=2}
    $o | Add-Member ScriptMethod Stop {
        $script:HeadStops++;$this.Latest=$null;$this.Closing=$true;$this.Stopped=-not $script:SlowHeadClose
        $this.State=if($this.Stopped){0}else{6}
    }
    return $o
}
function New-TestMicrophone {
    $o=[pscustomobject]@{Stopped=$false;Ok=$false;Status='opening'}
    $o | Add-Member ScriptMethod Start {$script:MicStarts++;$this.Ok=-not $script:FailMicrophone;$this.Stopped=$script:FailMicrophone;$this.Status=if($this.Ok){'active'}else{'unavailable'};return $true}
    $o | Add-Member ScriptMethod Stop {$script:MicStops++;$this.Ok=$false;$this.Stopped=-not $script:SlowMicClose;$this.Status=if($this.Stopped){'off'}else{'stopping'}}
    return $o
}
function Sync-Sources2 {
    param($audio,$screen)
    $script:SourceSyncs++
    $script:AudioDemand=$audio;$script:ScreenDemand=$screen
    if ($audio) {$script:Audio=[pscustomobject]@{Ok=$true;Stopped=$false;Status='active'}} else {$script:Audio=$null}
}
function Poll-TestInputs {
    $script:NextSensorPoll=[DateTime]::MinValue;$script:NextSensorStatus=[DateTime]::MinValue
    Sync-AliveSources
}
# Execute only the actual pre-Start source-demand statements, never startup I/O.
$engineText=[IO.File]::ReadAllText((Join-Path $Root 'keyboard-lighting/Aura-Background.ps1'))
$startupAt=$engineText.IndexOf('$aud = @(')
$startupEnd=$engineText.IndexOf('$eng.Start()', $startupAt)
Check-Alive ($startupAt -ge 0 -and $startupEnd -gt $startupAt) 'startup demand seam drifted'
$startupDemand=[scriptblock]::Create($engineText.Substring($startupAt,$startupEnd-$startupAt))
$script:SourceSyncs=0;$script:ScreenDemand=$false
$folder=Join-Path ([IO.Path]::GetTempPath()) ('lighting-alive-state-'+[guid]::NewGuid().ToString('N'))
$beforeLocal=$env:LOCALAPPDATA
[void][IO.Directory]::CreateDirectory((Join-Path $folder 'KeyboardLighting'))
try {
    $env:LOCALAPPDATA=$folder
    $script:HeadTracker=$null;$script:RoomCamera=$null;$script:Microphone=$null;$script:Audio=$null;$script:Screen=$null
    $script:NextCameraTry=$script:NextMicrophoneTry=$script:NextPlaybackTry=[DateTime]::MinValue
    $script:AliveAudioDemand=$script:AliveScreenDemand=$script:CameraWanted=$script:MicrophoneWanted=$false
    $script:HeadStarts=$script:HeadStops=0;$script:SlowHeadClose=$false
    $script:CameraStarts=$script:CameraStops=$script:MicStarts=$script:MicStops=0
    $script:FailCamera=$script:FailMicrophone=$script:SlowCameraClose=$script:SlowMicClose=$false
    $script:TestSessionAllowed=$true;$script:TestSessionPaused=$false
    $z0=[pscustomobject]@{Effect='alive';Enabled=$true;Master=0.565;Brightness=0.77;LiveFlags=4;Speed=0.5}
    $z1=[pscustomobject]@{Effect='gradient';Enabled=$true;Master=0.565;Brightness=0.23;LiveFlags=16;Speed=1.75}
    $eng=[pscustomobject]@{Groups=@($z0,$z1);Inputs=(New-Object AliveOptions);Camera=$null;Head=$null;HeadPaused=$false;Microphone=$null;RoomFactor=1.0;AliveMood=0;AliveKeysMode=1;AliveBarMode=3;Sys=$null;AliveActivity=0.6;AliveSound=0.3;AliveMovement=0.2;DitherMode=0;RequestedFps=144}
    $script:LiveLevel=565
    $panelPath=Join-Path $folder 'saved-panel.json'
    [IO.File]::WriteAllText($panelPath,'{"Brightness":1,"MasterLevel":10,"Smooth":true,"Inputs":{"Camera":true,"Microphone":true,"Floor":90,"Ceiling":20}}')
    Load-AlivePreferences $panelPath
    Check-Alive ($eng.Inputs.Camera -and $eng.Inputs.Microphone -and $eng.Inputs.Floor -eq 20) 'restart lost opt-in options or failed to normalize limits'
    Check-Alive ($script:LiveLevel -eq 565 -and $z0.Master -eq 0.565 -and $eng.DitherMode -eq 0) 'restart preferences changed master or policy'
    Check-Alive (-not $eng.Inputs.HeadTracking) 'old camera consent silently enabled face detection'
    [IO.File]::WriteAllText($panelPath,'{"Inputs":')
    Load-AlivePreferences $panelPath
    Check-Alive (-not $eng.Inputs.Camera -and -not $eng.Inputs.Microphone) 'malformed startup preferences granted consent'
    Set-AliveOptions ([pscustomobject]@{Inputs=[pscustomobject]@{Camera='true';Microphone='false';Playback=1;AutoBrightness='true';HeadTracking='true'}})
    Check-Alive (-not $eng.Inputs.Camera -and -not $eng.Inputs.Microphone -and -not $eng.Inputs.Playback -and -not $eng.Inputs.AutoBrightness) 'string/numeric consent accepted'
    Check-Alive (-not $eng.Inputs.HeadTracking) 'string face-position consent accepted'
    Set-AliveOptions ([pscustomobject]@{Inputs=[pscustomobject]@{Clock=$false;NightStart=1;NightEnd=9;BarFront=125}})
    Check-Alive (-not $eng.Inputs.Clock -and $eng.Inputs.NightStart -eq 1 -and $eng.Inputs.NightEnd -eq 9 -and $eng.Inputs.BarFront -eq 125) 'behaviour options not applied'
    Set-AliveOptions ([pscustomobject]@{Inputs=[pscustomobject]@{Clock='true';NightStart=24;NightEnd=-1;BarFront=1000}})
    Check-Alive (-not $eng.Inputs.Clock -and $eng.Inputs.NightStart -eq 23 -and $eng.Inputs.NightEnd -eq 7 -and $eng.Inputs.BarFront -eq 500) 'invalid behaviour options not safely defaulted'
    Set-AliveOptions ([pscustomobject]@{Inputs=[pscustomobject]@{NightStart=0;NightEnd=23;BarFront=999}})
    Check-Alive ($eng.Inputs.Clock -and $eng.Inputs.NightStart -eq 0 -and $eng.Inputs.NightEnd -eq 23 -and $eng.Inputs.BarFront -eq 999) 'behaviour bounds or default clock lost'
    Poll-TestInputs
    Check-Alive ($script:CameraStarts -eq 0 -and $script:MicStarts -eq 0) 'default/invalid preferences acquired devices'
    $before=ConvertTo-Json -InputObject $eng.Groups -Depth 8 -Compress
    Apply-LiveTheme ([pscustomobject]@{Inputs=[pscustomobject]@{Camera=$true;Microphone=$true;Playback=$true}})
    Check-Alive ($script:LiveLevel -eq 565 -and $eng.DitherMode -eq 0 -and $eng.RequestedFps -eq 144) 'sensor-only apply changed master/policy/rate'
    Check-Alive ((ConvertTo-Json -InputObject $eng.Groups -Depth 8 -Compress) -ceq $before) 'sensor-only apply changed zone choices'
    Poll-TestInputs;Poll-TestInputs
    Check-Alive ($script:CameraStarts -eq 1 -and $script:MicStarts -eq 1 -and $script:AudioDemand) 'all independently enabled sources did not start once'
    $statusPath=Join-Path $folder 'KeyboardLighting\sensor-status.json'
    $status=Get-Content -LiteralPath $statusPath -Raw | ConvertFrom-Json
    Check-Alive ($status.CameraState -eq 3 -and $status.MicState -eq 3 -and $status.Light -eq 400) 'active numeric status missing'
    Check-Alive (@($status.PSObject.Properties).Count -eq 11 -and $status.Activity -eq 600 -and $status.Sound -eq 300 -and $status.Movement -eq 200) 'status lost relative input meters or contains non-summary fields'
    Check-Alive ($status.KeysMode -eq 1 -and $status.BarMode -eq 3) 'neural behaviour IDs lost or confused with old Context'
    $validStatus=[IO.File]::ReadAllText($statusPath)
    Check-Alive ($null -ne (Get-AliveStatus $statusPath)) 'legacy rejected current numeric response meters'
    foreach ($field in 'Activity','Sound','Movement') {
        foreach ($bad in @(-1,1001,'500',0.5,$true,$null)) {
            $candidate=$validStatus | ConvertFrom-Json
            $candidate.$field=$bad
            [IO.File]::WriteAllText($statusPath,($candidate | ConvertTo-Json -Compress))
            Check-Alive ($null -eq (Get-AliveStatus $statusPath)) ('legacy accepted invalid meter ' + $field)
        }
    }
    [IO.File]::WriteAllText($statusPath,$validStatus)
    [IO.File]::SetLastWriteTimeUtc($statusPath,[DateTime]::UtcNow.AddSeconds(-6))
    Check-Alive ($null -eq (Get-AliveStatus $statusPath)) 'legacy retained stale response'
    [IO.File]::SetLastWriteTimeUtc($statusPath,[DateTime]::UtcNow.AddSeconds(6))
    Check-Alive ($null -eq (Get-AliveStatus $statusPath)) 'legacy accepted future response'
    [IO.File]::SetLastWriteTimeUtc($statusPath,[DateTime]::UtcNow)
    $eng.Inputs.Microphone=$false;Poll-TestInputs
    Check-Alive ($script:MicStops -eq 1 -and $null -eq $eng.Microphone -and $script:CameraStarts -eq 1) 'mic opt-out affected another source'
    $z0.Effect='gradient';Poll-TestInputs
    Check-Alive ($script:CameraStops -eq 1 -and $null -eq $eng.Camera -and -not $script:AudioDemand -and $eng.Inputs.Camera) 'unused input retained or preferences reset'
    $eng.Inputs.AutoBrightness=$true;Poll-TestInputs
    Check-Alive ($script:CameraStarts -eq 2 -and $script:MicStarts -eq 1) 'automatic brightness requires Alive or starts mic'
    $z0.Master=$z1.Master=0;Poll-TestInputs
    Check-Alive ($script:CameraStops -eq 2 -and $null -eq $eng.Camera) 'manual zero did not stop capture'
    $z0.Master=$z1.Master=0.565;$z0.Effect='alive';$eng.Inputs.Microphone=$true;Poll-TestInputs
    # PowerShell variable names are case-insensitive. Snapshot names must not
    # alias the live script:MicStarts counter in this script scope.
    $beforeCameraCount=$script:CameraStarts;$beforeMicCount=$script:MicStarts
    $script:TestSessionAllowed=$false;Poll-TestInputs
    Check-Alive ($null -eq $eng.Camera -and $null -eq $eng.Microphone -and -not $script:AudioDemand) 'locked/disconnected session retained optional input'
    Poll-TestInputs
    Check-Alive ($script:CameraStarts -eq $beforeCameraCount -and $script:MicStarts -eq $beforeMicCount) 'paused capture retried'
    $script:TestSessionAllowed=$true;$script:TestSessionPaused=$true;Poll-TestInputs
    Check-Alive ($script:CameraStarts -eq $beforeCameraCount -and $script:MicStarts -eq $beforeMicCount) 'power/session event pause ignored'
    $script:TestSessionPaused=$false;Poll-TestInputs
    Check-Alive ($script:CameraStarts -eq ($beforeCameraCount+1) -and $script:MicStarts -eq ($beforeMicCount+1)) 'resume lost opted-in inputs'
    # A closing driver is retained until finished; never overlap two captures.
    $script:SlowCameraClose=$true;$eng.Inputs.Camera=$false;Poll-TestInputs
    $beforeCameraCount=$script:CameraStarts
    Check-Alive ($null -eq $eng.Camera -and -not $script:RoomCamera.Stopped) 'slow camera close not detached'
    $stopping=Get-Content -LiteralPath $statusPath -Raw | ConvertFrom-Json
    Check-Alive ($stopping.CameraState -eq 6 -and $stopping.Light -eq -1) 'unchecked camera falsely showed Off before release'
    $beforeStopCount=$script:CameraStops;Poll-TestInputs
    Check-Alive ($script:CameraStops -eq $beforeStopCount) 'same slow camera stop was repeatedly waited on'
    $eng.Inputs.Camera=$true;Poll-TestInputs
    Check-Alive ($script:CameraStarts -eq $beforeCameraCount -and $null -eq $eng.Camera) 'closing camera overlapped'
    $script:SlowCameraClose=$false;$script:RoomCamera.Stopped=$true;Poll-TestInputs
    Check-Alive ($script:CameraStarts -eq ($beforeCameraCount+1)) 'closed camera never restarted'
    $script:SlowMicClose=$true;$eng.Inputs.Microphone=$false;Poll-TestInputs
    $stopping=Get-Content -LiteralPath $statusPath -Raw | ConvertFrom-Json
    Check-Alive ($stopping.MicState -eq 6 -and $null -eq $eng.Microphone -and -not $script:Microphone.Stopped) 'unchecked microphone falsely showed Off before release'
    $beforeStopCount=$script:MicStops;$beforeMicCount=$script:MicStarts;Poll-TestInputs
    Check-Alive ($script:MicStops -eq $beforeStopCount) 'same slow microphone stop was repeatedly waited on'
    $eng.Inputs.Microphone=$true;Poll-TestInputs
    Check-Alive ($script:MicStarts -eq $beforeMicCount -and $null -eq $eng.Microphone) 'closing microphone was overlapped'
    $script:SlowMicClose=$false;$script:Microphone.Stopped=$true;Poll-TestInputs
    Check-Alive ($script:MicStarts -eq ($beforeMicCount+1)) 'closed microphone never restarted'
    # Separate head opt-in, shared camera lease, stopping/non-overlap and lock.
    $eng.Inputs.HeadTracking=$true;Poll-TestInputs
    Check-Alive ($script:HeadStarts -eq 1 -and $null -ne $eng.Head -and $script:RoomCamera.Tracker -eq $script:HeadTracker) 'head detector not attached to existing permitted camera'
    $beforeCameraCount=$script:CameraStarts
    $script:HeadTracker.State=3;$script:HeadTracker.Latest=New-Object HeadSample -ArgumentList 0.2,0.4,0.2,0.3,([RoomCamera]::Clock()),1,$true
    Poll-TestInputs;$status=Get-Content -LiteralPath $statusPath -Raw | ConvertFrom-Json
    Check-Alive ($status.HeadState -eq 3 -and $script:CameraStarts -eq $beforeCameraCount) 'head state missing or second camera opened'
    $script:HeadTracker.Latest=New-Object HeadSample -ArgumentList 0.2,0.4,0.2,0.3,([RoomCamera]::Clock()-0.8),1,$true
    Poll-TestInputs;$status=Get-Content -LiteralPath $statusPath -Raw | ConvertFrom-Json
    Check-Alive ($status.HeadState -eq 8) 'stale face reported tracked'
    $wasAutomatic=$eng.Inputs.AutoBrightness;$z0.Effect='gradient';$eng.Inputs.AutoBrightness=$true;Poll-TestInputs
    $status=Get-Content -LiteralPath $statusPath -Raw | ConvertFrom-Json
    Check-Alive ($status.HeadState -eq 5 -and $eng.HeadPaused -and $null -eq $script:HeadTracker -and $script:CameraStarts -eq $beforeCameraCount) 'room-only camera reported active/unavailable face instead of paused'
    $z0.Effect='alive';$eng.Inputs.AutoBrightness=$wasAutomatic;Poll-TestInputs
    $headStartCount=$script:HeadStarts
    $script:SlowHeadClose=$true;$eng.Inputs.HeadTracking=$false;Poll-TestInputs
    $status=Get-Content -LiteralPath $statusPath -Raw | ConvertFrom-Json
    Check-Alive ($status.HeadState -eq 6 -and $null -eq $script:RoomCamera.Tracker -and $null -ne $script:HeadTracker -and $script:CameraStarts -eq $beforeCameraCount) 'head Off hid cleanup, retained sink or stopped room camera'
    $eng.Inputs.HeadTracking=$true;Poll-TestInputs
    Check-Alive ($script:HeadStarts -eq $headStartCount) 'closing head worker overlapped on quick re-enable'
    $script:SlowHeadClose=$false;$script:HeadTracker.Stopped=$true;Poll-TestInputs
    Check-Alive ($script:HeadStarts -eq ($headStartCount+1)) 'finished head worker never restarted'
    $script:TestSessionAllowed=$false;Poll-TestInputs
    Check-Alive ($eng.HeadPaused -and $null -eq $script:HeadTracker -and $null -eq $eng.Camera) 'lock did not stop face analysis and capture'
    $script:TestSessionAllowed=$true;$eng.Inputs.HeadTracking=$false;Poll-TestInputs
    # Independent Face Tracking uses the same one camera/face lease, but never
    # microphone, playback or GPU merely because those Alive options are on.
    Stop-AliveSources
    # A full stop is an engine-exit path, not a live effect transition. Start
    # this independent fixture with fresh retry bookkeeping; the preceding
    # Alive scenario deliberately left the camera wanted with a 10s deadline.
    $script:CameraWanted=$script:MicrophoneWanted=$false
    $script:NextCameraTry=$script:NextMicrophoneTry=[DateTime]::MinValue
    $z0.Effect='facetrack';$z1.Effect='gradient';$z0.Enabled=$z1.Enabled=$true
    $z0.Master=$z1.Master=0.565;$z0.Brightness=$z1.Brightness=1
    $eng.Inputs.Camera=$eng.Inputs.HeadTracking=$eng.Inputs.Microphone=$eng.Inputs.Playback=$true
    $eng.Inputs.AutoBrightness=$false
    $beforeCameraCount=$script:CameraStarts;$beforeMicCount=$script:MicStarts;$beforeHeadCount=$script:HeadStarts
    Poll-TestInputs
    Check-Alive ($script:CameraStarts -eq ($beforeCameraCount+1) -and $script:HeadStarts -eq ($beforeHeadCount+1)) 'face-only failed to demand camera/face'
    Check-Alive ($script:MicStarts -eq $beforeMicCount -and -not $script:AudioDemand -and -not $eng.HeadPaused) 'face-only demanded Alive sound or paused its own face'
    $z0.Master=0;Poll-TestInputs
    Check-Alive ($null -eq $eng.Camera -and $null -eq $eng.Head -and $eng.HeadPaused) 'unlit face-only selector acquired camera through a lit unrelated peer'
    $z0.Master=0.565;$eng.Inputs.HeadTracking=$false;Poll-TestInputs
    Check-Alive ($null -eq $eng.Camera -and $null -eq $eng.Head) 'face-only pattern enabled camera without face permission'
    $z0.Effect='alive';$eng.Inputs.HeadTracking=$false
    # Unavailable/denied devices retry slowly, with no substitute source.
    Stop-AliveSources;$script:FailCamera=$script:FailMicrophone=$true
    $script:CameraWanted=$script:MicrophoneWanted=$false
    $beforeCameraCount=$script:CameraStarts;$beforeMicCount=$script:MicStarts
    Poll-TestInputs;Poll-TestInputs;Poll-TestInputs
    Check-Alive ($script:CameraStarts -eq ($beforeCameraCount+1) -and $script:MicStarts -eq ($beforeMicCount+1)) 'unavailable sensor hot-looped'
    $eng.Inputs.Camera=$eng.Inputs.Microphone=$eng.Inputs.Playback=$false
    $script:NextCameraTry=$script:NextMicrophoneTry=[DateTime]::MinValue;Poll-TestInputs
    Check-Alive (-not $script:AudioDemand -and $null -eq $eng.Camera -and $null -eq $eng.Microphone) 'revoked/failed source silently substituted or retried'
    # Even a full source stop retains live closing owners until they finish.
    $script:RoomCamera=New-TestRoomCamera;$script:Microphone=New-TestMicrophone
    $eng.Camera=$script:RoomCamera;$eng.Microphone=$script:Microphone
    $script:SlowCameraClose=$script:SlowMicClose=$true
    Stop-AliveSources
    Check-Alive ($null -eq $eng.Camera -and $null -eq $eng.Microphone -and $null -ne $script:RoomCamera -and $null -ne $script:Microphone) 'full stop dropped live capture owners'
    $script:SlowCameraClose=$script:SlowMicClose=$false
    $script:RoomCamera.Stopped=$script:Microphone.Stopped=$true
    Stop-AliveSources
    Check-Alive ($null -eq $script:RoomCamera -and $null -eq $script:Microphone) 'finished stop retained capture owners'
    Check-Alive (-not (Test-Path -LiteralPath $statusPath)) 'shutdown left stale active status'
    # GPU activity demand follows the existing Alive/lit/computer/session gate.
    $gpuProbe=[pscustomobject]@{Wanted=$false;Calls=0}
    $gpuProbe | Add-Member ScriptMethod SetDemand {param([bool]$need) $this.Wanted=$need;$this.Calls++}
    $eng.Sys=[pscustomobject]@{Gpu=$gpuProbe}
    $priorOptions=$eng.Inputs;$eng.Inputs=New-Object AliveOptions
    $eng.Inputs.Computer=$true
    $z0.Effect='alive';$z0.Enabled=$true;$z0.Master=0.565;$z0.Brightness=0.77
    Poll-TestInputs
    Check-Alive ($gpuProbe.Wanted) 'GPU activity demand not enabled for approved lit Alive'
    $eng.Inputs.Computer=$false;Poll-TestInputs
    Check-Alive (-not $gpuProbe.Wanted) 'GPU activity demand ignored Computer Off'
    $eng.Inputs.Computer=$true;$script:TestSessionAllowed=$false;Poll-TestInputs
    Check-Alive (-not $gpuProbe.Wanted) 'GPU activity demand ignored locked session'
    $script:TestSessionAllowed=$true;$script:TestSessionPaused=$true;Poll-TestInputs
    Check-Alive (-not $gpuProbe.Wanted) 'GPU activity demand ignored session pause'
    $script:TestSessionPaused=$false;$z0.Master=0;$z1.Master=0;Poll-TestInputs
    Check-Alive (-not $gpuProbe.Wanted) 'GPU activity demand survived all-dark outputs'
    $z0.Master=0.565;Poll-TestInputs;Stop-AliveSources
    Check-Alive (-not $gpuProbe.Wanted) 'GPU activity demand survived explicit stop'
    $eng.Sys=$null;$eng.Inputs=$priorOptions
    $z0.Master=$z1.Master=0.565
    # Linked Alive hides the peer's old Music/screen request, at startup AND
    # while running. A zero-brightness selector can still drive a lit peer.
    $script:FailCamera=$script:FailMicrophone=$false
    foreach ($owner in 0,1) { foreach ($hiddenEffect in 'spectrum','ambient') {
        Sync-Sources2 $false $false
        $script:AliveAudioDemand=$script:AliveScreenDemand=$false
        foreach ($z in $eng.Groups) {$z.Enabled=$true;$z.Master=0.565;$z.Brightness=0.23;$z.Effect=$hiddenEffect}
        $eng.Groups[$owner].Effect='alive';$eng.Groups[$owner].Brightness=0
        $Effect=$eng.Groups[0].Effect;$barEff=$eng.Groups[1].Effect
        Set-AliveOptions ([pscustomobject]@{Inputs=[pscustomobject]@{Computer=$false}})
        $beforeSyncs=$script:SourceSyncs;$beforeCameraCount=$script:CameraStarts;$beforeMicCount=$script:MicStarts
        . $startupDemand
        Check-Alive ($script:SourceSyncs -eq $beforeSyncs -and -not $script:AudioDemand -and -not $script:ScreenDemand) 'hidden effect acquired a source before Start'
        Poll-TestInputs
        Check-Alive (-not $script:AudioDemand -and -not $script:ScreenDemand -and $script:CameraStarts -eq $beforeCameraCount -and $script:MicStarts -eq $beforeMicCount) 'linked saved effect bypassed input opt-in'
        $savedGroups=ConvertTo-Json -InputObject $eng.Groups -Depth 8 -Compress
        Set-AliveOptions ([pscustomobject]@{Inputs=[pscustomobject]@{Computer=$false;Playback=$true;Microphone=$true;Camera=$true}})
        Poll-TestInputs
        Check-Alive ($script:AudioDemand -and -not $script:ScreenDemand -and $script:CameraStarts -eq ($beforeCameraCount+1) -and $script:MicStarts -eq ($beforeMicCount+1)) 'muted selector did not serve its lit linked peer from checked sources'
        Check-Alive ((ConvertTo-Json -InputObject $eng.Groups -Depth 8 -Compress) -ceq $savedGroups) 'source ownership rewrote saved group settings'
        $eng.Inputs.Playback=$false;Poll-TestInputs
        Check-Alive (-not $script:AudioDemand -and -not $script:ScreenDemand) 'hidden Music effect overrode Alive playback opt-out'
        $eng.Groups[$owner].Enabled=$false;Poll-TestInputs
        Check-Alive ($script:AudioDemand -eq ($hiddenEffect -eq 'spectrum') -and $script:ScreenDemand -eq ($hiddenEffect -eq 'ambient')) 'leaving Alive did not restore saved Music/screen source semantics'
        Check-Alive ($null -eq $eng.Camera -and $null -eq $eng.Microphone -and $eng.Inputs.Camera -and $eng.Inputs.Microphone) 'disabled sole Alive retained optional sources or erased consent'
        Stop-AliveSources
    }}
    Sync-Sources2 $false $false
    'Lighting actual PowerShell Alive consent/source lifecycle regressions passed (synthetic devices/session)'
} finally {
    $env:LOCALAPPDATA=$beforeLocal
    [IO.Directory]::Delete($folder,$true)
}
