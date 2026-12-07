# Isolated production PowerShell adapters: no devices, UI, vendor software,
# owner files or engine threads. Run with stock Windows PowerShell 5.1 in CI.
param([string]$Root = (Split-Path -Parent $PSScriptRoot))
$ErrorActionPreference = 'Stop'
# Keep the first real replay failure visible through the checks API as well as
# downloadable logs. Rethrow it; reporting must never turn a failed gate green.
trap {
    $detail = ($_ | Out-String).Trim() + "`n" + $_.ScriptStackTrace
    $detail = $detail.Replace('%','%25').Replace("`r",'%0D').Replace("`n",'%0A')
    Write-Host ('::error::' + $detail)
    break
}
function Assert([bool]$condition, [string]$message) {
    if (-not $condition) { throw $message }
}
function Import-Functions([string]$path, [string[]]$names) {
    $tokens = $null; $errors = $null
    $ast = [System.Management.Automation.Language.Parser]::ParseFile($path, [ref]$tokens, [ref]$errors)
    Assert (-not $errors) ('parse failed: ' + $path)
    foreach ($name in $names) {
        $matches = @($ast.FindAll({ param($n)
            $n -is [System.Management.Automation.Language.FunctionDefinitionAst] -and $n.Name -eq $name
        }.GetNewClosure(), $true))
        Assert ($matches.Count -eq 1) ('missing/duplicate function: ' + $name)
        # Dot-source only this actual function, not the script's device startup.
        . ([scriptblock]::Create($matches[0].Extent.Text.Replace('function ' + $name, 'function script:' + $name)))
    }
}
Import-Functions (Join-Path $Root 'keyboard-lighting/Aura-Background.ps1') @(
    'Read-OutputBalance','Set-StartupOutputBalance','Set-StartupPreferences','Seed-Zone','Parse-Widths','Apply-LiveTheme',
    'Sync-Live','Publish-Live','Set-Live','Set-UpdateSchedule','Set-AliveOptions')
# Compile just the actual immutable calibration value, not device startup.
$rawEngine=[IO.File]::ReadAllText((Join-Path $Root 'keyboard-lighting/Aura-Background.ps1'))
$balanceClass=[regex]::Match($rawEngine,'(?s)public sealed class OutputBalance \{.*?\r?\n\}').Value
Assert ($balanceClass.Length -gt 0) 'OutputBalance value type missing'
Add-Type -TypeDefinition $balanceClass
Import-Functions (Join-Path $Root 'keyboard-lighting/Tray.ps1') @(
    'New-GroupCfg','Fix-Widths','Copy-PanelObject','Merge-PanelObject',
    'Write-PanelAtomic','Get-PanelStamp','Get-PanelMasterLevel','Set-PanelMasterLevel','Load-Cfg','Save-Cfg',
    'Set-MasterPercent',
    'Cur','Sync-Link','Sync-CfgFromUi','Load-UiFromCfg',
    'Get-EffectToken','New-ThemeBlock','Write-Theme','Sync-UpdateRateControls','Set-UpdateRate','Get-AliveStatus')
function Log { param($message, $level) }
function Sync-Sources2 { param($audio, $screen) }
function Set-KbdBacklight { param($level); return $true }
function Redraw-Swatches { }
function Update-EffectInfo { }
function Test-EngineAlive { return $true }
function Start-Engine { throw 'Rate changes must not restart the running engine' }
function Update-Status { }
function Write-LiveBrightness { throw 'Rate changes must not quantize/write exact master' }
# Minimal controls exercise the actual UI adapters without loading WinForms.
function New-TestToggle {
    $control = [pscustomobject]@{Checked=$false}
    $control | Add-Member ScriptMethod SetQuiet { param($value); $this.Checked=[bool]$value }
    return $control
}
$script:Effects = [ordered]@{'Scrolling gradient'='gradient';'Rainbow'='rainbow'}
$script:Tab = 'Kbd'
$chkSmooth=New-TestToggle; $chkEq=New-TestToggle; $chkLink=New-TestToggle
$chkOverlay=New-TestToggle; $chkMirror=New-TestToggle; $chkReverse=New-TestToggle
$chkLoop=New-TestToggle; $chkOn=New-TestToggle
$trkMaster=[pscustomobject]@{Value=100}; $trkSpeed=[pscustomobject]@{Value=10}
$trkBright=[pscustomobject]@{Value=100}
$trkUpdate=[pscustomobject]@{Value=60}; $valUpdate=[pscustomobject]@{Text=''}
$script:UpdatePresets=@(5,15,30,60,90,120,144,165,200,240)
$cboUpdate=[pscustomobject]@{SelectedIndex=0}
$cboUpdate | Add-Member ScriptMethod SetQuiet {param($index);$this.SelectedIndex=$index}
$valMB=[pscustomobject]@{Text=''}; $valSpeed=[pscustomobject]@{Text=''}; $valBright=[pscustomobject]@{Text=''}
$cboEffect=[pscustomobject]@{SelectedItem='Scrolling gradient'}
$cboEffect | Add-Member ScriptMethod SetQuiet { param($index); $this.SelectedItem=@($script:Effects.Keys)[$index] }
function New-Zone {
    return [pscustomobject]@{
        Idx=@(0); Effect='gradient'; Speed=1.0; Brightness=1.0; Mirror=$false; Reverse=$false
        Equalise=$true; Enabled=$true; Loop=$false; SoftBlend=$true; Master=1.0
        PosLoop=@(0); PosAcross=@(0); Pos=@(0); PalR=@(0,1); PalG=@(0,1); PalB=@(0,1); PalW=@(1,1)
        LiveMaster=565; LiveDirty=$false; LiveEffect='gradient'; LiveSpeedMilli=1000
        LiveFlags=0; LiveEnabled=1; LiveBrightness=1000; LivePal=$null
        Balance=(New-Object OutputBalance(100,100,100)); LiveBalance=$null
    }
}
$folder = Join-Path ([IO.Path]::GetTempPath()) ('lighting-state-' + [guid]::NewGuid().ToString('N'))
[void][IO.Directory]::CreateDirectory($folder)
try {
    $sensorPath = Join-Path $folder 'sensor-status.json'
    [IO.File]::WriteAllText($sensorPath,'{"CameraState":3,"MicState":3,"Light":400,"Factor":600,"Mood":2,"Activity":600,"Sound":300,"Movement":200,"HeadState":0}')
    $freshStatus = Get-AliveStatus $sensorPath
    Assert ($freshStatus.CameraState -eq 3 -and $freshStatus.Activity -eq 600 -and $freshStatus.Sound -eq 300 -and $freshStatus.Movement -eq 200) 'fresh capture status or response meters absent'
    [IO.File]::SetLastWriteTimeUtc($sensorPath,[DateTime]::UtcNow.AddSeconds(-5))
    Assert ($null -eq (Get-AliveStatus $sensorPath)) 'stale capture status accepted'
    [IO.File]::SetLastWriteTimeUtc($sensorPath,[DateTime]::UtcNow.AddSeconds(5))
    Assert ($null -eq (Get-AliveStatus $sensorPath)) 'future capture status accepted'
    foreach ($bad in @('{"CameraState":3,"MicState":3,"Light":400,"Factor":1001,"Mood":2,"Activity":600,"Sound":300,"Movement":200,"HeadState":0}',
                       '{"CameraState":"3","MicState":3,"Light":400,"Factor":600,"Mood":2,"Activity":600,"Sound":300,"Movement":200,"HeadState":0}',
                       '{"CameraState":3,"MicState":3,"Light":400,"Factor":600,"Activity":600,"Sound":300,"Movement":200,"HeadState":0}',
                       '{"CameraState":3,"MicState":3,"Light":400,"Factor":600,"Mood":2}', '{')) {
        [IO.File]::WriteAllText($sensorPath,$bad)
        Assert ($null -eq (Get-AliveStatus $sensorPath)) 'invalid/non-numeric sensor status accepted'
    }
    $liveFile = Join-Path $folder 'live.txt'
    $CfgFile = Join-Path $folder 'panel.json'
    $ThemeFile = Join-Path $folder 'theme.json'
    # Execute actual startup, absent/partial/invalid and mailbox paths.
    $z0=New-Zone;$z1=New-Zone
    [IO.File]::WriteAllText($CfgFile,'{"Kbd":{"WhiteRed":100,"WhiteGreen":84,"WhiteBlue":57},"Bar":{"WhiteRed":92,"WhiteGreen":100,"WhiteBlue":75}}')
    Set-StartupOutputBalance @($z0,$z1) $CfgFile @{}
    Assert ($z0.Balance.Green -eq 84 -and $z0.Balance.Blue -eq 57 -and $z1.Balance.Red -eq 92 -and $z1.Balance.Blue -eq 75) 'startup output balance not independent'
    Set-StartupOutputBalance @($z0,$z1) $CfgFile @{WhiteBlue=65;BarWhiteRed=100}
    Assert ($z0.Balance.Blue -eq 65 -and $z0.Balance.Green -eq 84 -and $z1.Balance.Red -eq 100) 'explicit native/CLI calibration lost to disk'
    $point=Read-OutputBalance ([pscustomobject]@{WhiteRed=-1;WhiteGreen=101;WhiteBlue='bad'}) $z0.Balance
    Assert ($point.Red -eq 100 -and $point.Green -eq 84 -and $point.Blue -eq 65) 'invalid calibration did not preserve current output'
    $point=Read-OutputBalance ([pscustomobject]@{WhiteRed=0}) $point
    Assert ($point.Red -eq 0 -and $point.Green -eq 84 -and $point.Blue -eq 65) 'partial channel/zero calibration lost'
    $eng=[pscustomobject]@{Groups=@($z0,$z1);DitherMode=0;RequestedFps=60}
    $NativeBrightness=$true
    Apply-LiveTheme ([pscustomobject]@{Kbd=[pscustomobject]@{WhiteBlue=51};Bar=[pscustomobject]@{WhiteGreen=91}})
    Assert ($z0.LiveBalance.Blue -eq 51 -and $z0.LiveBalance.Green -eq 84 -and $z1.LiveBalance.Green -eq 91 -and $z1.LiveBalance.Blue -eq 75) 'live per-output calibration crossed channels/groups'
    Apply-LiveTheme ([pscustomobject]@{Kbd=[pscustomobject]@{Brightness=0.4};Bar=[pscustomobject]@{Brightness=0.7}})
    Assert ($z0.LiveBalance.Blue -eq 51 -and $z1.LiveBalance.Green -eq 91) 'legacy/brightness-only theme erased pending balance'
    [IO.File]::WriteAllText($CfgFile,'{')
    Set-StartupOutputBalance @($z0,$z1) $CfgFile @{}
    Assert ($z0.Balance.Red -eq 100 -and $z0.Balance.Blue -eq 100 -and $z1.Balance.Green -eq 100) 'invalid startup file guessed a device correction'
    $script:GateReassertAt = [DateTime]::UtcNow.AddDays(1)
    $script:LiveWritePending = $false
    $NativeBrightness = $true
    $palR = $palG = $palB = @(0,1)
    foreach ($smooth in @($false,$true)) {
        foreach ($kbd in @($false,$true)) {
            foreach ($bar in @($false,$true)) {
                $z0=New-Zone; $z1=New-Zone
                $eng=[pscustomobject]@{Groups=@($z0,$z1);DitherMode=-1;RequestedFps=60;DeviceFpsCap=250;Fps=60}
                $eng | Add-Member ScriptMethod PinGate { param($level); return 0 }
                $steady = if ($smooth) {'on'} else {'off'}
                $ke = if ($kbd) {'on'} else {'off'}
                $be = if ($bar) {'on'} else {'off'}
                Seed-Zone $z0 gradient 1.0 0.77 $false $false $ke across $null $true '1,1'
                Seed-Zone $z1 rainbow 1.0 0.23 $false $false $be loop $null $false '1,1'
                Set-StartupPreferences $eng @($z0,$z1) $steady
                Assert ($z0.Equalise -eq $kbd -and $z1.Equalise -eq $bar) 'startup Balance restored incorrectly'
                Assert ($z0.SoftBlend -eq $smooth -and $z1.SoftBlend -eq $smooth) 'startup Steady restored incorrectly'
                Assert ($eng.DitherMode -eq $(if($smooth){0}else{1})) 'startup dither ignored saved false'
                $script:LiveLevel=565; $script:LastOnLevel=565
                $theme = [pscustomobject]@{Brightness=0.9;Smooth=$smooth
                    Kbd=[pscustomobject]@{Equalise=$kbd;On=$true;Brightness=0.77}
                    Bar=[pscustomobject]@{Equalise=$bar;On=$false;Brightness=0.23}}
                Apply-LiveTheme $theme
                Assert (($z0.LiveFlags -band 4) -eq $(if($kbd){4}else{0})) 'live Kbd Balance lost false'
                Assert (($z1.LiveFlags -band 4) -eq $(if($bar){4}else{0})) 'live Bar Balance lost false'
                Assert (($z0.LiveFlags -band 16) -eq $(if($smooth){16}else{0})) 'live Steady lost false'
                Assert ($script:LiveLevel -eq 565 -and $z0.LiveMaster -eq 565) 'a stale theme overwrote native master'
                Assert ($z0.LiveBrightness -eq 770 -and $z1.LiveBrightness -eq 230) 'zone brightness was conflated with master'
                Assert ($z0.LiveEnabled -eq 1 -and $z1.LiveEnabled -eq 0) 'zone enabled states were conflated'

                # Close/reopen all eight saved combinations through actual legacy functions.
                $script:Cfg=[pscustomobject]@{Brightness=50;Overlay=$true;Link=$false;OnExit='white';Smooth=$true;UpdateHz=60
                    Custom=@(16777215,123,16777215,456)
                    Kbd=(New-GroupCfg 'Scrolling gradient' @('#FF0000','#00FF00') $false)
                    Bar=(New-GroupCfg 'Rainbow' @('#123456','#ABCDEF') $true)}
                $script:Cfg.Smooth=$smooth; $script:Cfg.Kbd.Equalise=$kbd; $script:Cfg.Bar.Equalise=$bar
                Write-PanelAtomic $CfgFile $script:Cfg
                Load-Cfg
                $script:Cfg.Kbd.Speed=24;Save-Cfg
                $script:Cfg.Smooth=-not $smooth; $script:Cfg.Kbd.Equalise=-not $kbd; $script:Cfg.Bar.Equalise=-not $bar
                Load-Cfg
                Assert ($script:Cfg.Smooth -eq $smooth -and $script:Cfg.Kbd.Equalise -eq $kbd -and $script:Cfg.Bar.Equalise -eq $bar) 'legacy restart lost saved combinations'
                Assert ($script:Cfg.Custom[1] -eq 123 -and $script:Cfg.Custom[3] -eq 456) 'custom slot positions changed'
                Load-UiFromCfg
                $external=Copy-PanelObject $script:Cfg
                $external.Smooth=-not $smooth; $external.Kbd.Equalise=-not $kbd; $external.Bar.Equalise=-not $bar
                $external.Brightness=57; $external.Overlay=$false; $external.UpdateHz=144
                $external | Add-Member NoteProperty MasterLevel 565 -Force
                $external | Add-Member NoteProperty UnknownRoot 99
                $external.Kbd | Add-Member NoteProperty UnknownZone 'keep'
                Write-PanelAtomic $CfgFile $external
                $script:Cfg.Kbd.Speed=31;Save-Cfg
                $saved=Get-Content -LiteralPath $CfgFile -Raw | ConvertFrom-Json
                Assert ($saved.Smooth -eq (-not $smooth) -and $saved.Kbd.Equalise -eq (-not $kbd) -and $saved.Bar.Equalise -eq (-not $bar)) 'stale tray save overwrote external preferences'
                Assert ($saved.Kbd.Speed -eq 31 -and $saved.UnknownRoot -eq 99 -and $saved.Kbd.UnknownZone -eq 'keep') 'three-way merge lost local edit or unknown settings'
                Assert ($chkSmooth.Checked -eq (-not $smooth) -and $chkEq.Checked -eq (-not $kbd)) 'external preferences did not refresh existing controls'
                Assert ($trkMaster.Value -eq 57 -and -not $chkOverlay.Checked) 'external master/overlay left stale controls'
                Assert ($trkUpdate.Value -eq 144 -and $cboUpdate.SelectedIndex -eq 7) 'external rate left stale controls'
                # An unrelated later UI apply must not put old controls back.
                Sync-CfgFromUi; Save-Cfg
                $saved=Get-Content -LiteralPath $CfgFile -Raw | ConvertFrom-Json
                Assert ($saved.Smooth -eq (-not $smooth) -and $saved.Kbd.Equalise -eq (-not $kbd) -and $saved.Bar.Equalise -eq (-not $bar)) 'later UI save restored stale checkboxes'
                Assert ($saved.Brightness -eq 57 -and $saved.MasterLevel -eq 565) 'later UI save rounded or reverted external master'
                Assert ($saved.UpdateHz -eq 144) 'later unrelated UI save reverted external rate'
            }
        }
    }
    # Actual startup adapter: known minimum, unknown interval, below 15/s.
    foreach ($pair in @(@(240,10000,100),@(144,0,144),@(240,140000,7),@(5,10000,5))) {
        Set-UpdateSchedule $eng $pair[0] $pair[1]
        Assert ($eng.RequestedFps -eq $pair[0] -and $eng.Fps -eq $pair[2]) 'startup target/cap conflated'
    }
    # Rate-only legacy apply uses the same saved key, without writing exact
    # live master, changing either group, starting a process or forcing flags.
    $NativeBrightness=$false; $script:WantOff=$false
    $script:LiveLevel=565; $script:Cfg.Brightness=57
    [IO.File]::WriteAllText($liveFile,'565')
    $beforeZones=ConvertTo-Json -InputObject $eng.Groups -Depth 10 -Compress
    foreach ($rate in @(5,60,144,240,37)) {
        $script:Suppress=$false;Set-UpdateRate $rate
        $saved=Get-Content -LiteralPath $CfgFile -Raw | ConvertFrom-Json
        Assert ($saved.UpdateHz -eq $rate) 'legacy rate did not persist'
        $msg=Get-Content -LiteralPath $ThemeFile -Raw | ConvertFrom-Json
        Assert (@($msg.PSObject.Properties).Count -eq 1 -and $msg.UpdateHz -eq $rate) 'rate action published unrelated settings'
        Apply-LiveTheme $msg
        Assert ($eng.RequestedFps -eq $rate -and $script:LiveLevel -eq 565 -and [IO.File]::ReadAllText($liveFile) -ceq '565') 'rate action changed exact master'
        Assert ((ConvertTo-Json -InputObject $eng.Groups -Depth 10 -Compress) -ceq $beforeZones) 'rate action changed zone state'
        Load-Cfg;Load-UiFromCfg
        Assert ($trkUpdate.Value -eq $rate) 'legacy rate did not restore'
    }
    foreach ($bad in @(4,241,'144.5','oops',$null)) {
        $eng.RequestedFps=60
        Apply-LiveTheme ([pscustomobject]@{UpdateHz=$bad})
        Assert ($eng.RequestedFps -eq 60) 'invalid target was accepted'
        Assert ((ConvertTo-Json -InputObject $eng.Groups -Depth 10 -Compress) -ceq $beforeZones) 'invalid rate-only theme changed zone state'
    }
    # Full themes (ordinary controls / external refresh) carry the requested
    # target without pretending it is the device-limited/backed-off rate.
    $script:Cfg.UpdateHz=144;Write-Theme
    $msg=Get-Content -LiteralPath $ThemeFile -Raw | ConvertFrom-Json
    Assert ($msg.UpdateHz -eq 144 -and $null -ne $msg.Kbd.Speed -and $null -ne $msg.Bar.Speed) 'full theme lost global target/zone speeds'
    $NativeBrightness=$true
    # Exact master channel: apply both directions and half-percent steps, no echo.
    foreach ($level in @(500,450,440,430,500,550,565,580,0,1000)) {
        [IO.File]::WriteAllText($liveFile, [string]$level)
        Sync-Live
        Assert ($script:LiveLevel -eq $level -and $eng.Groups[0].LiveMaster -eq $level -and $eng.Groups[1].LiveMaster -eq $level) 'native master did not reach both engine groups'
        Assert ([IO.File]::ReadAllText($liveFile) -ceq [string]$level) 'engine echoed/quantized native input'
    }
    foreach ($bad in @('', '12x', '-1', '1001', '99999999999999999999')) {
        [IO.File]::WriteAllText($liveFile,$bad);Sync-Live
        Assert ($script:LiveLevel -eq 1000) 'malformed master sample was accepted'
    }
    [IO.File]::WriteAllText($liveFile,'565');Sync-Live
    Assert ($script:LastOnLevel -eq 565) 'Fn toggle forgot native last-on level'
    Set-Live ($script:LiveLevel - 50)
    Assert ([int][IO.File]::ReadAllText($liveFile) -eq 515 -and $eng.Groups[0].LiveMaster -eq 515) 'Fn relative action used stale master'
    $NativeBrightness=$false
    Apply-LiveTheme ([pscustomobject]@{Brightness=0.42;Smooth=$false;Equalise=$false})
    Assert ($script:LiveLevel -eq 420 -and [int][IO.File]::ReadAllText($liveFile) -eq 420) 'legacy theme did not update canonical master'
    # Independent legacy master audit. Run actual adapters, not a native test
    # or a duplicate implementation. Restore the real writer after rate-only
    # tests' deliberate throwing stub. This never starts a UI/device/engine.
    Import-Functions (Join-Path $Root 'keyboard-lighting/Tray.ps1') @('Write-LiveBrightness')
    function Update-Preview { }
    function Request-Apply { $script:MasterApplyCount++ }
    foreach ($level in 0..1000) {
        Assert ((Get-PanelMasterLevel ([pscustomobject]@{MasterLevel=$level;Brightness=42})) -eq $level) 'exact legacy master validation changed precision'
    }
    foreach ($bad in @($null,$true,'565',565.5,-1,1001)) {
        Assert ((Get-PanelMasterLevel ([pscustomobject]@{MasterLevel=$bad;Brightness=56.5})) -eq 565) 'legacy master fallback lost precision'
    }
    Assert ((Get-PanelMasterLevel ([pscustomobject]@{Brightness=0})) -eq 0) 'legacy off was replaced by default'
    Assert ((Get-PanelMasterLevel ([pscustomobject]@{Brightness=-10})) -eq 0) 'legacy lower bound failed'
    Assert ((Get-PanelMasterLevel ([pscustomobject]@{Brightness=110})) -eq 1000) 'legacy upper bound failed'
    Assert ((Get-PanelMasterLevel ([pscustomobject]@{Brightness='bad'})) -eq 1000) 'invalid legacy master accepted'
    foreach ($level in @(0,1,4,5,9,10,15,555,565,575,995,999,1000)) {
        # Native exact key wins over its rounded compatibility percentage and
        # a stale mailbox from the preceding run. Load never rewrites mailbox.
        $external=Copy-PanelObject $script:Cfg
        $external | Add-Member NoteProperty MasterLevel $level -Force
        $external.Brightness=[int][Math]::Floor(($level+5)/10.0)
        Write-PanelAtomic $CfgFile $external
        [IO.File]::WriteAllText($liveFile,'333')
        Load-Cfg;Load-UiFromCfg
        Assert ((Get-PanelMasterLevel) -eq $level -and [IO.File]::ReadAllText($liveFile) -ceq '333') 'legacy startup used or rewrote stale live master'
        Assert ($trkMaster.Value -eq $external.Brightness) 'legacy percentage thumb not restored'
        $trkSpeed.Value=27;$chkEq.Checked=-not $chkEq.Checked;$chkSmooth.Checked=-not $chkSmooth.Checked
        Sync-CfgFromUi;Save-Cfg;Write-Theme;Write-LiveBrightness
        $saved=Get-Content -LiteralPath $CfgFile -Raw | ConvertFrom-Json
        $msg=Get-Content -LiteralPath $ThemeFile -Raw | ConvertFrom-Json
        Assert ($saved.MasterLevel -eq $level -and [int][IO.File]::ReadAllText($liveFile) -eq $level) 'unrelated legacy apply quantized exact master'
        Assert ([Math]::Abs([double]$msg.Brightness-$level/1000.0) -lt 0.000000001) 'legacy theme quantized exact master'
        Load-Cfg
        Assert ((Get-PanelMasterLevel) -eq $level) 'legacy reopen lost exact master'
    }
    Set-PanelMasterLevel 565;Write-LiveBrightness
    $script:MasterApplyCount=0;$script:Suppress=$true
    Set-MasterPercent 80
    Assert ((Get-PanelMasterLevel) -eq 565 -and $script:MasterApplyCount -eq 0) 'quiet UI refresh changed exact master'
    $script:Suppress=$false;Set-MasterPercent 80;Save-Cfg
    $saved=Get-Content -LiteralPath $CfgFile -Raw | ConvertFrom-Json
    Assert ($saved.MasterLevel -eq 800 -and $saved.Brightness -eq 80 -and [int][IO.File]::ReadAllText($liveFile) -eq 800 -and $script:MasterApplyCount -eq 1) 'explicit legacy master action did not own both representations'
    [IO.File]::WriteAllText($CfgFile,'{"Smooth":false,"Kbd":')
    Save-Cfg
    Assert ([IO.File]::ReadAllText($CfgFile) -ceq '{"Smooth":false,"Kbd":') 'legacy save destroyed a malformed file'
    'Lighting PowerShell startup/live/legacy-persistence regressions passed'
} finally {
    [IO.Directory]::Delete($folder,$true)
}
# Same stock PowerShell 5.1 CI entry; synthetic I/O, no device/engine startup.
& (Join-Path $Root 'tests/lighting_colour_state.ps1') -Root $Root
