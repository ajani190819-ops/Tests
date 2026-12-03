# Compile the unmodified embedded engine with Framework C# 5, then execute its
# actual output and scheduler methods with synthetic I/O/time. No devices or UI.
param([string]$Root = (Split-Path -Parent $PSScriptRoot))
$ErrorActionPreference = 'Stop'
$tokens = $null; $errors = $null
$ast = [System.Management.Automation.Language.Parser]::ParseFile(
    (Join-Path $Root 'keyboard-lighting/Aura-Background.ps1'), [ref]$tokens, [ref]$errors)
if ($errors) { throw 'Lighting source parse failed' }
$blocks = @($ast.FindAll({ param($n)
    $n -is [System.Management.Automation.Language.StringConstantExpressionAst] -and
    $n.Value.Contains('public class LampEngine {')
}, $true))
if ($blocks.Count -ne 1) { throw 'Missing/duplicate embedded LampEngine' }
$source = $blocks[0].Value.Replace("`r`n", "`n")
$csc = "$env:WinDir\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
$folder = Join-Path ([IO.Path]::GetTempPath()) ('lighting-colour-' + [guid]::NewGuid().ToString('N'))
[void][IO.Directory]::CreateDirectory($folder)
try {
    $original = Join-Path $folder 'original.cs'
    [IO.File]::WriteAllText($original, $source, [Text.Encoding]::ASCII)
    & $csc /nologo /target:library /langversion:5 /optimize+ /r:System.dll /r:System.Core.dll "/out:$folder\original.dll" $original
    if ($LASTEXITCODE -ne 0) { throw 'Unmodified Lighting engine C# 5 compile failed' }

    $native = "  [DllImport(`"hid.dll`", SetLastError=true)]`n  static extern bool HidD_SetFeature(IntPtr h, byte[] b, int len);"
    if ([regex]::Matches($source, [regex]::Escape($native)).Count -ne 1) { throw 'HID test seam drifted' }
    $shim = @'
  public static int ColourTestWrites, ColourTestFailAt;
  public static bool[] ColourTestLampDither = new bool[256];
  public static readonly object ColourTestIOLock = new object();
  public static System.Action<byte[]> ColourTestBeforeWrite;
  public static System.Collections.Generic.List<int> ColourTestEvents = new System.Collections.Generic.List<int>();
  public static System.Collections.Generic.List<int> ColourTestKinds = new System.Collections.Generic.List<int>();
  public static System.Collections.Generic.List<byte[]> ColourTestReports = new System.Collections.Generic.List<byte[]>();
  static bool HidD_SetFeature(IntPtr h, byte[] b, int len) {
    if (len != b.Length) throw new Exception("wrong HID report length");
    bool ok;
    lock (ColourTestIOLock) {
      ColourTestEvents.Add(++ColourTestWrites);
      ColourTestKinds.Add(b[0] == 0x5a ? 3 : (b[0] == 9 ? 4 : b[1] + 1));
      ColourTestReports.Add((byte[])b.Clone());
      ok = ColourTestWrites != ColourTestFailAt;
    }
    // Wait outside the recording lock, so a broken production caller really
    // can interleave here. The fixture must not accidentally serialize it.
    if (ColourTestBeforeWrite != null) ColourTestBeforeWrite(b);
    return ok;
  }
'@
    $mock = $source.Replace($native, $shim)
    # Recent-input sampling is synthetic too: exercise native result/tick math
    # without reading the CI desktop or silently calling a missing Linux DLL.
    $mock = $mock.Replace('public class SysInfo {','public partial class SysInfo {')
    $inputImport = '  [DllImport("user32.dll")] static extern bool GetLastInputInfo(ref LASTINPUT input);'
    $tickImport = '  [DllImport("kernel32.dll")] static extern uint GetTickCount();'
    if ([regex]::Matches($mock, [regex]::Escape($inputImport)).Count -ne 1 -or
        [regex]::Matches($mock, [regex]::Escape($tickImport)).Count -ne 1) { throw 'Last-input test seam drifted' }
    $mock = $mock.Replace($inputImport,'  static bool GetLastInputInfo(ref LASTINPUT input) { return ActivityTestGetLastInput(ref input); }')
    $mock = $mock.Replace($tickImport,'  static uint GetTickCount() { return ActivityTestNow; }')
    $micPattern = [regex]'(?s)  void MicrophonePump\(\) \{.*?\n  \}'
    if ($micPattern.Matches($mock).Count -ne 1) { throw 'Microphone worker test seam drifted' }
    $mic = $micPattern.Match($mock).Value
    $mock = $mock.Replace($mic,$mic.Replace('Open()','AudioTestOpen()'))
    $mock = $mock.Replace('public class AudioCap {','public partial class AudioCap {')
    # Only COM factories/releases are synthetic. Execute actual enumeration,
    # endpoint opens, packet reads, FFT, merge and threaded teardown decisions.
    $factory = [regex]'(?s)  static IMMDeviceEnumerator NewAudioEnumerator\(\) \{.*?\n  \}'
    if ($factory.Matches($mock).Count -ne 1) { throw 'Playback COM factory seam drifted' }
    $mock = $factory.Replace($mock, '  static IMMDeviceEnumerator NewAudioEnumerator() { return LightingPlaybackReplay.NewEnumerator(); }')
    $audioAt = $mock.IndexOf('public partial class AudioCap {')
    $audioEnd = $mock.IndexOf('public partial class SysInfo {', $audioAt)
    if ($audioAt -lt 0 -or $audioEnd -le $audioAt) { throw 'Playback/SysInfo mock boundary drifted' }
    $audioSource = $mock.Substring($audioAt, $audioEnd - $audioAt)
    $mock = $mock.Substring(0, $audioAt) + $audioSource.Replace('Marshal.ReleaseComObject', 'LightingPlaybackReplay.Release') + $mock.Substring($audioEnd)
    # The actual camera worker uses synthetic native imports/CCW only. Its
    # setup, cancellation, shutdown order and pointer ownership stay intact.
    $cameraAt = $mock.IndexOf('static class RoomMf {')
    $cameraEnd = $mock.IndexOf('public class LampReportLayout {', $cameraAt)
    $cameraSource = $mock.Substring($cameraAt, $cameraEnd - $cameraAt)
    $cameraImports = @{
        'int CoInitializeEx(IntPtr p, uint flags)' = 'return LightingSensorReleaseReplay.CoInitializeEx(p, flags);'
        'void CoUninitialize()' = 'LightingSensorReleaseReplay.CoUninitialize();'
        'int MFStartup(int version, int flags)' = 'return LightingSensorReleaseReplay.MFStartup(version, flags);'
        'int MFShutdown()' = 'return LightingSensorReleaseReplay.MFShutdown();'
        'int MFCreateAttributes(out IntPtr p, uint n)' = 'return LightingSensorReleaseReplay.MFCreateAttributes(out p, n);'
        'int MFCreateMediaType(out IntPtr p)' = 'return LightingSensorReleaseReplay.MFCreateMediaType(out p);'
        'int MFEnumDeviceSources(IntPtr attrs, out IntPtr list, out uint count)' = 'return LightingSensorReleaseReplay.MFEnumDeviceSources(attrs, out list, out count);'
        'int MFCreateSourceReaderFromMediaSource(IntPtr source, IntPtr attrs, out IntPtr reader)' = 'return LightingSensorReleaseReplay.MFCreateSourceReaderFromMediaSource(source, attrs, out reader);'
    }
    foreach ($signature in $cameraImports.Keys) {
        $declaration = [regex]('  \[DllImport\([^\r\n]+\)\] public static extern ' + [regex]::Escape($signature) + ';')
        if ($declaration.Matches($cameraSource).Count -ne 1) { throw ('Camera native test seam drifted: ' + $signature) }
        $cameraSource = $declaration.Replace($cameraSource, ('  public static ' + $signature + ' { ' + $cameraImports[$signature] + ' }'))
    }
    $cameraSource = $cameraSource.Replace('Marshal.GetIUnknownForObject(this)', 'LightingSensorReleaseReplay.Callback(this)').Replace('Marshal.Release(callback)', 'LightingSensorReleaseReplay.ReleaseCallback(callback)')
    $mock = $mock.Substring(0, $cameraAt) + $cameraSource + $mock.Substring($cameraEnd)
    # Only OS entry points are mocked; real ABI slots, async cancellation,
    # bitmap lifetime, selection and worker decisions execute unchanged.
    $headAt = $mock.IndexOf('static class HeadWinRt {')
    $headEnd = $mock.IndexOf('sealed class WindowsHeadDetector', $headAt)
    if ($headAt -lt 0 -or $headEnd -le $headAt) { throw 'Head ABI mock boundary drifted' }
    $headSource = $mock.Substring($headAt, $headEnd - $headAt)
    $headImports = @{
        'int RoInitialize(uint kind)' = 'return LightingHeadReplay.RoInitialize(kind);'
        'void RoUninitialize()' = 'LightingHeadReplay.RoUninitialize();'
        'int WindowsCreateString(string value,int length,out IntPtr text)' = 'return LightingHeadReplay.CreateString(value,length,out text);'
        'int WindowsDeleteString(IntPtr text)' = 'return LightingHeadReplay.DeleteString(text);'
        'int RoGetActivationFactory(IntPtr name,ref Guid iid,out IntPtr value)' = 'return LightingHeadReplay.Factory(name,ref iid,out value);'
    }
    foreach ($signature in $headImports.Keys) {
        $declaration = [regex]('  \[DllImport\([^\r\n]+\)\]\s+(?:public )?static extern ' + [regex]::Escape($signature) + ';')
        if ($declaration.Matches($headSource).Count -ne 1) { throw ('Head native test seam drifted: ' + $signature) }
        $headSource = $declaration.Replace($headSource, ('  public static ' + $signature + ' { ' + $headImports[$signature] + ' }'))
    }
    $mock = $mock.Substring(0, $headAt) + $headSource + $mock.Substring($headEnd)
    # Record the production decision; do not substitute its threshold/formula.
    $decision = [regex]'bool lampDith = [^;]+;'
    if ($decision.Matches($mock).Count -ne 1) { throw 'Dither observation seam drifted' }
    $mock = $decision.Replace($mock, '$0 ColourTestLampDither[i] = lampDith;')
    $pace = [regex]'(?s)  void Pace\(int us\) \{.*?\n  \}'
    if ($pace.Matches($mock).Count -ne 1) { throw 'Pacing test seam drifted' }
    $mock = $pace.Replace($mock, '  void Pace(int us) { lock (ColourTestIOLock) { ColourTestEvents.Add(-us); } }')
    # Execute the full production Loop with virtual time and synthetic work.
    # Keep its decisions/conditions/arithmetic intact; never launch Start().
    $loopPattern = [regex]'(?s)  void Loop\(\) \{.*?\n  \}'
    if ($loopPattern.Matches($mock).Count -ne 1) { throw 'Scheduler test seam drifted' }
    $loop = $loopPattern.Match($mock).Value
    $replayLoop = $loop.Replace('Stopwatch', 'LightingReplayClock').Replace('Thread.Sleep', 'LightingReplayClock.Sleep').Replace('Thread.SpinWait', 'LightingReplayClock.SpinWait')
    $replayLoop = $replayLoop.Replace('timeBeginPeriod(1)', 'LightingReplayClock.Begin(1)').Replace('timeEndPeriod(1)', 'LightingReplayClock.End(1)')
    $replayLoop = $replayLoop.Replace('        Frame(', '        CadenceTestFrame(').Replace('        Push();', '        CadenceTestPush();').Replace('        PublishFrame();', '        CadenceTestPublish();')
    $mock = $mock.Replace($loop, $replayLoop).Replace('public class LampEngine {', 'public partial class LampEngine {')
    $mockPath = Join-Path $folder 'replay.cs'
    [IO.File]::WriteAllText($mockPath, $mock, [Text.Encoding]::ASCII)
    $harness = Join-Path $Root 'tests/native/lighting_colour_harness.cs.txt'
    $cadence = Join-Path $Root 'tests/native/lighting_cadence_harness.cs.txt'
    $motion = Join-Path $Root 'tests/native/lighting_motion_harness.cs.txt'
    $alive = Join-Path $Root 'tests/native/lighting_alive_harness.cs.txt'
    $playback = Join-Path $Root 'tests/native/lighting_playback_harness.cs.txt'
    $sensorRelease = Join-Path $Root 'tests/native/lighting_sensor_release_harness.cs.txt'
    $head = Join-Path $Root 'tests/native/lighting_head_harness.cs.txt'
    & $csc /nologo /target:library /langversion:5 /optimize+ /r:System.dll /r:System.Core.dll "/out:$folder\replay.dll" $mockPath $harness $cadence $motion $alive $playback $sensorRelease $head
    if ($LASTEXITCODE -ne 0) { throw 'Lighting C# colour replay compile failed' }
    [void][Reflection.Assembly]::LoadFrom((Join-Path $folder 'replay.dll'))
    [LightingColourReplay]::Run()
    [LightingCadenceReplay]::Run()
    [LightingMotionReplay]::Run()
    [LightingAliveReplay]::Run()
    [LightingPlaybackReplay]::Run()
    [LightingSensorReleaseReplay]::Run()
    [LightingHeadReplay]::Run()
    & (Join-Path $Root 'tests/lighting_playback_state.ps1') -Root $Root
    & (Join-Path $Root 'tests/lighting_alive_state.ps1') -Root $Root
    & (Join-Path $Root 'tests/lighting_report_state.ps1') -Root $Root
    [LightingHeadReplay]::ProbeOS([Reflection.Assembly]::LoadFile((Join-Path $folder 'original.dll')))
} finally {
    # Framework keeps a loaded DLL locked until this short-lived CI process ends.
    Get-ChildItem -LiteralPath $folder -Filter '*.cs' | Remove-Item -Force
    Remove-Item -LiteralPath (Join-Path $folder 'original.dll') -Force -ErrorAction SilentlyContinue
}
