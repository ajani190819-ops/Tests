# Actual supervisor adapter with only the endpoint-manager factory replaced.
# No devices, media, game hooks, owner settings or engine threads.
param([string]$Root = (Split-Path -Parent $PSScriptRoot))
$ErrorActionPreference='Stop'
function Check-Playback([bool]$condition,[string]$message) { if (-not $condition) { throw ('Playback PS: ' + $message) } }
$tokens=$null;$errors=$null
$ast=[Management.Automation.Language.Parser]::ParseFile((Join-Path $Root 'keyboard-lighting/Aura-Background.ps1'),[ref]$tokens,[ref]$errors)
Check-Playback (-not $errors) 'source parse'
$matches=@($ast.FindAll({param($n) $n -is [Management.Automation.Language.FunctionDefinitionAst] -and $n.Name -eq 'Sync-Sources2'},$true))
Check-Playback ($matches.Count -eq 1) 'actual source adapter missing'
. ([scriptblock]::Create($matches[0].Extent.Text.Replace('New-Object AudioCap','New-TestPlayback')))
function Say { param($message,$colour) }
$script:Starts=0;$script:Stops=0;$script:SlowStop=$false
function New-TestPlayback {
    $o=[pscustomobject]@{Stopped=$false;Status='opening';Err=''}
    $o | Add-Member ScriptMethod Start {$script:Starts++;$this.Status='active';return $true}
    $o | Add-Member ScriptMethod Stop {$script:Stops++;$this.Stopped=-not $script:SlowStop;$this.Status=if($this.Stopped){'off'}else{'stopping'}}
    return $o
}
$eng=[pscustomobject]@{Audio=$null;Screen=$null}
$script:Audio=$script:Screen=$null
Sync-Sources2 $true $false;Sync-Sources2 $true $false
Check-Playback ($script:Starts -eq 1 -and $null -ne $eng.Audio) 'shared music/Alive demand created duplicate managers'
$script:SlowStop=$true
Sync-Sources2 $false $false
Check-Playback ($null -eq $eng.Audio -and $null -ne $script:Audio -and -not $script:Audio.Stopped) 'closing endpoint manager was dropped or still rendered'
Sync-Sources2 $true $false;Sync-Sources2 $true $false
Check-Playback ($script:Starts -eq 1 -and $script:Stops -eq 1 -and $null -eq $eng.Audio) 'new demand overlapped a still-closing manager'
$script:Audio.Stopped=$true;$script:SlowStop=$false
Sync-Sources2 $true $false
Check-Playback ($script:Starts -eq 2 -and $null -ne $eng.Audio -and $eng.Audio.Status -eq 'active') 'fully closed manager did not restart'
Sync-Sources2 $false $false;Sync-Sources2 $false $false
Check-Playback ($null -eq $eng.Audio -and $null -eq $script:Audio -and $script:Starts -eq 2) 'unused capture retained or restarted'
'Lighting actual PowerShell all-playback manager lifecycle regressions passed (synthetic factory)'
