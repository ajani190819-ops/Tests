# Actual discovery adapters with synthetic native probes/caps. No HID handles,
# owner files, vendor packets, UI, or lighting threads. Framework C# replay has
# already loaded LampReportLayout before this script is called by Windows CI.
param([string]$Root = (Split-Path -Parent $PSScriptRoot))
$ErrorActionPreference = 'Stop'
function Check([bool]$condition,[string]$message) {
    if (-not $condition) { throw ('Lighting report adapter: ' + $message) }
}
Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
public static class LightingReportHid {
  public static byte[] Caps;
  public static readonly Dictionary<int,int> Offsets = new Dictionary<int,int>();
  public static bool Shifted, Duplicate, Fail;
  public static int HidP_GetValueCaps(int type, byte[] caps, ref ushort n, IntPtr pp) {
    if (type != 2 || Caps == null || caps.Length < Caps.Length) return -1;
    Array.Copy(Caps,caps,Caps.Length); n=(ushort)(Caps.Length/72); return 0x110000;
  }
  public static int HidP_SetUsageValue(int type, ushort page, ushort collection,
      ushort usage, uint value, IntPtr pp, byte[] report, uint length) {
    int offset;
    if (Fail || type != 2 || page != 0x59 || collection != 0 || report[0] != 4 ||
        length != report.Length || !Offsets.TryGetValue(usage,out offset)) return -1;
    report[offset]=(byte)(Shifted?value*2:value);
    if (Duplicate) report[offset+1]=(byte)value;
    return 0x110000;
  }
}
'@
$path=Join-Path $Root 'keyboard-lighting/Aura-Background.ps1'
$tokens=$null;$errors=$null
$ast=[System.Management.Automation.Language.Parser]::ParseFile($path,[ref]$tokens,[ref]$errors)
Check (-not $errors) 'production script parse'
foreach($name in @('Read-ValueCaps','Find-Report','Rpt-Len','Probe-Off','Resolve-MultiReport')) {
    $matches=@($ast.FindAll({param($n)
        $n -is [System.Management.Automation.Language.FunctionDefinitionAst] -and $n.Name -eq $name
    }.GetNewClosure(),$true))
    Check ($matches.Count -eq 1) ('missing/duplicate ' + $name)
    # Substitute only the native boundary; all production adapter logic remains.
    . ([scriptblock]::Create($matches[0].Extent.Text.Replace('[HidNative]','[LightingReportHid]')))
}
function Say { param($message,$colour) }
$script:HIDOK=0x110000;$script:pp=[IntPtr]1;$script:featLen=64;$script:outLen=64
$U_LAMPCOUNT=3;$U_FLAGS=0x55;$U_LAMPID=0x21
$U_RED=0x51;$U_GREEN=0x52;$U_BLUE=0x53;$U_INTENSITY=0x54
$script:reports=@{}
$usages=@(3,0x55,0x21,0x51,0x52,0x53,0x54)
$raw=New-Object byte[] (72*$usages.Count)
for($j=0;$j -lt $usages.Count;$j++) {
    $o=72*$j;$u=$usages[$j]
    $bits=if($u -eq 0x21){16}else{8}
    $maximum=if($u -eq 3){8}else{255}
    [Array]::Copy([BitConverter]::GetBytes([uint16]0x59),0,$raw,$o,2)
    $raw[$o+2]=4
    [Array]::Copy([BitConverter]::GetBytes([uint16]$bits),0,$raw,($o+18),2)
    [Array]::Copy([BitConverter]::GetBytes([uint16]1),0,$raw,($o+20),2)
    [Array]::Copy([BitConverter]::GetBytes([int]$maximum),0,$raw,($o+44),4)
    [Array]::Copy([BitConverter]::GetBytes([uint16]$u),0,$raw,($o+56),2)
}
[LightingReportHid]::Caps=$raw
Read-ValueCaps 2 $usages.Count
$r=$script:reports['2:4']
Check ($r.Usages[0x51] -eq 1 -and $r.LogicalMax[3] -eq 8) 'ReportCount conflated with slot capacity'
Check ($r.BitSizes[0x21] -eq 16 -and $r.BitSizes[0x51] -eq 8) 'descriptor field widths'
$script:reports['1:4']=@{Type=1;Rid=4;Usages=$r.Usages}
$selected=Find-Report @(0x51,0x21) @()
Check ($selected.Type -eq 2) 'Output shadowed a Feature report'
$script:reports.Remove('2:4')
Check ($null -eq (Find-Report @(0x51,0x21) @())) 'Output-only report entered Feature writer'
$script:reports['2:4']=$r
$script:reports['2:8']=@{Type=2;Rid=8;Usages=@{3=1}}
Check ((Find-Report @(3) @(0x51)).Rid -eq 8) 'multi-update mistaken for device attributes'

$text=[IO.File]::ReadAllText($path).Replace("`r`n","`n")
$start=$text.IndexOf('$interleaved=$false' + "`n" + '$multiLayout=')
$end=$text.IndexOf("# ============================================================================`n# COLOUR",$start)
Check ($start -ge 0 -and $end -gt $start) 'actual layout handoff block'
$handoff=[scriptblock]::Create($text.Substring($start,$end-$start))
foreach($length in @(51,64)) { foreach($planar in @($false,$true)) {
    foreach($idLast in @(0,1)) { foreach($colourLast in @(0,1)) {
        $script:featLen=$length
        $red=19+$colourLast*7*$(if($planar){1}else{4})
        [LightingReportHid]::Offsets.Clear()
        [LightingReportHid]::Offsets.Add(3,1);[LightingReportHid]::Offsets.Add(0x55,2)
        [LightingReportHid]::Offsets.Add(0x21,(3+$idLast*14))
        [LightingReportHid]::Offsets.Add(0x51,$red)
        [LightingReportHid]::Offsets.Add(0x52,($red+$(if($planar){8}else{1})))
        [LightingReportHid]::Offsets.Add(0x53,($red+$(if($planar){16}else{2})))
        [LightingReportHid]::Offsets.Add(0x54,($red+$(if($planar){24}else{3})))
        $rMulti=$r;$fast=$false
        . $handoff
        Check ($fast -and $slots -eq 8 -and $offId -eq 3 -and $offR -eq 19) 'slots/ID/red handoff'
        Check ($offG -eq $(if($planar){27}else{20}) -and $offB -eq $(if($planar){35}else{21})) 'green/blue handoff'
        Check ($offI -eq $(if($planar){43}else{22}) -and $interleaved -eq (-not $planar)) 'intensity/stride handoff'
        Check ($offCnt -eq 1 -and $offFlg -eq 2) 'header handoff'
    }}
}}
# An incompatible or failed probe must not turn into the old guessed fallback.
[LightingReportHid]::Shifted=$true
Check ((Probe-Off $r 0x51 1) -eq -1) 'bit-shifted byte probe accepted'
[LightingReportHid]::Shifted=$false;[LightingReportHid]::Duplicate=$true
Check ((Probe-Off $r 0x51 1) -eq -1) 'multi-field byte probe accepted'
[LightingReportHid]::Duplicate=$false;[LightingReportHid]::Fail=$true
Check ($null -eq (Resolve-MultiReport $r)) 'failed probe guessed a layout'
[LightingReportHid]::Fail=$false
$r.BitSizes[0x51]=7
Check ($null -eq (Resolve-MultiReport $r)) 'packed colour field entered byte writer'
$r.BitSizes[0x51]=8;$r.LogicalMax[3]=9
Check ($null -eq (Resolve-MultiReport $r)) 'conflicting capacity was ignored'
$r.LogicalMax[3]=8;$r.Type=1
Check ($null -eq (Resolve-MultiReport $r)) 'Output layout entered Feature writer'
Write-Host 'Lighting actual PowerShell report adapters passed (synthetic caps/probes, no devices)'
