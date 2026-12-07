#requires -Version 5.1
<#
  AURA-BACKGROUND  v3
  Smooth animated keyboard lighting, direct HID LampArray control.

  WHAT CHANGED IN v3
    * The animation loop now runs in COMPILED C# on its own high-priority
      thread. PowerShell only sets things up. This is the real fix for the
      stutter: an interpreted loop cannot hold a 16 ms frame budget.
    * Frame pacing is sleep-then-spin, so frames land on time instead of
      drifting by whatever Start-Sleep felt like.
    * The gradient is now CYCLIC. The last colour blends back into the
      first, so a colour leaving the right edge returns on the left with
      no seam.

  QUICK USE
    .\Aura-Background.ps1 -Effect gradient -Colors "#FF0000,#FF7F00,#FFFF00,#00FF00,#0000FF,#8B00FF"
    .\Aura-Background.ps1 -Effect rainbow -Fps 60
    .\Aura-Background.ps1 -Effect off
    .\Aura-Background.ps1 -Restore
#>

[CmdletBinding()]
param(
    [ValidateSet('wave','rainbow','breathe','comet','pulse','scanner','fire',
                 'gradient','static','off',
                 'spectrum','vumeter','beat','pulsebass',
                 'ambient','cycle','strobe','stars','ripple','aurora','alive','facetrack',
                 'battery','cpu','clock',
                 'zonetest')]
    [string]$Effect = 'gradient',

    [string]$Colors = '#FF0000,#FF7F00,#FFFF00,#00FF00,#0000FF,#8B00FF',
    [string]$Color  = '#00B4FF',
    [string]$Color2 = '#FF0066',

    # Relative band width per colour, same order and count as -Colors.
    # '2,1' gives the first colour twice the strip of the second. Empty or
    # the wrong count means even, which is what it always did.
    [string]$Widths = '',
    [string]$BarWidths = '',

    [ValidateRange(0.01, 50.0)]
    [double]$Speed = 1.0,

    [ValidateRange(0.0, 1.0)]
    [double]$Brightness = 1.0,

    # Global delivery target, independent of every group's animation speed.
    # Device minimum intervals, report pacing and sustained-load backoff apply.
    [ValidateRange(5, 240)]
    [int]$Fps = 60,

    [string]$Custom,

    # Process id of the app that launched us, or 0 when run by hand.
    #
    # Nothing else ties this process to the tray app, so if the app died the
    # engine carried on forever: an invisible powershell.exe still driving
    # the keyboard, with no tray icon left to stop it. The only way out was
    # Task Manager. When an owner is given we watch it, and shut ourselves
    # down properly the moment it disappears.
    #
    # Zones.ps1, MyEffect.ps1 and a manual run pass nothing, so they keep
    # the old behaviour of running until told to stop.
    [int]$OwnerPid = 0,

    # Native panel owns press/hold/mode arbitration. In this mode the engine
    # consumes absolute live.txt levels, never the same Custom press twice.
    [switch]$NativeBrightness,
    [ValidateSet('auto','on','off')]
    [string]$Smooth = 'auto',
    # Output calibration is separate from the palette and master curve.
    [ValidateRange(0,100)][int]$WhiteRed = 100,
    [ValidateRange(0,100)][int]$WhiteGreen = 100,
    [ValidateRange(0,100)][int]$WhiteBlue = 100,
    [ValidateRange(0,100)][int]$BarWhiteRed = 100,
    [ValidateRange(0,100)][int]$BarWhiteGreen = 100,
    [ValidateRange(0,100)][int]$BarWhiteBlue = 100,

    # Hardware backlight level to hold, 0 to 3, or -1 to leave it alone.
    #
    # Defaults to full. This is not the app's brightness slider - that
    # scales the colour values we send and is still the control the user
    # actually adjusts. This is the controller's own master level, which
    # only has four steps and gates everything above it, so holding it at
    # the top gives the slider its full range to work in.
    [int]$KbdBacklight = 3,

    [switch]$Mirror,
    [switch]$Reverse,

    # Briefly show battery status when the charger is plugged in or pulled
    # out, and when the battery gets low, then return to the chosen effect.
    [switch]$OverlayOn,

    # ---- light bar overrides -------------------------------------------
    # Anything omitted follows the keyboard's setting.
    [string]$BarEffect,
    [string]$BarColors,
    [double]$BarSpeed = -1,
    [double]$BarBrightness = -1,
    [switch]$BarMirror,
    [switch]$BarReverse,
    [ValidateSet('','on','off')]
    [string]$BarEqualise = '',
    [ValidateSet('','across','loop')]
    [string]$BarLayout = '',
    [switch]$BarOff,
    [switch]$KbdOff,
    # Master level, applied on top of each group's own brightness. The
    # Fn keys and the panel's master slider both drive this.
    [double]$Master = 1.0,
    [switch]$Restore,
    [switch]$Quiet,

    # Even out the apparent brightness of the palette so no one colour
    # (yellow especially) drowns out the rest. On by default.
    [ValidateSet('on','off')]
    [string]$Equalise = 'on',

    # across = left-to-right. loop = travels around the chassis perimeter,
    # so the light bar genuinely circles instead of pulsing as one block.
    [switch]$NoLive,
    [ValidateSet('across','loop')]
    [string]$Layout = 'loop',

    # Used by Zones.ps1: light only these zone numbers, hold, then exit.
    [string]$ZoneTest = '',
    [double]$HoldSeconds = 1.5,

    # What to leave the keyboard doing when this stops.
    #   off      all lamps dark
    #   white    plain white, so the keys stay readable
    #   firmware hand control back and let the keyboard do its own thing
    [ValidateSet('off','white','firmware')]
    [string]$OnExit = 'off',

    # Used by Zones.ps1: walk the ring one lamp at a time to show the path.
    [switch]$ChaseTest,
    [ValidateSet('bar','kbd')]
    [string]$ChaseWhich = 'bar'
)

$ErrorActionPreference = 'Stop'
function Say($msg, $col = 'Gray') { if (-not $Quiet) { Write-Host $msg -ForegroundColor $col } }

# ============================================================================
# NATIVE + COMPILED ENGINE
# ============================================================================
# The C# below is ~66 KB and used to be handed to Add-Type on every single
# start, which meant waiting for a compiler before a single key lit up.
# Setup now pre-builds it into Engine.dll, so the normal path is just loading
# an assembly. The source is still here and still compiles on demand: that is
# what happens if the DLL is missing, stale, or built by a different runtime,
# so a failed or half-finished Setup degrades to "slow" instead of "broken".
$EngineSource = $MyInvocation.MyCommand.Path
$Here = Split-Path -Parent $EngineSource
$EngineDll = Join-Path $Here 'Engine.dll'
if (-not ('LampEngine' -as [type])) {
    if (Test-Path $EngineDll) {
        try {
            # Also works for the native EXE's separately named bundled copy.
            $src = Get-Item -LiteralPath $EngineSource -ErrorAction SilentlyContinue
            $dll = Get-Item $EngineDll
            # A DLL older than the script it came from is from a previous
            # version. Ignore it rather than run yesterday's engine.
            if (-not $src -or $dll.LastWriteTime -ge $src.LastWriteTime) {
                Add-Type -Path $EngineDll -ErrorAction Stop
            }
        } catch { }
    }
}

if (-not ('HidNative' -as [type])) {
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Threading;

public static class AuraPowerWatch {
  static int _wakes = 0;
  public static volatile bool SensorsPaused = false;
  static bool _hooked = false;
  public static void Start() {
    if (_hooked) return;
    _hooked = true;
    try { Microsoft.Win32.SystemEvents.PowerModeChanged += OnPower; } catch { }
    try { Microsoft.Win32.SystemEvents.SessionSwitch += OnSession; } catch { }
  }
  public static void Stop() {
    if (!_hooked) return;
    _hooked = false;
    try { Microsoft.Win32.SystemEvents.PowerModeChanged -= OnPower; } catch { }
    try { Microsoft.Win32.SystemEvents.SessionSwitch -= OnSession; } catch { }
  }
  static void OnPower(object s, Microsoft.Win32.PowerModeChangedEventArgs e) {
    if (e.Mode == Microsoft.Win32.PowerModes.Suspend) SensorsPaused = true;
    if (e.Mode == Microsoft.Win32.PowerModes.Resume) { SensorsPaused = false; Interlocked.Increment(ref _wakes); }
  }
  static void OnSession(object s, Microsoft.Win32.SessionSwitchEventArgs e) {
    if (e.Reason == Microsoft.Win32.SessionSwitchReason.SessionLock ||
        e.Reason == Microsoft.Win32.SessionSwitchReason.SessionLogoff ||
        e.Reason == Microsoft.Win32.SessionSwitchReason.ConsoleDisconnect ||
        e.Reason == Microsoft.Win32.SessionSwitchReason.RemoteDisconnect) SensorsPaused = true;
    if (e.Reason == Microsoft.Win32.SessionSwitchReason.SessionUnlock ||
        e.Reason == Microsoft.Win32.SessionSwitchReason.SessionLogon ||
        e.Reason == Microsoft.Win32.SessionSwitchReason.ConsoleConnect ||
        e.Reason == Microsoft.Win32.SessionSwitchReason.RemoteConnect) SensorsPaused = false;
    Interlocked.Increment(ref _wakes);
  }
  public static int ConsumeWakes() { return Interlocked.Exchange(ref _wakes, 0); }
}

public static class HidNative {
  [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)]
  public static extern IntPtr CreateFileW(string path, uint access, uint share, IntPtr sa, uint disp, uint flags, IntPtr tmpl);
  [DllImport("kernel32.dll", SetLastError=true)]
  public static extern bool CloseHandle(IntPtr h);
  [DllImport("kernel32.dll", SetLastError=true)]
  public static extern bool WriteFile(IntPtr h, byte[] buf, uint n, out uint written, IntPtr ov);
  [DllImport("hid.dll", SetLastError=true)]
  public static extern bool HidD_GetPreparsedData(IntPtr h, out IntPtr pp);
  [DllImport("hid.dll", SetLastError=true)]
  public static extern bool HidD_FreePreparsedData(IntPtr pp);
  [DllImport("hid.dll", SetLastError=true)]
  public static extern int HidP_GetCaps(IntPtr pp, byte[] caps);
  [DllImport("hid.dll", SetLastError=true)]
  public static extern int HidP_GetValueCaps(int type, byte[] vc, ref ushort len, IntPtr pp);
  [DllImport("hid.dll", SetLastError=true)]
  public static extern int HidP_SetUsageValue(int type, ushort page, ushort coll, ushort usage, uint val, IntPtr pp, byte[] rpt, uint len);
  [DllImport("hid.dll", SetLastError=true)]
  public static extern int HidP_GetUsageValue(int type, ushort page, ushort coll, ushort usage, out uint val, IntPtr pp, byte[] rpt, uint len);
  [DllImport("hid.dll", SetLastError=true)]
  public static extern bool HidD_SetFeature(IntPtr h, byte[] buf, int len);
  [DllImport("hid.dll", SetLastError=true)]
  public static extern bool HidD_GetFeature(IntPtr h, byte[] buf, int len);
}
'@
}

if (-not ('LampEngine' -as [type])) {
# If this fails to compile the process would otherwise die here with the
# error going nowhere, and the keyboard would just stay dark. Record it.
try {
Add-Type -TypeDefinition @'
using System;
using System.IO;
using System.Runtime.InteropServices;
using System.Threading;
using System.Diagnostics;


// One palette, complete, as handed from the settings watcher to the render
// thread. Build it, publish it, never touch it again - that is what makes
// the hand-off safe without a lock. W may be null, meaning even bands.
public class PalSet {
  public readonly int[] R, G, B;
  public readonly double[] W;
  public PalSet(int[] r, int[] g, int[] b, double[] w) { R = r; G = g; B = b; W = w; }
  public int Count { get { return R.Length; } }
}

// One independently-controlled set of lamps. The deck keys and the light
// bar each get one of these, so they can run different effects, palettes
// and speeds at the same time.
// One immutable RGB snapshot. No guessed device profile, clipping boost or
// palette rewrite. 100/100/100 is exactly the previous output path.
public sealed class OutputBalance {
  public readonly int Red, Green, Blue;
  static int Gain(int value) { return value >= 0 && value <= 100 ? value : 100; }
  public OutputBalance(int red, int green, int blue) {
    Red=Gain(red); Green=Gain(green); Blue=Gain(blue);
  }
}

public class Zone {
  public string Name = "";
  public int[]  Idx  = new int[0];     // indices into the engine's lamp arrays
  public double[] Pos = new double[0]; // 0..1 travel position within this group
  public double[] PosAcross = null;
  public double[] PosLoop   = null;
  public int N { get { return Idx.Length; } }

  public string Effect = "gradient";
  public double Speed  = 1.0;
  public double Brightness = 1.0;   // this group's own slider, 0..1
  public double Master     = 1.0;   // master slider / Fn keys, 0..1
  public OutputBalance Balance = new OutputBalance(100,100,100);
  public volatile OutputBalance LiveBalance = null;
  public bool   Mirror = false, Reverse = false, Equalise = true, Loop = false, SoftBlend = true;
  public bool   Enabled = true;
  public double Dir { get { return Reverse ? -1.0 : 1.0; } }

  public int[] PalR = new int[] { 255, 0, 0 };
  public int[] PalG = new int[] { 0, 255, 0 };
  public int[] PalB = new int[] { 0, 0, 255 };
  // How wide each colour's band is, relative to the others. All 1 = the
  // even spacing this had before widths existed. Null or wrong-length is
  // treated as all 1, so an old theme file still behaves the same.
  public double[] PalW = null;

  public double[] plR, plG, plB, palGain;

  // The palette being faded OUT of, held for the length of a changeover.
  //
  // Swapping the palette outright is what made changing a colour flash.
  // The cycle keeps running while the colours underneath it are replaced,
  // so whatever the lamps were showing jumped straight to whatever the new
  // palette says for that same point in the cycle - measured at up to the
  // full 255 in a single frame, worst exactly when the strip was already
  // mid-crossfade. Keeping the old palette for a moment and easing across
  // turns that step into a short, deliberate blend, which is what the eye
  // reads as "the colours changed" rather than "something glitched".
  public double[] oldR, oldG, oldB, oldGain;
  public double[] oldW = null;
  public int      oldCount = 0;
  public double   XfadeLeft = 0.0;      // seconds remaining, 0 = not fading
  public double   XfadeTotal = 0.0;

  public double[] Heat = new double[0];
  public double Phase = 0.0;
  public AliveAgent Creature = new AliveAgent();

  // live-update inbox, same pattern as the engine's
  public volatile int    LiveBrightness = -1;
  public volatile int    LiveMaster     = -1;
  public volatile int    LiveSpeedMilli = -1;
  public volatile string LiveEffect     = null;
  public volatile int    LiveFlags = -1;
  public volatile int    LiveEnabled = -1;
  public volatile bool   LiveDirty = false;

  // A whole palette handed over in one go.
  //
  // These used to be four separate volatile arrays (LivePalR, LivePalG,
  // LivePalB, LivePalW) assigned one after another by the watcher thread
  // while the render thread read them. Changing a colour without changing
  // how MANY colours there are keeps every length the same, so the
  // length check could not tell a half-applied update from a finished
  // one, and a frame could be drawn with red from the new palette and
  // blue from the old one. One wrong frame is a visible flash - the
  // flicker seen on every change.
  //
  // Bundling them means the hand-off is a single reference assignment,
  // which is atomic: the render thread sees either the entire old palette
  // or the entire new one. Nothing is ever mutated after publishing, so
  // there is nothing to tear.
  public volatile PalSet LivePal = null;

  public void Alloc() {
    Heat = new double[Idx.Length];
  }
}

// Resolve byte-aligned LampMultiUpdate geometry before the engine writes it.
// FeatureReportByteLength can include padding for OTHER reports. A value probe
// can identify a first or a last repeated field; never assume either one.
// Alive uses numerical signals only. No speech, faces, process names or files.
// Small fixed neural animation policy. Training/provenance: train_alive_policy.py.
// Inputs are bounded numeric summaries plus transient curiosity/goal distance.
// Outputs: four behaviour scores, then aim/split/pace. No runtime learning/I/O.
public static class AlivePolicy {
  // BEGIN GENERATED ALIVE POLICY
  static readonly double[] Weights = new double[] {
    0.119847616, 0.1341142414, 0.2548862172, -0.2139514099, -0.129050774, 0.07690759812, 0.2463863248, -0.01630336728,
    0.7336694288, 0.5098202787, -0.7635513697, -0.08427032405, -0.07194680959, 1.038845289, 0.1186082167, 0.06676514087,
    -0.0338413565, -0.1425973971, -0.001243957262, 0.05538053646, -0.2841704365, -0.2650681895, 0.453830539, 0.01012562456,
    0.9212713037, -0.04710727193, -0.1828022032, 0.04351561397, 0.2155442261, -0.009952568779, -0.1233935479, -0.0933484762,
    -0.4253407057, -0.2946104007, -0.1366707897, -0.1587049985, -0.1611748685, 0.002422640494, 0.0233539258, 0.03399397575,
    0.2510335106, -0.2984591581, -0.0495877008, -0.5523801008, 0.703848904, 0.3891120205, 0.2763859665, 0.5137524606,
    0.1249178348, -0.1630149989, -0.2564288224, -0.009720849242, 0.3546101327, 0.1604380917, -0.9844333138, -0.0255698157,
    0.02873423064, 0.01829062465, 1.097556287, 1.197433696, 1.364802472, 1.48933468, -0.00533050623, 0.02573149635,
    -0.02623082361, -0.1904272648, 0.2317183657, -0.7370151341, 0.1881360182, -0.3600679153, 0.1593542408, 0.05570161237,
    -0.07588312469, -0.138857234, 0.217130093, 0.3769447157, -0.08005693416, -0.07772553638, 0.6233046819, 0.3200520978,
    0.4216570103, -0.04199380299, -0.07172471809, -0.09254775285, 0.02299788645, -0.407199445, 0.05938172411, -0.1303262987,
    -0.03390525689, 0.02569903227, 0.01825810131, 1.526720872, 1.337814763, 1.315118792, 1.191216754, -0.01051968819,
    0.03028046572, -0.02351111168, -0.2372268517, 0.3597082751, 0.3932390958, -0.5408543963, 0.3455558039, -0.09885797152,
    -0.03016498938, -0.02393402313, -0.1854208991, 0.332250281, 0.09130631236, -0.1832958621, 0.06035250506, 0.09795066472,
    0.0583027777, 3.61820742, -1.522494875, -1.504304716, -1.567362435, 0.002404797077, 0.082797507, -0.02868150613,
    0.4583419001, 0.2877128264, 0.173341067, 0.1602096245, 0.3937846747, -0.06855119397, -0.06407278745, -0.1142133399,
    0.2382276009, 0.2769134887, 0.08161324775, 0.1683151032, -0.9245249944, -0.6925924787, -1.887560922, 2.367395579,
    -2.098425145, -0.7852098343, -0.8009530339, -1.429202025, -0.7525068769, -0.94143898, 1.062150158, -2.164683102,
    -0.8406558523, 1.610544807, -1.309723319, -0.9193090144, -0.6615663753, 0.7083886477, -0.07118152899, 1.990734156,
    -1.496736711, -0.890274573, 0.9416967046, 0.4968984945, 0.3989473963, 0.2738734221, -0.1012686222, -0.9487269563,
    -0.9073997683, -1.112785605, 0.8032996181, 0.4737739904, -2.0625789, 2.063557731, 1.771220682, 1.856889276,
    -1.462107323, 1.162619309, 0.2539915009, 1.107353479, 2.750125258, 1.3877309, -1.564686843, -0.05069289153,
    0.2758005943, 0.7640706413, 1.764022898, -0.2889890218, -1.708476127, -0.02471663644, 0.2353033762, 0.7388843194,
    0.6304452196, -1.044406503, 1.102418443, -0.7282916316, -0.3872323568, 4.181669396, -0.8605900051, -0.6203266736,
    -3.975768133, -0.6858930235, -0.03509636802, -0.5802264954, -0.3315559079, 0.7855872053, 1.278137761, 0.0393043144,
    -0.3585417214, 0.7115068194, 0.05966939135, -0.3054571499, -1.920808437, -0.02529960455, 0.2570267536, 0.03440374707,
    0.6999740634, -0.4648982478, -0.1123283025, 0.8833529865, 1.141754396, -1.559407458, 0.7714477513, 0.08901570242,
    0.5419861945, -0.616255686, 0.1066119397, 1.523791422, -0.1574242304, -0.8935571883, -0.4142341724
  };
  // END GENERATED ALIVE POLICY
  public static double Sigmoid(double x) {
    return 1.0 / (1.0 + Math.Exp(-Math.Max(-40.0, Math.Min(40.0, x))));
  }
  public static bool Predict(double[] input, double[] hidden, double[] output) {
    for (int i = 0; i < 12; i++) {
      double sum = Weights[i * 11 + 10];
      for (int j = 0; j < 10; j++) sum += Weights[i * 11 + j] * AliveMath.Unit(input[j]);
      hidden[i] = Math.Tanh(sum);
    }
    for (int i = 0; i < 7; i++) {
      double sum = Weights[132 + i * 13 + 12];
      for (int j = 0; j < 12; j++) sum += Weights[132 + i * 13 + j] * hidden[j];
      if (Double.IsNaN(sum) || Double.IsInfinity(sum)) return false;
      output[i] = i < 4 ? sum : Sigmoid(sum);
    }
    return true;
  }
}

// Bounded scalar audio cues, not music/genre/emotion recognition. Only the
// already consented fresh source reaches this gate. No audio buffers/history.
public sealed class AliveHearing {
  public double Level = 0.0, Rhythm = 0.0, Startle = 0.0, Pulse = 0.0;
  public double Floor = 0.035;
  double remainder = 0.0, previous = 0.0, previousBeat = 0.0;
  double age = 10.0, interval = 0.0, regular = 0.0, steady = 0.0;
  double evidence = 0.0, loudAge = 0.0, cooldown = 0.0;
  public void Reset() {
    Level = Rhythm = Startle = Pulse = remainder = previous = previousBeat = 0.0;
    interval = regular = steady = evidence = loudAge = cooldown = 0.0;
    age = 10.0; Floor = 0.035;
  }
  public void Advance(double dt, double raw, double beat, bool permitted) {
    if (!permitted) { Reset(); return; }
    if (Double.IsNaN(dt) || Double.IsInfinity(dt) || dt <= 0.0 || dt > 1.5) return;
    raw = AliveMath.Unit(raw); beat = AliveMath.Unit(beat);
    remainder += dt;
    while (remainder + 0.0000000001 >= 0.05) {
      remainder -= 0.05; age += 0.05;
      cooldown = Math.Max(0.0, cooldown - 0.05);
      Startle = Math.Max(0.0, Startle - 0.05 / 1.6);
      Rhythm = Math.Max(0.0, Rhythm - 0.05 / 4.0);
      Pulse = Math.Max(0.0, Pulse - 0.05 / 0.45);
      double change = Math.Abs(raw - previous);
      bool pulse = raw > 0.10 && ((raw - previous > 0.035) || (beat > 0.70 && previousBeat <= 0.70));
      if (pulse && age >= 0.24) {
        if (age <= 1.5) {
          regular = interval > 0.0 && Math.Abs(age - interval) < Math.Max(0.10, interval * 0.25) ? regular + 1.0 : 1.0;
          interval = age;
          if (regular >= 3.0) { Rhythm = Math.Min(1.0, Rhythm + 0.55); Pulse = 1.0; }
        } else { interval = 0.0; regular = 0.0; }
        age = 0.0;
      }
      // Slowly learn steady low/mid-level background, never normalize a loud
      // event into silence or learn rhythmic material as the noise floor.
      steady = change < 0.012 && Rhythm < 0.15 && raw < 0.25 ? steady + 0.05 : 0.0;
      double floorTarget = steady > 2.5 ? Math.Min(0.20, raw) : Math.Min(Floor, raw);
      Floor = AliveMath.Follow(Floor, floorTarget, 0.05, floorTarget > Floor ? 8.0 : 2.0);
      double gate = Math.Max(0.065, Floor + 0.035);
      double wanted = Math.Sqrt(AliveMath.Unit((raw - gate) / 0.55));
      evidence = Math.Max(0.0, Math.Min(0.8, evidence + 0.05 * (wanted > 0.5 ? 1.0 : -2.0)));
      // One short spike does not choose Listening or disturb sleep. A real
      // high-level event needs two 20Hz observations and has a six-second holdoff.
      double wasLoud = loudAge;
      loudAge = raw > 0.82 ? loudAge + 0.05 : 0.0;
      if (loudAge >= 0.10 && wasLoud < 0.10 && cooldown <= 0.0) { Startle = 1.0; cooldown = 6.0; }
      double audible = evidence >= 0.30 || Rhythm > 0.35 || Startle > 0.0 ? wanted : 0.0;
      Level = AliveMath.Follow(Level, audible, 0.05, audible > Level ? 0.18 : 0.65);
      previous = raw; previousBeat = beat;
    }
    if (remainder < 0.0) remainder = 0.0;
  }
}

// Transient shared animation controller. All timers use bounded WALL time.
// The standalone speed/loop parameters remain for policy replay; the linked
// engine always uses one normal-speed controller, independent of saved effects.
// Energy/boredom/engagement describe animation, not measurements of a person.
public sealed class AliveAgent {
  readonly double[] input = new double[10];
  readonly double[] sampled = new double[10];
  readonly double[] hidden = new double[12];
  readonly double[] output = new double[7];
  readonly double[] baseline = new double[8];
  readonly double[] habit = new double[8];
  readonly double[] eventLevel = new double[8];
  readonly double[] sleepBackground = new double[8];
  readonly double[] adjusted = new double[4];
  public bool Ready = false;
  public int Mode = 0; // Resting / Playing / Tracking / Listening, authored animation
  public double Position = 0.5, Goal = 0.5, Velocity = 0.0;
  public double Split = 0.35, Pace = 0.3, Blend = 0.0, FrontFocus = 0.0;
  public double Energy = 0.78, Interest = 0.0, Habituation = 0.0, Novelty = 0.0;
  public double ComputerPressure = 0.0; // authored arousal, not temperature or emotion
  // Engagement is the legacy A4 field name for the combined Interest readout.
  public double Boredom = 0.0, Engagement = 0.0, SoundRhythm = 0.0, Startle = 0.0, SoundPulse = 0.0;
  public int ListeningStyle = 0; // gentle / rhythmic / startled, not an emotion detector
  public double SleepDepth = 0.0, Night = 0.0, CommitLeft = 0.0, SleepLeft = 0.0;
  public double TargetAge = 0.0, EventAge = 0.0, SleepOffset = 0.0;
  public double SleepBlend = 0.0; // fade to a local, stationary breathing pool
  public int Candidate = 0, BehaviourCandidate = 0, SleepStage = 0, Reason = 0, LastEvent = 0;
  public int Target = 0, SampleMask = -1; // none / computer / sound / Move A..D / detected face position
  double remainder = 0.0, age = 0.0, dwell = 0.0, arrival = 0.0, awakeAge = 0.0;
  double stageAge = 0.0, wakeEvidence = 0.0, attentionCooldown = 0.0, focusStrength = 0.0;
  double wantSplit = 0.35, wantPace = 0.3;
  bool deepPlanned = false, previousHeadPermit = false;
  double headStrength = 0.0, headPosition = 0.5;
  public bool SampleHead = false;
  int ticks = 0, previousMask = 15;
  uint seed = 190819;
  const double Step = 1.0 / 120.0;
  public double Feature(int i) { return Ready ? sampled[i] : 0.0; }
  public double Hidden(int i) { return Ready ? hidden[i] : 0.0; }
  public double Score(int i) { return Ready ? AlivePolicy.Sigmoid(output[i]) : 0.0; }
  public double Action(int i) { return Ready ? output[i + 4] : 0.0; }
  public double Drive(int i) { return Ready ? AlivePolicy.Sigmoid(adjusted[i]) : 0.0; }
  public void Reset() {
    Ready = false; Mode = 0; Position = Goal = 0.5; Velocity = Blend = FrontFocus = 0.0;
    Split = wantSplit = 0.35; Pace = wantPace = 0.3;
    Energy = 0.78; Interest = Habituation = Novelty = SleepDepth = Night = 0.0;
    ComputerPressure = Boredom = Engagement = SoundRhythm = Startle = SoundPulse = 0.0; ListeningStyle = 0;
    CommitLeft = SleepLeft = TargetAge = EventAge = SleepOffset = focusStrength = 0.0;
    SleepBlend = 0.0;
    remainder = age = dwell = arrival = awakeAge = stageAge = wakeEvidence = attentionCooldown = 0.0;
    ticks = 0; seed = 190819; Candidate = BehaviourCandidate = SleepStage = Reason = LastEvent = Target = 0;
    SampleMask = -1; previousMask = 15; deepPlanned = false;
    for (int i = 0; i < 10; i++) { input[i] = 0.0; sampled[i] = 0.0; }
    for (int i = 0; i < 8; i++) baseline[i] = habit[i] = eventLevel[i] = sleepBackground[i] = 0.0;
    for (int i = 0; i < 7; i++) output[i] = 0.0;
    previousHeadPermit = SampleHead = false; headStrength = 0.0; headPosition = 0.5;
    for (int i = 0; i < 12; i++) hidden[i] = 0.0;
    for (int i = 0; i < 4; i++) adjusted[i] = 0.0;
  }
  // Render/telemetry views copy one shared decision, never run another brain.
  // Only Tracking is projected into the bar's front half; play can roam the ring.
  public void CopyFrom(AliveAgent other, bool perimeter) {
    Ready=other.Ready;Mode=other.Mode;Candidate=other.Candidate;BehaviourCandidate=other.BehaviourCandidate;
    double scale = perimeter ? 1.0 - other.FrontFocus * 0.5 : 1.0;
    Position=0.5+(other.Position-0.5)*scale;Goal=0.5+(other.Goal-0.5)*scale;Velocity=other.Velocity*scale;
    Split=other.Split;Pace=other.Pace;Blend=other.Blend;FrontFocus=other.FrontFocus;
    Energy=other.Energy;Interest=other.Interest;Habituation=other.Habituation;Novelty=other.Novelty;
    ComputerPressure=other.ComputerPressure;Boredom=other.Boredom;Engagement=other.Engagement;SoundRhythm=other.SoundRhythm;Startle=other.Startle;SoundPulse=other.SoundPulse;ListeningStyle=other.ListeningStyle;
    SleepDepth=other.SleepDepth;Night=other.Night;CommitLeft=other.CommitLeft;SleepLeft=other.SleepLeft;
    TargetAge=other.TargetAge;EventAge=other.EventAge;SleepOffset=other.SleepOffset;
    SleepBlend=other.SleepBlend;
    SleepStage=other.SleepStage;Reason=other.Reason;LastEvent=other.LastEvent;Target=other.Target;
    SampleMask=other.SampleMask;SampleHead=other.SampleHead;
    for(int i=0;i<10;i++) sampled[i]=other.sampled[i];
    for(int i=0;i<12;i++) hidden[i]=other.hidden[i];
    for(int i=0;i<7;i++) output[i]=other.output[i];
    for(int i=0;i<4;i++) adjusted[i]=other.adjusted[i];
  }
  double RandomUnit() {
    seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
    return (seed & 0x00ffffff) / 16777215.0;
  }
  static double Delta(double a, double b, bool loop) {
    double d = a - b;
    if (loop) { if (d > 0.5) d -= 1.0; else if (d < -0.5) d += 1.0; }
    return d;
  }
  void Steer(double motionStep, bool loop, double limit) {
    bool face = Mode == 2 && Target == 7;
    // Leaving an edge-tracking pose must not snap back to the roam inset.
    double low = face ? 0.0 : Math.Min(0.02, Position);
    double high = face ? 1.0 : Math.Max(0.98, Position);
    if (face) {
      // Critically damped PD (P=4, D=4), derivative on measured velocity:
      // no derivative kick from detector steps. I=0 deliberately: this pose
      // has no static load/bias to cancel and cannot accumulate wind-up.
      double error = Delta(Goal, Position, loop);
      double acceleration = Math.Max(-0.45, Math.Min(0.45, 4.0 * error - 4.0 * Velocity));
      Velocity = Math.Max(-limit, Math.Min(limit, Velocity + acceleration * motionStep));
      double travel = Velocity * motionStep;
      // Stop on the held destination instead of crossing it and ringing.
      if (error * travel >= 0.0 && Math.Abs(travel) >= Math.Abs(error)) {
        Position = Goal; Velocity = 0.0;
      } else Position += travel;
    } else {
      double desired = Math.Max(-limit, Math.Min(limit, Delta(Goal, Position, loop) * 1.8));
      Velocity = AliveMath.Follow(Velocity, desired, motionStep, 0.7);
      Position += Velocity * motionStep;
    }
    if (loop) Position -= Math.Floor(Position);
    else if (Position < low || Position > high) {
      Position = Math.Max(low, Math.Min(high, Position)); Velocity = 0.0;
    }
  }
  // Pose-only entry for the independent Face Tracking effect. No Predict,
  // attention, energy, clock, sleep, hearing or procedural animation executes.
  public void FollowFaceOnly(double dt, bool permitted, double head) {
    if (!permitted) { Reset(); return; }
    if (Double.IsNaN(head) || Double.IsInfinity(head) || head < 0.0 || head > 1.0) {
      Goal = Position; Velocity = remainder = 0.0; return; // hold, never roam
    }
    Mode = 2; Target = 7; Goal = head; Ready = true;
    if (Double.IsNaN(dt) || Double.IsInfinity(dt) || dt <= 0.0 || dt > 1.5) return;
    remainder+=dt;
    while (remainder + 0.0000000001 >= Step) {
      remainder -= Step; Steer(Step, false, 0.20);
    }
    if (remainder < 0.0) remainder = 0.0;
  }
  static bool Permitted(int target, int mask) {
    return target == 1 ? (mask & 1) != 0 : target == 2 ? (mask & 6) != 0 : target >= 3 && (mask & 8) != 0;
  }
  double Stimulus(int i) { return i == 7 ? headStrength : input[i]; }
  double Strength(int target) {
    return target == 1 ? 0.35 * input[0] + 0.2 * input[1] : target >= 2 ? Stimulus(target) : 0.0;
  }
  double Fatigue(int target) { return target == 1 ? Math.Max(habit[0], habit[1]) : target >= 2 ? habit[target] : 0.0; }
  int AttendTarget() {
    if (headStrength > 0.06) return 7;
    int region = 3;
    for (int i = 4; i < 7; i++) if (input[i] > input[region]) region = i;
    // Tracking means a camera target, never a CPU-load peak posing as one.
    return input[region] > 0.08 ? region : 0;
  }
  void Event(int why) { LastEvent = why; EventAge = 0.0; }
  void ForgetTarget() { Target = 0; TargetAge = Interest = focusStrength = 0.0; Goal = Position; }
  void Enter(int next, int why, int focus) {
    int old = Mode;
    Mode = next; age = dwell = arrival = 0.0; Reason = why; Event(why);
    if ((old == 2 || old == 3) && next != old) attentionCooldown = 8.0 + 4.0 * RandomUnit();
    // Seeded variation changes lease/roam lengths, NEVER chooses a state.
    CommitLeft = next == 0 || next == 1 ? 8.0 + 8.0 * RandomUnit() : 6.0 + 6.0 * RandomUnit();
    ForgetTarget();
    if (next == 2 || next == 3) { Target = focus; Interest = focus == 0 ? 0.0 : 1.0; focusStrength = Strength(focus); }
  }
  void BeginSleep() {
    Enter(0, Night > 0.5 ? 7 : 6, 0);
    SleepStage = 1; stageAge = wakeEvidence = 0.0;
    // Enter already holds Goal at Position. Cancel leftover travel, without
    // moving the pose: sleep breathes HERE, not towards the old destination.
    Velocity = 0.0;
    deepPlanned = Night > 0.5 || Energy < 0.22;
    SleepLeft = 120.0 + 300.0 * Night + 60.0 * (1.0 - Energy) + 60.0 * RandomUnit();
    CommitLeft = 2.0;
    for (int i = 0; i < 8; i++) { sleepBackground[i] = baseline[i] = Stimulus(i); eventLevel[i] = 0.0; }
    Novelty = 0.0;
  }
  void Wake(int why) {
    SleepStage = 4; stageAge = wakeEvidence = 0.0; SleepLeft = 0.0;
    CommitLeft = 5.0; Reason = why; Event(why); ForgetTarget();
  }
  public void Advance(double dt, double speed, bool loop, double activity, double load, double sound,
                      double a, double b, double c, double d, double lowBattery,
                      double night = 0.0, int permits = 15, bool perimeter = false,
                      bool headPermit = false, double headX = -1.0,
                      double rhythm = 0.0, double startle = 0.0, double pulse = 0.0) {
    permits &= 15;
    headPermit = headPermit && (permits & 8) != 0;
    if (previousHeadPermit != headPermit) {
      if (Target == 7 && !headPermit) {
        ForgetTarget(); Event(11); Reason = 11;
        if (SleepStage == 0) { Mode = 0; age = dwell = arrival = CommitLeft = 0.0; }
      }
      baseline[7] = habit[7] = eventLevel[7] = sleepBackground[7] = 0.0;
      previousHeadPermit = headPermit; SampleMask = -1; ticks = 0;
    }
    // A presence level is an authored animation stimulus, NOT confidence.
    headStrength = headPermit && !Double.IsNaN(headX) && !Double.IsInfinity(headX) && headX >= 0.0 && headX <= 1.0 ? 0.7 : 0.0;
    if (headStrength > 0.0) {
      // Position change renews interest; a stationary face may become familiar.
      double movement = Math.Abs(headX - headPosition);
      if (movement > 0.025) habit[7] = Math.Max(0.0, habit[7] - movement * 2.0);
      headPosition = headX;
    }
    if (permits != previousMask) {
      // Revocation is not an interesting event and never waits for a lease.
      if (Target != 0 && !Permitted(Target, permits)) {
        ForgetTarget(); Event(11); Reason = 11;
        if (SleepStage == 0) { Mode = 0; age = dwell = arrival = CommitLeft = 0.0; }
      }
      for (int i = 0; i < 7; i++) {
        int bit = i < 2 ? 1 : i == 2 ? 6 : 8;
        if ((permits & bit) == 0) { input[i] = sampled[i] = baseline[i] = habit[i] = eventLevel[i] = sleepBackground[i] = 0.0; }
      }
      if ((permits & 1) == 0) input[7] = sampled[7] = Night = 0.0;
      previousMask = permits; SampleMask = -1; ticks = 0;
    }
    if ((permits & 1) == 0) ComputerPressure = 0.0;
    // Current source cues clear even on a zero-time revocation/stale frame;
    // remembered pose/interest is animation history, not live sound evidence.
    SoundRhythm = (permits & 6) != 0 ? AliveMath.Unit(rhythm) : 0.0;
    Startle = (permits & 6) != 0 ? AliveMath.Unit(startle) : 0.0;
    SoundPulse = (permits & 6) != 0 ? AliveMath.Unit(pulse) : 0.0;
    ListeningStyle = Mode != 3 ? 0 : Startle > 0.05 ? 2 : SoundRhythm > 0.35 ? 1 : 0;
    // No unbounded catch-up after sleep or hostile speed; saved speed is intact.
    if (Double.IsNaN(dt) || Double.IsInfinity(dt) || dt <= 0.0 || dt > 1.5 ||
        Double.IsNaN(speed) || Double.IsInfinity(speed) || speed <= 0.0) return;
    input[0] = (permits & 1) != 0 ? AliveMath.Unit(activity) : 0.0;
    input[1] = (permits & 1) != 0 ? AliveMath.Unit(load) : 0.0;
    input[2] = (permits & 6) != 0 ? AliveMath.Unit(sound) : 0.0;
    input[3] = (permits & 8) != 0 ? AliveMath.Unit(a) : 0.0;
    input[4] = (permits & 8) != 0 ? AliveMath.Unit(b) : 0.0;
    input[5] = (permits & 8) != 0 ? AliveMath.Unit(c) : 0.0;
    input[6] = (permits & 8) != 0 ? AliveMath.Unit(d) : 0.0;
    input[7] = (permits & 1) != 0 ? AliveMath.Unit(lowBattery) : 0.0;
    Night = (permits & 1) != 0 ? AliveMath.Unit(night) : 0.0;
    double motionStep = Step * Math.Min(8.0, speed);
    remainder += dt;
    while (remainder + 0.0000000001 >= Step) {
      remainder -= Step; age += Step; dwell += motionStep;
      EventAge = Math.Min(600.0, EventAge + Step);
      CommitLeft = Math.Max(0.0, CommitLeft - Step);
      attentionCooldown = Math.Max(0.0, attentionCooldown - Step);
      double novelty = 0.0;
      for (int i = 0; i < 8; i++) {
        double weight = i == 1 ? 0.25 : i == 0 ? 0.5 : 1.0;
        // Disappearance is target loss, NOT an exciting new stimulus.
        double difference = Math.Max(0.0, Stimulus(i) - baseline[i]) * weight;
        eventLevel[i] = AliveMath.React(eventLevel[i], difference, Step);
        novelty = Math.Max(novelty, eventLevel[i]);
        baseline[i] = AliveMath.Follow(baseline[i], Stimulus(i), Step, 3.0);
        double adaptation = Stimulus(i) > 0.06 ? (1.0 - eventLevel[i]) / 18.0 - eventLevel[i] * 0.65 : -0.08;
        if (!(Target == 1 ? i < 2 : Target >= 2 && Target == i)) adaptation -= 0.025;
        if (i == 2) adaptation -= SoundRhythm * 0.08;
        habit[i] = AliveMath.Unit(habit[i] + Step * adaptation);
      }
      // Sustained computer load builds arousal slowly, then settles more slowly.
      // It changes body/colour as well as travel; unavailable GPU/heat is not guessed.
      double pressure = AliveMath.Unit((input[1] - 0.45) / 0.5);
      ComputerPressure = AliveMath.Follow(ComputerPressure, pressure, Step, pressure > ComputerPressure ? 6.0 : 18.0);
      Novelty = novelty;
      int attend = AttendTarget();
      double stimulation = Math.Max(Strength(attend), input[2]);
      double recentInput = AliveMath.Unit((input[0] - 0.25 * input[1]) / 0.6);
      Habituation = Target != 0 ? Fatigue(Target) : Math.Max(Fatigue(attend), habit[2]);
      if (Target != 0) {
        TargetAge = Strength(Target) > 0.06 ? 0.0 : Math.Min(600.0, TargetAge + Step);
        double wantedInterest = (1.0 - Habituation) * Math.Max(0.0, 1.0 - TargetAge / 3.0) * (1.0 - AliveMath.Unit(age / 180.0));
        Interest = AliveMath.Follow(Interest, wantedInterest, Step, 1.2);
      }
      if (SleepStage == 0) {
        awakeAge += Step;
        double drain = Mode == 0 ? 0.00018 : 0.00075 + 0.0003 * Pace + 0.0002 * Night;
        Energy = AliveMath.Unit(Energy - Step * drain);
        bool nightRest = Night > 0.5 && Energy < 0.5 && stimulation < 0.35 && recentInput < 0.25;
        // Sustained audible sound can keep a tired creature awake; quiet is
        // not itself a reason to idle when there is still energy for play.
        if (awakeAge > 180.0 && input[2] < 0.45 && (CommitLeft <= 0.0 || Energy < 0.18) && (Energy < 0.35 || nightRest)) BeginSleep();
      } else {
        stageAge += Step;
        Energy = AliveMath.Unit(Energy + Step * (0.0012 + 0.0018 * SleepDepth));
        if (SleepStage != 4) {
          SleepLeft = Math.Max(0.0, SleepLeft - Step);
          double threshold = SleepStage == 3 ? 0.65 : SleepStage == 2 ? 0.5 : 0.45;
          // Unlike slow-changing CPU/background motion, admitted sound does
          // not become harmless merely by being present at sleep entry.
          double wakeSignal = Math.Max(Novelty, input[2]);
          for (int i = 0; i < 8; i++) {
            double weight = i == 1 ? 0.25 : i == 0 ? 1.5 : 1.0;
            wakeSignal = Math.Max(wakeSignal, Math.Max(0.0, Stimulus(i) - sleepBackground[i]) * weight);
          }
          wakeEvidence = Math.Max(0.0, Math.Min(2.0, wakeEvidence + Step * (wakeSignal > threshold ? 1.0 : -2.0)));
          if (SleepLeft <= 0.0 || Energy >= 0.88) Wake(10);
          else if (CommitLeft <= 0.0 && wakeEvidence >= (SleepStage == 3 ? 1.5 : 0.6)) Wake(9);
          else if (SleepStage == 1 && stageAge >= 12.0) { SleepStage = 2; stageAge = wakeEvidence = 0.0; CommitLeft = 4.0; }
          else if (SleepStage == 2 && stageAge >= 32.0 && deepPlanned) { SleepStage = 3; stageAge = wakeEvidence = 0.0; CommitLeft = 8.0; }
          Reason = SleepStage == 4 ? Reason : 8;
        } else if (stageAge >= 5.0) {
          SleepStage = 0; stageAge = awakeAge = age = 0.0; CommitLeft = 4.0;
          // An interrupted rest does not manufacture energy.
          attentionCooldown = 6.0; Reason = 12;
          for (int i = 0; i < 8; i++) habit[i] *= 0.5;
        }
      }
      double depth = SleepStage == 1 ? 0.25 : SleepStage == 2 ? 0.6 : SleepStage == 3 ? 0.92 : 0.0;
      SleepDepth = AliveMath.Follow(SleepDepth, depth, Step, SleepStage == 3 ? 10.0 : 4.0);
      SleepOffset += motionStep * SleepDepth;
      SleepBlend = AliveMath.Follow(SleepBlend, SleepStage >= 1 && SleepStage <= 3 ? 1.0 : 0.0, Step, 2.0);
      double distance = Math.Abs(Delta(Goal, Position, loop));
      arrival = distance < 0.035 ? arrival + motionStep : 0.0;
      if (ticks++ % 6 == 0) {
        input[8] = Mode == 1 ? (distance > 0.035 ? 0.85 : 0.0) : AliveMath.Unit(dwell / 7.0);
        input[9] = AliveMath.Unit(distance);
        if (!AlivePolicy.Predict(input, hidden, output)) { Reset(); return; }
        for (int i = 0; i < 10; i++) sampled[i] = input[i];
        Ready = true; SampleMask = permits; SampleHead = headPermit;
        Candidate = Mode;
        for (int i = 0; i < 4; i++) {
          if (output[i] > output[Candidate]) Candidate = i;
          adjusted[i] = output[i];
        }
        adjusted[0] += (1.0 - Energy) * 1.5 + Night * 0.6;
        adjusted[1] += 3.0 + Habituation * 3.0;
        if (Energy > 0.35 && !(Night > 0.5 && Energy < 0.5)) adjusted[0] -= 12.0;
        if (attend == 0) adjusted[2] = -24.0;
        else adjusted[2] += Strength(attend) * 5.0;
        if (input[2] < 0.35) adjusted[3] = -24.0;
        else adjusted[3] += input[2] * 4.0 + SoundRhythm * 2.0 + Startle * 5.0;
        // Optional detector is a transparent supervised drive, not a new NN
        // feature. Habituation, stronger sound, fatigue and sleep still govern.
        adjusted[2] += headStrength * 5.0;
        adjusted[2] -= Fatigue(attend) * 4.0 + (attentionCooldown > 0.0 ? 3.0 : 0.0);
        adjusted[3] -= habit[2] * 4.0 + (attentionCooldown > 0.0 ? 3.0 : 0.0);
        int next = Mode;
        for (int i = 0; i < 4; i++) if (adjusted[i] > adjusted[next]) next = i;
        BehaviourCandidate = next;
        int focus = next == 2 ? attend : next == 3 && input[2] > 0.08 ? 2 : 0;
        bool lost = Target != 0 && TargetAge >= 3.0;
        double freshEvent = focus == 1 ? Math.Max(eventLevel[0], eventLevel[1]) : focus >= 2 ? eventLevel[focus] : 0.0;
        bool stronger = focus != 0 && focus != Target && freshEvent > 0.45 &&
                        Strength(focus) > focusStrength + 0.15 && age >= (Target == 0 ? 0.3 : 0.7) && Energy > 0.45;
        if (SleepStage == 0) {
          bool spent = Target != 0 && Interest < 0.22 && age > 3.0;
          bool allow = stronger || lost || (CommitLeft <= 0.0 && (Target == 0 || spent));
          // Even a stimulating but repetitive task eventually loses its appeal.
          if (spent && !stronger && CommitLeft <= 0.0) { next = Energy < 0.35 ? 0 : 1; focus = 0; }
          if (lost && focus == 0) next = Energy < 0.45 ? 0 : 1;
          bool change = age >= (next == 0 ? 0.8 : 0.3) && allow &&
                        ((next != Mode && (lost || spent || adjusted[next] > adjusted[Mode] + 0.18)) ||
                         (focus != Target && focus != 0 && (stronger || lost)));
          int why = lost ? 5 : spent ? 3 : attentionCooldown > 0.0 ? 12 : 1;
          if (change) { Enter(next, stronger ? 13 : why, focus); lost = false; }
          else Reason = TargetAge > 0.0 && Target != 0 ? 4 : !allow && next != Mode ? 2 : why;
          wantSplit = AliveMath.Unit(output[5]); wantPace = AliveMath.Unit(output[6]);
          if (Mode == 2 && Target != 0 && !lost && attend == Target && TargetAge <= 0.0) {
            // Face rectangles supply only horizontal position; otherwise use
            // the original coarse-motion aim, not gaze. A perimeter attends
            // across its FRONT half instead of mapping left/right round the back.
            double sourceAim = Target == 7 ? headPosition : output[4];
            double aim = perimeter ? 0.5 + (sourceAim - 0.5) * 0.5 : sourceAim;
            if (change) Goal = aim;
            else if (Target == 7 || Math.Abs(Delta(aim, Goal, loop)) > 0.025) Goal = AliveMath.Follow(Goal, aim, Step * 6.0, Target == 7 ? 0.35 : 2.0);
          } else if (Mode == 1 && (change || arrival > 0.45)) {
            // Playing is recognisable travel with short turnarounds, not
            // a random state/position choice or a long motionless lease.
            Goal = Position < 0.5 ? 0.92 : 0.08;
            dwell = arrival = 0.0;
          }
          // Listen has no spatial information: hold its entry position rather
          // than inventing a direction to the microphone/playback source.
        } else { Mode = 0; wantSplit = 0.18; wantPace = 0.12; }
      }
      Boredom = AliveMath.Follow(Boredom, Mode == 0 ? 0.0 : Target != 0 ? Habituation : AliveMath.Unit(age / 90.0), Step, 1.0);
      double engaged = Mode == 0 ? 0.0 : Mode == 1 ? 0.7 * (1.0 - Boredom * 0.5) :
                       Interest * (0.25 + 0.75 * (Mode == 3 ? Math.Max(input[2], SoundRhythm) : Strength(Target)));
      Engagement = AliveMath.Follow(Engagement, engaged, Step, 0.8);
      ListeningStyle = Mode != 3 ? 0 : Startle > 0.05 ? 2 : SoundRhythm > 0.35 ? 1 : 0;
      if (Mode == 3) {
        wantPace = ListeningStyle == 2 ? 0.15 : 0.18 + SoundRhythm * 0.5;
        wantSplit = ListeningStyle == 2 ? 0.08 : 0.20 + SoundRhythm * 0.35;
      }
      // A mode change cannot teleport the bar between full-ring Playing and
      // front-half Tracking. This projection blend belongs to the shared brain.
      // Retain the Bar projection while asleep, too; otherwise the same
      // held logical pose would slide from the front half onto the full ring.
      if (SleepStage == 0 || SleepStage == 4)
        FrontFocus = AliveMath.Follow(FrontFocus, Mode == 2 ? 1.0 : 0.0, Step, 0.65);
      // Offset the requested pose, never accumulate pressure into the held
      // inference targets between their 20 Hz updates.
      double pressureSplit = SleepStage == 0 ? ComputerPressure * 0.12 : 0.0;
      double pressurePace = SleepStage == 0 ? ComputerPressure * (Mode == 1 ? 0.35 : 0.18) : 0.0;
      Split = AliveMath.Follow(Split, AliveMath.Unit(wantSplit + pressureSplit), motionStep, 1.0);
      Pace = AliveMath.Follow(Pace, AliveMath.Unit(wantPace + pressurePace), motionStep, 1.0);
      Blend = AliveMath.Follow(Blend, 0.85, motionStep, 2.0);
      double limit = (0.06 + 0.14 * Pace) * (1.0 - SleepDepth);
      Steer(motionStep, loop, limit);
    }
    if (remainder < 0.0) remainder = 0.0;
  }
}

public class AliveOptions {
  public bool Computer = true, Playback = false, Microphone = false;
  public bool Camera = false, AutoBrightness = false, CameraMirror = true, Clock = true;
  public bool HeadTracking = false; // separate explicit consent; never migrated from Camera
  public int NightStart = 23, NightEnd = 7, BarFront = 500;
  public int Floor = 30, Ceiling = 100, Dark = 100, Bright = 800;
}

public static class AliveMath {
  // The existing Breathing effect curve, also used more slowly during sleep.
  public static double Breathe(double time) {
    double w = (1.0 + Math.Sin(time * 1.6 * Math.PI)) / 2.0;
    return 0.02 + 0.98 * w * w;
  }
  // CPU and GPU are concurrent loads, not additive percentages or a heat estimate.
  public static double ComputerLoad(double cpu, double cpuAge, double gpu, double gpuAge) {
    double c = cpuAge >= 0.0 && cpuAge <= 3.0 ? Unit(cpu) : 0.0;
    double g = gpuAge >= 0.0 && gpuAge <= 3.0 ? Unit(gpu) : 0.0;
    return Math.Max(c, g);
  }
  // Continuous, low-depth, dim-only modulation; never a strobe or gain boost.
  public static double PressureShimmer(double pressure, double time, double u) {
    return 1.0 - Unit(pressure) * 0.035 *
           (0.5 + 0.5 * Math.Sin(time * 5.1 + u * 8.7) * Math.Sin(time * 2.6 - u * 4.3));
  }
  public static double Unit(double x) {
    if (Double.IsNaN(x) || Double.IsInfinity(x)) return 0.0;
    return Math.Max(0.0, Math.Min(1.0, x));
  }
  public static double Follow(double value, double target, double dt, double seconds) {
    if (Double.IsNaN(dt) || Double.IsInfinity(dt) || dt <= 0.0 || dt > 1.5) return value;
    return value + (target - value) * (1.0 - Math.Exp(-dt / seconds));
  }
  // A face touching the image edge still has an inset rectangle centre.
  // Map its available travel (frame width minus face width), not 0..frame.
  // Keep the published rectangle untouched; a full-width face has no travel.
  public static double HeadPosition(double centre, double width) {
    if (Double.IsNaN(centre) || Double.IsInfinity(centre) || centre < 0.0 || centre > 1.0 ||
        Double.IsNaN(width) || Double.IsInfinity(width) || width <= 0.0 || width > 1.0) return -1.0;
    return width == 1.0 ? 0.5 : Unit((centre - width * 0.5) / (1.0 - width));
  }
  public static bool HeadFresh(double age) { return age >= 0.0 && age <= 0.75; }
  public static bool Fresh(double age) {
    return age >= 0.0 && age <= 2.0;
  }
  public static double Room(double light, int dark, int bright, int floor, int ceiling) {
    // A reversed/degenerate calibration is unknown, never maximum darkness.
    if (dark < 0 || bright > 1000 || bright - dark < 50 || Double.IsNaN(light) || Double.IsInfinity(light)) return 1.0;
    double low = Unit(Math.Min(floor, ceiling) / 100.0);
    double high = Unit(Math.Max(floor, ceiling) / 100.0);
    double u = Unit((light * 1000.0 - dark) / (bright - dark));
    return high + (low - high) * u;
  }
  public static double CommonDelta(double a, double b, double c, double d) {
    return (Math.Max(Math.Min(a,b), Math.Min(c,d)) + Math.Min(Math.Max(a,b), Math.Max(c,d))) * 0.5;
  }
  public static double Motion(double current, double previous, double exposureDelta) {
    // Reject uniform exposure/light changes as a spatial movement signal.
    return Unit((Math.Abs((current - previous) - exposureDelta) - 0.015) * 6.0);
  }
  public static double Spatial(double u, double a, double b, double c, double d, bool mirror) {
    double f = Unit(mirror ? 1.0 - u : u) * 3.0;
    if (f < 1.0) return a + (b - a) * f;
    if (f < 2.0) return b + (c - b) * (f - 1.0);
    return c + (d - c) * (f - 2.0);
  }
  public static int Demand(bool session, bool lit, bool alive, bool camera, bool automatic, bool microphone, bool playback) {
    if (!session || !lit) return 0;
    int demand = 0;
    if (camera && (alive || automatic)) demand |= 1;
    if (microphone && alive) demand |= 2;
    if (playback && alive) demand |= 4;
    return demand;
  }
  // Local wall clock only supplies a slow preference. Leases/sleep durations
  // never use calendar time, so a clock/DST change cannot skip a sleep timer.
  public static double NightBias(double hour, int start, int end) {
    if (Double.IsNaN(hour) || Double.IsInfinity(hour) || hour < 0.0 || hour >= 24.0 ||
        start < 0 || start > 23 || end < 0 || end > 23 || start == end) return 0.0;
    double span = (end - start + 24) % 24;
    double elapsed = hour - start;
    if (elapsed < 0.0) elapsed += 24.0;
    return elapsed >= span ? 0.0 : Unit(Math.Min(elapsed, span - elapsed));
  }
  // Inverse maps are also used by the numeric inspector. Only Alive uses
  // this front anchor; no lamp order or other effect's travel map is changed.
  public static double BarCoordinate(double u, double front, bool loop) {
    front = Unit(front);
    if (loop) { double v = u - front + 0.5; return v - Math.Floor(v); }
    if (u <= front && front > 0.0) return 0.5 * u / front;
    return front < 1.0 ? 0.5 + 0.5 * (u - front) / (1.0 - front) : 0.5 * u;
  }
  public static double BarPosition(double u, double front, bool loop) {
    front = Unit(front);
    if (loop) { double v = u + front - 0.5; return v - Math.Floor(v); }
    return u <= 0.5 ? 2.0 * front * u : front + 2.0 * (1.0 - front) * (u - 0.5);
  }
  public static double Activity(double cpu, double idle) {
    // Recent input, not key contents. A minute-long plateau hid ordinary use.
    return Unit(0.25 * Unit(cpu) + 0.6 * (1.0 - Unit(idle / 3.0)));
  }
  public static double Sound(double level) {
    // Shape ONLY Alive's response; keep the Music analyser/FFT unchanged.
    return Math.Sqrt(Unit((level - 0.01) / 0.24));
  }
  public static double Movement(double level) {
    // The camera averages 144 samples/region: small moving objects are diluted.
    // Reject tiny noise, then lift a partial-region signal, not just a full bin.
    return Math.Sqrt(Unit((level - 0.002) * 10.0));
  }
  public static double React(double value, double target, double dt) {
    return Follow(value, target, dt, target > value ? 0.12 : 0.9);
  }
  public static double Glow(double energy, double wave, double local) {
    // Preserve a lit autonomous bed; input contrast dominates its gentle wave.
    return Unit(0.42 + energy * 0.55 + wave * 0.05 + local * 0.45);
  }
  public static double Energy(bool computer, double cpu, double idle, double sound,
                              double motion, bool lowBattery) {
    double active = computer ? Activity(cpu, idle) : 0.0;
    double energy = Unit(0.15 + active + 0.65 * Unit(sound) + 0.2 * Unit(motion));
    return lowBattery && computer ? energy * 0.75 : energy;
  }
}

public sealed class RoomSample {
  public readonly double Light, A, B, C, D, Stamp;
  public RoomSample(double light, double a, double b, double c, double d, double stamp) {
    Light = light; A = a; B = b; C = c; D = d; Stamp = stamp;
  }
}

// Optional face POSITION only. Windows' local detector supplies rectangles;
// there is no identity, embedding, gaze, head rotation or emotion inference.
[StructLayout(LayoutKind.Sequential)]
public struct HeadRect { public uint X, Y, Width, Height; }
public sealed class HeadSample {
  public readonly double X, Y, Width, Height, Stamp;
  public readonly int Count;
  public readonly bool Found;
  public HeadSample(double x, double y, double width, double height, double stamp, int count, bool found) {
    X=x; Y=y; Width=width; Height=height; Stamp=stamp; Count=count; Found=found;
  }
}
sealed class HeadFrame {
  public readonly byte[] Gray;
  public readonly int Width, Height;
  public readonly double Stamp;
  public HeadFrame(byte[] gray, int width, int height, double stamp) { Gray=gray; Width=width; Height=height; Stamp=stamp; }
  public void Clear() { Array.Clear(Gray, 0, Gray.Length); }
  // IMFMediaBuffer.Lock points to the beginning of storage. A negative stride
  // is bottom-up; preserve aspect ratio and cap transient pixels at 320x240.
  public static HeadFrame Copy(IntPtr bytes, uint length, int width, int height, int stride, double stamp) {
    long pitch=Math.Abs((long)stride);
    if (bytes==IntPtr.Zero || width<1 || height<1 || width>4096 || height>4096 ||
        pitch<width*4L || pitch*height>67108864L || length<pitch*height ||
        Double.IsNaN(stamp) || Double.IsInfinity(stamp)) return null;
    double scale=Math.Min(1.0, Math.Min(320.0/width, 240.0/height));
    int w=Math.Max(1,(int)(width*scale)), h=Math.Max(1,(int)(height*scale));
    byte[] gray=new byte[w*h], row=new byte[width*4];
    try {
      for(int y=0;y<h;y++) {
        int sy=Math.Min(height-1,(int)((y+0.5)*height/h));
        if(stride<0) sy=height-1-sy;
        Marshal.Copy(new IntPtr(bytes.ToInt64()+sy*pitch),row,0,row.Length);
        for(int x=0;x<w;x++) {
          int sx=Math.Min(width-1,(int)((x+0.5)*width/w))*4;
          gray[y*w+x]=(byte)((54*row[sx+2]+183*row[sx+1]+19*row[sx]+128)>>8);
        }
      }
      return new HeadFrame(gray,w,h,stamp);
    } finally { Array.Clear(row,0,row.Length); }
  }
}
// Largest face initially; retain a nearby, similar-size rectangle rather than
// jumping to a newly larger face. Geometry is not recognition or an identity.
sealed class HeadSelection {
  double x,y,w,h,lastSeen=-1,lastStamp=-1;
  int hits;
  public void Reset() { x=y=w=h=0; lastSeen=lastStamp=-1; hits=0; }
  public HeadSample Update(HeadRect[] faces,int width,int height,double stamp) {
    if(faces==null || faces.Length>16 || width<1 || height<1 || Double.IsNaN(stamp) || Double.IsInfinity(stamp))
      throw new InvalidOperationException("Invalid face result");
    if(lastStamp>=0 && (stamp<lastStamp || stamp-lastStamp>0.75)) Reset();
    lastStamp=stamp;
    int best=-1; double cost=Double.MaxValue;
    bool retain=hits>0 && stamp-lastSeen<=0.65;
    for(int i=0;i<faces.Length;i++) {
      HeadRect r=faces[i];
      if(r.Width==0 || r.Height==0 || (ulong)r.X+r.Width>(ulong)width || (ulong)r.Y+r.Height>(ulong)height)
        throw new InvalidOperationException("Face rectangle outside frame");
      double nw=r.Width/(double)width,nh=r.Height/(double)height;
      double nx=(r.X+r.Width*0.5)/width,ny=(r.Y+r.Height*0.5)/height;
      double distance=(nx-x)*(nx-x)+(ny-y)*(ny-y),area=nw*nh;
      double value=retain ? distance : -area+0.00001*((nx-0.5)*(nx-0.5)+(ny-0.5)*(ny-0.5));
      if(retain && (distance>0.09 || area<w*h*0.3 || area>w*h*3.0)) continue;
      if(value<cost) { cost=value;best=i; }
    }
    if(best<0) {
      if(!retain) { hits=0;lastSeen=-1; }
      return new HeadSample(0,0,0,0,stamp,faces.Length,false);
    }
    HeadRect box=faces[best];
    if(!retain) hits=0;
    x=(box.X+box.Width*0.5)/width;y=(box.Y+box.Height*0.5)/height;
    w=box.Width/(double)width;h=box.Height/(double)height;lastSeen=stamp;hits=Math.Min(2,hits+1);
    return hits>=2 ? new HeadSample(x,y,w,h,stamp,faces.Length,true) : new HeadSample(0,0,0,0,stamp,faces.Length,false);
  }
}
interface IHeadDetector : IDisposable { HeadRect[] Detect(HeadFrame frame, ManualResetEvent stop); }
// WinRT ABI uses only OS components, loaded lazily on the opted-in worker.
// No SDK/.winmd, extra DLL, runtime model download or service is required.
// Interfaces/slots: Microsoft Windows SDK, Windows.Media.FaceAnalysis,
// Windows.Graphics.Imaging, Windows.Storage.Streams and IAsyncInfo.
static class HeadWinRt {
  [DllImport("combase.dll", ExactSpelling=true)] public static extern int RoInitialize(uint kind);
  [DllImport("combase.dll", ExactSpelling=true)] public static extern void RoUninitialize();
  [DllImport("combase.dll", ExactSpelling=true, CharSet=CharSet.Unicode)]
  static extern int WindowsCreateString(string value,int length,out IntPtr text);
  [DllImport("combase.dll", ExactSpelling=true)] static extern int WindowsDeleteString(IntPtr text);
  [DllImport("combase.dll", ExactSpelling=true)]
  static extern int RoGetActivationFactory(IntPtr name,ref Guid iid,out IntPtr value);
  [UnmanagedFunctionPointer(CallingConvention.StdCall)] public delegate int GetObject(IntPtr p,out IntPtr value);
  [UnmanagedFunctionPointer(CallingConvention.StdCall)] public delegate int Query(IntPtr p,ref Guid iid,out IntPtr value);
  [UnmanagedFunctionPointer(CallingConvention.StdCall)] public delegate int NoArg(IntPtr p);
  [UnmanagedFunctionPointer(CallingConvention.StdCall)] public delegate int GetInt(IntPtr p,out int value);
  [UnmanagedFunctionPointer(CallingConvention.StdCall)] public delegate int GetBool(IntPtr p,out byte value);
  [UnmanagedFunctionPointer(CallingConvention.StdCall)] public delegate int FormatSupported(IntPtr p,int format,out byte value);
  [UnmanagedFunctionPointer(CallingConvention.StdCall)] public delegate int CreateBitmap(IntPtr p,int format,int width,int height,out IntPtr value);
  [UnmanagedFunctionPointer(CallingConvention.StdCall)] public delegate int CreateBuffer(IntPtr p,uint capacity,out IntPtr value);
  [UnmanagedFunctionPointer(CallingConvention.StdCall)] public delegate int SetLength(IntPtr p,uint length);
  [UnmanagedFunctionPointer(CallingConvention.StdCall)] public delegate int ObjectArg(IntPtr p,IntPtr value);
  [UnmanagedFunctionPointer(CallingConvention.StdCall)] public delegate int Detect(IntPtr p,IntPtr bitmap,out IntPtr value);
  [UnmanagedFunctionPointer(CallingConvention.StdCall)] public delegate int AtIndex(IntPtr p,uint index,out IntPtr value);
  [UnmanagedFunctionPointer(CallingConvention.StdCall)] public delegate int Bounds(IntPtr p,out HeadRect value);
  public static Delegate At(IntPtr p,int slot,Type kind) {
    if(p==IntPtr.Zero) throw new InvalidOperationException("Missing face API interface");
    return Marshal.GetDelegateForFunctionPointer(Marshal.ReadIntPtr(Marshal.ReadIntPtr(p),slot*IntPtr.Size),kind);
  }
  public static void Check(int hr) { if(hr<0) Marshal.ThrowExceptionForHR(hr); }
  public static IntPtr Factory(string name,string iid) {
    IntPtr text=IntPtr.Zero,value=IntPtr.Zero;
    try {
      Check(WindowsCreateString(name,name.Length,out text));Guid id=new Guid(iid);
      Check(RoGetActivationFactory(text,ref id,out value));return value;
    } catch { Release(ref value);throw; }
    finally { if(text!=IntPtr.Zero) WindowsDeleteString(text); }
  }
  public static IntPtr QI(IntPtr p,string iid) {
    IntPtr value=IntPtr.Zero;Guid id=new Guid(iid);
    try { Check(((Query)At(p,0,typeof(Query)))(p,ref id,out value));return value; }
    catch { Release(ref value);throw; }
  }
  public static void Release(ref IntPtr p) {
    IntPtr owned=p;p=IntPtr.Zero;
    if(owned!=IntPtr.Zero) { try { ((NoArg)At(owned,2,typeof(NoArg)))(owned); } catch { } }
  }
  public static void Close(IntPtr p) {
    if(p==IntPtr.Zero) return;
    IntPtr closer=IntPtr.Zero;
    try { closer=QI(p,"30d5a829-7fa4-4026-83bb-d75bae4ea99e");((NoArg)At(closer,6,typeof(NoArg)))(closer); }
    catch { } finally { Release(ref closer); }
  }
  // Cancellation never releases a bitmap/operation that is still in use.
  // A stalled native operation keeps only this worker Stopping, not capture.
  public static IntPtr Result(IntPtr operation,ManualResetEvent stop) {
    IntPtr info=IntPtr.Zero,result=IntPtr.Zero;bool cancelled=false;
    Stopwatch watch=Stopwatch.StartNew();
    try {
      info=QI(operation,"00000036-0000-0000-c000-000000000046");
      for(;;) {
        int status;Check(((GetInt)At(info,7,typeof(GetInt)))(info,out status));
        if(status==1) {
          Check(((GetObject)At(operation,8,typeof(GetObject)))(operation,out result));
          if(cancelled || stop.WaitOne(0)) throw new OperationCanceledException();
          IntPtr ready=result;result=IntPtr.Zero;return ready;
        }
        if(status==2) throw new OperationCanceledException();
        if(status==3) { int error;Check(((GetInt)At(info,8,typeof(GetInt)))(info,out error));Check(error);throw new InvalidOperationException("Face operation failed"); }
        if(status!=0) throw new InvalidOperationException("Invalid face operation state");
        if(!cancelled && (stop.WaitOne(0) || watch.ElapsedMilliseconds>2000)) {
          cancelled=true;((NoArg)At(info,9,typeof(NoArg)))(info);
        }
        Thread.Sleep(10); // no UI/render thread or capture callback waits here
      }
    } finally {
      Release(ref result);
      if(info!=IntPtr.Zero) { try { ((NoArg)At(info,10,typeof(NoArg)))(info); } catch { } }
      Release(ref info);Release(ref operation);
    }
  }
}
sealed class WindowsHeadDetector : IHeadDetector {
  IntPtr detector,bitmapFactory,bufferFactory;bool initialized;
  public WindowsHeadDetector(ManualResetEvent stop) {
    IntPtr factory=IntPtr.Zero,operation=IntPtr.Zero;
    try {
      HeadWinRt.Check(HeadWinRt.RoInitialize(1));initialized=true;
      if(stop.WaitOne(0)) throw new OperationCanceledException();
      factory=HeadWinRt.Factory("Windows.Media.FaceAnalysis.FaceDetector","bc042d67-9047-33f6-881b-6746c1b218b8");
      byte supported;HeadWinRt.Check(((HeadWinRt.GetBool)HeadWinRt.At(factory,9,typeof(HeadWinRt.GetBool)))(factory,out supported));
      if(supported==0) throw new NotSupportedException("Windows face detection unavailable");
      HeadWinRt.Check(((HeadWinRt.FormatSupported)HeadWinRt.At(factory,8,typeof(HeadWinRt.FormatSupported)))(factory,62,out supported));
      if(supported==0) throw new NotSupportedException("Gray8 face detection unavailable");
      if(stop.WaitOne(0)) throw new OperationCanceledException();
      HeadWinRt.Check(((HeadWinRt.GetObject)HeadWinRt.At(factory,6,typeof(HeadWinRt.GetObject)))(factory,out operation));
      IntPtr pending=operation;operation=IntPtr.Zero;detector=HeadWinRt.Result(pending,stop);
      if(stop.WaitOne(0)) throw new OperationCanceledException();
      bitmapFactory=HeadWinRt.Factory("Windows.Graphics.Imaging.SoftwareBitmap","c99feb69-2d62-4d47-a6b3-4fdb6a07fdf8");
      bufferFactory=HeadWinRt.Factory("Windows.Storage.Streams.Buffer","71af914d-c10f-484b-bc50-14bc623b3a27");
    } catch { Dispose();throw; }
    finally { HeadWinRt.Release(ref operation);HeadWinRt.Release(ref factory); }
  }
  public HeadRect[] Detect(HeadFrame frame,ManualResetEvent stop) {
    if(frame==null || frame.Width<1 || frame.Height<1 || frame.Width>320 || frame.Height>240 || frame.Gray.Length!=frame.Width*frame.Height)
      throw new InvalidOperationException("Invalid face frame");
    IntPtr buffer=IntPtr.Zero,access=IntPtr.Zero,bitmap=IntPtr.Zero,operation=IntPtr.Zero,faces=IntPtr.Zero;
    try {
      if(stop.WaitOne(0)) throw new OperationCanceledException();
      HeadWinRt.Check(((HeadWinRt.CreateBuffer)HeadWinRt.At(bufferFactory,6,typeof(HeadWinRt.CreateBuffer)))(bufferFactory,(uint)frame.Gray.Length,out buffer));
      access=HeadWinRt.QI(buffer,"905a0fef-bc53-11df-8c49-001e4fc686da");IntPtr data;
      HeadWinRt.Check(((HeadWinRt.GetObject)HeadWinRt.At(access,3,typeof(HeadWinRt.GetObject)))(access,out data));
      if(data==IntPtr.Zero) throw new InvalidOperationException("Missing face pixel buffer");
      Marshal.Copy(frame.Gray,0,data,frame.Gray.Length);
      HeadWinRt.Check(((HeadWinRt.SetLength)HeadWinRt.At(buffer,8,typeof(HeadWinRt.SetLength)))(buffer,(uint)frame.Gray.Length));
      HeadWinRt.Check(((HeadWinRt.CreateBitmap)HeadWinRt.At(bitmapFactory,6,typeof(HeadWinRt.CreateBitmap)))(bitmapFactory,62,frame.Width,frame.Height,out bitmap));
      HeadWinRt.Check(((HeadWinRt.ObjectArg)HeadWinRt.At(bitmap,17,typeof(HeadWinRt.ObjectArg)))(bitmap,buffer));
      if(stop.WaitOne(0)) throw new OperationCanceledException();
      HeadWinRt.Check(((HeadWinRt.Detect)HeadWinRt.At(detector,6,typeof(HeadWinRt.Detect)))(detector,bitmap,out operation));
      IntPtr pending=operation;operation=IntPtr.Zero;faces=HeadWinRt.Result(pending,stop);
      int count;HeadWinRt.Check(((HeadWinRt.GetInt)HeadWinRt.At(faces,7,typeof(HeadWinRt.GetInt)))(faces,out count));
      if(count<0 || count>16) throw new InvalidOperationException("Too many face candidates");
      HeadRect[] result=new HeadRect[count];
      for(int i=0;i<count;i++) {
        IntPtr face=IntPtr.Zero;
        try {
          HeadWinRt.Check(((HeadWinRt.AtIndex)HeadWinRt.At(faces,6,typeof(HeadWinRt.AtIndex)))(faces,(uint)i,out face));
          HeadWinRt.Check(((HeadWinRt.Bounds)HeadWinRt.At(face,6,typeof(HeadWinRt.Bounds)))(face,out result[i]));
        } finally { HeadWinRt.Release(ref face); }
      }
      return result;
    } finally {
      HeadWinRt.Release(ref faces);HeadWinRt.Release(ref operation);HeadWinRt.Close(bitmap);
      HeadWinRt.Release(ref bitmap);HeadWinRt.Release(ref access);HeadWinRt.Release(ref buffer);
    }
  }
  public void Dispose() {
    HeadWinRt.Release(ref detector);HeadWinRt.Release(ref bitmapFactory);HeadWinRt.Release(ref bufferFactory);
    if(initialized) { initialized=false;HeadWinRt.RoUninitialize(); }
  }
}
public sealed class HeadWorker {
  readonly object gate=new object();
  readonly ManualResetEvent quit=new ManualResetEvent(false),ready=new ManualResetEvent(false);
  readonly Func<ManualResetEvent,IHeadDetector> factory;
  readonly HeadSelection selection=new HeadSelection();
  HeadFrame pending;Thread thread;
  public volatile HeadSample Latest;
  public volatile int State=1; // off/opening/searching/tracked/unavailable/paused/stopping/acquiring/stale
  public bool Stopped { get { return thread==null || !thread.IsAlive; } }
  public bool Closing { get { return quit.WaitOne(0); } }
  public HeadWorker() : this(delegate(ManualResetEvent stop) { return new WindowsHeadDetector(stop); }) { }
  internal HeadWorker(Func<ManualResetEvent,IHeadDetector> create) { factory=create; }
  public void Start() {
    if(thread!=null || Closing) return;
    thread=new Thread(new ThreadStart(Pump));thread.IsBackground=true;thread.Priority=ThreadPriority.BelowNormal;thread.Start();
  }
  internal void Submit(HeadFrame frame) {
    if(frame==null) return;
    lock(gate) {
      if(Closing || State==4) { frame.Clear();return; }
      if(pending!=null) pending.Clear();pending=frame;ready.Set();
    }
  }
  public void Stop() {
    lock(gate) {
      quit.Set();Latest=null;
      if(pending!=null) { pending.Clear();pending=null; }
      State=Stopped?0:6; // never wait/call WinRT from the supervisor or callback
    }
  }
  void Pump() {
    try {
      using(IHeadDetector detector=factory(quit)) {
        if(Closing) return;State=2;
        while(!Closing) {
          if(WaitHandle.WaitAny(new WaitHandle[] {quit,ready})!=1) break;
          HeadFrame frame;
          lock(gate) { frame=pending;pending=null;ready.Reset(); }
          if(frame==null) continue;
          try {
            double age=RoomCamera.Clock()-frame.Stamp;
            if(age<0 || age>0.75) {
              lock(gate) { Latest=null;State=8;selection.Reset(); }
              continue;
            }
            HeadRect[] faces=detector.Detect(frame,quit);
            age=RoomCamera.Clock()-frame.Stamp;
            lock(gate) {
              if(Closing) break;
              if(age<0 || age>0.75) { Latest=null;State=8;continue; }
              Latest=selection.Update(faces,frame.Width,frame.Height,frame.Stamp);
              State=Latest.Found?3:Latest.Count>0?7:2;
            }
          } finally { frame.Clear(); }
        }
      }
    } catch {
      lock(gate) { Latest=null;State=Closing?6:4;if(pending!=null) { pending.Clear();pending=null; } }
      if(!Closing) quit.WaitOne(); // no repeated unsupported/failed detector retry
    } finally {
      lock(gate) { Latest=null;selection.Reset();if(pending!=null) { pending.Clear();pending=null; }State=0; }
    }
  }
}

public static class SensorSession {
  [DllImport("user32.dll", SetLastError=true)] static extern IntPtr OpenInputDesktop(uint flags, bool inherit, uint access);
  [DllImport("user32.dll")] static extern bool CloseDesktop(IntPtr h);
  [DllImport("user32.dll", CharSet=CharSet.Unicode, SetLastError=true)]
  static extern bool GetUserObjectInformationW(IntPtr h, int index, System.Text.StringBuilder text, uint bytes, out uint needed);
  [DllImport("wtsapi32.dll", SetLastError=true)]
  static extern bool WTSQuerySessionInformationW(IntPtr server, int session, int info, out IntPtr data, out uint bytes);
  [DllImport("wtsapi32.dll")] static extern void WTSFreeMemory(IntPtr data);
  public static bool Allowed() {
    IntPtr desktop = IntPtr.Zero, data = IntPtr.Zero;
    try {
      uint bytes;
      // WTS_CURRENT_SESSION / WTSConnectState / WTSActive. Fail closed.
      if (!WTSQuerySessionInformationW(IntPtr.Zero, -1, 8, out data, out bytes) || bytes < 4 || Marshal.ReadInt32(data) != 0) return false;
      desktop = OpenInputDesktop(0, false, 1);
      if (desktop == IntPtr.Zero) return false;
      System.Text.StringBuilder name = new System.Text.StringBuilder(256);
      uint needed;
      return GetUserObjectInformationW(desktop, 2, name, 512, out needed) &&
             String.Equals(name.ToString(), "Default", StringComparison.OrdinalIgnoreCase);
    } catch { return false; }
    finally {
      if (data != IntPtr.Zero) WTSFreeMemory(data);
      if (desktop != IntPtr.Zero) CloseDesktop(desktop);
    }
  }
}

// Minimal Media Foundation ABI, checked against Microsoft's public SDK vtables.
// Raw COM pointers avoid inheriting IMFAttributes incorrectly under Framework 4.
// Every call preserves HRESULT and every acquired interface is released.
static class RoomMf {
  [DllImport("ole32.dll")] public static extern int CoInitializeEx(IntPtr p, uint flags);
  [DllImport("ole32.dll")] public static extern void CoUninitialize();
  [DllImport("mfplat.dll", ExactSpelling=true)] public static extern int MFStartup(int version, int flags);
  [DllImport("mfplat.dll", ExactSpelling=true)] public static extern int MFShutdown();
  [DllImport("mfplat.dll", ExactSpelling=true)] public static extern int MFCreateAttributes(out IntPtr p, uint n);
  [DllImport("mfplat.dll", ExactSpelling=true)] public static extern int MFCreateMediaType(out IntPtr p);
  [DllImport("mf.dll", ExactSpelling=true)] public static extern int MFEnumDeviceSources(IntPtr attrs, out IntPtr list, out uint count);
  [DllImport("mfreadwrite.dll", ExactSpelling=true)] public static extern int MFCreateSourceReaderFromMediaSource(IntPtr source, IntPtr attrs, out IntPtr reader);
  [UnmanagedFunctionPointer(CallingConvention.StdCall)] public delegate int NoArg(IntPtr p);
  [UnmanagedFunctionPointer(CallingConvention.StdCall)] public delegate int GetObject(IntPtr p, out IntPtr value);
  [UnmanagedFunctionPointer(CallingConvention.StdCall)] public delegate int ByGuid(IntPtr p, ref Guid key, ref Guid value);
  [UnmanagedFunctionPointer(CallingConvention.StdCall)] public delegate int SetNumber(IntPtr p, ref Guid key, uint value);
  [UnmanagedFunctionPointer(CallingConvention.StdCall)] public delegate int GetNumber(IntPtr p, ref Guid key, out uint value);
  [UnmanagedFunctionPointer(CallingConvention.StdCall)] public delegate int GetSize(IntPtr p, ref Guid key, out ulong value);
  [UnmanagedFunctionPointer(CallingConvention.StdCall)] public delegate int SetObject(IntPtr p, ref Guid key, IntPtr value);
  [UnmanagedFunctionPointer(CallingConvention.StdCall)] public delegate int Activate(IntPtr p, ref Guid iid, out IntPtr value);
  [UnmanagedFunctionPointer(CallingConvention.StdCall)] public delegate int ReaderType(IntPtr p, uint stream, out IntPtr value);
  [UnmanagedFunctionPointer(CallingConvention.StdCall)] public delegate int SetType(IntPtr p, uint stream, IntPtr reserved, IntPtr type);
  [UnmanagedFunctionPointer(CallingConvention.StdCall)] public delegate int Select(IntPtr p, uint stream, int selected);
  [UnmanagedFunctionPointer(CallingConvention.StdCall)] public delegate int Read(IntPtr p, uint stream, uint flags, IntPtr actual, IntPtr streamFlags, IntPtr stamp, IntPtr sample);
  [UnmanagedFunctionPointer(CallingConvention.StdCall)] public delegate int Flush(IntPtr p, uint stream);
  [UnmanagedFunctionPointer(CallingConvention.StdCall)] public delegate int Lock(IntPtr p, out IntPtr bytes, out uint max, out uint length);
  public static Delegate At(IntPtr p, int slot, Type type) {
    return Marshal.GetDelegateForFunctionPointer(Marshal.ReadIntPtr(Marshal.ReadIntPtr(p), slot * IntPtr.Size), type);
  }
  public static void Check(int hr) { if (hr < 0) Marshal.ThrowExceptionForHR(hr); }
  public static void Release(ref IntPtr p) { if (p != IntPtr.Zero) { Marshal.Release(p); p = IntPtr.Zero; } }
  public static void ReleaseQuiet(ref IntPtr p) {
    try { Release(ref p); } catch { p = IntPtr.Zero; }
  }
  public static void Shutdown(IntPtr p, int slot) {
    if (p != IntPtr.Zero) { try { ((NoArg)At(p, slot, typeof(NoArg)))(p); } catch { } }
  }
  public static void GuidValue(IntPtr p, string key, string value) {
    Guid k = new Guid(key), v = new Guid(value);
    Check(((ByGuid)At(p, 24, typeof(ByGuid)))(p, ref k, ref v));
  }
  public static void Number(IntPtr p, string key, uint value) {
    Guid k = new Guid(key);
    Check(((SetNumber)At(p, 21, typeof(SetNumber)))(p, ref k, value));
  }
}

[ComVisible(true), Guid("DEEC8D99-FA1D-4D82-84C2-2C8969944867"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
public interface IRoomReaderCallback {
  [PreserveSig] int OnReadSample(int hr, uint stream, uint flags, long stamp, IntPtr sample);
  [PreserveSig] int OnFlush(uint stream);
  [PreserveSig] int OnEvent(uint stream, IntPtr ev);
}

[ComVisible(true), ClassInterface(ClassInterfaceType.None)]
public sealed class RoomCamera : IRoomReaderCallback {
  const uint Video = 0xFFFFFFFC;
  readonly ManualResetEvent quit = new ManualResetEvent(false);
  readonly ManualResetEvent received = new ManualResetEvent(false);
  readonly ManualResetEvent callbackIdle = new ManualResetEvent(true);
  Thread thread;
  volatile bool closing, stopRequested, fault, formatChanged;
  readonly object stateLock = new object();
  public volatile string Status = "off";
  public volatile RoomSample Latest;
  public volatile HeadWorker Tracker; // attached only by opted-in source supervisor
  int width, height, stride, frames;
  double[] previous;
  public static double Clock() { return Stopwatch.GetTimestamp() / (double)Stopwatch.Frequency; }
  public bool Stopped { get { return thread == null || !thread.IsAlive; } }
  public void Start() {
    if (thread != null) return;
    thread = new Thread(new ThreadStart(Pump)); thread.IsBackground = true;
    thread.Priority = ThreadPriority.BelowNormal; thread.Start();
  }
  public void Stop() {
    bool firstStop;
    lock (stateLock) {
      firstStop = !stopRequested; stopRequested = true; closing = true; Latest = null; Tracker = null;
      Status = Stopped ? "off" : "stopping";
    }
    // Only the worker owns its COM objects. Repeat Off must not repeatedly
    // block the supervisor on the same driver that is already shutting down.
    try { quit.Set(); if (firstStop && thread != null) thread.Join(800); } catch { }
    lock (stateLock) { Status = Stopped ? "off" : "stopping"; }
  }
  void Format(IntPtr reader) {
    IntPtr type = IntPtr.Zero;
    try {
      RoomMf.Check(((RoomMf.ReaderType)RoomMf.At(reader, 6, typeof(RoomMf.ReaderType)))(reader, Video, out type));
      Guid k = new Guid("1652c33d-d6b2-4012-b834-72030849a37d"); ulong size;
      RoomMf.Check(((RoomMf.GetSize)RoomMf.At(type, 8, typeof(RoomMf.GetSize)))(type, ref k, out size));
      width = (int)(size >> 32); height = (int)(size & 0xFFFFFFFF);
      k = new Guid("644b4e48-1e02-4516-b0eb-c01ca9d49ac6"); uint line;
      int hr = ((RoomMf.GetNumber)RoomMf.At(type, 7, typeof(RoomMf.GetNumber)))(type, ref k, out line);
      stride = hr < 0 ? width * 4 : unchecked((int)line);
      if (width < 1 || height < 1 || width > 4096 || height > 4096 || Math.Abs((long)stride) < width * 4L || Math.Abs((long)stride) * height > 67108864L)
        throw new InvalidOperationException("Unsupported camera format");
      previous = null; frames = 0;
    } finally { RoomMf.Release(ref type); }
  }
  void Pump() {
    IntPtr attrs = IntPtr.Zero, list = IntPtr.Zero, activation = IntPtr.Zero;
    IntPtr source = IntPtr.Zero, reader = IntPtr.Zero, type = IntPtr.Zero;
    uint count = 0; bool com = false, mf = false;
    try {
      lock (stateLock) { if (closing) return; Status = "opening"; }
      RoomMf.Check(RoomMf.CoInitializeEx(IntPtr.Zero, 0)); com = true;
      if (closing) return;
      RoomMf.Check(RoomMf.MFStartup(0x20070, 0)); mf = true;
      if (closing) return;
      RoomMf.Check(RoomMf.MFCreateAttributes(out attrs, 2));
      RoomMf.GuidValue(attrs, "c60ac5fe-252a-478f-a0ef-bc8fa5f7cad3", "8ac3587a-4ae7-42d8-99e0-0a6013eef90f");
      RoomMf.Check(RoomMf.MFEnumDeviceSources(attrs, out list, out count));
      if (count == 0 || closing) return;
      activation = Marshal.ReadIntPtr(list);
      Guid iid = new Guid("279a808d-aec7-40c8-9c6b-a6b492c78a66");
      RoomMf.Check(((RoomMf.Activate)RoomMf.At(activation, 33, typeof(RoomMf.Activate)))(activation, ref iid, out source));
      if (closing) return; // a late activation belongs only to cleanup
      RoomMf.Release(ref attrs);
      RoomMf.Check(RoomMf.MFCreateAttributes(out attrs, 2));
      RoomMf.Number(attrs, "fb394f3d-ccf1-42ee-bbb3-f9b845d5681d", 1);
      IntPtr callback = Marshal.GetIUnknownForObject(this);
      try {
        Guid key = new Guid("1e3dbeac-bb43-4c35-b507-cd644464c965");
        RoomMf.Check(((RoomMf.SetObject)RoomMf.At(attrs, 27, typeof(RoomMf.SetObject)))(attrs, ref key, callback));
      } finally { Marshal.Release(callback); }
      if (closing) return;
      RoomMf.Check(RoomMf.MFCreateSourceReaderFromMediaSource(source, attrs, out reader));
      if (closing) return;
      RoomMf.Check(((RoomMf.Select)RoomMf.At(reader, 4, typeof(RoomMf.Select)))(reader, 0xFFFFFFFE, 0));
      if (closing) return;
      RoomMf.Check(((RoomMf.Select)RoomMf.At(reader, 4, typeof(RoomMf.Select)))(reader, Video, 1));
      RoomMf.Check(RoomMf.MFCreateMediaType(out type));
      if (closing) return;
      RoomMf.GuidValue(type, "48eba18e-f8c9-4687-bf11-0a74c9f96a8f", "73646976-0000-0010-8000-00aa00389b71");
      RoomMf.GuidValue(type, "f7e34c9a-42e8-4714-b74b-cb29d72c35e5", "00000016-0000-0010-8000-00aa00389b71");
      RoomMf.Check(((RoomMf.SetType)RoomMf.At(reader, 7, typeof(RoomMf.SetType)))(reader, Video, IntPtr.Zero, type));
      if (closing) return;
      Format(reader);
      lock (stateLock) { if (closing) return; Status = "warming"; }
      while (!closing && !quit.WaitOne(0)) {
        received.Reset();
        RoomMf.Check(((RoomMf.Read)RoomMf.At(reader, 9, typeof(RoomMf.Read)))(reader, Video, 0, IntPtr.Zero, IntPtr.Zero, IntPtr.Zero, IntPtr.Zero));
        if (WaitHandle.WaitAny(new WaitHandle[] { quit, received }, 2000) != 1) break;
        if (fault) break;
        if (formatChanged) { formatChanged = false; Format(reader); }
        if (quit.WaitOne(250)) break; // <=4 analyses/sec, independent of lighting Hz
      }
    } catch { } // unavailable only AFTER cleanup; never force a busy device open
    finally {
      lock (stateLock) { closing = true; Latest = null; Status = "stopping"; }
      if (reader != IntPtr.Zero) {
        try { ((RoomMf.Flush)RoomMf.At(reader, 10, typeof(RoomMf.Flush)))(reader, Video); } catch { }
      }
      callbackIdle.WaitOne(1000);
      // Shut down this source AND IMFActivate's cached object before releasing
      // reader/session references. None of these operations owns other apps.
      RoomMf.Shutdown(source, 12);
      RoomMf.Shutdown(activation, 34);
      // A callback may still hold a sample buffer after a slow native call.
      // Keep its owner Stopping until that buffer is returned as well.
      callbackIdle.WaitOne();
      RoomMf.ReleaseQuiet(ref reader); RoomMf.ReleaseQuiet(ref type); RoomMf.ReleaseQuiet(ref attrs);
      RoomMf.ReleaseQuiet(ref source);
      if (list != IntPtr.Zero) {
        for (int i = 0; i < count; i++) { IntPtr p = Marshal.ReadIntPtr(list, i * IntPtr.Size); RoomMf.ReleaseQuiet(ref p); }
        Marshal.FreeCoTaskMem(list);
      }
      try { if (mf) RoomMf.MFShutdown(); } catch { }
      try { if (com) RoomMf.CoUninitialize(); } catch { }
      lock (stateLock) { previous = null; Latest = null; Status = stopRequested ? "off" : "unavailable"; }
      // WaitHandles are owned by this instance and reclaimed when it is collected.
    }
  }
  public int OnReadSample(int hr, uint stream, uint flags, long stamp, IntPtr sample) {
    callbackIdle.Reset();
    try {
      if (closing) return 0;
      if (hr < 0 || (flags & 3) != 0) { fault = true; return 0; }
      if ((flags & 0x30) != 0) { formatChanged = true; return 0; }
      if (sample != IntPtr.Zero) Analyse(sample);
    } catch { fault = true; }
    finally { callbackIdle.Set(); received.Set(); }
    return 0;
  }
  public int OnFlush(uint stream) { received.Set(); return 0; }
  public int OnEvent(uint stream, IntPtr ev) { return 0; }
  void Analyse(IntPtr sample) {
    double captured = Clock();
    IntPtr buffer = IntPtr.Zero, bytes = IntPtr.Zero; bool locked = false;
    try {
      RoomMf.Check(((RoomMf.GetObject)RoomMf.At(sample, 41, typeof(RoomMf.GetObject)))(sample, out buffer));
      uint max, length;
      RoomMf.Check(((RoomMf.Lock)RoomMf.At(buffer, 3, typeof(RoomMf.Lock)))(buffer, out bytes, out max, out length)); locked = true;
      long pitch = Math.Abs((long)stride);
      if (length > max || length < pitch * height || bytes == IntPtr.Zero) return;
      // Fixed-size in-memory luminance grid, discarded on stop. No image output.
      double[] grid = new double[32 * 18]; double sum = 0.0;
      for (int y = 0; y < 18; y++) for (int x = 0; x < 32; x++) {
        int row = ((2 * y + 1) * height) / 36;
        int col = ((2 * x + 1) * width) / 64;
        long offset = row * pitch + col * 4L;
        IntPtr p = new IntPtr(bytes.ToInt64() + offset);
        double lum = (0.0722 * Marshal.ReadByte(p, 0) + 0.7152 * Marshal.ReadByte(p, 1) + 0.2126 * Marshal.ReadByte(p, 2)) / 255.0;
        grid[y * 32 + x] = lum; sum += lum;
      }
      double light = sum / grid.Length;
      // Copy a bounded Gray8 view only for the separate opted-in worker. Never
      // pass the native capture buffer across threads or await face detection.
      HeadWorker tracker = Tracker;
      if (tracker != null && !tracker.Closing && tracker.State != 4 && frames >= 7 && !closing) {
        HeadFrame frame = HeadFrame.Copy(bytes, length, width, height, stride, captured);
        tracker.Submit(frame); // latest-only ownership; pixels cleared after use
      }
      double[] movement = new double[4];
      if (previous != null) {
        double[] delta = new double[4];
        for (int i = 0; i < grid.Length; i++) delta[(i % 32) / 8] += (grid[i] - previous[i]) / 144.0;
        double common = AliveMath.CommonDelta(delta[0], delta[1], delta[2], delta[3]);
        for (int i = 0; i < grid.Length; i++)
          movement[(i % 32) / 8] += AliveMath.Motion(grid[i], previous[i], common) / 144.0;
      }
      lock (stateLock) {
        if (closing) return;
        previous = grid;
        if (++frames >= 8) {
          Latest = new RoomSample(light, movement[0], movement[1], movement[2], movement[3], Clock());
          Status = "active";
        }
      }
    } finally {
      if (locked) { try { ((RoomMf.NoArg)RoomMf.At(buffer, 4, typeof(RoomMf.NoArg)))(buffer); } catch { } }
      RoomMf.Release(ref buffer);
    }
  }
}

public class LampReportLayout {
  public int Slots, OffCount, OffFlags, OffId, OffR, OffG, OffB, OffI;
  public bool Interleaved;

  public static LampReportLayout Resolve(int length, int capacity, int count,
      int flags, int id, int red, int green, int blue, int intensity) {
    if (length < 9 || length > 65535 || capacity < 0 || capacity > 255) return null;
    if (count <= 0 || flags <= 0 || count == flags || id <= 0 || red <= 0 ||
        green <= 0 || blue <= 0 || intensity <= 0) return null;
    if (count >= length || flags >= length || id >= length || red >= length ||
        green >= length || blue >= length || intensity >= length) return null;
    int maximum = Math.Min(255, (length - 3) / 6);
    // LampCount's logical maximum is a slot capacity, not ReportCount for
    // one channel usage. A declared capacity must agree with the probes.
    if (capacity > 0) {
      if (capacity > maximum) return null;
      return TrySlots(length, capacity, count, flags, id, red, green, blue, intensity);
    }
    LampReportLayout resolved = null;
    for (int slots = 1; slots <= maximum; slots++) {
      LampReportLayout candidate = TrySlots(length, slots, count, flags, id, red, green, blue, intensity);
      if (candidate == null) continue;
      if (resolved != null) return null; // no guessing between valid layouts
      resolved = candidate;
    }
    return resolved;
  }

  static LampReportLayout TrySlots(int length, int slots, int count, int flags,
      int id, int red, int green, int blue, int intensity) {
    bool interleaved = green == red + 1 && blue == green + 1 && intensity == blue + 1;
    int stride = interleaved ? 4 : 1;
    for (int idLast = 0; idLast <= 1; idLast++) {
      int firstId = id - idLast * (slots - 1) * 2;
      // The fast writer supports the contiguous count/flags, IDs and RGBI
      // form, with optional trailing transport padding, not unknown fields.
      if (firstId != Math.Max(count, flags) + 1) continue;
      for (int colourLast = 0; colourLast <= 1; colourLast++) {
        int shift = colourLast * (slots - 1) * stride;
        int r = red - shift, g = green - shift, b = blue - shift, i = intensity - shift;
        if (r != firstId + slots * 2) continue;
        if (interleaved) {
          if (r + slots * 4 > length) continue;
        } else {
          if (g != r + slots || b != g + slots || i != b + slots || i + slots > length) continue;
        }
        LampReportLayout result = new LampReportLayout();
        result.Slots = slots; result.OffCount = count; result.OffFlags = flags;
        result.OffId = firstId; result.OffR = r; result.OffG = g;
        result.OffB = b; result.OffI = i; result.Interleaved = interleaved;
        return result;
      }
    }
    return null;
  }
}

public class LampEngine {
  [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)]
  static extern IntPtr CreateFileW(string p, uint a, uint s, IntPtr sa, uint d, uint f, IntPtr t);
  [DllImport("kernel32.dll", SetLastError=true)]
  static extern bool CloseHandle(IntPtr h);
  [DllImport("hid.dll", SetLastError=true)]
  static extern bool HidD_SetFeature(IntPtr h, byte[] b, int len);
  [DllImport("winmm.dll")] static extern uint timeBeginPeriod(uint p);
  [DllImport("winmm.dll")] static extern uint timeEndPeriod(uint p);

  // ---- set these from PowerShell before Start() ----
  public string DevicePath = "";
  public int    LampCount  = 16;
  public int[]  Order;                 // slot -> real lamp id
  public int    ReportId   = 4;
  public int    Slots      = 8;
  public int    ReportLen  = 51;
  public int    OffCount, OffFlags, OffId, OffR, OffG, OffB, OffI;
  public int    MaxR = 255, MaxG = 255, MaxB = 255, MaxI = 255;

  // Temporal dither trades a 1-level flicker for extra apparent colour
  // depth. That is a good trade on a coarse panel and a bad one here: this
  // keyboard reports a full 255 levels per channel, so there is no extra
  // depth to win, and the error feedback just toggles the bottom bit
  // forever (40,41,40,41...). The four keyboard lamps almost always carry
  // the same colour, so they toggle in lockstep and it reads as a shimmer;
  // the twelve bar lamps sit at different phases and average out, which is
  // why the bar looked smooth while the keyboard did not.
  // -1 = decide from the device scale, 0 = force off, 1 = force on.
  public volatile int DitherMode = -1;
  public bool UseDither {
    get {
      int m = DitherMode;
      if (m == 0) return false;
      if (m == 1) return true;
      // Auto: only worth it when the panel is coarser than our 0..255.
      return MaxR < 255 || MaxG < 255 || MaxB < 255;
    }
  }

  public string Effect     = "gradient";
  public double Speed      = 1.0;
  public double Brightness = 1.0;
  public int    Fps        = 60;

  // The requested delivery cadence is independent of animation time. Only the
  // render thread changes Fps; the PowerShell adapter publishes this mailbox.
  public volatile int RequestedFps = 60;
  public int DeviceFpsCap = 250;

  // Elapsed-time motion is the default, like frame-rate-independent game
  // animation. Keep the former even-stride clock as an explicit legacy opt-in,
  // never as a hidden consequence of selecting a higher update rate.
  public bool   FixedStep  = false;
  double NominalDt { get { return Fps > 0 ? 1.0 / Fps : 1.0 / 60.0; } }
  public bool   Mirror     = false;
  public bool   Reverse    = false;
  public int[]  PalR, PalG, PalB;

  // Normalised physical position of each slot, 0.0 = far left, 1.0 = far right.
  // Position-based effects use this instead of the slot index, because the
  // zones are NOT evenly spaced across the keyboard.
  public double[] SlotPos;

  public string LastError = "";

  // ---- device-loss recovery ----
  // After sleep the USB port is power-cycled and this handle is dead.
  // Writes then fail silently forever, so count them and rebuild.
  public volatile bool DeviceLost = false;
  public volatile int  Reopens = 0;
  int failRun = 0;

  // One process can still have two writers: the render thread and the
  // PowerShell gate/wake poller. Exclusive open only excludes OTHER apps.
  // Hold this monitor for a complete frame (through COMPLETE and cache
  // promotion), maintenance transfers, and every handle lifetime change.
  readonly object hidLock = new object();
  IntPtr h = IntPtr.Zero;
  Thread th;
  volatile bool running;
  byte[][] bufs;
  int nbatch;
  double[] fr, fg, fb;
  // Intended rendered colour, BEFORE device RGB attenuation/quantisation.
  // Promotion follows a complete successful (or unchanged) HID transaction.
  double[] previewR, previewG, previewB;
  int[] shownR, shownG, shownB;
  double[] heat;
  Random rnd = new Random();

  // LampArrayControl report, prebuilt by PowerShell. Sending this on OUR
  // OWN handle re-asserts host control: some firmware drops back to
  // autonomous mode when the handle that disabled it is closed, which
  // makes every update silently do nothing.
  public byte[] CtrlOff = null;

  // Optional data sources for the reactive / info effects.
  public Zone[] Groups = new Zone[0];

  public volatile AliveOptions Inputs = new AliveOptions();
  public volatile RoomCamera Camera = null;
  public volatile AudioCap Microphone = null;
  public volatile int AliveMood = 0; // compatible coarse input context, not neural intent
  public volatile int AliveKeysMode = -1, AliveBarMode = -1;
  public double AliveActivity = 0.0, AliveSound = 0.0, AliveMovement = 0.0;
  public double RoomFactor = 1.0;
  double aliveEnergy = 0.15, roomLight = 0.0, roomTarget = 1.0;
  readonly AliveAgent sharedAlive = new AliveAgent();
  readonly AliveAgent faceFollow = new AliveAgent(); // pose-only; never calls Advance
  bool faceTracked = false;
  readonly AliveHearing hearing = new AliveHearing();
  double rawAliveSound = 0.0, rawAliveBeat = 0.0, brainIdle = 60.0, aliveRemainder = 0.0;
  bool aliveSoundFresh = false;
  int hearingMask = 0;
  Zone aliveSource = null;
  int aliveSourceIndex = -1;
  Zone[] aliveViews = new Zone[0];
  double aliveClock = 0.0;
  double brainLoad = 0.0, brainBattery = 0.0, brainA = 0.0, brainB = 0.0, brainC = 0.0, brainD = 0.0;
  public HeadWorker Head;
  public volatile bool HeadPaused;
  public int AliveHeadState = 0, AliveHeadCount = 0, AliveHeadAge = 1000;
  public double AliveHeadX = -1.0, AliveHeadY = 0.0, AliveHeadW = 0.0, AliveHeadH = 0.0;
  void TickHeadInputs() {
    AliveOptions opt = Inputs;
    HeadWorker worker = Head;
    AliveHeadX = -1.0; AliveHeadY = AliveHeadW = AliveHeadH = 0.0;
    AliveHeadCount = 0; AliveHeadAge = 1000; AliveHeadState = 0;
    if (worker != null && worker.Closing && !worker.Stopped) { AliveHeadState = 6; return; }
    if (!opt.Camera || !opt.HeadTracking) return;
    bool lit = false;
    for (int z = 0; z < Groups.Length; z++) {
      Zone gr = Groups[z];
      if (gr.Enabled && gr.Master > 0.0 && gr.Brightness > 0.0) lit = true;
    }
    if ((FindAliveSource() < 0 && FaceTrackingMask() == 0) || !lit || HeadPaused) { AliveHeadState = 5; return; }
    if (worker == null || worker.Closing) { AliveHeadState = 4; return; }
    AliveHeadState = worker.State;
    HeadSample head = worker.Latest;
    if (head == null) return;
    double age = RoomCamera.Clock() - head.Stamp;
    if (!AliveMath.HeadFresh(age)) { AliveHeadState = 8; return; }
    AliveHeadAge = (int)(age * 1000.0 + 0.5); AliveHeadCount = head.Count;
    if (!head.Found) return;
    AliveHeadState = 3;
    AliveHeadX = head.X; AliveHeadY = head.Y; AliveHeadW = head.Width; AliveHeadH = head.Height;
  }

  double motionA, motionB, motionC, motionD;
  public AudioCap Audio  = null;
  public SysInfo  Sys    = null;
  public ScreenCap Screen = null;
  public volatile int  OverlayMode = 0;    // 0 none, 1 battery, 2 cpu
  // NOTE: C# forbids "volatile" on double (CS0677). This is only ever
  // written by the poll loop and read by the render thread, and a torn
  // read would at worst end an overlay one frame early, so a plain field
  // is correct here.
  public double OverlayUntil = 0.0;
  public double Now = 0.0;

  // Channel stride within one report. Planar layouts put each colour plane
  // Slots apart (stride 1 between lamps of the same channel); interleaved
  // layouts store R,G,B,I together so consecutive lamps are 4 apart.
  public bool Interleaved = false;

  // ---- owning the endpoint -----------------------------------------
  // A second writer interleaving its own frames with ours is the one cause of
  // flicker that no amount of host-side timing can fix. Vendor lighting
  // software contests the keyboard deck specifically and often leaves the
  // chassis light bar alone, which is exactly the reported symptom: the four
  // deck zones step while the twelve bar lamps stay smooth.
  //
  // Opening with dwShareMode 0 makes every other process's open of this HID
  // interface fail with ERROR_SHARING_VIOLATION, so holding the handle is the
  // cure and failing to get it is the diagnosis. BetterRGB arrived at the same
  // design independently, after its own lights kept vanishing.
  //
  // Exclusive is tried first and shared is the fallback, so a machine where
  // something else already owns the device still gets lighting rather than
  // none. Both the first open and every reopen after a resume go through
  // OpenHandle, so the two cannot drift apart.
  public bool WantExclusiveLock = true;
  public volatile bool ExclusiveLock = false;
  public volatile int  LockFallbacks = 0;
  // How many times a shared handle has been traded in for another attempt at
  // the exclusive one. Logged next to fallbacks, so "fallbacks 9, retries 8"
  // reads as what it is: we lost the open at startup and have been asking ever
  // since, rather than as a device that keeps disappearing.
  public volatile int  LockRetries = 0;
  // Retry schedule, in Loop()'s own seconds. Fields rather than locals so the
  // first attempt lands 3s after start instead of immediately after the Open()
  // that just failed.
  double nextLockTry = 3.0;
  double lockTryGap  = 3.0;

  bool OpenHandle() {
    if (WantExclusiveLock) {
      IntPtr xh = CreateFileW(DevicePath, 0xC0000000, 0, IntPtr.Zero, 3, 0, IntPtr.Zero);
      if (xh != (IntPtr)(-1)) { h = xh; ExclusiveLock = true; return true; }
    }
    // 3 = FILE_SHARE_READ | FILE_SHARE_WRITE, the old behaviour.
    IntPtr nh = CreateFileW(DevicePath, 0xC0000000, 3, IntPtr.Zero, 3, 0, IntPtr.Zero);
    if (nh == (IntPtr)(-1)) nh = CreateFileW(DevicePath, 0x40000000, 3, IntPtr.Zero, 3, 0, IntPtr.Zero);
    if (nh == (IntPtr)(-1)) { h = IntPtr.Zero; ExclusiveLock = false; return false; }
    h = nh; ExclusiveLock = false; LockFallbacks++;
    return true;
  }

  public bool Open() {
    lock (hidLock) {
      if (!OpenHandle()) {
        // Say which of the two it is likely to be, because "CreateFile failed"
        // on its own reads as a permissions problem and this one is not.
        LastError = "CreateFile failed: " + Marshal.GetLastWin32Error()
                  + " (another program may be holding the keyboard exclusively;"
                  + " try KBL_EXCLUSIVE_LOCK=0)";
        return false;
      }

      if (CtrlOff != null) HidD_SetFeature(h, CtrlOff, CtrlOff.Length);

      nbatch = (LampCount + Slots - 1) / Slots;
      bufs = new byte[nbatch][];
      for (int bi = 0; bi < nbatch; bi++) {
        byte[] b = new byte[ReportLen];
        b[0] = (byte)ReportId;
        int first = bi * Slots;
        int n = Math.Min(Slots, LampCount - first);
        b[OffCount] = (byte)n;
        for (int s = 0; s < n; s++) {
          int lid = first + s;
          b[OffId + s*2]     = (byte)(lid & 0xFF);
          b[OffId + s*2 + 1] = (byte)((lid >> 8) & 0xFF);
          b[Interleaved ? (OffI + s*4) : (OffI + s)] = (byte)MaxI;
        }
        bufs[bi] = b;
      }
      fr = new double[LampCount]; fg = new double[LampCount]; fb = new double[LampCount];
      previewR = new double[LampCount]; previewG = new double[LampCount]; previewB = new double[LampCount];
      shownR = new int[LampCount]; shownG = new int[LampCount]; shownB = new int[LampCount];
      er = new double[LampCount]; eg = new double[LampCount]; eb = new double[LampCount];
      SeedDither();
      pr = new int[LampCount]; pg = new int[LampCount]; pb = new int[LampCount];
      for (int i = 0; i < LampCount; i++) { pr[i] = -1; pg[i] = -1; pb[i] = -1; }
      heat = new double[LampCount];

      // Gamma tables + palette gains must exist before any colour is produced.
      PrepPalette();
      // Same for every group: Heat must be sized or fire/stars index past the
      // end, and the palette must exist before the first RenderGroup call.
      for (int z = 0; z < Groups.Length; z++) {
        Zone gz = Groups[z];
        gz.Alloc();
        PrepPaletteG(gz);
        if (gz.Pos == null || gz.Pos.Length != gz.N) {
          gz.Pos = new double[gz.N];
          for (int i = 0; i < gz.N; i++) gz.Pos[i] = (gz.N > 1) ? (i / (double)(gz.N - 1)) : 0.0;
        }
      }
      if (SlotPos == null || SlotPos.Length != LampCount) {
        SlotPos = new double[LampCount];
        for (int i = 0; i < LampCount; i++)
          SlotPos[i] = (LampCount > 1) ? (i / (double)(LampCount - 1)) : 0.0;
      }
      return true;
    }
  }


  // Battery meter: a left-to-right fill across the zone, as you look at
  // the laptop. The lit span IS the charge level, and the fill is a
  // gradient that LEADS UP TO green at its head - so 75% charge glows a
  // gradient ending in green three-quarters of the way across the board.
  // As the battery tops up the whole gradient slides towards green as
  // well, so a full battery reads as solid green. While charging a bright
  // pulse runs along the fill like charge flowing in; below 15% on
  // battery the fill breathes slowly instead of blinking hard.
  void DrawBattery(Zone gr) {
    int pct = (Sys != null) ? Sys.Battery : -1;
    bool chg = (Sys != null) && Sys.Charging;
    if (pct < 0) pct = 100;
    if (pct > 100) pct = 100;
    double f = pct / 100.0;
    if (f < 0.025) f = 0.025;   // keep a visible toe even at 2%
    // Start hue slides up with charge: red when nearly empty, reaching
    // solid green exactly at 100%.
    double hueStart = 120.0 * Math.Max(0.0, 2.0 * f - 1.0);
    double head = chg ? ((Now * 0.4) % 1.0) : -1.0;
    bool low = (!chg && f <= 0.15);
    double breathe = low ? (0.55 + 0.45 * (0.5 + 0.5 * Math.Sin(Now * 2.2))) : 1.0;
    for (int i = 0; i < gr.N; i++) {
      // Always the physical left-to-right axis, ignoring Mirror/Reverse:
      // a battery meter must read as a level from where you sit, and a
      // mirrored or reversed fill is unreadable as one.
      double u = (gr.PosAcross != null && gr.PosAcross.Length == gr.N)
               ? gr.PosAcross[i] : gr.Pos[i];
      double on;
      if (u <= f) on = 1.0;
      else { double d = (u - f) / 0.06; on = (d < 1.0) ? (1.0 - d) : 0.0; }
      double t = (u <= f) ? (u / f) : 1.0;
      double hue = hueStart + (120.0 - hueStart) * t;
      double hr, hg, hb;
      Hsv(hue, 0.92, 1.0, out hr, out hg, out hb);
      double r = hr * on, g = hg * on, b = hb * on;
      // Green cap light right at the fill level, so the "leads up to
      // green" end stays readable even on a 4-lamp keyboard zone.
      double cap = Math.Exp(-Math.Abs(u - f) * 22.0);
      r += 70 * cap; g += 150 * cap; b += 70 * cap;
      if (chg && head >= 0) {
        double d2 = Math.Abs(u - head * f);
        double w = Math.Exp(-d2 * 16.0);
        r += 225 * w; g += 225 * w; b += 195 * w;
      }
      if (on < 0.02) { r += 5; g += 6; b += 8; }
      SetZoneG(gr, i, r * breathe, g * breathe, b * breathe);
    }
  }

  // CPU load meter: green at idle through to red under full load.
  void DrawCpu(Zone gr) {
    double c = (Sys != null) ? Sys.Cpu : 0.0;
    double hr, hg, hb;
    Hsv(120.0 - 120.0 * c, 1.0, 1.0, out hr, out hg, out hb);
    for (int i = 0; i < gr.N; i++) {
      double u = PosOf(gr, i);
      double on;
      if (u <= c) on = 1.0;
      else { double d = (u - c) / 0.05; on = (d < 1.0) ? (1.0 - d) : 0.0; }
      double r = hr * on, g = hg * on, b = hb * on;
      if (on < 0.02) { r = 5; g = 5; b = 5; }
      SetZoneG(gr, i, r, g, b);
    }
  }

  void SetZoneG(Zone gr, int slot, double r, double g, double b) {
    int n = gr.N;
    if (slot < 0 || slot >= n) return;
    // Mirror is handled by folding the sampling POSITION (see PosOf), not
    // by shuffling which lamp gets written. The old code remapped the
    // index here as slot -> (half-1-slot)/(slot-half), which only ever
    // produced 0..half-1: half the lamps were never written and kept
    // whatever they last had, which read as reversed rather than
    // mirrored.
    int i = gr.Idx[slot];
    if (i < 0 || i >= LampCount) return;

    // Dim in LINEAR light, not on the sRGB-encoded value.
    //
    // Multiplying the encoded number is both wrong and lossy. Wrong
    // because sRGB is a curve, so half the encoded value is about a fifth
    // of the actual light - the slider never matched what the eye saw.
    // Lossy because the surviving values bunch together: at 30% a full
    // 0-255 sweep collapsed to roughly 78 distinct steps instead of 150,
    // and bunched steps are exactly what makes a slow gradient sit still
    // and then jump. Converting to linear, scaling there, and converting
    // back keeps the steps evenly spread and makes the slider mean what
    // it says. Both directions are interpolated lookups, so this costs
    // very little per lamp. BuildTables is idempotent and returns
    // immediately once built - called here because SetZoneG has callers
    // (the all-off path, for one) that never touch PrepPaletteG, and a
    // null table would be a crash rather than a wrong colour.
    double br = gr.Brightness * gr.Master;
    // Output-only adjustment: never write Master/live.txt or change its curve.
    if (RoomFactor != 1.0) br *= RoomFactor;
    if (br <= 0.0005) {
      fr[i] = 0.0; fg[i] = 0.0; fb[i] = 0.0;
      previewR[i] = previewG[i] = previewB[i] = 0.0;
      // Reset to this lamp's seed, not to zero. Zeroing every lamp at once
      // re-synced them, so when the group lit again (master slider back up, or
      // an effect's black phase ending) all four keyboard lamps - which carry
      // the same colour - rounded and stepped on the same frame and pulsed
      // together. That whole-keyboard flash is what SeedDither's per-lamp phase
      // exists to prevent; dropping to zero here undid it on every off/on cycle.
      SeedLamp(i);
      return;
    }
    if (br < 0.9995) {
      // Direct hardware PWM dimming curve for human night/day perception:
      // Previously ToSrgb(0.05) sent 65/255 (25.5% LED duty cycle!) at the
      // bottom of the slider. This perceptual curve maps 100% -> 255/255,
      // 50% -> ~66/255, 10% -> ~3.4/255, 4% -> ~1.0/255, 1% -> ~0.59/255,
      // and 0% -> exact 0/255 blackout.
      double ramp = (br < 0.01) ? (br / 0.01) : 1.0;
      double gain = 0.0022 * ramp + 0.9978 * Math.Pow(br, 1.95);
      r *= gain;
      g *= gain;
      b *= gain;
    }
    if (r < 0) r = 0; else if (r > 255) r = 255;
    if (g < 0) g = 0; else if (g > 255) g = 255;
    if (b < 0) b = 0; else if (b > 255) b = 255;
    previewR[i] = r; previewG[i] = g; previewB[i] = b;
    // Correct the physical output, AFTER the unchanged brightness curve and
    // clamping, BEFORE quantisation. Never renormalise/boost another channel.
    OutputBalance balance = gr.Balance;
    if (balance != null) {
      r *= balance.Red / 100.0;
      g *= balance.Green / 100.0;
      b *= balance.Blue / 100.0;
    }
    fr[i] = r; fg[i] = g; fb[i] = b;
  }

  // Rebuild the working palette. When xfade is true, the palette being
  // replaced is kept so GroupPal can ease across to the new one instead of
  // cutting to it. Startup passes false: there is nothing to fade from,
  // and fading up from an unset palette would itself be a visible blink.
  void PrepPaletteG(Zone gr) { PrepPaletteG(gr, false); }
  void PrepPaletteG(Zone gr, bool xfade) {
    BuildTables();

    // Snapshot the outgoing palette BEFORE the new one overwrites it.
    // Only worth doing if there is a complete one to snapshot.
    if (xfade && gr.plR != null && gr.plR.Length > 0 &&
        gr.palGain != null && gr.palGain.Length == gr.plR.Length) {

      if (gr.XfadeLeft > 0.0 && gr.oldCount > 0 && gr.oldR != null) {
        // A changeover is already running, so the palette in gr.plR is one
        // the user has never actually seen in full - the lamps are showing
        // a blend of it and the one before. Starting the next fade from
        // gr.plR would jump straight to that unseen palette first, which
        // is what made clicking quickly through colours look worse than
        // one slow change. Freeze what is genuinely on screen right now
        // and fade from that instead.
        int fc = gr.plR.Length;
        double[] fr2 = new double[fc], fg2 = new double[fc], fb2 = new double[fc];
        double[] fgain = new double[fc];
        double u0 = 1.0 - (gr.XfadeLeft / gr.XfadeTotal);
        if (u0 < 0.0) u0 = 0.0; else if (u0 > 1.0) u0 = 1.0;
        u0 = u0 * u0 * (3.0 - 2.0 * u0);
        for (int i = 0; i < fc; i++) {
          // Sample the two palettes entry-by-entry. Index against the OLD
          // palette's own length: the two need not be the same size.
          int oi = (gr.oldCount > 0) ? (i % gr.oldCount) : 0;
          double og = gr.oldGain[oi], ng = gr.palGain[i];
          double La, Aa, Ba, Lb, Ab, Bb, mr, mg, mb;
          ToOklab(gr.oldR[oi]*og, gr.oldG[oi]*og, gr.oldB[oi]*og,
                  out La, out Aa, out Ba);
          ToOklab(gr.plR[i]*ng, gr.plG[i]*ng, gr.plB[i]*ng,
                  out Lb, out Ab, out Bb);
          MixOklab(La, Aa, Ba, Lb, Ab, Bb, u0, out mr, out mg, out mb);
          fr2[i] = mr; fg2[i] = mg; fb2[i] = mb; fgain[i] = 1.0;
        }
        gr.oldR = fr2; gr.oldG = fg2; gr.oldB = fb2; gr.oldGain = fgain;
        gr.oldW = gr.PalW;
        gr.oldCount = fc;
      } else {
        gr.oldR = gr.plR; gr.oldG = gr.plG; gr.oldB = gr.plB;
        gr.oldGain = gr.palGain;
        gr.oldW = gr.PalW;
        gr.oldCount = gr.plR.Length;
      }
      gr.XfadeTotal = PalXfadeSeconds;
      gr.XfadeLeft  = PalXfadeSeconds;
    } else if (!xfade) {
      gr.XfadeLeft = 0.0;
      gr.oldCount = 0;
    }

    int pc = gr.PalR.Length;
    if (pc == 0) { pc = 1; gr.PalR = new int[]{255}; gr.PalG = new int[]{255}; gr.PalB = new int[]{255}; }
    gr.plR = new double[pc]; gr.plG = new double[pc]; gr.plB = new double[pc];
    gr.palGain = new double[pc];
    for (int i = 0; i < pc; i++) {
      gr.plR[i] = ToLin(gr.PalR[i]);
      gr.plG[i] = ToLin(gr.PalG[i]);
      gr.plB[i] = ToLin(gr.PalB[i]);
      gr.palGain[i] = 1.0;
    }
    if (gr.Equalise) BalancePalette(gr.plR, gr.plG, gr.plB);

  }

  // OKLab, from LINEAR sRGB. Used only when the palette changes, to measure
  // how far apart two colours LOOK rather than how far apart their numbers
  // are. Plain RGB and HSV both lie about this: equal steps in either can
  // be an obvious jump in one part of the spectrum and invisible in
  // another, which is what made one palette colour hold the strip longer
  // than the next.
  // Inverse of ToOklab: perceptual coordinates back to LINEAR sRGB.
  static void FromOklab(double L, double A, double B2,
                        out double r, out double g, out double b) {
    double l_ = L + 0.3963377774 * A + 0.2158037573 * B2;
    double m_ = L - 0.1055613458 * A - 0.0638541728 * B2;
    double s_ = L - 0.0894841775 * A - 1.2914855480 * B2;
    double l = l_ * l_ * l_, m = m_ * m_ * m_, s = s_ * s_ * s_;
    r =  4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s;
    g = -1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s;
    b = -0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s;
  }

  // Display-gamut test in LINEAR sRGB. Both palette stops and brightness
  // balancing are in the 0..1 display range, so out-of-gamut mixes must not
  // rely on clipping individual channels at the device boundary.
  static bool InOklabGamut(double r, double g, double b) {
    return r >= -1e-9 && g >= -1e-9 && b >= -1e-9 &&
           r <= 1.0 + 1e-9 && g <= 1.0 + 1e-9 && b <= 1.0 + 1e-9;
  }

  // Keep OKLab lightness and hue, reducing chroma only as much as needed
  // to fit the complete sRGB gamut. This avoids the blue/white cast caused
  // by clipping one channel of a bright transition.
  static void FitOklabGamut(double L, double A, double B2,
                            out double r, out double g, out double b) {
    FromOklab(L, A, B2, out r, out g, out b);
    if (!InOklabGamut(r, g, b)) {
      double lo = 0.0, hi = 1.0;
      for (int it = 0; it < 18; it++) {
        double mid = (lo + hi) * 0.5;
        FromOklab(L, A * mid, B2 * mid, out r, out g, out b);
        if (InOklabGamut(r, g, b)) lo = mid;
        else hi = mid;
      }
      FromOklab(L, A * lo, B2 * lo, out r, out g, out b);
    }
    if (r < 0) r = 0; else if (r > 1) r = 1;
    if (g < 0) g = 0; else if (g > 1) g = 1;
    if (b < 0) b = 0; else if (b > 1) b = 1;
  }

  // Balance each palette stop in OKLab lightness. The geometric mean keeps
  // one very bright or dark stop from steering the whole palette. Moving
  // each stop 55% toward it is deliberately visible but keeps the swatches
  // distinct; A/B stay fixed so hue is preserved, and chroma is reduced only
  // when the adjusted colour would leave the display gamut. Black stays off
  // and neutral white stays neutral.
  static void BalancePalette(double[] plR, double[] plG, double[] plB) {
    const double BalanceStrength = 0.55;
    int n = 0;
    double logSum = 0.0;
    for (int i = 0; i < plR.Length; i++) {
      double L, A, B2;
      ToOklab(plR[i], plG[i], plB[i], out L, out A, out B2);
      if (L > 0.0005) { logSum += Math.Log(L); n++; }
    }
    if (n == 0) return;
    double target = Math.Exp(logSum / n);
    for (int i = 0; i < plR.Length; i++) {
      double L, A, B2, r, g, b;
      ToOklab(plR[i], plG[i], plB[i], out L, out A, out B2);
      if (L <= 0.0005) { plR[i] = 0; plG[i] = 0; plB[i] = 0; continue; }
      double balancedL = L + (target - L) * BalanceStrength;
      FitOklabGamut(balancedL, A, B2, out r, out g, out b);
      plR[i] = r; plG[i] = g; plB[i] = b;
    }
  }

  // Palette blends use a straight OKLab path, rather than rotating along a
  // hue arc. A short OKLCh arc made saturated purple-to-orange transitions
  // flash through a vivid pink/red band; the perceptual chord keeps the motion
  // smooth and makes that intermediate colour much less dominant. Fit the
  // result to display gamut without channel clipping that would bend the hue.
  static void MixOklab(double L1, double A1, double B1,
                       double L2, double A2, double B2, double w,
                       out double r, out double g, out double b) {
    double Lm = L1 + (L2 - L1) * w;
    double Am = A1 + (A2 - A1) * w;
    double Bm = B1 + (B2 - B1) * w;
    FitOklabGamut(Lm, Am, Bm, out r, out g, out b);
  }

  static void ToOklab(double r, double g, double b,
                      out double L, out double A, out double B2) {
    double l = 0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b;
    double m = 0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b;
    double s = 0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b;
    l = Math.Pow(l < 0 ? 0 : l, 1.0 / 3.0);
    m = Math.Pow(m < 0 ? 0 : m, 1.0 / 3.0);
    s = Math.Pow(s < 0 ? 0 : s, 1.0 / 3.0);
    L  = 0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s;
    A  = 1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s;
    B2 = 0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s;
  }

  // How long a palette change takes to ease in.
  //
  // The eased curve peaks at 1.5x the average rate, so the worst per-frame
  // step for a full-range edit (a colour taken to black, say) is about
  // 1.5 * 255 / (seconds * fps). At 60fps: 0.15s leaves a 42/255 step,
  // 0.22s leaves 29, 0.30s leaves 21. Below roughly 20 it stops reading as
  // a step at all. Going longer keeps helping in theory, but the panel
  // starts to feel like it is lagging behind the click, and dragging a
  // width bar would stack fades on top of each other.
  public const double PalXfadeSeconds = 0.30;

  void GroupPal(Zone gr, double f, out double r, out double g, out double b) {
    if (gr.plR == null || gr.plR.Length == 0) PrepPaletteG(gr);

    // Normal case: one palette, sample it and done.
    if (gr.XfadeLeft <= 0.0 || gr.oldCount <= 0 || gr.oldR == null) {
      SamplePal(gr, gr.plR, gr.plG, gr.plB, gr.palGain, gr.PalW, f,
                out r, out g, out b);
      return;
    }

    // Mid-changeover: sample BOTH palettes at this point in the cycle and
    // ease from the old one to the new one. Both are sampled at the same
    // phase, so the animation carries on travelling at the same speed
    // throughout - only the colours move, which is exactly what a colour
    // change should look like.
    double o_r, o_g, o_b, n_r, n_g, n_b;
    SamplePal(gr, gr.oldR, gr.oldG, gr.oldB, gr.oldGain, gr.oldW, f,
              out o_r, out o_g, out o_b);
    SamplePal(gr, gr.plR, gr.plG, gr.plB, gr.palGain, gr.PalW, f,
              out n_r, out n_g, out n_b);

    double u = 1.0 - (gr.XfadeLeft / gr.XfadeTotal);
    if (u < 0.0) u = 0.0; else if (u > 1.0) u = 1.0;
    u = u * u * (3.0 - 2.0 * u);     // ease in and out, no hard start/stop

    // Use the same straight OKLab path for a palette replacement as for its
    // moving stops. Unlike the short OKLCh hue arc, the chord does not drive
    // purple through a vivid magenta band; its lower midpoint chroma keeps the
    // fade continuous without a conspicuous pink flash. SamplePal answers in
    // lamp bytes (0-255, gamma-encoded); OKLab works in linear 0-1.
    double La, Aa, Ba, Lb, Ab, Bb, mr, mg, mb;
    ToOklab(ToLin(o_r), ToLin(o_g), ToLin(o_b), out La, out Aa, out Ba);
    ToOklab(ToLin(n_r), ToLin(n_g), ToLin(n_b), out Lb, out Ab, out Bb);
    MixOklab(La, Aa, Ba, Lb, Ab, Bb, u, out mr, out mg, out mb);
    r = ToSrgb(mr); g = ToSrgb(mg); b = ToSrgb(mb);
  }

  // Sample one palette at position f. Split out of GroupPal so the same
  // layout maths serves both the live palette and the one being faded out.
  void SamplePal(Zone gr, double[] plR, double[] plG, double[] plB,
                 double[] palGain, double[] PalW, double f,
                 out double r, out double g, out double b) {
    int pc = plR.Length;
    f = f % 1.0; if (f < 0) f += 1.0;
    // Hold each palette colour, then cross in a short window.
    //
    // The ask is for the palette colours themselves to dominate and the
    // blend between them to be a small part of the cycle, rather than an
    // even sweep where every in-between shade gets equal time. So the
    // first and last 30% of each step are flat - exactly the palette
    // colour - and the middle 40% does the whole transition, eased at both
    // ends so it does not start or stop abruptly.
    //
    // How wide that middle window is depends on how many lamps the zone
    // has, and it has to.
    //
    // On the twelve light-bar lamps a narrow window is exactly right: at
    // any moment different lamps sit at different points, so the strip
    // shows solid blocks of colour with a short blend between them, which
    // is the look that was asked for.
    //
    // The keyboard has four lamps. With a narrow window all four sit
    // inside the flat holds nearly all the time, so instead of a gradient
    // travelling across the keys they sit on one colour, all flip
    // together, and sit on the next - blocks snapping rather than motion.
    // Widening the span does not help; it just lands more lamps in the
    // holds. The only fix is to give a sparse zone more of its cycle to
    // move in.
    //
    // So: twelve or more lamps keep a 35% window, four or fewer get 50%,
    // and anything between is interpolated. Both zones keep the same
    // palette and the same blend, so the colours are unchanged.
    //
    // A wider transition window makes a few-lamp keyboard animate instead
    // of snapping between endpoints. Perceptual OKLab mixing keeps the path
    // continuous while avoiding a saturated pink band between purple and orange;
    // the flat holds still give each requested palette colour real time.
    //
    // 0.50 is the floor, not a preference. At 0.40 the four keyboard lamps
    // are pinned on an endpoint 60% of the time and start snapping between
    // colours together. The 0.50 floor gives them enough travel to read as
    // motion without making the gradient feel like a slow crossfade.
    double nlamp = (double)gr.N;
    double trans;
    if (gr.SoftBlend) {
      trans = 0.92;
    } else {
      if (nlamp >= 12.0) trans = 0.24;
      else if (nlamp <= 4.0) trans = 0.40;
      else trans = 0.40 + (0.24 - 0.40) * ((nlamp - 4.0) / 8.0);
    }

    // Lay the cycle out as: hold colour 0, fade, hold colour 1, fade, ...
    // Every fade is the same length; the holds are what the width sliders
    // change. Widths are relative, so 2 and 1 means the first colour gets
    // twice the strip of the second whatever the numbers actually are.
    //
    // With every width equal this is arithmetically identical to the fixed
    // 1/pc slots it replaces - verified to 1e-15 - so a palette nobody has
    // touched looks exactly as it did.
    double fade = trans / pc;             // one fade, in cycle units
    double holdTot = 1.0 - fade * pc;     // what is left for the flat holds
    if (holdTot < 0.0) holdTot = 0.0;

    double wsum = 0.0;
    bool haveW = (PalW != null && PalW.Length == pc);
    if (haveW) {
      for (int i = 0; i < pc; i++) {
        double v = PalW[i];
        if (v < 0.0) v = 0.0;
        wsum += v;
      }
      if (wsum <= 1e-9) haveW = false;    // all zero: fall back to even
    }

    // Start half a hold early so colour 0 sits centred on f=0, which is
    // where the old layout put it.
    double firstHold = holdTot * (haveW ? (Math.Max(0.0, PalW[0]) / wsum) : (1.0 / pc));
    double xx = f + firstHold * 0.5;
    xx = xx % 1.0; if (xx < 0) xx += 1.0;

    int a = pc - 1, n2 = 0;
    double w = 1.0;
    double pos = 0.0;
    for (int i = 0; i < pc; i++) {
      double hi = holdTot * (haveW ? (Math.Max(0.0, PalW[i]) / wsum) : (1.0 / pc));
      if (xx < pos + hi) { a = i; n2 = (i + 1) % pc; w = 0.0; break; }
      pos += hi;
      if (xx < pos + fade) {
        a = i; n2 = (i + 1) % pc;
        double tt = (fade > 1e-12) ? (xx - pos) / fade : 1.0;
        if (tt < 0.0) tt = 0.0; else if (tt > 1.0) tt = 1.0;
        w = tt * tt * (3.0 - 2.0 * tt);
        break;
      }
      pos += fade;
    }

    double ga = palGain[a], gb = palGain[n2];
    double ar = plR[a] * ga, ag2 = plG[a] * ga, ab = plB[a] * ga;
    double br = plR[n2] * gb, bg = plG[n2] * gb, bb = plB[n2] * gb;

    // Blend along a straight OKLab path. The short OKLCh hue arc sends
    // saturated purple-to-orange transitions through a vivid magenta band;
    // the perceptual chord lets chroma fall naturally around the midpoint
    // instead of making that intermediate hue flash. Endpoints stay exact.
    double lr, lg, lb;
    double La, Aa, Ba, Lb, Ab, Bb;
    ToOklab(ar, ag2, ab, out La, out Aa, out Ba);
    ToOklab(br, bg, bb, out Lb, out Ab, out Bb);
    MixOklab(La, Aa, Ba, Lb, Ab, Bb, w, out lr, out lg, out lb);
    r = ToSrgb(lr); g = ToSrgb(lg); b = ToSrgb(lb);
  }

  // Pull every group's live inbox into its active settings.
  void ApplyLive() {
    for (int z = 0; z < Groups.Length; z++) {
      Zone gr = Groups[z];
      if (!gr.LiveDirty) continue;
      gr.LiveDirty = false;          // clear first so a concurrent write is kept
      bool repal = false;

      int lb = gr.LiveBrightness;
      if (lb >= 0) gr.Brightness = lb / 1000.0;
      int lm = gr.LiveMaster;
      if (lm >= 0) gr.Master = lm / 1000.0;
      int ls = gr.LiveSpeedMilli;
      if (ls >= 0) gr.Speed = ls / 1000.0;
      string le = gr.LiveEffect;
      if (le != null && le.Length > 0) gr.Effect = le;
      int en = gr.LiveEnabled;
      if (en >= 0) gr.Enabled = (en != 0);
      OutputBalance balance = gr.LiveBalance;
      if (balance != null) gr.Balance = balance;

      // One read of one reference: whatever we get here is a complete,
      // self-consistent palette. It cannot be a mix of the old and new
      // ones, which is what used to put a wrong-coloured frame on the
      // keyboard every time a colour was changed.
      PalSet ps = gr.LivePal;
      if (ps != null && ps.Count > 0 &&
          ps.G.Length == ps.Count && ps.B.Length == ps.Count) {
        // Only count this as a colour CHANGE when the colours actually
        // differ from the ones on screen. The panel re-sends the palette
        // with every theme write, and slider drags write every ~40ms, so
        // taking each write as a change restarted the 300ms changeover on
        // every tick - the board sat mid-fade (white, before the scale fix)
        // for the whole drag instead of just getting brighter. An identical
        // palette is not a change; widths alone can move with no fade.
        bool samePal = (gr.PalR != null && gr.PalR.Length == ps.Count);
        if (samePal) {
          for (int i = 0; i < ps.Count; i++) {
            if (gr.PalR[i] != ps.R[i] || gr.PalG[i] != ps.G[i] ||
                gr.PalB[i] != ps.B[i]) { samePal = false; break; }
          }
        }
        if (!samePal) {
          gr.PalR = ps.R; gr.PalG = ps.G; gr.PalB = ps.B;
          // Widths travel with the colours, so they can never be applied
          // against a palette of a different size.
          gr.PalW = (ps.W != null && ps.W.Length == ps.Count) ? ps.W : null;
          repal = true;
        } else {
          gr.PalW = (ps.W != null && ps.W.Length == ps.Count) ? ps.W : null;
        }
      }

      int lf = gr.LiveFlags;
      if (lf >= 0) {
        gr.Mirror    = (lf & 1) != 0;
        gr.Reverse   = (lf & 2) != 0;
        gr.SoftBlend = (lf & 16) != 0;
        bool eq = (lf & 4) != 0;
        if (eq != gr.Equalise) { gr.Equalise = eq; repal = true; }
        bool lp = (lf & 8) != 0;
        if (lp != gr.Loop) {
          gr.Loop = lp;
          double[] want = lp ? gr.PosLoop : gr.PosAcross;
          if (want != null && want.Length == gr.N) gr.Pos = want;
        }
      }
      // true = ease across from the palette being replaced rather than
      // cutting straight to the new one.
      if (repal) PrepPaletteG(gr, true);
    }
  }


  int[] pr, pg, pb;
  int[] nr, ng, nb2;       // this frame's bytes, promoted only once sent

  // Measured cost of talking to the device. Every frame on an animating
  // effect issues two synchronous feature reports, and on an EC-backed
  // keyboard each can take milliseconds. If the pair costs more than the
  // frame budget the render loop cannot hold its cadence and the lighting
  // lands unevenly - which looks like flicker. These are read by the
  // status line so it can be measured rather than guessed at.
  public volatile int  WriteUs   = 0;   // last frame's two writes, microsec
  public volatile int  WriteUsMax = 0;  // worst seen
  public volatile int  LateFrames = 0;  // frames that missed their deadline
  // Writes the device refused. A failed write leaves the lamps showing the
  // previous frame for one cycle, which looks like a flicker, and until now
  // nothing counted them - so there was no way to tell that apart from a
  // timing problem when reading the log.
  public volatile int  WriteFails = 0;

  // Gap to leave between the batched feature reports that make up ONE frame.
  // HID control transfers are scheduled per 1 ms USB frame, so two reports
  // sent back to back can land in the same frame and the EC can drop or
  // coalesce one of them. The deck then misses that frame while the bar keeps
  // up, which reads as stepping rather than as a slowdown, and it is invisible
  // in WriteFails because the transfer the host was told about succeeded.
  // keyRGB ships the same knob for the same reason. 0 disables pacing.
  //
  // The cost is real but bounded: 1 ms on a 16.7 ms budget, only between
  // batches, and it lands INSIDE the measured WriteUs window so the adaptive
  // backoff still sees the true cost of a frame.
  public int ReportPaceUs = 1000;

  int overrun = 0;                      // consecutive frames whose writes overflowed
  double[] er, eg, eb;     // carried quantisation error, for temporal dither
  double[] frPrev, fgPrev, fbPrev;   // last targets, for moving-only dither
  double targetsAt = -1.0;             // wall-time stamp of those targets

  // ---- live frame publishing -------------------------------------
  // The control panel used to redraw the preview by re-implementing the
  // effects in PowerShell, which only ever matched for the simplest ones.
  // Publish the actual rendered palette/effect/brightness BEFORE hardware
  // RGB compensation and quantisation, after an accepted frame transaction.
  // The preview is not a measurement or reconstruction of physical LED RGB.
  public string FramePath = null;      // null = don't publish
  public int    FrameHz    = 20;       // cap: the panel cannot use more
  double nextFrameAt = -1.0;
  double nextLayoutAt = -1.0;
  byte[] frameBuf = null;
  char[] hexPairs = "0123456789abcdef".ToCharArray();

  // ---- getting the preview to disk without stalling the render ----------
  //
  // frame.txt used to be created, written and closed twenty times a second
  // on the render thread, and it kept doing it whether or not anything was
  // reading it. Every one of those goes through the filesystem filter
  // stack - Defender included, and LOCALAPPDATA is a scanned location - so
  // a write that normally costs a fraction of a millisecond can now and
  // then take several.
  //
  // On the render thread that directly delays the next frame. Because the
  // animation advances by real elapsed time, the frame after a stall then
  // covers a larger step and the gradient lurches. Small irregular lurches
  // a few times a second is exactly the stuttery, candle-like flicker this
  // produces - and it is invisible in the timing figures, because the cost
  // lands outside the part of the frame being measured.
  //
  // The render thread now only copies bytes into a buffer. A background
  // thread owns the disk, and if the disk is slow it is the preview that
  // falls behind, never the lighting.
  readonly object pubLock = new object();
  byte[] pubBuf   = null;
  int    pubLen   = 0;
  volatile bool pubReady = false;
  string pendingLayout = null;
  Thread pubTh  = null;
  volatile bool pubRun = false;

  void PubLoop() {
    byte[] local = null;
    while (pubRun) {
      int len = 0;
      string lay = null;
      lock (pubLock) {
        if (pubReady) {
          len = pubLen;
          if (local == null || local.Length < len) local = new byte[len];
          Buffer.BlockCopy(pubBuf, 0, local, 0, len);
          pubReady = false;
        }
        if (pendingLayout != null) { lay = pendingLayout; pendingLayout = null; }
      }
      if (lay != null && LayoutPath != null) {
        try { File.WriteAllText(LayoutPath, lay); } catch { }
      }
      if (len > 0 && FramePath != null) {
        try {
          using (FileStream fs = new FileStream(FramePath, FileMode.Create,
                                                FileAccess.Write, FileShare.ReadWrite)) {
            fs.Write(local, 0, len);
          }
        } catch { }
      }
      Thread.Sleep(25);
    }
  }


  // Publish the map actually sampled by the renderer, including canonical
  // across/perimeter linked Alive views. Saved maps/Loop settings are not edited.
  // Re-evaluate periodically: changing the selected effect may change the view.
  public string LayoutPath = null;
  string lastLayout = null;

  void PublishLayout() {
    if (LayoutPath == null || Groups == null || Groups.Length == 0) return;
    System.Text.StringBuilder sb = new System.Text.StringBuilder();
    string[] names = new string[] { "kbd", "bar" };
    for (int gi = 0; gi < Groups.Length && gi < 2; gi++) {
      Zone original = Groups[gi];
      if (original == null || original.N == 0) continue;
      Zone gr = aliveSource != null && original.Enabled && original.Master > 0.0 && original.Brightness > 0.0
                ? SharedAliveView(original, gi) : original.Effect == "facetrack" ? FaceTrackingView(original, gi) : original;
      // Order this group's lamps by where they physically are.
      int[] ord = new int[gr.N];
      for (int i = 0; i < gr.N; i++) ord[i] = i;
      for (int a2 = 1; a2 < gr.N; a2++) {
        int key = ord[a2]; int b2 = a2 - 1;
        while (b2 >= 0 && gr.Pos[ord[b2]] > gr.Pos[key]) { ord[b2 + 1] = ord[b2]; b2--; }
        ord[b2 + 1] = key;
      }
      sb.Append(names[gi]).Append('=');
      for (int i = 0; i < gr.N; i++) {
        if (i > 0) sb.Append(',');
        sb.Append(gr.Idx[ord[i]].ToString());
      }
      // Tell the panel whether this group is a closed ring, so it can
      // blend across the seam instead of stopping at the last lamp.
      sb.Append('\n').Append(names[gi]).Append("ring=")
        .Append(gr.Loop ? "1" : "0");
      sb.Append('\n').Append(names[gi]).Append("pos=");
      double lo = gr.Pos[ord[0]], hi = gr.Pos[ord[gr.N - 1]], sp = hi - lo;
      for (int i = 0; i < gr.N; i++) {
        if (i > 0) sb.Append(',');
        double v = (sp > 0) ? (gr.Pos[ord[i]] - lo) / sp
                            : (gr.N > 1 ? i / (double)(gr.N - 1) : 0.0);
        sb.Append(v.ToString("0.####", System.Globalization.CultureInfo.InvariantCulture));
      }
      sb.Append('\n');
    }
    string txt = sb.ToString();
    if (txt == lastLayout) return;      // only write on a real change
    lastLayout = txt;
    // Queued for the writer thread rather than written here, for the same
    // reason as the frame itself.
    lock (pubLock) { pendingLayout = txt; }
  }

  // Display RGB is independent of hardware channel gains (including zero).
  static int PreviewByte(double value) {
    if (Double.IsNaN(value) || value <= 0.0) return 0;
    if (value >= 255.0) return 255;
    return (int)(value + 0.5);
  }

  void CommitPreview() {
    for (int i = 0; i < LampCount; i++) {
      shownR[i] = PreviewByte(previewR[i]);
      shownG[i] = PreviewByte(previewG[i]);
      shownB[i] = PreviewByte(previewB[i]);
    }
  }

  void WritePreviewColours(byte[] buffer, ref int w) {
    for (int i = 0; i < LampCount; i++) {
      int r = shownR[i], g = shownG[i], b = shownB[i];
      buffer[w++] = (byte)hexPairs[(r >> 4) & 15]; buffer[w++] = (byte)hexPairs[r & 15];
      buffer[w++] = (byte)hexPairs[(g >> 4) & 15]; buffer[w++] = (byte)hexPairs[g & 15];
      buffer[w++] = (byte)hexPairs[(b >> 4) & 15]; buffer[w++] = (byte)hexPairs[b & 15];
    }
  }

  // Trace shares the existing latest-only, background-written preview. The
  // render thread encodes fixed bounded integers only; never opens a file.
  static int TraceUnit(double value) { return (int)(AliveMath.Unit(value) * 1000.0 + 0.5); }
  static int TraceSeconds(double value) { return (int)(Math.Max(0.0, Math.Min(600.0, value)) * 10.0 + 0.5); }
  static void TraceHex(byte[] buffer, ref int w, int value) {
    const string hex = "0123456789abcdef";
    for (int shift = 12; shift >= 0; shift -= 4) buffer[w++] = (byte)hex[(value >> shift) & 15];
  }
  static void TraceWord(byte[] buffer, ref int w, ref int check, int value) {
    check = (check * 31 + value) & 65535;
    TraceHex(buffer, ref w, value);
  }
  void WriteAliveTrace(byte[] buffer, ref int w) {
    buffer[w++] = 10; buffer[w++] = (byte)'A'; buffer[w++] = (byte)'4'; buffer[w++] = (byte)':';
    int check = 0;
    AliveOptions opt = Inputs;
    int mask = (opt.Computer ? 1 : 0) | (opt.Playback ? 2 : 0) | (opt.Microphone ? 4 : 0) | (opt.Camera ? 8 : 0);
    bool headAllowed = opt.Camera && opt.HeadTracking;
    int owner = FindAliveSource();
    bool shared = owner >= 0 && aliveSourceIndex == owner && aliveSource == Groups[owner] &&
                  sharedAlive.Ready && sharedAlive.SampleMask == mask &&
                  sharedAlive.SampleHead == headAllowed && OverlayMode == 0;
    TraceWord(buffer, ref w, ref check, mask);
    TraceWord(buffer, ref w, ref check, TraceUnit(AliveActivity));
    TraceWord(buffer, ref w, ref check, TraceUnit(AliveSound));
    TraceWord(buffer, ref w, ref check, TraceUnit(AliveMovement));
    TraceWord(buffer, ref w, ref check, opt.Clock ? 1 : 0);
    TraceWord(buffer, ref w, ref check, opt.NightStart);
    TraceWord(buffer, ref w, ref check, opt.NightEnd);
    TraceWord(buffer, ref w, ref check, opt.BarFront);
    for (int z = 0; z < 2; z++) {
      Zone gr = z < Groups.Length ? Groups[z] : null;
      AliveAgent agent = gr != null ? gr.Creature : null;
      bool active = shared && agent != null && agent.Ready && agent.SampleMask == mask && agent.SampleHead == (opt.Camera && opt.HeadTracking) && gr.Enabled && aliveSource != null &&
                    gr.Master > 0.0 && gr.Brightness > 0.0 && OverlayMode == 0;
      int flags = active ? 1 | (gr.Name == "bar" ? 8 : 0) : 0;
      TraceWord(buffer, ref w, ref check, flags);
      TraceWord(buffer, ref w, ref check, active ? agent.Mode + 1 : 0);
      TraceWord(buffer, ref w, ref check, active ? agent.Candidate + 1 : 0);
      TraceWord(buffer, ref w, ref check, active ? TraceUnit(agent.Position) : 0);
      TraceWord(buffer, ref w, ref check, active ? TraceUnit(agent.Goal) : 0);
      TraceWord(buffer, ref w, ref check, active ? TraceUnit(0.5 + agent.Velocity * 0.5) * 2 : 1000);
      TraceWord(buffer, ref w, ref check, active ? TraceUnit(agent.Split) : 0);
      TraceWord(buffer, ref w, ref check, active ? TraceUnit(agent.Pace) : 0);
      for (int i = 0; i < 10; i++) TraceWord(buffer, ref w, ref check, active ? TraceUnit(agent.Feature(i)) : 0);
      for (int i = 0; i < 12; i++) TraceWord(buffer, ref w, ref check, active ? TraceUnit(0.5 + agent.Hidden(i)*0.5) * 2 : 1000);
      for (int i = 0; i < 4; i++) TraceWord(buffer, ref w, ref check, active ? TraceUnit(agent.Score(i)) : 0);
      for (int i = 0; i < 3; i++) TraceWord(buffer, ref w, ref check, active ? TraceUnit(agent.Action(i)) : 0);
      TraceWord(buffer, ref w, ref check, active ? TraceUnit(agent.Energy) : 0);
      TraceWord(buffer, ref w, ref check, active ? TraceUnit(agent.Interest) : 0);
      TraceWord(buffer, ref w, ref check, active ? TraceUnit(agent.Habituation) : 0);
      TraceWord(buffer, ref w, ref check, active ? TraceUnit(agent.Novelty) : 0);
      TraceWord(buffer, ref w, ref check, active ? TraceUnit(agent.SleepDepth) : 0);
      TraceWord(buffer, ref w, ref check, active ? TraceUnit(agent.Night) : 0);
      TraceWord(buffer, ref w, ref check, active ? agent.SleepStage : 0);
      TraceWord(buffer, ref w, ref check, active ? agent.Reason : 0);
      TraceWord(buffer, ref w, ref check, active ? agent.LastEvent : 0);
      TraceWord(buffer, ref w, ref check, active ? TraceSeconds(agent.CommitLeft) : 0);
      TraceWord(buffer, ref w, ref check, active ? TraceSeconds(agent.TargetAge) : 0);
      TraceWord(buffer, ref w, ref check, active ? TraceSeconds(agent.SleepLeft) : 0);
      TraceWord(buffer, ref w, ref check, active ? TraceSeconds(agent.EventAge) : 0);
      TraceWord(buffer, ref w, ref check, active ? agent.Target : 0);
      TraceWord(buffer, ref w, ref check, active ? agent.BehaviourCandidate + 1 : 0);
      for (int i = 0; i < 4; i++) TraceWord(buffer, ref w, ref check, active ? TraceUnit(agent.Drive(i)) : 0);
    }
    int headState = headAllowed || AliveHeadState == 6 ? AliveHeadState : 0;
    bool tracked = headAllowed && headState == 3;
    TraceWord(buffer, ref w, ref check, opt.HeadTracking ? 1 : 0);
    TraceWord(buffer, ref w, ref check, opt.CameraMirror ? 1 : 0);
    TraceWord(buffer, ref w, ref check, headState);
    TraceWord(buffer, ref w, ref check, tracked ? TraceUnit(AliveHeadX) : 0);
    TraceWord(buffer, ref w, ref check, tracked ? TraceUnit(AliveHeadY) : 0);
    TraceWord(buffer, ref w, ref check, tracked ? TraceUnit(AliveHeadW) : 0);
    TraceWord(buffer, ref w, ref check, tracked ? TraceUnit(AliveHeadH) : 0);
    TraceWord(buffer, ref w, ref check, headAllowed ? AliveHeadCount : 0);
    TraceWord(buffer, ref w, ref check, headAllowed ? AliveHeadAge : 1000);
    TraceWord(buffer, ref w, ref check, shared ? aliveSourceIndex + 1 : 0);
    TraceWord(buffer, ref w, ref check, shared ? TraceUnit(hearing.Level) : 0);
    TraceWord(buffer, ref w, ref check, shared ? TraceUnit(hearing.Rhythm) : 0);
    TraceWord(buffer, ref w, ref check, shared ? TraceUnit(hearing.Startle) : 0);
    TraceWord(buffer, ref w, ref check, shared ? sharedAlive.ListeningStyle : 0);
    TraceWord(buffer, ref w, ref check, shared ? TraceUnit(sharedAlive.Boredom) : 0);
    TraceWord(buffer, ref w, ref check, shared ? TraceUnit(sharedAlive.Engagement) : 0);
    TraceHex(buffer, ref w, check);buffer[w++] = 10;
  }

  void WriteFaceTrace(byte[] buffer, ref int w) {
    int selected = FaceTrackingMask();
    if (selected == 0) return;
    bool permitted = aliveSource == null && Inputs.Camera && Inputs.HeadTracking && !HeadPaused && OverlayMode == 0;
    bool ready = permitted && faceFollow.Ready;
    buffer[w++] = 10; buffer[w++] = (byte)'F'; buffer[w++] = (byte)'1'; buffer[w++] = (byte)':';
    int check = 0;
    TraceWord(buffer, ref w, ref check, permitted ? selected : 0);
    TraceWord(buffer, ref w, ref check, ready ? 1 : 0);
    TraceWord(buffer, ref w, ref check, ready && faceTracked ? 1 : 0);
    TraceWord(buffer, ref w, ref check, ready ? TraceUnit(faceFollow.Position) : 0);
    TraceWord(buffer, ref w, ref check, ready ? TraceUnit(faceFollow.Goal) : 0);
    TraceHex(buffer, ref w, check);buffer[w++] = 10;
  }

  void PublishFrame() {
    if (FramePath == null) return;
    if (Now < nextFrameAt) return;
    nextFrameAt = Now + (1.0 / (double)(FrameHz > 0 ? FrameHz : 20));

    // The layout only changes when the user toggles something structural,
    // but working out whether it changed meant rebuilding the whole string
    // - sorting each group and allocating as it went - twenty times a
    // second. That churn is pure garbage for the collector to clear up,
    // and a collection that lands mid-frame is another source of the same
    // stutter. Once a second is far more often than the layout can
    // actually change.
    if (Now >= nextLayoutAt) {
      nextLayoutAt = Now + 1.0;
      PublishLayout();
    }

    int n = LampCount;
    // "<count>;" then 6 hex chars per lamp, in device lamp order.
    int need = 12 + n * 6 + 553 + 29;
    if (frameBuf == null || frameBuf.Length < need) frameBuf = new byte[need];
    int w = 0;
    string head = n.ToString() + ";";
    for (int i = 0; i < head.Length; i++) frameBuf[w++] = (byte)head[i];
    // Palette/effect/brightness are visible; hardware white balance is not.
    // Never divide by gains: a zero-gain channel has no recoverable wire RGB.
    WritePreviewColours(frameBuf, ref w);
    WriteAliveTrace(frameBuf, ref w);
    WriteFaceTrace(frameBuf, ref w);
    // Hand the bytes to the writer thread. This is a buffer copy and
    // nothing else - no file handle is opened on the render thread - so it
    // cannot be delayed by the disk or by a scanner. If the previous frame
    // has not been written yet it is simply replaced: the panel wants the
    // newest frame, not every frame.
    lock (pubLock) {
      if (pubBuf == null || pubBuf.Length < w) pubBuf = new byte[w];
      Buffer.BlockCopy(frameBuf, 0, pubBuf, 0, w);
      pubLen = w;
      pubReady = true;
    }
  }

  void Push() { Push(false); }

  // Stagger the dither so lamps do not all step on the same frame.
  //
  // The carried error started at zero for every lamp. Error feedback is
  // deterministic, so any two lamps showing the same colour then rounded
  // the same way on the same frame and stepped together for as long as
  // they matched. The four keyboard lamps almost always carry the same
  // colour, so all four flipped at once - a whole-keyboard pulse rather
  // than a per-lamp one, which is exactly the candle shimmer the dither
  // was supposed to avoid. The light bar escaped it only by accident,
  // because its twelve lamps hold different colours and so drift apart.
  //
  // Giving each lamp and channel a different starting fraction breaks the
  // symmetry permanently: they still each average out to the right colour,
  // but they take their steps on different frames, so across the group the
  // steps cancel instead of adding up. The golden ratio is used because
  // successive multiples of it spread out evenly and never fall into a
  // short repeating pattern.
  // One lamp's seed: a deterministic, evenly-spread starting fraction. Kept
  // separate from SeedDither so a lamp that blacks out can be reset to its own
  // phase rather than to zero (see SetZoneG).
  void SeedLamp(int i) {
    const double G = 0.6180339887498949;
    er[i] = ((i * G) % 1.0) - 0.5;
    eg[i] = (((i * G) + 0.3333) % 1.0) - 0.5;
    eb[i] = (((i * G) + 0.6667) % 1.0) - 0.5;
  }

  void SeedDither() {
    for (int i = 0; i < LampCount; i++) SeedLamp(i);
  }

  // Optional error feedback represents fractional device codes over time.
  // Its one-code toggles can themselves be visible at host refresh rates;
  // it is a trade-off, not a guaranteed cure for a slow fade. UseDither and
  // the moving/non-black checks below decide whether the owner permits it.
  static int Dither(double v, double scale, ref double err, bool on) {
    double x = v * scale / 255.0;
    if (!on) {
      // Straight rounding. Clearing the carry matters: a stale error would
      // bias the very next frame after dither is switched back off.
      err = 0.0;
      int p = (int)(x + 0.5);
      return p < 0 ? 0 : (p > 255 ? 255 : p);
    }
    x += err;
    int q = (int)(x + 0.5);
    if (q < 0) q = 0; else if (q > 255) q = 255;
    err = x - q;
    if (err > 1.0) err = 1.0; else if (err < -1.0) err = -1.0;
    return q;
  }

  // Busy-wait a short, precise gap. Sleep on its own is too coarse to be
  // worth calling at these lengths even with the 1 ms timer period active,
  // and the render thread already spins for its frame deadline, so this costs
  // nothing it was not going to cost anyway.
  void Pace(int us) {
    if (us <= 0) return;
    long f = Stopwatch.Frequency;
    long target = Stopwatch.GetTimestamp() + (us * f) / 1000000L;
    if (us >= 3000) Thread.Sleep((us - 2000) / 1000);
    while (Stopwatch.GetTimestamp() < target) Thread.SpinWait(40);
  }

  void Push(bool force) {
    lock (hidLock) {
      PushFrame(force);
    }
  }

  // Called only while hidLock is held, including the unchanged-frame return.
  void PushFrame(bool force) {
    int last = nbatch - 1;
    bool changed = force;
    bool dith = UseDither;
    // A fixed 0.05-byte delta per FRAME silently changed the moving/held
    // policy with refresh rate: the same 6-byte/s fade dithered at 60 Hz,
    // but rounded at 144/240 Hz. Jitter could alternate both policies and
    // repeatedly clear their carry. Preserve the old 60 Hz sensitivity in
    // source bytes/SECOND, using actual sample time, never requested FPS.
    double elapsed = Now - targetsAt;
    double motionStep = targetsAt >= 0.0 && elapsed > 0.0 && elapsed <= 1.5
                      ? 3.0 * elapsed : 0.05;
    targetsAt = Now; // includes unchanged samples; not a HID-write timestamp

    // Staging buffers for what this frame WANTS to send. pr/pg/pb must keep
    // describing what the device actually has until the writes come back
    // clean - see the promotion step at the bottom.
    if (nr == null) {
      nr = new int[LampCount]; ng = new int[LampCount]; nb2 = new int[LampCount];
      frPrev = new double[LampCount]; fgPrev = new double[LampCount]; fbPrev = new double[LampCount];
    }

    for (int bi = 0; bi < nbatch; bi++) {
      byte[] b = bufs[bi];
      int first = bi * Slots;
      int n = Math.Min(Slots, LampCount - first);
      for (int s = 0; s < n; s++) {
        int i = first + s;
        int st = Interleaved ? s*4 : s;
        double peak = Math.Max(fr[i], Math.Max(fg[i], fb[i]));
        // Respect the saved dither policy at every brightness. The old
        // low-level override re-enabled error feedback with Steady Colours
        // on, so even a rising fade could emit reverse one-code steps.
        // When allowed, dither only moving targets; a held colour must round
        // straight rather than shimmer forever between adjacent codes.
        double df0 = fr[i] - frPrev[i], df1 = fg[i] - fgPrev[i], df2 = fb[i] - fbPrev[i];
        frPrev[i] = fr[i]; fgPrev[i] = fg[i]; fbPrev[i] = fb[i];
        bool moving = df0 > motionStep || df0 < -motionStep || df1 > motionStep || df1 < -motionStep || df2 > motionStep || df2 < -motionStep;
        bool lampDith = dith && moving && peak > 0.0005;
        // Keep neutral colours neutral during low-level temporal dithering.
        // Independent RGB error phases can make a requested white/grey emit
        // one channel a code higher than the others. When the device-space
        // targets match, share one error accumulator and one quantised code.
        double codeR = fr[i] * MaxR / 255.0;
        double codeG = fg[i] * MaxG / 255.0;
        double codeB = fb[i] * MaxB / 255.0;
        int qr, qg, qb;
        if (Math.Abs(codeR - codeG) < 0.05 && Math.Abs(codeG - codeB) < 0.05) {
          double sharedErr = (er[i] + eg[i] + eb[i]) / 3.0;
          double neutralCode = (codeR + codeG + codeB) / 3.0;
          int q = Dither(neutralCode, 255.0, ref sharedErr, lampDith);
          er[i] = sharedErr; eg[i] = sharedErr; eb[i] = sharedErr;
          qr = q; qg = q; qb = q;
        } else {
          qr = Dither(fr[i], MaxR, ref er[i], lampDith);
          qg = Dither(fg[i], MaxG, ref eg[i], lampDith);
          qb = Dither(fb[i], MaxB, ref eb[i], lampDith);
        }
        if (qr != pr[i] || qg != pg[i] || qb != pb[i]) changed = true;
        nr[i] = qr; ng[i] = qg; nb2[i] = qb;
        b[OffR + st] = (byte)qr;
        b[OffG + st] = (byte)qg;
        b[OffB + st] = (byte)qb;
      }
      b[OffFlags] = (bi == last) ? (byte)1 : (byte)0;
    }

    // A skipped frame costs no HID time. Do not let a previous slow write
    // qualify a later scheduler-only miss as device overload.
    WriteUs = 0;
    // Nothing moved, not even by one dithered step: skip the transfer.
    if (!changed) {
      // Intended colours may change behind zero gains or a quantisation step.
      CommitPreview(); return;
    }

    long t0 = Stopwatch.GetTimestamp();
    bool allOk = true;
    for (int bi = 0; bi < nbatch; bi++) {
      byte[] b = bufs[bi];
      if (!HidD_SetFeature(h, b, b.Length)) allOk = false;
      // Separate this report from the next one of the SAME frame so they
      // cannot share a USB frame. Never after the last batch: that would tax
      // every frame for a gap nothing is waiting on.
      if (bi + 1 < nbatch && ReportPaceUs > 0) Pace(ReportPaceUs);
    }
    int us = (int)((Stopwatch.GetTimestamp() - t0) * 1000000L / Stopwatch.Frequency);
    WriteUs = us;
    if (us > WriteUsMax) WriteUsMax = us;

    // Only now is it true that the device holds these colours. Recording
    // them earlier was the flicker: a failed write left the keyboard on a
    // stale frame while pr/pg/pb claimed otherwise, so the next frame sent
    // only the small delta from a frame that never landed and the lamps
    // sat frozen until a later write happened to catch up. It bites the
    // keyboard hardest because lamps 0-3 are the buffered batch - the
    // device withholds them until the batch carrying the apply flag
    // arrives, so losing that second write strands exactly those lamps.
    if (allOk) {
      for (int i = 0; i < LampCount; i++) { pr[i] = nr[i]; pg[i] = ng[i]; pb[i] = nb2[i]; }
      CommitPreview();
    }

    // One failed write is noise (a busy endpoint). A run of them means the
    // handle is dead - almost always a resume from sleep.
    if (allOk) { failRun = 0; }
    else {
      WriteFails++;
      failRun++;
      if (failRun >= 8) { DeviceLost = true; failRun = 0; }
    }
  }

  // Re-assert the EC's 0..3 hardware brightness gate on the same vendor
  // feature channel G-Helper drives. The software master paints frames;
  // this packet stops G-Helper's idle timer / Fn keys from stepping the
  // hardware cap back down under it. WMI Set-KbdBacklight is the second,
  // independent pin - belt and braces on purpose.
  public bool PinGate(int level) {
    lock (hidLock) {
      try {
        if (h == IntPtr.Zero || h == (IntPtr)(-1)) return false;
        int len = ReportLen < 5 ? 5 : ReportLen;
        byte[] pkt = new byte[len];
        pkt[0] = 0x5a; pkt[1] = 0xBA; pkt[2] = 0xC5; pkt[3] = 0xC4;
        pkt[4] = (byte)(level & 0x03);
        return HidD_SetFeature(h, pkt, len);
      } catch { return false; }
    }
  }

  // Re-send the "host is in charge" control report. This is the only thing
  // that recovers the lighting after the EC quietly takes the keyboard back
  // - lid close, Modern Standby, display off - WITHOUT the USB device ever
  // disappearing. No write fails in that case, so nothing else notices.
  //
  // History worth keeping, because I got this wrong: this ran every 3
  // seconds, I removed it while chasing a flicker, the flicker turned out
  // to be brightness quantisation, and the lighting then stopped coming
  // back after the lid was opened. The cost argument was wrong too - the
  // measurements put one extra control transfer at well under a millisecond
  // on a 16.7ms budget, once every 180 frames.
  //
  // So the heartbeat is back, with the part that actually could be seen
  // removed: it no longer invalidates the colour cache. Re-asserting
  // ownership does not change what the lamps are showing, so forcing a
  // full 16-lamp repaint every 3 seconds was pure cost. A real wake still
  // passes force=true and does invalidate, because there the cache genuinely
  // is stale.
  public void ReAssert() { ReAssert(true); }
  public void ReAssert(bool force) {
    lock (hidLock) {
      if (h == IntPtr.Zero || h == (IntPtr)(-1)) return;
      if (CtrlOff != null) HidD_SetFeature(h, CtrlOff, CtrlOff.Length);
      if (!force) return;
      // Only after a real wake: whatever the device was showing is gone, so
      // the next Push has to resend every zone even if the computed colours
      // are identical.
      if (pr != null) {
        for (int i = 0; i < LampCount; i++) { pr[i] = -1; pg[i] = -1; pb[i] = -1; }
      }
    }
  }

  // Rebuild the connection after the device has gone away and come back.
  // Safe to call from the render thread.
  public bool Reopen() {
    lock (hidLock) {
      try {
        if (h != IntPtr.Zero && h != (IntPtr)(-1)) CloseHandle(h);
      } catch { }
      h = IntPtr.Zero;

      if (!OpenHandle()) {
        LastError = "reopen failed: " + Marshal.GetLastWin32Error()
                  + " (another program may be holding the keyboard)";
        return false;
      }

      // The firmware reverts to autonomous mode across a power cycle, so it
      // must be told again to hand control over.
      if (CtrlOff != null) HidD_SetFeature(h, CtrlOff, CtrlOff.Length);

      // Force a full repaint: the cached previous values no longer reflect
      // anything the hardware is showing.
      if (pr != null) {
        for (int i = 0; i < LampCount; i++) { pr[i] = -1; pg[i] = -1; pb[i] = -1; }
      }
      if (er != null) {
        SeedDither();
      }
      failRun = 0;
      DeviceLost = false;
      Reopens++;
      return true;
    }
  }

  // Trade a working shared handle for the exclusive one.
  //
  // OpenHandle decides this once, at Open(), and until now nothing revisited
  // it - so a rival that happened to hold the device during the single instant
  // we started left two writers on the same LEDs for the whole session. That
  // is not a hypothetical: the owner's log ran fourteen minutes at
  // "lock SHARED, fallbacks 1, reopens 0", with writes costing 3-6 ms instead
  // of the measured 2.2 ms uncontended, one write taking 34 ms, and about 5%
  // of frames late against the ~1% ordinary scheduler jitter accounts for.
  //
  // Whoever holds the device exclusively wins, and a rival that only opens it
  // to send a packet leaves gaps between its writes. This is how we take one.
  //
  // Our own handle has to go first, because dwShareMode 0 refuses to open
  // while ANY handle to the device exists - including ours. That leaves a
  // brief window holding nothing, so OpenHandle's shared fallback and the
  // second attempt below both exist to guarantee we never return without a
  // handle unless the device has genuinely gone away. Only the render thread
  // calls this, between frames, like Reopen().
  bool TryExclusiveUpgrade() {
    lock (hidLock) {
      if (h == IntPtr.Zero || h == (IntPtr)(-1)) return false;

      try { CloseHandle(h); } catch { }
      h = IntPtr.Zero;

      bool got = OpenHandle();
      if (!got) {
        // Something took it in the gap. One more try after a beat, then hand it
        // to the loop's DeviceLost path rather than spinning here.
        Thread.Sleep(60);
        got = OpenHandle();
        if (!got) {
          LastError = "lock upgrade lost the device: " + Marshal.GetLastWin32Error();
          DeviceLost = true;
          return false;
        }
      }
      // Open again, but still shared: the rival holds it more permanently than a
      // per-packet open. Report the loss of exclusivity, not of the device, and
      // let the caller schedule another attempt.
      if (!ExclusiveLock) return false;

      // Same post-open sequence as Reopen(): the firmware reverts to autonomous
      // mode when the handle goes away, and the cached previous colours no
      // longer describe what the hardware is showing.
      if (CtrlOff != null) HidD_SetFeature(h, CtrlOff, CtrlOff.Length);
      if (pr != null) {
        for (int i = 0; i < LampCount; i++) { pr[i] = -1; pg[i] = -1; pb[i] = -1; }
      }
      if (er != null) SeedDither();
      lockTryGap = 3.0;
      return true;
    }
  }

  static void Hsv(double hDeg, double s, double v, out double r, out double g, out double b) {
    hDeg = hDeg % 360.0; if (hDeg < 0) hDeg += 360.0;
    double c = v * s;
    double x = c * (1.0 - Math.Abs(((hDeg / 60.0) % 2.0) - 1.0));
    double m = v - c;
    double rr, gg, bb;
    int seg = (int)Math.Floor(hDeg / 60.0);
    if      (seg == 0) { rr=c; gg=x; bb=0; }
    else if (seg == 1) { rr=x; gg=c; bb=0; }
    else if (seg == 2) { rr=0; gg=c; bb=x; }
    else if (seg == 3) { rr=0; gg=x; bb=c; }
    else if (seg == 4) { rr=x; gg=0; bb=c; }
    else               { rr=c; gg=0; bb=x; }
    r = 255*(rr+m); g = 255*(gg+m); b = 255*(bb+m);
  }

  // ---- colour science -------------------------------------------------
  //
  // An LED's brightness is proportional to the byte we send (linear light),
  // but sRGB colour values are gamma-encoded. Blending or dimming the raw
  // bytes therefore produces mid-tones that are far too bright, which reads
  // as washed-out, muddy colour. Everything below works in LINEAR light and
  // converts back to gamma only at the very end.

  static double[] _toLin;    // gamma byte -> linear 0..1
  static double[] _toSrgb;   // linear (4096 steps) -> gamma byte

  static void BuildTables() {
    if (_toLin != null) return;
    _toLin = new double[256];
    for (int i = 0; i < 256; i++) {
      double c = i / 255.0;
      _toLin[i] = (c <= 0.04045) ? (c / 12.92) : Math.Pow((c + 0.055) / 1.055, 2.4);
    }
    _toSrgb = new double[4097];
    for (int i = 0; i <= 4096; i++) {
      double c = i / 4096.0;
      double s = (c <= 0.0031308) ? (12.92 * c) : (1.055 * Math.Pow(c, 1.0 / 2.4) - 0.055);
      _toSrgb[i] = s * 255.0;
    }
  }

  static double ToLin(double v) {
    if (v <= 0) return 0;
    if (v >= 255) return 1;
    int i = (int)v;
    double f = v - i;
    if (i >= 255) return 1;
    return _toLin[i] + (_toLin[i + 1] - _toLin[i]) * f;
  }

  static double ToSrgb(double lv) {
    if (lv <= 0) return 0;
    if (lv >= 1) return 255;
    double x = lv * 4096.0;
    int i = (int)x;
    double f = x - i;
    if (i >= 4096) return 255;
    return _toSrgb[i] + (_toSrgb[i + 1] - _toSrgb[i]) * f;
  }

  // Set to true to even out the palette so no single colour dominates.
  public bool Equalise = true;

  // Live control. The panel writes a small file; the engine picks it up
  // without restarting, so changes apply instantly.
  // ---- live control ------------------------------------------------
  // Written from the PowerShell thread, read on the render thread. Only
  // types C# allows to be volatile are used, so doubles travel as ints.
  public volatile int    LiveBrightness = -1;   // 0..1000, -1 = untouched
  public volatile int    LiveSpeedMilli = -1;   // Speed * 1000
  public volatile string LiveEffect     = null;
  public volatile int[]  LivePalR       = null;
  public volatile int[]  LivePalG       = null;
  public volatile int[]  LivePalB       = null;
  public volatile int    LiveFlags      = -1;   // 1 mirror 2 reverse 4 equalise 8 loop
  public volatile bool   LiveDirty      = false;

  // Both layouts are worked out up front so the loop/across switch can be
  // flipped live without tearing the engine down.
  public double[] SlotPosAcross;
  public double[] SlotPosLoop;

  // Per-stop gain applied in linear light, computed once at startup.
  double[] palGain;
  double[] plR, plG, plB;    // palette in linear light

  void PrepPalette() {
    BuildTables();
    int pc = PalR.Length;
    plR = new double[pc]; plG = new double[pc]; plB = new double[pc];
    palGain = new double[pc];

    for (int i = 0; i < pc; i++) {
      plR[i] = ToLin(PalR[i]);
      plG[i] = ToLin(PalG[i]);
      plB[i] = ToLin(PalB[i]);
      palGain[i] = 1.0;
    }
    if (!Equalise || pc == 0) return;
    BalancePalette(plR, plG, plB);
  }

  // Cyclic palette sample. f is 0..1 around the whole loop.
  // Interpolates in OKLab so purple-to-orange midpoints do not take the
  // saturated magenta detour of a short OKLCh hue arc.
  void Pal(double f, out double r, out double g, out double b) {
    int pc = plR.Length;
    f = f % 1.0; if (f < 0) f += 1.0;
    double x = f * pc;
    int a = (int)Math.Floor(x);
    double u = x - a;
    int n2 = (a + 1) % pc;
    a = a % pc;

    // Smoothstep the crossfade: less time in the ambiguous middle, so each
    // stop reads as its own colour for longer.
    double w = u * u * (3.0 - 2.0 * u);

    double ga = palGain[a], gb = palGain[n2];
    double La, Aa, Ba, Lb, Ab, Bb, lr, lg, lb;
    ToOklab(plR[a] * ga, plG[a] * ga, plB[a] * ga, out La, out Aa, out Ba);
    ToOklab(plR[n2] * gb, plG[n2] * gb, plB[n2] * gb, out Lb, out Ab, out Bb);
    MixOklab(La, Aa, Ba, Lb, Ab, Bb, w, out lr, out lg, out lb);
    r = ToSrgb(lr); g = ToSrgb(lg); b = ToSrgb(lb);
  }

  // Apply a 0..1 fade weight to a colour in LINEAR light, so tails and
  // pulses ramp the way the eye expects instead of staying bright then
  // falling off a cliff.
  static void Fade(double r, double g, double b, double w,
                   out double orr, out double og, out double ob) {
    if (w <= 0) { orr = 0; og = 0; ob = 0; return; }
    if (w >= 1) { orr = r; og = g; ob = b; return; }
    orr = ToSrgb(ToLin(r) * w);
    og  = ToSrgb(ToLin(g) * w);
    ob  = ToSrgb(ToLin(b) * w);
  }

  void TickInputs(double dt) {
    AliveOptions options = Inputs;
    bool alive = false, lit = false;
    for (int z = 0; z < Groups.Length; z++) {
      Zone zone = Groups[z];
      if (!zone.Enabled) continue;
      if (zone.Effect == "alive") alive = true;
      if (zone.Master > 0.0 && zone.Brightness > 0.0) lit = true;
    }
    alive = alive && lit;
    if (!lit || (!alive && !options.AutoBrightness)) {
      RoomFactor = 1.0; AliveMood = 0;
      AliveActivity = AliveSound = AliveMovement = 0.0;
      aliveEnergy = 0.15; motionA = motionB = motionC = motionD = 0.0;
      brainLoad = brainBattery = brainA = brainB = brainC = brainD = 0.0;
      hearing.Reset(); rawAliveSound = rawAliveBeat = 0.0; aliveSoundFresh = false;
      return; // unchanged effects do not run physical sensor analysis
    }
    // Snapshot nullable references once: the supervisor may detach them
    // concurrently while a frame is being rendered.
    RoomCamera camera = Camera;
    AudioCap playback = Audio, microphone = Microphone;
    RoomSample sample = camera != null ? camera.Latest : null;
    bool fresh = options.Camera && sample != null && AliveMath.Fresh(RoomCamera.Clock() - sample.Stamp);
    double a = fresh ? AliveMath.Movement(sample.A) : 0.0, b = fresh ? AliveMath.Movement(sample.B) : 0.0;
    double c = fresh ? AliveMath.Movement(sample.C) : 0.0, d = fresh ? AliveMath.Movement(sample.D) : 0.0;
    motionA = AliveMath.React(motionA, a, dt);
    motionB = AliveMath.React(motionB, b, dt);
    motionC = AliveMath.React(motionC, c, dt);
    motionD = AliveMath.React(motionD, d, dt);
    double sound = 0.0;
    bool soundFresh = false;
    if (options.Playback && playback != null && playback.Ok && playback.SignalFresh) { sound = AliveMath.Unit(playback.Level); soundFresh = true; }
    if (options.Microphone && microphone != null && microphone.Ok && microphone.SignalFresh) { sound = Math.Max(sound, AliveMath.Unit(microphone.Level)); soundFresh = true; }
    double cpu = Sys != null ? Sys.ComputerLoad : 0.0;
    double idle = Sys != null ? Sys.IdleSeconds : 60.0;
    bool low = Sys != null && !Sys.OnAc && Sys.Battery >= 0 && Sys.Battery < 20;
    double beat = 0.0;
    if (options.Playback && playback != null && playback.Ok && playback.SignalFresh) beat = AliveMath.Unit(playback.Beat);
    if (options.Microphone && microphone != null && microphone.Ok && microphone.SignalFresh) beat = Math.Max(beat, AliveMath.Unit(microphone.Beat));
    // Snapshot raw permitted summaries. Hearing and decisions advance together
    // below, on one bounded 120Hz clock, not each render's end-of-frame value.
    int audioMask = (options.Playback ? 2 : 0) | (options.Microphone ? 4 : 0);
    if (audioMask != hearingMask) { hearing.Reset(); hearingMask = audioMask; }
    rawAliveSound = sound; rawAliveBeat = beat; aliveSoundFresh = alive && soundFresh;
    if (!aliveSoundFresh) hearing.Reset();
    sound = hearing.Level;
    double movement = Math.Max(Math.Max(a,b), Math.Max(c,d));
    double energy = AliveMath.Energy(options.Computer, cpu, idle, sound, movement, low);
    if (!alive) aliveEnergy = AliveMath.React(aliveEnergy, energy, dt);
    AliveActivity = alive && options.Computer ? AliveMath.Activity(cpu, idle) : 0.0;
    AliveSound = alive ? sound : 0.0; AliveMovement = alive ? movement : 0.0;
    brainLoad = alive && options.Computer ? AliveMath.Unit(cpu) : 0.0;
    brainIdle = idle;
    brainBattery = alive && options.Computer && low ? 1.0 : 0.0;
    brainA = alive ? a : 0.0; brainB = alive ? b : 0.0;
    brainC = alive ? c : 0.0; brainD = alive ? d : 0.0;
    AliveMood = !alive ? 0 : sound > 0.25 ? 3 : !options.Computer ? 0 : cpu > 0.65 ? 2 : idle < 3.0 ? 1 : 0;
    roomLight = AliveMath.Follow(roomLight, fresh ? sample.Light : 0.0, dt, 3.0);
    double target = fresh && options.AutoBrightness ?
      AliveMath.Room(sample.Light, options.Dark, options.Bright, options.Floor, options.Ceiling) : 1.0;
    // Hysteresis belongs to the sensor target, NOT the per-frame fade, so a
    // higher update target refines the very same transition to its endpoint.
    if (!options.AutoBrightness || !options.Camera) { RoomFactor = 1.0; roomTarget = 1.0; }
    else {
      if (!fresh || Math.Abs(target - roomTarget) > 0.01) roomTarget = target;
      RoomFactor = AliveMath.Follow(RoomFactor, roomTarget, dt, 5.0);
    }
  }

  int FaceTrackingMask() {
    int mask = 0;
    for (int z = 0; z < Groups.Length && z < 2; z++) {
      Zone gr = Groups[z];
      if (gr.Enabled && gr.Master > 0.0 && gr.Brightness > 0.0 && gr.Effect == "facetrack") mask |= 1 << z;
    }
    return mask;
  }

  void AdvanceFaceTracking(double dt) {
    bool permitted = aliveSource == null && FaceTrackingMask() != 0 &&
                     Inputs.Camera && Inputs.HeadTracking && !HeadPaused;
    double facePosition=AliveMath.HeadPosition(AliveHeadX,AliveHeadW);
    faceTracked = permitted && AliveHeadState == 3 && facePosition >= 0.0;
    faceFollow.FollowFaceOnly(dt, permitted, !faceTracked ? -1.0 : Inputs.CameraMirror ? 1.0 - facePosition : facePosition);
  }

  Zone FaceTrackingView(Zone original, int z) {
    if (aliveViews.Length != Groups.Length) aliveViews = new Zone[Groups.Length];
    if (aliveViews[z] == null) aliveViews[z] = new Zone();
    Zone view = aliveViews[z];
    view.Name=original.Name;view.Idx=original.Idx;
    view.Pos = original.Name == "bar" ? original.PosLoop : original.PosAcross;
    if (view.Pos == null) view.Pos=original.Pos;
    view.Enabled=original.Enabled;view.Master = original.Master;view.Balance = original.Balance;view.Brightness = original.Brightness;
    view.Effect="facetrack";view.Speed=1.0;view.Reverse = false;view.Mirror = false;view.Loop = original.Name == "bar";
    // Unlike Alive, Face Tracking never takes over the peer's palette/effect.
    view.Equalise=original.Equalise;view.SoftBlend=original.SoftBlend;
    view.PalR=original.PalR;view.PalG=original.PalG;view.PalB=original.PalB;view.PalW=original.PalW;
    view.plR=original.plR;view.plG=original.plG;view.plB=original.plB;view.palGain=original.palGain;
    view.oldR=original.oldR;view.oldG=original.oldG;view.oldB=original.oldB;
    view.oldGain=original.oldGain;view.oldW=original.oldW;view.oldCount=original.oldCount;
    view.XfadeLeft=original.XfadeLeft;view.XfadeTotal=original.XfadeTotal;
    return view;
  }

  // One selected enabled Alive group links both enabled outputs. Settings
  // remain untouched. Keys win the shared palette when both select Alive.
  int FindAliveSource() {
    for (int z = 0; z < Groups.Length; z++) {
      Zone gr = Groups[z];
      if (gr.Enabled && gr.Effect == "alive") return z;
    }
    return -1;
  }

  void StepAlive(double dt) {
    hearing.Advance(dt, rawAliveSound, rawAliveBeat, aliveSoundFresh);
    AliveSound = hearing.Level;
    double energy = AliveMath.Energy(Inputs.Computer, brainLoad, brainIdle, AliveSound, AliveMovement, brainBattery > 0.0);
    aliveEnergy = AliveMath.React(aliveEnergy, energy, dt);
    AliveMood = AliveSound > 0.25 ? 3 : !Inputs.Computer ? 0 : brainLoad > 0.65 ? 2 : brainIdle < 3.0 ? 1 : 0;
    int permits = (Inputs.Computer ? 1 : 0) | (Inputs.Playback ? 2 : 0) | (Inputs.Microphone ? 4 : 0) | (Inputs.Camera ? 8 : 0);
    double night = Inputs.Computer && Inputs.Clock && Sys != null ? AliveMath.NightBias(Sys.LocalHour, Inputs.NightStart, Inputs.NightEnd) : 0.0;
    bool swap = Inputs.CameraMirror;
    double head = AliveMath.HeadPosition(AliveHeadX, AliveHeadW);
    sharedAlive.Advance(dt, 1.0, false, AliveActivity, brainLoad, AliveSound,
                        swap ? brainD : brainA, swap ? brainC : brainB,
                        swap ? brainB : brainC, swap ? brainA : brainD, brainBattery,
                        night, permits, false, Inputs.Camera && Inputs.HeadTracking,
                        head < 0.0 ? -1.0 : swap ? 1.0 - head : head,
                        hearing.Rhythm, hearing.Startle, hearing.Pulse);
  }

  void AdvanceAlive(double dt) {
    aliveSourceIndex = FindAliveSource();
    bool lit = false;
    for (int z = 0; z < Groups.Length; z++) {
      Zone gr = Groups[z];
      if (gr.Enabled && gr.Master > 0.0 && gr.Brightness > 0.0) lit = true;
    }
    aliveSource = aliveSourceIndex >= 0 && lit ? Groups[aliveSourceIndex] : null;
    if (aliveSource == null) {
      sharedAlive.Reset(); hearing.Reset(); aliveClock = aliveRemainder = 0.0;
      for (int z = 0; z < Groups.Length; z++) Groups[z].Creature.Reset();
      return;
    }
    if (aliveViews.Length != Groups.Length) aliveViews = new Zone[Groups.Length];
    if (aliveSource.plR == null) PrepPaletteG(aliveSource);
    // Apply revocation/invalid-source clearing even with no elapsed time.
    StepAlive(0.0);
    if (!Double.IsNaN(dt) && !Double.IsInfinity(dt) && dt > 0.0 && dt <= 1.5) {
      aliveClock += dt; aliveRemainder += dt;
      const double step = 1.0 / 120.0;
      while (aliveRemainder + 0.0000000001 >= step) {
        aliveRemainder -= step; StepAlive(step);
      }
      if (aliveRemainder < 0.0) aliveRemainder = 0.0;
    }
    for (int z = 0; z < Groups.Length; z++) {
      Zone gr = Groups[z];
      if (gr.Enabled && gr.Master > 0.0 && gr.Brightness > 0.0) {
        gr.Creature.CopyFrom(sharedAlive, gr.Name == "bar");
        if (gr.Creature.Ready) {
          if (z == 0) AliveKeysMode = gr.Creature.Mode;
          else if (z == 1) AliveBarMode = gr.Creature.Mode;
        }
      } else gr.Creature.Reset();
    }
  }

  Zone SharedAliveView(Zone original, int z) {
    if (aliveViews[z] == null) aliveViews[z] = new Zone();
    Zone view = aliveViews[z];
    view.Name=original.Name;view.Idx=original.Idx;
    view.Pos=original.Name == "bar" ? original.PosLoop : original.PosAcross;
    if (view.Pos == null) view.Pos=original.Pos;
    view.Enabled=original.Enabled;view.Master=original.Master;view.Balance=original.Balance;view.Brightness=original.Brightness;
    view.Effect="alive";view.Speed=1.0;view.Reverse=false;view.Mirror=false;view.Loop=original.Name == "bar";
    view.Creature=original.Creature;
    // Colour and phase belong to the same creature, not each saved effect.
    view.Equalise=aliveSource.Equalise;view.SoftBlend=aliveSource.SoftBlend;
    view.PalR=aliveSource.PalR;view.PalG=aliveSource.PalG;view.PalB=aliveSource.PalB;view.PalW=aliveSource.PalW;
    view.plR=aliveSource.plR;view.plG=aliveSource.plG;view.plB=aliveSource.plB;view.palGain=aliveSource.palGain;
    view.oldR=aliveSource.oldR;view.oldG=aliveSource.oldG;view.oldB=aliveSource.oldB;
    view.oldGain=aliveSource.oldGain;view.oldW=aliveSource.oldW;view.oldCount=aliveSource.oldCount;
    view.XfadeLeft=aliveSource.XfadeLeft;view.XfadeTotal=aliveSource.XfadeTotal;
    return view;
  }

  void Frame(double t) { Frame(t, 1.0 / Fps); }

  void Frame(double t, double dt) {
    ApplyLive();
    Now = t;
    TickInputs(dt);
    TickHeadInputs();
    AliveKeysMode = AliveBarMode = -1;

    // An overlay temporarily takes over every group, then hands control
    // straight back to whatever each group was doing.
    int ov = OverlayMode;
    if (ov != 0) {
      if (t < OverlayUntil) {
        for (int z = 0; z < Groups.Length; z++) {
          if (ov == 1) DrawBattery(Groups[z]);
          else         DrawCpu(Groups[z]);
        }
        return;
      }
      OverlayMode = 0;
    }

    for (int z = 0; z < Groups.Length; z++) {
      Zone gr = Groups[z];
      if (!gr.Enabled) { gr.Creature.Reset(); BlankGroup(gr); continue; }

      // Run down a palette changeover in real time, so it takes the same
      // length whatever the frame rate. Released once finished: the old
      // palette is only needed while it is still visible.
      if (gr.XfadeLeft > 0.0) {
        gr.XfadeLeft -= dt;
        if (gr.XfadeLeft <= 0.0) {
          gr.XfadeLeft = 0.0;
          gr.oldR = null; gr.oldG = null; gr.oldB = null;
          gr.oldGain = null; gr.oldW = null; gr.oldCount = 0;
        }
      }

    }
    AdvanceAlive(dt);
    AdvanceFaceTracking(dt);
    for (int z = 0; z < Groups.Length; z++) {
      Zone gr = Groups[z];
      if (!gr.Enabled) { BlankGroup(gr); continue; }
      // Non-Alive saved phases still advance independently; the linked
      // creature ignores their speed/reverse/mirror/loop and colour settings.
      gr.Phase += (FixedStep ? NominalDt : dt) * gr.Speed;
      if (aliveSource != null && gr.Master > 0.0 && gr.Brightness > 0.0)
        RenderGroup(SharedAliveView(gr, z), aliveClock, dt);
      else {
        gr.Creature.Reset();
        if (gr.Effect == "facetrack") RenderGroup(FaceTrackingView(gr, z), gr.Phase, dt);
        else RenderGroup(gr, gr.Phase, dt);
      }
    }
  }

  void BlankGroup(Zone gr) {
    for (int i = 0; i < gr.N; i++) SetZoneG(gr, i, 0, 0, 0);
  }

  // Distance from a to b along the group. On a ring the short way round
  // may cross the seam, so 0.95 and 0.02 are 0.07 apart, not 0.93. Without
  // this a travelling head disappears at the seam instead of carrying on.
  static double Gap(Zone gr, double a, double b) {
    double d = a - b;
    if (!gr.Loop) return d;
    while (d > 0.5) d -= 1.0;
    while (d < -0.5) d += 1.0;
    return d;
  }

  // Where slot i samples the effect from, 0..1 within the group.
  // Mirror folds this into a triangle so the pattern runs out from the
  // centre to both ends and is symmetric; without it this is just the
  // lamp's real physical position.
  static double PosOf(Zone gr, int i) {
    double u = gr.Pos[i];
    if (!gr.Mirror) return u;
    double f = 1.0 - Math.Abs(2.0 * u - 1.0);
    if (f < 0) f = 0; else if (f > 1) f = 1;
    return f;
  }

  static double AlivePosOf(Zone gr, int i, int front) {
    if (gr.Name == "bar") {
      double u = AliveMath.BarCoordinate(gr.Pos[i], front / 1000.0, gr.Loop);
      return gr.Mirror ? 1.0 - Math.Abs(2.0 * u - 1.0) : u;
    }
    return PosOf(gr, i);
  }

  // Two broad pools, not per-key tendrils. Signed group time keeps the
  // procedural muscle/direction; transient neural intent steers the envelope.
  // No per-lamp allocations. The second pool gathers and separates.
  static double AliveBody(Zone gr, double u, double t) {
    double drift = t * 0.105 + 0.035 * Math.Sin(t * 0.73) + 0.018 * Math.Sin(t * 1.31);
    double stretch = 0.5 + 0.5 * Math.Sin(t * 0.47 - 0.7);
    double separation = 0.04 + 0.44 * stretch;
    double a, b;
    if (gr.Loop) {
      a = drift - Math.Floor(drift);
      b = drift - separation; b -= Math.Floor(b);
    } else {
      // Reflect smoothly BEFORE the ends: a body never vanishes off a line.
      a = 0.5 + 0.46 * Math.Sin(drift * Math.PI * 2.0);
      b = 0.5 + 0.46 * Math.Sin((drift - separation) * Math.PI * 2.0);
    }
    double wa = 0.16 + 0.055 * (0.5 + 0.5 * Math.Sin(t * 0.61 + 1.7));
    double wb = 0.13 + 0.06 * (0.5 + 0.5 * Math.Sin(t * 0.83 - 0.4));
    double da = Gap(gr, u, a) / wa, db = Gap(gr, u, b) / wb;
    double first = Math.Exp(-0.5 * da * da);
    double second = (0.5 + 0.5 * stretch) * Math.Exp(-0.5 * db * db);
    // Smooth union: no hard max ridge or brightness spike when pools merge.
    double body = AliveMath.Unit(first + second - first * second);
    if (gr.Creature.Ready) {
      // Crossfade ENVELOPES, never ring coordinates: circular interpolation
      // jumps at the antipode when a roaming goal crosses the old oscillator.
      double sign = gr.Dir < 0.0 ? -1.0 : 1.0;
      double center = sign < 0.0 ? 1.0 - gr.Creature.Position : gr.Creature.Position;
      double sway = (gr.Creature.Mode == 3 ? 0.025 + gr.Creature.SoundPulse * 0.035 : 0.025) + gr.Creature.ComputerPressure * 0.025;
      double na = center + sign * sway * Math.Sin(t * 0.73) * (1.0 - gr.Creature.SleepDepth);
      double nb = center - sign * gr.Creature.Split * (0.12 + 0.60 * stretch);
      if (!gr.Loop) nb = Math.Max(0.02, Math.Min(0.98, nb));
      double nda = Gap(gr, u, na) / wa, ndb = Gap(gr, u, nb) / wb;
      double nf = Math.Exp(-0.5 * nda * nda);
      double ns = (0.5 + 0.5 * stretch) * Math.Exp(-0.5 * ndb * ndb);
      double intent = AliveMath.Unit(nf + ns - nf * ns);
      body += gr.Creature.Blend * (intent - body);
    }
    return AliveMath.Unit(body);
  }

  void RenderGroup(Zone gr, double t, double dt) {
    switch (gr.Effect) {
          case "facetrack": {
            // A steady localized palette, moved ONLY by a fresh opted-in face.
            // No time/speed conveyor, CPU, microphone, movement or Alive state.
            double center = gr.Name == "bar" ? 0.25 + faceFollow.Position * 0.5 : faceFollow.Position;
            for (int i = 0; i < gr.N; i++) {
              double u = AlivePosOf(gr, i, Inputs.BarFront);
              double distance = Gap(gr,u,center) / 0.16;
              double pool = faceFollow.Ready ? Math.Exp(-0.5 * distance * distance) : 0.0;
              double r, g, b, rr, gg, bb;
              GroupPal(gr, (u - center) * 0.65, out r, out g, out b);
              Fade(r, g, b, 0.03 + 0.97 * pool, out rr, out gg, out bb);
              SetZoneG(gr, i, rr, gg, bb);
            }
            break;
          }
          case "alive": {
            // Organic motion still runs with every input off. Keep its
            // redistribution MULTIPLICATIVE: the same-phase input contrast
            // survives even a one-colour palette. Never raise the manual gain.
            double travel = (t - gr.Creature.SleepOffset) * gr.Dir;
            double span = gr.Loop ? 1.0 : 0.65;
            for (int i = 0; i < gr.N; i++) {
              double u = AlivePosOf(gr, i, Inputs.BarFront);
              double body = AliveBody(gr, u, travel);
              double local = AliveMath.Spatial(u, motionA, motionB, motionC, motionD, Inputs.CameraMirror);
              double r, g, b;
              double colour = u * span - travel * 0.11 + body * 0.18;
              if (gr.Creature.Ready) {
                double center = gr.Dir < 0.0 ? 1.0 - gr.Creature.Position : gr.Creature.Position;
                // Colour belongs to the creature, not a conveyor under it.
                // Loop keeps an integer span; line colour follows its pose.
                colour = (u - center) * span;
              }
              // Rhythmic listening gently explores the saved shared palette.
              // A startle contracts the body; it never flashes or raises gain.
              if (gr.Creature.Mode == 3) colour += gr.Creature.SoundRhythm * 0.12 * Math.Sin(travel * 0.7);
              GroupPal(gr, gr.Creature.Ready ? colour : colour + aliveEnergy * 0.15 + roomLight * 0.08, out r, out g, out b);
              // A bounded warm tint retains the selected palette/black and never
              // raises its peak channel. Arousal is not a temperature reading.
              double tint = gr.Creature.ComputerPressure * 0.28;
              double peak = Math.Max(r, Math.Max(g, b));
              r += (peak - r) * tint;
              g += (peak * 0.18 - g) * tint;
              b += (peak * 0.08 - b) * tint;
              double wave = Math.Sin(travel * 0.65 + u * Math.PI * 2.0);
              double response = AliveMath.Glow(aliveEnergy, wave, local);
              // Small, continuous dim-only shimmer, not random full-bright flashes.
              response *= AliveMath.PressureShimmer(gr.Creature.ComputerPressure, t, u);
              double glow = response * (0.5 + 0.5 * body) * (1.0 - 0.55 * gr.Creature.SleepDepth);
              if (gr.Creature.Ready && gr.Creature.SleepBlend > 0.0) {
                double center = gr.Dir < 0.0 ? 1.0 - gr.Creature.Position : gr.Creature.Position;
                double distance = Gap(gr, u, center) / 0.16;
                double pool = Math.Exp(-0.5 * distance * distance);
                // Same sine-squared breathing curve, slowed to a five-second
                // cycle and localized at the held pose. No colour conveyor,
                // moving background, gain boost or effect/palette rewrite.
                double resting = AliveMath.Breathe(t * 0.25) * pool * (1.0 - 0.55 * gr.Creature.SleepDepth);
                glow += gr.Creature.SleepBlend * (resting - glow);
              }
              double rr, gg, bb;
              Fade(r, g, b, glow, out rr, out gg, out bb);
              SetZoneG(gr, i, rr, gg, bb);
            }
            break;
          }
          case "gradient": {
            // A band of colour that rolls through and wraps around, like
            // looking at one face of a rotating roll of tape: each colour
            // holds as a solid block, slides off one end and comes back on
            // the other.
            //
            // The strip used to show exactly one full palette loop, which
            // pinned the two ends to the same colour - nothing could move
            // past the edge, so it cycled in place and looked like a pulse.
            // Showing only PART of the loop at a time is what makes the
            // colours hold and travel.
            //
            // Span shrinks as colours are added so each one keeps a
            // readable block: 2 colours -> 0.5 of the loop on screen,
            // 3 -> 0.42, 4 -> 0.38.
            int pcg = gr.PalR.Length; if (pcg < 1) pcg = 1;
            double span = (pcg <= 1) ? 1.0 : 1.0 / (1.0 + 0.5 * (double)pcg);
            // A ring has no ends: the last lamp sits right next to the
            // first, so the pattern has to close on itself. That only
            // happens if a whole number of palette loops fits around it -
            // any fraction leaves a visible break at the seam and the
            // colours never appear to travel round. Use exactly one loop.
            if (gr.Loop) span = 1.0;
            double phase = t * 0.25 * gr.Dir;
            for (int i = 0; i < gr.N; i++) {
              double r, g, b;
              // Real physical position, so the band travels at an even
              // speed across unevenly-spaced lamps.
              GroupPal(gr, PosOf(gr, i) * span + phase, out r, out g, out b);
              SetZoneG(gr, i, r, g, b);
            }
            break;
          }
          case "rainbow": {
            for (int i = 0; i < gr.N; i++) {
              double r, g, b;
              Hsv(PosOf(gr, i) * 360.0 + t * 90.0 * gr.Dir, 1.0, 1.0, out r, out g, out b);
              SetZoneG(gr, i, r, g, b);
            }
            break;
          }
          case "wave": {
            // Deliberately NOT a second scrolling gradient. Gradient moves
            // colour; wave holds the colour still and moves BRIGHTNESS - a
            // crest of light travelling along a steady colour bed, like
            // wind over a field.
            //
            // The colour changes slowly over time rather than with
            // position, so at any instant the strip is essentially one
            // colour with a bright crest running through it. That is what
            // makes it read differently from gradient.
            double baseF = t * 0.07 * gr.Dir;
            for (int i = 0; i < gr.N; i++) {
              double r, g, b;
              GroupPal(gr, baseF, out r, out g, out b);
              // Two crests along the strip, travelling.
              double ph = (t * 0.7 * gr.Dir) - PosOf(gr, i) * 2.0;
              double w = (1.0 + Math.Sin(ph * Math.PI)) / 2.0;
              double lvl = 0.30 + 0.70 * (w * w);
              SetZoneG(gr, i, r * lvl, g * lvl, b * lvl);
            }
            break;
          }
          case "comet": {
            // Head travels 0..1 across the real width, wrapping.
            double head = (t * 0.45 * gr.Dir) % 1.0; if (head < 0) head += 1.0;
            // The head used to be locked to colour 1 and every other colour
            // was ignored. Walk the palette as the comet travels, so a
            // two-colour comet visibly changes colour lap to lap and the
            // trail shades through the palette behind the head.
            for (int i = 0; i < gr.N; i++) {
              // Distance behind the head, wrapping round the seam on a ring
              // so the tail follows the comet all the way round.
              double d = head - PosOf(gr, i);
              if (gr.Loop) { while (d < 0) d += 1.0; while (d >= 1.0) d -= 1.0; }
              else if (d < 0) d += 1.0;
              double w = Math.Exp(-d * 9.0);
              double pr2, pg2, pb2;
              GroupPal(gr, (t * 0.45 * gr.Dir) - d, out pr2, out pg2, out pb2);
              double cr, cg, cb;
              Fade(pr2, pg2, pb2, w, out cr, out cg, out cb);
              SetZoneG(gr, i, cr, cg, cb);
            }
            break;
          }
          case "scanner": {
            // A ring has no ends to bounce off, so sweep continuously
            // round it. Bouncing only makes sense on a straight run.
            double p;
            if (gr.Loop) {
              p = (t * 0.55 * gr.Dir) % 1.0; if (p < 0) p += 1.0;
            } else {
              p = (t * 0.55) % 2.0; if (p < 0) p += 2.0;
              if (p > 1.0) p = 2.0 - p;         // bounce 0..1..0
            }
            // Take the colour from the palette at the sweep's position, so
            // a multi-colour scanner changes colour as it crosses instead
            // of always being colour 1.
            double sr, sg, sb;
            GroupPal(gr, t * 0.275 * gr.Dir, out sr, out sg, out sb);
            for (int i = 0; i < gr.N; i++) {
              double w = 1.0 - (Math.Abs(Gap(gr, PosOf(gr, i), p)) / 0.18);
              if (w < 0) w = 0; w = w * w;
              double cr, cg, cb;
              Fade(sr, sg, sb, w, out cr, out cg, out cb);
              SetZoneG(gr, i, cr, cg, cb);
            }
            break;
          }
          case "breathe": {
            double w = AliveMath.Breathe(t);
            // Advance through the palette as it breathes, so every colour
            // you picked gets its turn rather than only the first.
            double br2, bg2, bb2;
            GroupPal(gr, t * 0.8 * gr.Dir / (double)Math.Max(1, gr.PalR.Length),
                     out br2, out bg2, out bb2);
            double cr, cg, cb;
            Fade(br2, bg2, bb2, w, out cr, out cg, out cb);
            for (int i = 0; i < gr.N; i++) SetZoneG(gr, i, cr, cg, cb);
            break;
          }
          case "pulse": {
            double w = Math.Exp(-(t % 1.0) * 4.5);
            double r, g, b;
            Hsv(Math.Floor(t) * 47.0, 1.0, 1.0, out r, out g, out b);
            double pr2, pg2, pb2;
            Fade(r, g, b, w, out pr2, out pg2, out pb2);
            for (int i = 0; i < gr.N; i++) SetZoneG(gr, i, pr2, pg2, pb2);
            break;
          }
          // ---------------- audio reactive ----------------
          case "spectrum": {
            // Each zone is one frequency band, low on the left.
            float[] bd = (Audio != null && Audio.Ok) ? Audio.Bands : null;
            for (int i = 0; i < gr.N; i++) {
              double u = PosOf(gr, i);
              double v = 0.0;
              if (bd != null) {
                int b = (int)(u * (AudioCap.BANDS - 1) + 0.5);
                if (b < 0) b = 0; if (b >= AudioCap.BANDS) b = AudioCap.BANDS - 1;
                v = bd[b];
              }
              double r, g, b2;
              GroupPal(gr, u, out r, out g, out b2);
              SetZoneG(gr, i, r * v, g * v, b2 * v);
            }
            break;
          }
          case "vumeter": {
            // Palette bar that fills from the left with overall loudness.
            double lv = (Audio != null && Audio.Ok) ? Audio.Level : 0.0;
            for (int i = 0; i < gr.N; i++) {
              double u = PosOf(gr, i);
              double on = (u <= lv) ? 1.0 : 0.0;
              if (on < 1.0) {
                double d = (u - lv) / 0.08;        // soft edge
                on = (d < 1.0) ? (1.0 - d) : 0.0;
                if (on < 0) on = 0;
              }
              double r, g, b;
              GroupPal(gr, u, out r, out g, out b);
              SetZoneG(gr, i, r * on, g * on, b * on);
            }
            break;
          }
          case "beat": {
            // Whole keyboard flashes on the beat, colour cycles per hit.
            double e = (Audio != null && Audio.Ok) ? Audio.Beat : 0.0;
            double bass = (Audio != null && Audio.Ok) ? Audio.Bass : 0.0;
            double w = e * 0.75 + bass * 0.45;
            if (w > 1.0) w = 1.0;
            w = 0.04 + 0.96 * w * w;
            double r0, g0, b0;
            GroupPal(gr, t * 0.08, out r0, out g0, out b0);
            for (int i = 0; i < gr.N; i++) SetZoneG(gr, i, r0 * w, g0 * w, b0 * w);
            break;
          }
          case "pulsebass": {
            // Bass drives a wave outward from the centre.
            double bass = (Audio != null && Audio.Ok) ? Audio.Bass : 0.0;
            for (int i = 0; i < gr.N; i++) {
              double d = Math.Abs(PosOf(gr, i) - 0.5) * 2.0;
              double v = bass - d * 0.55;
              if (v < 0) v = 0; if (v > 1) v = 1;
              v = v * v;
              double r, g, b;
              GroupPal(gr, PosOf(gr, i) + t * 0.05, out r, out g, out b);
              SetZoneG(gr, i, r * v, g * v, b * v);
            }
            break;
          }

          // ---------------- ambient (screen mirror) ----------------
          case "ambient": {
            int[] cols = (Screen != null && Screen.Ok) ? Screen.Cols : null;
            for (int i = 0; i < gr.N; i++) {
              double u = PosOf(gr, i);
              double r = 0, g = 0, b = 0;
              if (cols != null && cols.Length > 0) {
                double f = u * (cols.Length - 1);
                int a = (int)f; if (a < 0) a = 0; if (a >= cols.Length) a = cols.Length - 1;
                int c2 = a + 1; if (c2 >= cols.Length) c2 = cols.Length - 1;
                double w = f - a;
                int ca = cols[a], cb = cols[c2];
                r = ((ca >> 16) & 0xFF) * (1 - w) + ((cb >> 16) & 0xFF) * w;
                g = ((ca >>  8) & 0xFF) * (1 - w) + ((cb >>  8) & 0xFF) * w;
                b = ( ca        & 0xFF) * (1 - w) + ( cb        & 0xFF) * w;
                // Screens are mostly desaturated; push saturation so the
                // keyboard shows a colour rather than a grey wash.
                double mx = Math.Max(r, Math.Max(g, b));
                double mn = Math.Min(r, Math.Min(g, b));
                if (mx > 1.0) {
                  double mid = (mx + mn) * 0.5;
                  r = mid + (r - mid) * 1.55;
                  g = mid + (g - mid) * 1.55;
                  b = mid + (b - mid) * 1.55;
                  double k = 255.0 / Math.Max(255.0, Math.Max(r, Math.Max(g, b)));
                  r *= k; g *= k; b *= k;
                  if (r < 0) r = 0; if (g < 0) g = 0; if (b < 0) b = 0;
                }
              }
              SetZoneG(gr, i, r, g, b);
            }
            break;
          }

          // ---------------- classic presets ----------------
          case "cycle": {
            // Whole keyboard one colour, slowly walking the hue wheel.
            double r, g, b;
            Hsv((t * 18.0 * gr.Dir) % 360.0, 1.0, 1.0, out r, out g, out b);
            for (int i = 0; i < gr.N; i++) SetZoneG(gr, i, r, g, b);
            break;
          }
          case "strobe": {
            double ph = t * 6.0;
            double w = (ph - Math.Floor(ph)) < 0.5 ? 1.0 : 0.0;
            double r, g, b;
            GroupPal(gr, Math.Floor(ph) * 0.13, out r, out g, out b);
            for (int i = 0; i < gr.N; i++) SetZoneG(gr, i, r * w, g * w, b * w);
            break;
          }
          case "stars": {
            // Twinkling points of light on a dark keyboard.
            double fade = Math.Pow(0.28, dt);
            double born = 1.0 - Math.Pow(1.0 - 0.055, dt * 60.0);
            for (int i = 0; i < gr.N; i++) {
              gr.Heat[i] *= fade;
              if (rnd.NextDouble() < born) gr.Heat[i] = 0.75 + rnd.NextDouble() * 0.25;
              double v = gr.Heat[i];
              double r, g, b;
              GroupPal(gr, (i * 0.137) % 1.0, out r, out g, out b);
              SetZoneG(gr, i, r * v, g * v, b * v);
            }
            break;
          }
          case "ripple": {
            // Expanding rings from the centre.
            double sp = 0.55 * gr.Dir;
            double v0 = (t * sp) % 1.0;
            for (int i = 0; i < gr.N; i++) {
              double d = Math.Abs(PosOf(gr, i) - 0.5) * 2.0;
              double ph = d - v0;
              ph = ph - Math.Floor(ph);
              double w = Math.Exp(-ph * 5.0);
              double r, g, b;
              GroupPal(gr, PosOf(gr, i) + t * 0.1, out r, out g, out b);
              SetZoneG(gr, i, r * w, g * w, b * w);
            }
            break;
          }
          case "aurora": {
            // Three slow sine layers - the soft drifting look.
            for (int i = 0; i < gr.N; i++) {
              double u = PosOf(gr, i);
              double a = 0.5 + 0.5 * Math.Sin((u * 2.1 + t * 0.21 * gr.Dir) * Math.PI * 2.0);
              double b2 = 0.5 + 0.5 * Math.Sin((u * 1.3 - t * 0.14 * gr.Dir + 0.33) * Math.PI * 2.0);
              double c = 0.5 + 0.5 * Math.Sin((u * 3.7 + t * 0.09 * gr.Dir + 0.66) * Math.PI * 2.0);
              double f = (a * 0.5 + b2 * 0.35 + c * 0.15);
              double r, g, bb;
              GroupPal(gr, f, out r, out g, out bb);
              double v = 0.35 + 0.65 * f;
              SetZoneG(gr, i, r * v, g * v, bb * v);
            }
            break;
          }

          // ---------------- information ----------------
          case "battery": {
            DrawBattery(gr);
            break;
          }
          case "cpu": {
            DrawCpu(gr);
            break;
          }
          case "clock": {
            // Hue follows time of day; a bright marker walks with the minutes.
            DateTime nowT = DateTime.Now;
            double dayF = (nowT.Hour * 3600.0 + nowT.Minute * 60.0 + nowT.Second) / 86400.0;
            double mF   = (nowT.Minute * 60.0 + nowT.Second) / 3600.0;
            for (int i = 0; i < gr.N; i++) {
              double r, g, b;
              Hsv(210.0 + 150.0 * Math.Sin(dayF * Math.PI * 2.0 - Math.PI / 2.0), 0.85, 1.0, out r, out g, out b);
              double d = Math.Abs(PosOf(gr, i) - mF);
              if (d > 0.5) d = 1.0 - d;
              double mark = Math.Exp(-d * 26.0);
              double v = 0.16 + 0.84 * mark;
              SetZoneG(gr, i, r * v, g * v, b * v);
            }
            break;
          }
          case "fire": {
            // Cool every zone, then randomly spark a few. The old model added
            // heat every frame, which drove the steady state above 1.0 so every
            // zone sat clamped at maximum - a flat, pale glow with no life.
            double cool  = Math.Pow(0.02, dt);              // frame-rate independent
            double spark = 1.0 - Math.Pow(1.0 - 0.10, dt * 60.0);
            for (int i = 0; i < gr.N; i++) {
              gr.Heat[i] *= cool;
              if (rnd.NextDouble() < spark) gr.Heat[i] += 0.30 + rnd.NextDouble() * 0.45;
              if (gr.Heat[i] > 1.0) gr.Heat[i] = 1.0;
              double v = gr.Heat[i];
              // Blackbody-ish ramp in LINEAR light. Blue is held at zero until
              // the zone is genuinely hot, so the fire stays saturated instead
              // of washing out to pale orange.
              double lr = v * 1.45; if (lr > 1.0) lr = 1.0;
              double g2 = (v - 0.32) * 1.5; if (g2 < 0) g2 = 0; if (g2 > 1) g2 = 1;
              double b2 = (v - 0.78) * 3.0; if (b2 < 0) b2 = 0; if (b2 > 1) b2 = 1;
              SetZoneG(gr, i, ToSrgb(lr), ToSrgb(g2 * g2), ToSrgb(b2 * b2 * b2));
            }
            break;
          }
          default: {
            for (int i = 0; i < gr.N; i++) SetZoneG(gr, i, gr.PalR[0], gr.PalG[0], gr.PalB[0]);
            break;
          }
        }
  }


  int CappedFps(int requested) {
    int rate = requested >= 5 && requested <= 240 ? requested : 60;
    return Math.Min(rate, Math.Max(1, DeviceFpsCap));
  }

  void Loop() {
    timeBeginPeriod(1);
    Stopwatch sw = Stopwatch.StartNew();
    double lastNow = 0.0;
    long freq = Stopwatch.Frequency;
    int appliedRequest = RequestedFps;
    Fps = CappedFps(appliedRequest);
    long per  = freq / Fps;
    long next = sw.ElapsedTicks + per;
    double nextAssert = 0.0, nextActivity = 0.0;
    bool woke = false;
    try {
      while (running) {
        int request = RequestedFps;
        if (request != appliedRequest) {
          appliedRequest = request;
          Fps = CappedFps(request);
          per = freq / Fps;
          next = sw.ElapsedTicks + per;
          overrun = 0; // the old budget cannot qualify overload at a new rate
        }
        double now = sw.ElapsedTicks / (double)freq;
        double dt  = now - lastNow;

        // A frame that took far longer than it should means the machine was
        // suspended or the thread was frozen. That is direct evidence of a
        // wake, and unlike PowerModeChanged it works for Modern Standby.
        if (dt > 1.5) woke = true;

        lastNow = now;
        if (dt < 0 || dt > 1.5) dt = 0.0; // pause across wake, not ordinary missed frames

        // Reconnect before drawing, so the very first frame after a resume
        // already lands on the keyboard.
        if (DeviceLost) {
          if (!Reopen()) {
            // Device not back yet. Wait a beat instead of hammering it.
            Thread.Sleep(400);
            next = sw.ElapsedTicks + per;
            continue;
          }
        }

        // Still sharing the device with somebody else. Keep asking for the
        // exclusive handle, on a gap that doubles after each refusal up to
        // five minutes - so a machine where something genuinely owns the
        // device is not hammered for it, while a rival that later quits is
        // still locked out within five minutes of doing so.
        //
        // On success the !ExclusiveLock test keeps this out of the way. If a
        // later resume drops us back to shared, nextLockTry is already in the
        // past, so we try again straight away with the gap reset to 3s.
        if (!ExclusiveLock && WantExclusiveLock && !DeviceLost && now >= nextLockTry) {
          LockRetries++;
          if (!TryExclusiveUpgrade()) {
            nextLockTry = now + lockTryGap;
            lockTryGap = Math.Min(lockTryGap * 2.0, 300.0);
          }
        }

        // Re-assert ownership on a slow heartbeat, and immediately after a
        // detected wake. One 51-byte feature report every 3 seconds, which
        // the measurements show is nothing next to the frame budget.
        //
        // The heartbeat is what handles a lid open: the EC grabs the
        // keyboard back without the USB device ever going away, so no write
        // fails, DeviceLost never trips, and the wake detectors can stay
        // silent. Nothing else would ever notice.
        if (woke) {
          ReAssert(true);
          nextAssert = now + 3.0;
          woke = false;
        } else if (now >= nextAssert) {
          ReAssert(false);          // no cache invalidation, no repaint
          nextAssert = now + 3.0;
        }

        // Cheap existing idle-time summary, not CPU/power polling per frame.
        // Do not let a slow PowerShell supervisor delay Computer response.
        if (Inputs.Computer && Sys != null && (AliveKeysMode >= 0 || AliveBarMode >= 0) && now >= nextActivity) {
          Sys.PollActivity(); nextActivity = now + 0.05;
        }
        // Preview/overlay timers use wall time, never animation speed.
        // Each group advances its own speed-scaled position inside Frame.
        Frame(now, dt);
        // Reopen()/ReAssert() invalidate the previous-colour cache, so the
        // next frame is a full repaint even for a static effect.
        Push();
        // Publish AFTER Push, so pr/pg/pb hold this frame's real bytes.
        // Outside the "changed" test on purpose: a static effect still has
        // to show up in the panel's preview.
        PublishFrame();

        long remain = next - sw.ElapsedTicks;
        if (remain > 0) {
          overrun = 0;              // overload must be consecutive
          int ms = (int)((remain * 1000) / freq);
          if (ms > 1) Thread.Sleep(ms - 1);
          while (sw.ElapsedTicks < next) Thread.SpinWait(40);
        } else {
          // Missed the deadline. Count it, but do NOT slow down just
          // because of this: measurement on real hardware shows the two
          // writes taking about 11% of a 60fps budget, and the misses
          // being roughly 1% of frames caused by ordinary scheduler
          // jitter. Backing off there would permanently degrade a device
          // with 15ms of slack every frame - an earlier version of this
          // code did exactly that.
          //
          // Only react when the writes themselves genuinely cannot fit in
          // the budget, which is a real capacity limit rather than a
          // hiccup. Requires a sustained run, so one slow write cannot
          // trigger it.
          LateFrames++;
          long budgetUs = (per * 1000000L) / freq;
          if (WriteUs > (budgetUs * 3) / 4) {
            overrun++;
            if (overrun >= 120) {
              overrun = 0;
              if (Fps > 15) {
                // Clamp BEFORE changing the period. Derive both from the
                // same integer rate. Motion still follows elapsed time.
                // A reported device cap below 15 is never raised.
                Fps = Math.Max(15, (Fps * 4) / 5);
                per = freq / Fps;
              }
            }
          } else {
            overrun = 0;            // cheap HID + late CPU is not overload
          }
          next = sw.ElapsedTicks;   // fell behind, resync rather than spiral
        }
        next += per;
      }
    } catch (Exception ex) {
      LastError = ex.Message;
    } finally {
      timeEndPeriod(1);
    }
  }

  public void Start() {
    running = true;
    // Below normal on purpose: this thread exists so that disk waits happen
    // somewhere other than the render thread, and it must never compete
    // with it for CPU.
    pubRun = true;
    pubTh = new Thread(new ThreadStart(PubLoop));
    pubTh.IsBackground = true;
    try { pubTh.Priority = ThreadPriority.BelowNormal; } catch { }
    pubTh.Start();

    th = new Thread(new ThreadStart(Loop));
    th.IsBackground = true;
    try { th.Priority = ThreadPriority.AboveNormal; } catch { }
    th.Start();
  }

  public void Stop() {
    running = false;
    if (th != null) { try { th.Join(600); } catch { } }
    // After the render thread, so any last staged frame still gets out.
    pubRun = false;
    if (pubTh != null) { try { pubTh.Join(400); } catch { } }
  }

  // Light one raw lamp by its device index, bypassing all grouping and
  // effects. Used by the zone checker so the number shown on screen is
  // unambiguously the number of the lamp that lit up.
  public void SetOne(int idx, int r, int g, int b) {
    if (idx < 0 || idx >= LampCount) return;
    fr[idx] = r; fg[idx] = g; fb[idx] = b;
    previewR[idx] = r; previewG[idx] = g; previewB[idx] = b;
    er[idx] = 0; eg[idx] = 0; eb[idx] = 0;
  }

  // Send whatever is staged, unconditionally.
  public void Flush() {
    Push(true);
    nextFrameAt = -1.0; PublishFrame();
  }

  public void Blank() {
    for (int i = 0; i < LampCount; i++) {
      fr[i]=0; fg[i]=0; fb[i]=0;
      previewR[i]=previewG[i]=previewB[i]=0;
      er[i]=0; eg[i]=0; eb[i]=0;
    }
    Push(true);
    nextFrameAt = -1.0; PublishFrame();
  }

  public void Solid(int r, int g, int b) {
    // Static colour: zero the dither error so the output is perfectly
    // steady rather than shimmering between two adjacent bytes.
    double rr = r * Brightness, gg = g * Brightness, bb = b * Brightness;
    if (rr > 255) rr = 255; if (gg > 255) gg = 255; if (bb > 255) bb = 255;
    if (rr < 0) rr = 0;     if (gg < 0) gg = 0;     if (bb < 0) bb = 0;
    for (int i = 0; i < LampCount; i++) {
      fr[i]=rr; fg[i]=gg; fb[i]=bb;
      previewR[i]=rr; previewG[i]=gg; previewB[i]=bb;
      er[i]=0;  eg[i]=0;  eb[i]=0;
    }
    // One-shot static / leave-white use the same destination calibration.
    // Raw SetOne zone/chase diagnostics intentionally remain uncorrected.
    for (int z = 0; z < Groups.Length; z++) {
      Zone gr = Groups[z]; OutputBalance balance = gr.Balance;
      if (balance == null) continue;
      for (int j = 0; j < gr.Idx.Length; j++) {
        int i = gr.Idx[j]; if (i < 0 || i >= LampCount) continue;
        fr[i]=rr*(balance.Red/100.0); fg[i]=gg*(balance.Green/100.0); fb[i]=bb*(balance.Blue/100.0);
      }
    }
    Push(true);
    nextFrameAt = -1.0; PublishFrame();
  }

  public void Close() {
    lock (hidLock) {
      if (h != IntPtr.Zero) { CloseHandle(h); h = IntPtr.Zero; }
    }
  }
}
// ====================================================================
//  AUDIO LOOPBACK CAPTURE
//  Pure WASAPI over COM interop - no NAudio, no drivers, no downloads.
//  One loopback worker per active render endpoint; games on a non-default
//  headset are included without a microphone, routing changes or game hooks.
//  Combine analysed envelopes, not unsynchronised raw device sample clocks.
// ====================================================================
[ComImport, Guid("A95664D2-9614-4F35-A746-DE8DB63617E6"),
 InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
interface IMMDeviceEnumerator {
  [PreserveSig] int EnumAudioEndpoints(int dataFlow, int stateMask, out IMMDeviceCollection devices);
  [PreserveSig] int GetDefaultAudioEndpoint(int dataFlow, int role, out IMMDevice device);
  [PreserveSig] int GetDevice([MarshalAs(UnmanagedType.LPWStr)] string id, out IMMDevice device);
}

[ComImport, Guid("0BD7A1BE-7A1A-44DB-8397-C0A3F71473E8"),
 InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
interface IMMDeviceCollection {
  [PreserveSig] int GetCount(out uint count);
  [PreserveSig] int Item(uint index, out IMMDevice device);
}

[ComImport, Guid("D666063F-1587-4E43-81F1-B948E807363F"),
 InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
interface IMMDevice {
  [PreserveSig] int Activate(ref Guid iid, int clsCtx, IntPtr actParams,
               [MarshalAs(UnmanagedType.IUnknown)] out object iface);
  // OpenPropertyStore is never called, but COM dispatches by slot order,
  // so it cannot be left out or GetId would land on the wrong function.
  // Declared with a plain pointer to avoid dragging in IPropertyStore.
  [PreserveSig] int OpenPropertyStore(int stgmAccess, out IntPtr props);
  // Out as IntPtr, not [MarshalAs(LPWStr)] string: the string is allocated
  // by COM and the caller has to free it. Marshalling it as a string would
  // copy it and leak the original on every poll.
  [PreserveSig] int GetId(out IntPtr id);
  [PreserveSig] int GetState(out int state);
}

[ComImport, Guid("1CB9AD4C-DBFA-4c32-B178-C2F568A703B2"),
 InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
interface IAudioClient {
  [PreserveSig] int Initialize(int shareMode, int streamFlags, long bufDuration,
                 long periodicity, IntPtr format, IntPtr sessionGuid);
  [PreserveSig] int GetBufferSize(out uint frames);
  [PreserveSig] int GetStreamLatency(out long latency);
  [PreserveSig] int GetCurrentPadding(out uint padding);
  [PreserveSig] int IsFormatSupported(int shareMode, IntPtr format, IntPtr closest);
  [PreserveSig] int GetMixFormat(out IntPtr format);
  [PreserveSig] int GetDevicePeriod(out long defPeriod, out long minPeriod);
  [PreserveSig] int Start();
  [PreserveSig] int Stop();
  [PreserveSig] int Reset();
  [PreserveSig] int SetEventHandle(IntPtr h);
  [PreserveSig] int GetService(ref Guid riid, [MarshalAs(UnmanagedType.IUnknown)] out object ppv);
}

[ComImport, Guid("C8ADBD64-E71E-48a0-A4DE-185C395CD317"),
 InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
interface IAudioCaptureClient {
  [PreserveSig] int GetBuffer(out IntPtr data, out uint frames, out uint flags,
                out long devPos, out long qpcPos);
  [PreserveSig] int ReleaseBuffer(uint frames);
  [PreserveSig] int GetNextPacketSize(out uint frames);
}

public static class PlaybackMath {
  public static float Merge(float current, float value) {
    // Max per feature keeps quiet/mirrored endpoints from diluting/doubling it.
    return (float)Math.Max(current, AliveMath.Unit(value));
  }
  public static bool Format(int tag, int chans, int rate, int bits, int align) {
    return chans >= 1 && chans <= 32 && rate >= 8000 && rate <= 384000 &&
      ((tag == 3 && bits == 32) || (tag == 1 && (bits == 16 || bits == 24 || bits == 32))) &&
      align == chans * (bits / 8);
  }
  public static double Pcm24(int value) {
    return (value >= 0x800000 ? value - 0x1000000 : value) / 8388608.0;
  }
}

public class AudioCap {
  const int N = 1024;                 // FFT size
  public const int BANDS = 16;

  public volatile bool  Ok      = false;
  public volatile string Err    = "";
  public volatile string Status = "off";
  long signalAt = 0;
  public bool SignalFresh {
    get {
      long stamp = Interlocked.Read(ref signalAt);
      return stamp > 0 && AliveMath.Fresh((Stopwatch.GetTimestamp() - stamp) / (double)Stopwatch.Frequency);
    }
  }
  public volatile float[] Bands = new float[BANDS];
  public volatile float Level   = 0f;   // overall loudness 0..1
  public volatile float Bass    = 0f;   // low-end energy 0..1
  public volatile float Beat    = 0f;   // decays after a bass hit

  IAudioClient cli;
  IAudioCaptureClient cap;
  Thread th;
  volatile bool run = false;

  int rate = 48000, chans = 2, bits = 32, blockAlign = 8;
  bool isFloat = true;

  readonly double[] ring = new double[N];
  int ringPos = 0;
  readonly double[] re = new double[N];
  readonly double[] im = new double[N];
  readonly double[] win = new double[N];
  readonly float[] smooth = new float[BANDS];
  readonly int[] bandLo = new int[BANDS];
  readonly int[] bandHi = new int[BANDS];
  double bassAvg = 0.0;

  readonly bool microphone = false;
  readonly string endpointId = null; // non-null only for a pinned render worker
  readonly object stateLock = new object();
  readonly System.Collections.Generic.Dictionary<string, AudioCap> outputs =
    new System.Collections.Generic.Dictionary<string, AudioCap>(StringComparer.Ordinal);
  public volatile int PlaybackDevices = 0;
  public AudioCap(bool input) : this() { microphone = input; }
  AudioCap(string id) : this() { endpointId = id; }

  public AudioCap() {
    for (int i = 0; i < N; i++)                     // Hann window
      win[i] = 0.5 * (1.0 - Math.Cos(2.0 * Math.PI * i / (N - 1)));
  }

  // Endpoint id of the device we are currently capturing, so a switch can
  // be spotted. Null until the first successful open.
  string curId = null;

  static IMMDeviceEnumerator NewAudioEnumerator() {
    Type t = Type.GetTypeFromCLSID(new Guid("BCDE0395-E52F-467C-8E3D-C4579291692E"));
    return (IMMDeviceEnumerator)Activator.CreateInstance(t);
  }

  // null means discovery failed, NOT that all devices disappeared. Keep healthy
  // workers through a transient enumeration failure; each still detects errors.
  static string[] ActiveRenderIds() {
    IMMDeviceEnumerator en = null; IMMDeviceCollection devices = null;
    try {
      en = NewAudioEnumerator();
      // eRender / DEVICE_STATE_ACTIVE only; never enumerate physical inputs.
      if (en.EnumAudioEndpoints(0, 1, out devices) != 0 || devices == null) return null;
      uint count;
      if (devices.GetCount(out count) != 0) return null;
      var ids = new System.Collections.Generic.HashSet<string>(StringComparer.Ordinal);
      for (uint i = 0; i < count; i++) {
        IMMDevice dev = null; IntPtr id = IntPtr.Zero;
        try {
          if (devices.Item(i, out dev) != 0 || dev == null || dev.GetId(out id) != 0 || id == IntPtr.Zero) return null;
          string value = Marshal.PtrToStringUni(id);
          if (!String.IsNullOrEmpty(value)) ids.Add(value);
        } finally {
          if (id != IntPtr.Zero) Marshal.FreeCoTaskMem(id);
          if (dev != null) Marshal.ReleaseComObject(dev);
        }
      }
      string[] result = new string[ids.Count]; ids.CopyTo(result); return result;
    } catch { return null; }
    finally {
      if (devices != null) Marshal.ReleaseComObject(devices);
      if (en != null) Marshal.ReleaseComObject(en);
    }
  }

  static IMMDevice GetRenderEndpoint(string id) {
    IMMDeviceEnumerator en = null; IMMDevice dev = null;
    try {
      en = NewAudioEnumerator();
      int state;
      if (en.GetDevice(id, out dev) != 0 || dev == null || dev.GetState(out state) != 0 || state != 1) {
        if (dev != null) Marshal.ReleaseComObject(dev);
        return null;
      }
      return dev;
    } catch { if (dev != null) Marshal.ReleaseComObject(dev); return null; }
    finally { if (en != null) Marshal.ReleaseComObject(en); }
  }

  IMMDevice GetDefaultInput(out string id) {
    id = null;
    IMMDeviceEnumerator en = null; IMMDevice dev = null;
    IntPtr p = IntPtr.Zero;
    try {
      en = NewAudioEnumerator();
      // eCapture, eConsole. Windows privacy/endpoint permissions are authoritative.
      if (en.GetDefaultAudioEndpoint(1, 0, out dev) != 0 || dev == null) {
        if (dev != null) Marshal.ReleaseComObject(dev);
        return null;
      }
      if (dev.GetId(out p) == 0 && p != IntPtr.Zero) id = Marshal.PtrToStringUni(p);
      return dev;
    } catch { if (dev != null) Marshal.ReleaseComObject(dev); return null; }
    finally { if (p != IntPtr.Zero) Marshal.FreeCoTaskMem(p); if (en != null) Marshal.ReleaseComObject(en); }
  }

  // Only the optional microphone follows the current default input. Render
  // additions/removals are reconciled independently by the playback manager.
  bool DeviceChanged() {
    try {
      string id;
      if (!microphone) return false; // render workers stay pinned, not default-bound
      IMMDevice d = GetDefaultInput(out id);
      if (d != null) Marshal.ReleaseComObject(d);
      if (id == null) return false;              // nothing to switch to yet
      return (curId != null && id != curId);
    } catch { return false; }
  }

  public bool Start() {
    if (th != null) return run;
    Status = "opening"; run = true;
    // All device discovery/open work stays off the PowerShell supervisor.
    th = new Thread(microphone ? new ThreadStart(MicrophonePump) :
      (endpointId == null ? new ThreadStart(PlaybackPump) : new ThreadStart(Pump)));
    th.IsBackground = true;
    th.Priority = ThreadPriority.BelowNormal;
    th.Start();
    return true;
  }

  // The manager alone owns this dictionary. Keep a closing worker until its
  // thread has actually exited, including a slow driver open/close operation.
  void RefreshPlayback(string[] ids) {
    if (ids == null) return;
    var wanted = new System.Collections.Generic.HashSet<string>(ids, StringComparer.Ordinal);
    foreach (string id in new System.Collections.Generic.List<string>(outputs.Keys)) {
      AudioCap item = outputs[id];
      if (!wanted.Contains(id)) item.RequestStop();
      if (item.Stopped) { item.Stop(); outputs.Remove(id); }
    }
    foreach (string id in wanted) {
      if (!run) break;
      if (String.IsNullOrEmpty(id) || outputs.ContainsKey(id)) continue;
      AudioCap item = new AudioCap(id);
      outputs.Add(id, item);
      item.Start();
    }
  }

  void MixPlayback() {
    float level = 0, bass = 0, beat = 0;
    float[] bands = new float[BANDS];
    int available = 0; bool fresh = false;
    foreach (AudioCap item in outputs.Values) {
      if (!item.run || !item.Ok) continue;
      available++;
      if (!item.SignalFresh) continue;
      fresh = true;
      level = PlaybackMath.Merge(level, item.Level);
      bass = PlaybackMath.Merge(bass, item.Bass);
      beat = PlaybackMath.Merge(beat, item.Beat);
      float[] values = item.Bands;
      for (int b = 0; b < BANDS; b++) bands[b] = PlaybackMath.Merge(bands[b], values[b]);
    }
    lock (stateLock) {
      if (!run) return;
      Bands = bands; Level = level; Bass = bass; Beat = beat;
      PlaybackDevices = available;
      Ok = available > 0;
      Status = Ok ? "active" : "unavailable";
      Err = Ok ? "" : "no available playback output";
      Interlocked.Exchange(ref signalAt, fresh ? Stopwatch.GetTimestamp() : 0);
    }
  }

  void PlaybackPump() {
    double nextScan = 0;
    try {
      while (run) {
        try {
          double now = Stopwatch.GetTimestamp() / (double)Stopwatch.Frequency;
          if (now >= nextScan) {
            nextScan = now + 1.0;
            RefreshPlayback(ActiveRenderIds());
          }
          MixPlayback();
        } catch {
          lock (stateLock) {
            if (run) { Ok = false; Status = "unavailable"; Err = "playback monitor unavailable"; ClearSignal(); }
          }
        }
        Thread.Sleep(8);
      }
    } finally {
      foreach (AudioCap item in outputs.Values) item.RequestStop();
      // Stopped must not become true while an old endpoint worker is alive.
      foreach (AudioCap item in outputs.Values) while (!item.Stopped) Thread.Sleep(20);
      outputs.Clear();
      lock (stateLock) { ClearSignal(); Ok = false; Status = "off"; }
    }
  }

  void MicrophonePump() {
    try {
      if (!run || !Open() || !run) return;
      lock (stateLock) { if (!run) return; Ok = true; Status = "active"; }
      Pump();
    } finally {
      CloseClient();
      lock (stateLock) { Ok = false; Status = run ? "unavailable" : "off"; }
    }
  }

  // Open one explicitly enumerated render endpoint, or the separately opted-in
  // default microphone. A render endpoint never falls back to an input device.
  bool Open() {
    IMMDevice dev = null;
    IntPtr fmt = IntPtr.Zero;
    try {
      if (!run) return false;
      dev = microphone ? GetDefaultInput(out curId) : GetRenderEndpoint(endpointId);
      if (!run) return false;
      if (dev == null) { Err = microphone ? "no microphone device" : "no playback device"; return false; }
      Guid iidAc = new Guid("1CB9AD4C-DBFA-4c32-B178-C2F568A703B2");
      object o;
      if (dev.Activate(ref iidAc, 23, IntPtr.Zero, out o) != 0) {
        Err = "activate failed"; return false;
      }
      cli = (IAudioClient)o;
      if (!run) return false;

      if (cli.GetMixFormat(out fmt) != 0 || fmt == IntPtr.Zero) {
        Err = "no mix format"; return false;
      }
      int tag = Marshal.ReadInt16(fmt, 0) & 0xFFFF;
      chans   = Marshal.ReadInt16(fmt, 2) & 0xFFFF;
      rate    = Marshal.ReadInt32(fmt, 4);
      bits    = Marshal.ReadInt16(fmt, 14) & 0xFFFF;
      blockAlign = Marshal.ReadInt16(fmt, 12) & 0xFFFF;
      if (tag == 0xFFFE) {
        if (Marshal.ReadInt16(fmt, 16) < 22) { Err = "short audio format"; return false; }
        Guid sub = (Guid)Marshal.PtrToStructure((IntPtr)(fmt.ToInt64() + 24), typeof(Guid));
        if (sub == new Guid("00000003-0000-0010-8000-00AA00389B71")) tag = 3;
        else if (sub == new Guid("00000001-0000-0010-8000-00AA00389B71")) tag = 1;
        else { Err = "unsupported audio subtype"; return false; }
        int validBits = Marshal.ReadInt16(fmt, 18) & 0xFFFF;
        if (validBits < 1 || validBits > bits) { Err = "invalid audio precision"; return false; }
      }
      isFloat = (tag == 3);
      if (!PlaybackMath.Format(tag, chans, rate, bits, blockAlign)) {
        Err = "unsupported audio format"; return false;
      }

      if (!run) return false;
      // 0 = shared, 0x00020000 = loopback, 200ms buffer
      int hr;
      if (microphone) hr = cli.Initialize(0, 0, 2000000, 0, fmt, IntPtr.Zero);
      else hr = cli.Initialize(0, 0x00020000, 2000000, 0, fmt, IntPtr.Zero);
      Marshal.FreeCoTaskMem(fmt); fmt = IntPtr.Zero;
      if (hr != 0) { Err = "init failed 0x" + hr.ToString("X"); return false; }

      if (!run) return false; // opt-out while Initialize was blocked
      Guid iidCap = new Guid("C8ADBD64-E71E-48a0-A4DE-185C395CD317");
      object oc;
      if (cli.GetService(ref iidCap, out oc) != 0) { Err = "no capture service"; return false; }
      cap = (IAudioCaptureClient)oc;

      PrepBands();
      if (!run) return false; // opt-out while GetService was blocked
      if (cli.Start() != 0) { Err = "start failed"; return false; }
      if (!run) return false;
      Err = "";
      return true;
    } catch (Exception ex) {
      Err = ex.Message;
      return false;
    } finally {
      if (fmt != IntPtr.Zero) Marshal.FreeCoTaskMem(fmt);
      if (dev != null) Marshal.ReleaseComObject(dev);
    }
  }

  // Drop the current client without touching the pump thread.
  void CloseClient() {
    try { if (cli != null) cli.Stop(); } catch { }
    try { if (cap != null) Marshal.ReleaseComObject(cap); } catch { }
    try { if (cli != null) Marshal.ReleaseComObject(cli); } catch { }
    cap = null; cli = null;
    ClearSignal();
    Array.Clear(ring, 0, ring.Length); Array.Clear(smooth, 0, smooth.Length);
    ringPos = 0; bassAvg = 0;
  }

  // Re-open on the pinned output or current default microphone. Called from the pump thread
  // when the endpoint changes or goes invalid.
  bool Reopen() {
    CloseClient();
    bool got = run && Open();
    lock (stateLock) {
      got = got && run;
      Ok = got;
      Status = got ? "active" : (run ? "unavailable" : "stopping");
    }
    if (!got) CloseClient();
    return got;
  }

  // Log-spaced band edges:pitch perception is logarithmic, so linear bins
  // would put almost everything in the first two bars.
  void PrepBands() {
    // Start at 80Hz, not 40: at 48kHz/1024 one bin is 47Hz, so bands below
    // ~90Hz would all collapse onto bins 1-2 and the first three bars would
    // move as one. Also force every band to start above the previous one.
    double lo = 80.0, hi = Math.Min(15000.0, rate / 2.0 - 1.0);
    double binHz = (double)rate / N;
    int prev = 0;
    for (int b = 0; b < BANDS; b++) {
      double f0 = lo * Math.Pow(hi / lo, b / (double)BANDS);
      double f1 = lo * Math.Pow(hi / lo, (b + 1) / (double)BANDS);
      int i0 = (int)(f0 / binHz), i1 = (int)(f1 / binHz);
      if (i0 <= prev) i0 = prev + 1;      // never reuse the previous band
      if (i0 < 1) i0 = 1;
      if (i1 < i0) i1 = i0;
      if (i1 > N / 2 - 1) i1 = N / 2 - 1;
      if (i0 > N / 2 - 1) i0 = N / 2 - 1;
      bandLo[b] = i0; bandHi[b] = i1;
      prev = i1;
    }
  }

  public bool Stopped { get { return th == null || !th.IsAlive; } }

  void ClearSignal() {
    Interlocked.Exchange(ref signalAt, 0);
    Bands = new float[BANDS]; Level = Bass = Beat = 0f; PlaybackDevices = 0;
  }

  void RequestStop() {
    lock (stateLock) { run = false; Ok = false; Status = "stopping"; ClearSignal(); }
  }

  public void Stop() {
    bool wait = run;
    RequestStop();
    try { if (wait && th != null) th.Join(400); } catch { }
    if (Stopped) CloseClient(); // the running pump owns its COM client
    Ok = false;
    Status = Stopped ? "off" : "stopping";
  }

  // AUDCLNT_E_DEVICE_INVALIDATED - the endpoint went away underneath us.
  const int E_INVALIDATED = unchecked((int)0x88890004);

  void Pump() {
    int sinceCheck = 0;     // ms since we last asked "is this still the device?"
    int retryIn    = 0;     // ms to wait before trying to open again

    try {
    while (run) {
      try {
        // Not currently attached: keep trying to come back. This is the
        // path taken when Bluetooth headphones connect and briefly leave
        // the machine with no usable endpoint at all.
        if (cli == null || cap == null) {
          Decay();
          Thread.Sleep(120);
          retryIn -= 120;
          if (run && retryIn <= 0) { if (!Reopen()) retryIn = microphone ? 10000 : 900; }
          continue;
        }

        // Only a microphone tracks default-input switches. A render worker
        // stays pinned; switching/adding outputs is the manager's job.
        sinceCheck += 8;
        if (sinceCheck >= 1000) {
          sinceCheck = 0;
          if (DeviceChanged()) { Reopen(); continue; }
        }

        uint avail;
        int hr = cap.GetNextPacketSize(out avail);
        if (hr == E_INVALIDATED) { CloseClient(); Ok = false; retryIn = 0; continue; }
        if (hr != 0) { CloseClient(); Ok = false; retryIn = microphone ? 10000 : 900; continue; }
        if (avail == 0) { Thread.Sleep(8); Decay(); continue; }

        while (avail > 0 && run) {
          IntPtr p; uint frames, flags; long dp, qp;
          int hb = cap.GetBuffer(out p, out frames, out flags, out dp, out qp);
          if (hb == E_INVALIDATED) { CloseClient(); Ok = false; retryIn = 0; break; }
          if (hb != 0) { CloseClient(); Ok = false; retryIn = microphone ? 10000 : 900; break; }
          try {
            bool silent = (flags & 0x2) != 0;
            if (frames > 0) {
              if (silent) {
                for (int i = 0; i < frames; i++) { ring[ringPos] = 0.0; ringPos = (ringPos + 1) % N; }
              } else {
                Ingest(p, (int)frames);
              }
            }
          } finally { cap.ReleaseBuffer(frames); }
          if (cap.GetNextPacketSize(out avail) != 0) { CloseClient(); Ok = false; break; }
        }
        if (cli == null) continue;      // invalidated inside the drain loop
        Analyse();
      } catch {
        CloseClient(); Ok = false;
        retryIn = microphone ? 10000 : 900;
        Thread.Sleep(50);
      }
    }
    } finally { CloseClient(); Ok = false; }
  }

  // Mix all channels down to mono and push into the ring buffer.
  void Ingest(IntPtr p, int frames) {
    int stride = blockAlign;
    for (int f = 0; f < frames; f++) {
      double s = 0.0;
      IntPtr baseP = (IntPtr)(p.ToInt64() + (long)f * stride);
      for (int c = 0; c < chans; c++) {
        if (isFloat && bits == 32) {
          // ReadInt32 + BitConverter avoids an unsafe float* cast
          int raw = Marshal.ReadInt32(baseP, c * 4);
          s += BitConverter.ToSingle(BitConverter.GetBytes(raw), 0);
        } else if (bits == 16) {
          s += Marshal.ReadInt16(baseP, c * 2) / 32768.0;
        } else if (bits == 24) {
          int at = c * 3;
          int raw = Marshal.ReadByte(baseP, at) | (Marshal.ReadByte(baseP, at + 1) << 8) | (Marshal.ReadByte(baseP, at + 2) << 16);
          s += PlaybackMath.Pcm24(raw);
        } else if (bits == 32) {
          s += Marshal.ReadInt32(baseP, c * 4) / 2147483648.0;
        }
      }
      double mono = s / chans;
      ring[ringPos] = Double.IsNaN(mono) || Double.IsInfinity(mono) ? 0.0 : Math.Max(-1.0, Math.Min(1.0, mono));
      ringPos = (ringPos + 1) % N;
    }
  }

  void Decay() {
    float[] outB = new float[BANDS];
    for (int b = 0; b < BANDS; b++) { smooth[b] *= 0.86f; outB[b] = smooth[b]; }
    Bands = outB;
    Level *= 0.86f;
    Bass  *= 0.86f;
    Beat  *= 0.80f;
    Interlocked.Exchange(ref signalAt, Stopwatch.GetTimestamp());
  }

  void Analyse() {
    for (int i = 0; i < N; i++) {
      re[i] = ring[(ringPos + i) % N] * win[i];
      im[i] = 0.0;
    }
    Fft();

    float[] outB = new float[BANDS];
    double rms = 0.0;
    for (int i = 0; i < N; i++) rms += ring[i] * ring[i];
    rms = Math.Sqrt(rms / N);

    for (int b = 0; b < BANDS; b++) {
      double sum = 0.0; int n = 0;
      for (int i = bandLo[b]; i <= bandHi[b]; i++) {
        double mag = Math.Sqrt(re[i] * re[i] + im[i] * im[i]) / (N / 2.0);
        sum += mag; n++;
      }
      double v = (n > 0) ? sum / n : 0.0;
      // dB scale: raw magnitudes are uselessly spiky
      double db = 20.0 * Math.Log10(v + 1e-9);
      double nv = (db + 62.0) / 52.0;          // -62dB..-10dB -> 0..1
      if (nv < 0) nv = 0; if (nv > 1) nv = 1;
      // Tilt: high frequencies carry far less energy, lift them so the
      // top of the spectrum is not permanently dead.
      nv *= 0.72 + 0.55 * (b / (double)(BANDS - 1));
      if (nv > 1) nv = 1;
      float f = (float)nv;
      // fast attack, slow release
      if (f > smooth[b]) smooth[b] = smooth[b] + (f - smooth[b]) * 0.55f;
      else               smooth[b] = smooth[b] + (f - smooth[b]) * 0.16f;
      outB[b] = smooth[b];
    }
    Bands = outB;

    double lvl = (rms * 4.0); if (lvl > 1) lvl = 1;
    Level = (float)(Level * 0.7 + lvl * 0.3);

    double bs = (outB[0] + outB[1] + outB[2]) / 3.0;
    Bass = (float)bs;
    bassAvg = bassAvg * 0.95 + bs * 0.05;
    if (bs > bassAvg * 1.35 && bs > 0.18) Beat = 1.0f;
    else Beat *= 0.88f;
    Interlocked.Exchange(ref signalAt, Stopwatch.GetTimestamp());
  }

  // In-place iterative radix-2 FFT.
  void Fft() {
    int n = N;
    for (int i = 1, j = 0; i < n; i++) {
      int bit = n >> 1;
      for (; (j & bit) != 0; bit >>= 1) j ^= bit;
      j ^= bit;
      if (i < j) {
        double tr = re[i]; re[i] = re[j]; re[j] = tr;
        double ti = im[i]; im[i] = im[j]; im[j] = ti;
      }
    }
    for (int len = 2; len <= n; len <<= 1) {
      double ang = -2.0 * Math.PI / len;
      double wr = Math.Cos(ang), wi = Math.Sin(ang);
      for (int i = 0; i < n; i += len) {
        double cr = 1.0, ci = 0.0;
        for (int k = 0; k < len / 2; k++) {
          int a = i + k, b = i + k + len / 2;
          double xr = re[b] * cr - im[b] * ci;
          double xi = re[b] * ci + im[b] * cr;
          re[b] = re[a] - xr; im[b] = im[a] - xi;
          re[a] = re[a] + xr; im[a] = im[a] + xi;
          double ncr = cr * wr - ci * wi;
          ci = cr * wi + ci * wr;
          cr = ncr;
        }
      }
    }
  }
}

// ====================================================================
//  SYSTEM INFO  -  battery/CPU and optional built-in GPU load (never heat)
// ====================================================================
public class SysInfo {
  [StructLayout(LayoutKind.Sequential)]
  struct PWR {
    public byte ACLineStatus;
    public byte BatteryFlag;
    public byte BatteryLifePercent;
    public byte SystemStatusFlag;
    public int  BatteryLifeTime;
    public int  BatteryFullLifeTime;
  }
  [DllImport("kernel32.dll")] static extern bool GetSystemPowerStatus(out PWR s);
  [DllImport("kernel32.dll")] static extern bool GetSystemTimes(out long idle, out long kern, out long usr);

  public volatile int   Battery  = -1;      // 0..100, -1 unknown
  public volatile bool  Charging = false;
  public volatile bool  OnAc     = false;
  public volatile float Cpu      = 0f;      // 0..1 smoothed
  double cpuStamp = RoomCamera.Clock();
  public readonly GpuActivity Gpu = new GpuActivity();
  public double ComputerLoad {
    get {
      double now = RoomCamera.Clock(); GpuSample sample = Gpu.Latest;
      return AliveMath.ComputerLoad(Cpu, now - Interlocked.CompareExchange(ref cpuStamp, 0.0, 0.0),
                                    sample != null ? sample.Level : 0.0, sample != null ? now - sample.Stamp : -1.0);
    }
  }
  public volatile float IdleSeconds = 60f;
  public volatile float LocalHour = -1f; // unknown until supervisor poll
  [StructLayout(LayoutKind.Sequential)] struct LASTINPUT { public uint size, tick; }
  [DllImport("user32.dll")] static extern bool GetLastInputInfo(ref LASTINPUT input);
  [DllImport("kernel32.dll")] static extern uint GetTickCount();

  long pIdle = 0, pKern = 0, pUsr = 0;
  double cpuSm = 0.0;

  public void PollActivity() {
    try {
      LASTINPUT input = new LASTINPUT(); input.size = (uint)Marshal.SizeOf(typeof(LASTINPUT));
      if (GetLastInputInfo(ref input)) IdleSeconds = unchecked(GetTickCount() - input.tick) / 1000f;
      else IdleSeconds = 60f;
    } catch { IdleSeconds = 60f; }
  }
  public void Poll() {
    PollActivity();
    LocalHour = (float)DateTime.Now.TimeOfDay.TotalHours;
    try {
      PWR p;
      if (GetSystemPowerStatus(out p)) {
        Battery  = (p.BatteryLifePercent <= 100) ? p.BatteryLifePercent : -1;
        OnAc     = (p.ACLineStatus == 1);
        Charging = ((p.BatteryFlag & 8) != 0) || (OnAc && Battery >= 0 && Battery < 100);
      }
    } catch { }
    try {
      long i2, k2, u2;
      if (GetSystemTimes(out i2, out k2, out u2)) {
        long di = i2 - pIdle, dk = k2 - pKern, du = u2 - pUsr;
        pIdle = i2; pKern = k2; pUsr = u2;
        long tot = dk + du;                    // kernel already includes idle
        if (tot > 0) {
          double busy = (tot - di) / (double)tot;
          if (busy < 0) busy = 0; if (busy > 1) busy = 1;
          cpuSm = cpuSm * 0.7 + busy * 0.3;
          Cpu = (float)cpuSm; Interlocked.Exchange(ref cpuStamp, RoomCamera.Clock());
        }
      }
    } catch { }
  }
}

// ====================================================================
// Optional built-in Windows GPU-engine counters. No driver/install/elevation,
// process names, persistent samples, temperature guesses or UI/render-thread I/O.
public sealed class GpuSample {
  public readonly double Level, Stamp;
  public GpuSample(double level, double stamp) { Level=level;Stamp=stamp; }
}
public interface IGpuQuery : IDisposable { bool Read(out double level); }
public sealed class GpuActivity {
  readonly object gate = new object();
  readonly Func<IGpuQuery> open;
  readonly Func<double> clock;
  readonly int period;
  sealed class Run {
    public readonly ManualResetEvent Stop = new ManualResetEvent(false);
    public int Generation;
  }
  Run running;
  bool wanted;
  int generation;
  double retryAt;
  volatile GpuSample latest;
  public GpuSample Latest { get { return latest; } }
  public bool Stopped { get { lock(gate) return running==null; } }
  public GpuActivity() : this(delegate { return new WindowsGpuQuery(); }, RoomCamera.Clock, 1000) { }
  public GpuActivity(Func<IGpuQuery> factory, Func<double> time, int milliseconds) {
    open=factory;clock=time;period=Math.Max(10,milliseconds);
  }
  public void SetDemand(bool need) {
    lock(gate) {
      if(wanted!=need) { generation++;latest=null; }
      wanted=need;
      if(!need) { if(running!=null) running.Stop.Set();return; }
      if(running!=null || clock()<retryAt) return;
      Run owner=new Run();owner.Generation=generation;running=owner;
      Thread thread=new Thread(delegate() { Pump(owner); });
      thread.IsBackground=true;thread.Priority=ThreadPriority.BelowNormal;
      try { thread.Start(); } catch { running=null;owner.Stop.Dispose();retryAt=clock()+30.0; }
    }
  }
  void Pump(Run owner) {
    IGpuQuery query=null;
    try {
      query=open();int failures=0;
      while(!owner.Stop.WaitOne(period)) {
        double level;
        bool valid=query.Read(out level) && !Double.IsNaN(level) && !Double.IsInfinity(level) && level>=0.0 && level<=1.0;
        lock(gate) {
          if(!wanted || running!=owner || generation!=owner.Generation) break;
          latest=valid ? new GpuSample(level,clock()) : null;
        }
        failures=valid ? 0 : failures+1;
        if(failures>=3) throw new InvalidOperationException("GPU counters unavailable");
      }
    } catch { lock(gate) { if(running==owner) latest=null;retryAt=clock()+30.0; } }
    finally {
      try { if(query!=null) query.Dispose(); } catch { }
      lock(gate) { if(running==owner) running=null;owner.Stop.Dispose(); }
    }
  }
}
// Sum process contributions only within the SAME physical GPU engine; then
// take the busiest engine. Parallel engines/adapters never add past 100%.
public sealed class GpuEngineLevels {
  readonly System.Collections.Generic.Dictionary<string,double> engines =
    new System.Collections.Generic.Dictionary<string,double>(StringComparer.OrdinalIgnoreCase);
  public int Count { get { return engines.Count; } }
  public double Peak;
  public void Add(string name, double percent, uint status) {
    if(status>1 || name==null || name.Length>240 || !name.StartsWith("pid_",StringComparison.OrdinalIgnoreCase) ||
       Double.IsNaN(percent) || Double.IsInfinity(percent) || percent<0.0) return;
    int start=name.IndexOf("_luid_",StringComparison.OrdinalIgnoreCase);
    int end=name.IndexOf("_engtype_",StringComparison.OrdinalIgnoreCase);
    if(start<5 || end<=start || name.IndexOf("_phys_",start,StringComparison.OrdinalIgnoreCase)<start ||
       name.IndexOf("_eng_",start,StringComparison.OrdinalIgnoreCase)<start) return;
    string key=name.Substring(start,end-start);double total;
    engines.TryGetValue(key,out total);total=Math.Min(100.0,total+percent);engines[key]=total;
    Peak=Math.Max(Peak,total/100.0);
  }
}
public sealed class WindowsGpuQuery : IGpuQuery {
  [DllImport("pdh.dll",CharSet=CharSet.Unicode,ExactSpelling=true)] static extern uint PdhOpenQueryW(IntPtr source, UIntPtr user, out IntPtr query);
  [DllImport("pdh.dll",CharSet=CharSet.Unicode,ExactSpelling=true)] static extern uint PdhAddEnglishCounterW(IntPtr query, string path, UIntPtr user, out IntPtr counter);
  [DllImport("pdh.dll")] static extern uint PdhCollectQueryData(IntPtr query);
  [DllImport("pdh.dll",CharSet=CharSet.Unicode,ExactSpelling=true)] static extern uint PdhGetFormattedCounterArrayW(IntPtr counter, uint format, ref uint bytes, ref uint count, IntPtr values);
  [DllImport("pdh.dll")] static extern uint PdhCloseQuery(IntPtr query);
  [StructLayout(LayoutKind.Sequential)] struct Value { public uint Status;public double Number; }
  [StructLayout(LayoutKind.Sequential)] struct Item { public IntPtr Name;public Value Data; }
  IntPtr query, counter;
  public WindowsGpuQuery() {
    try {
      if(PdhOpenQueryW(IntPtr.Zero,UIntPtr.Zero,out query)!=0 ||
         PdhAddEnglishCounterW(query,@"\GPU Engine(*)\Utilization Percentage",UIntPtr.Zero,out counter)!=0 ||
         PdhCollectQueryData(query)!=0) throw new InvalidOperationException("GPU counters unavailable");
    } catch { Dispose();throw; }
  }
  public bool Read(out double level) {
    level=0.0;
    if(PdhCollectQueryData(query)!=0) return false;
    uint bytes=0,count=0;
    if(PdhGetFormattedCounterArrayW(counter,0x8200,ref bytes,ref count,IntPtr.Zero)!=0x800007D2u || bytes==0 || bytes>1048576) return false;
    IntPtr data=Marshal.AllocHGlobal((int)bytes);
    try {
      uint capacity=bytes;
      if(PdhGetFormattedCounterArrayW(counter,0x8200,ref bytes,ref count,data)!=0 || bytes>capacity) return false;
      return Decode(data,(int)bytes,(int)count,out level);
    } finally { Marshal.FreeHGlobal(data); }
  }
  public static bool Decode(IntPtr data, int bytes, int count, out double level) {
    level=0.0;int size=Marshal.SizeOf(typeof(Item));
    if(data==IntPtr.Zero || count<=0 || count>4096 || bytes<0 || bytes>1048576 || (long)count*size>bytes) return false;
    long first=data.ToInt64(),last=first+bytes;GpuEngineLevels values=new GpuEngineLevels();
    for(int i=0;i<count;i++) {
      Item item=(Item)Marshal.PtrToStructure(IntPtr.Add(data,i*size),typeof(Item));
      long pointer=item.Name.ToInt64();
      if(pointer<first+(long)count*size || pointer>last-2 || (pointer&1)!=0) continue;
      int length=0,limit=(int)Math.Min(241,(last-pointer)/2);
      while(length<limit && Marshal.ReadInt16(item.Name,length*2)!=0) length++;
      if(length==limit) continue;
      values.Add(Marshal.PtrToStringUni(item.Name,length),item.Data.Number,item.Data.Status);
    }
    level=values.Peak;return values.Count>0;
  }
  public void Dispose() {
    IntPtr old=query;query=counter=IntPtr.Zero;
    if(old!=IntPtr.Zero) PdhCloseQuery(old);
  }
}

// ====================================================================
//  SCREEN SAMPLER  -  average screen colour for the ambient mode.
//  Raw GDI so it needs no System.Drawing reference.
// ====================================================================
public class ScreenCap {
  [DllImport("user32.dll")] static extern IntPtr GetDC(IntPtr h);
  [DllImport("user32.dll")] static extern int ReleaseDC(IntPtr h, IntPtr dc);
  [DllImport("user32.dll")] static extern int GetSystemMetrics(int i);
  [DllImport("gdi32.dll")]  static extern IntPtr CreateCompatibleDC(IntPtr dc);
  [DllImport("gdi32.dll")]  static extern bool DeleteDC(IntPtr dc);
  [DllImport("gdi32.dll")]  static extern IntPtr SelectObject(IntPtr dc, IntPtr o);
  [DllImport("gdi32.dll")]  static extern bool DeleteObject(IntPtr o);
  [DllImport("gdi32.dll")]  static extern bool StretchBlt(IntPtr d, int dx, int dy, int dw, int dh,
                                                          IntPtr s, int sx, int sy, int sw, int sh, int rop);
  [DllImport("gdi32.dll")]  static extern int SetStretchBltMode(IntPtr dc, int mode);
  [DllImport("gdi32.dll")]  static extern IntPtr CreateDIBSection(IntPtr dc, ref BITMAPINFO bmi, uint usage,
                                                                  out IntPtr bits, IntPtr sect, uint off);
  [StructLayout(LayoutKind.Sequential)]
  struct BITMAPINFOHEADER {
    public uint biSize; public int biWidth; public int biHeight;
    public ushort biPlanes; public ushort biBitCount; public uint biCompression;
    public uint biSizeImage; public int biXPelsPerMeter; public int biYPelsPerMeter;
    public uint biClrUsed; public uint biClrImportant;
  }
  [StructLayout(LayoutKind.Sequential)]
  struct BITMAPINFO { public BITMAPINFOHEADER h; public uint c0; }

  const int W = 16, H = 9;
  public volatile int[] Cols = new int[W];    // one colour per column, 0xRRGGBB
  public volatile int Avg = 0;
  public volatile bool Ok = false;
  Thread th; volatile bool run = false;

  public void Start() {
    run = true;
    th = new Thread(new ThreadStart(Pump));
    th.IsBackground = true;
    th.Priority = ThreadPriority.Lowest;
    th.Start();
  }
  public void Stop() {
    run = false;
    try { if (th != null) th.Join(400); } catch { }
    Ok = false;
  }

  void Pump() {
    while (run) {
      try { Grab(); Ok = true; } catch { Ok = false; }
      Thread.Sleep(55);                 // ~18 fps is plenty for ambient
    }
  }

  void Grab() {
    int sw = GetSystemMetrics(0), sh = GetSystemMetrics(1);
    if (sw <= 0 || sh <= 0) return;
    IntPtr screen = GetDC(IntPtr.Zero);
    IntPtr mem = CreateCompatibleDC(screen);
    BITMAPINFO bi = new BITMAPINFO();
    bi.h.biSize = 40; bi.h.biWidth = W; bi.h.biHeight = -H;   // top-down
    bi.h.biPlanes = 1; bi.h.biBitCount = 32; bi.h.biCompression = 0;
    IntPtr bits;
    IntPtr dib = CreateDIBSection(mem, ref bi, 0, out bits, IntPtr.Zero, 0);
    IntPtr old = SelectObject(mem, dib);
    SetStretchBltMode(mem, 4);                                 // HALFTONE
    StretchBlt(mem, 0, 0, W, H, screen, 0, 0, sw, sh, 0x00CC0020);

    int[] cols = new int[W];
    long ar = 0, ag = 0, ab = 0;
    for (int x = 0; x < W; x++) {
      long r = 0, g = 0, b = 0;
      for (int y = 0; y < H; y++) {
        int px = Marshal.ReadInt32(bits, (y * W + x) * 4);
        b += (px & 0xFF); g += ((px >> 8) & 0xFF); r += ((px >> 16) & 0xFF);
      }
      r /= H; g /= H; b /= H;
      cols[x] = (int)((r << 16) | (g << 8) | b);
      ar += r; ag += g; ab += b;
    }
    Cols = cols;
    Avg = (int)(((ar / W) << 16) | ((ag / W) << 8) | (ab / W));

    SelectObject(mem, old);
    DeleteObject(dib);
    DeleteDC(mem);
    ReleaseDC(IntPtr.Zero, screen);
  }
}

'@ -ErrorAction Stop
} catch {
    $msg = $_.Exception.Message
    try {
        # This runs before the main log path is worked out, so repeat the
        # choice here: program folder first, AppData if that fails. Uses
        # $Here, set at the top of the script - $MyInvocation inside a
        # catch block does not reliably refer to the script itself.
        $sd = Join-Path $Here 'logs'
        try { New-Item -ItemType Directory -Force -Path $sd -ErrorAction Stop | Out-Null }
        catch {
            $sd = Join-Path (Join-Path $env:LOCALAPPDATA 'KeyboardLighting') 'logs'
            New-Item -ItemType Directory -Force -Path $sd | Out-Null
        }
        Add-Content -Path (Join-Path $sd 'engine.log') -Encoding UTF8 -ErrorAction SilentlyContinue `
            -Value ('{0}  ERROR  engine failed to compile: {1}' -f (Get-Date).ToString('yyyy-MM-dd HH:mm:ss'), $msg)
    } catch { }
    Write-Host ''
    Write-Host '  The lighting engine could not be compiled.' -ForegroundColor Red
    Write-Host ("  {0}" -f $msg) -ForegroundColor Red
    Write-Host '  This has been written to logs\engine.log.' -ForegroundColor Red
    exit 2
}
}

$HIDGUID='{4d1e55b2-f16f-11cf-88cb-001111000030}'
$INVALID=[IntPtr](-1); $HIDOK=0x00110000
$GENRW=[uint32]3221225472; $GENW=[uint32]1073741824
$SHARERW=[uint32]3; $OPENEXIST=[uint32]3

$U_LAMPCOUNT=0x03; $U_LAMPID=0x21; $U_POSX=0x23; $U_POSY=0x24
$U_REDLVL=0x28; $U_GRNLVL=0x29; $U_BLULVL=0x2A; $U_INTLVL=0x2B
$U_RED=0x51; $U_GREEN=0x52; $U_BLUE=0x53; $U_INTENSITY=0x54; $U_FLAGS=0x55
$U_IDSTART=0x61; $U_IDEND=0x62; $U_AUTONOMOUS=0x71

# ============================================================================
# DISCOVERY  (proven working; unchanged in shape)
# ============================================================================
Say ""
$bannerBar = $Effect; if ($BarEffect) { $bannerBar = $BarEffect }
Say ("AURA-BACKGROUND v16   keyboard={0}  bar={1}  fps={2}" -f $Effect,$bannerBar,$Fps) 'Cyan'
Say ""

# A laptop exposes MANY HID collections on the same VID/PID, and more than
# one of them can declare the Lighting page (0x59). Taking the first match
# picks the wrong collection, so score every candidate and keep the one
# that really carries a LampArray: it must advertise a lamp count, a
# multi-update report and an attributes report.
function Test-LampCandidate([string]$path) {
    $res=[pscustomobject]@{ Ok=$false; Score=0; FeatLen=0 }
    $t=[HidNative]::CreateFileW($path,[uint32]0,$SHARERW,[IntPtr]::Zero,$OPENEXIST,[uint32]0,[IntPtr]::Zero)
    if ($t -eq $INVALID) { return $res }
    $tpp=[IntPtr]::Zero
    if (-not [HidNative]::HidD_GetPreparsedData($t,[ref]$tpp)) {
        [void][HidNative]::CloseHandle($t); return $res
    }
    try {
        $c=New-Object byte[] 64
        if ([HidNative]::HidP_GetCaps($tpp,$c) -ne $HIDOK) { return $res }
        if ([BitConverter]::ToUInt16($c,2) -ne 0x59) { return $res }

        $fl=[int][BitConverter]::ToUInt16($c,8)
        $res.FeatLen=$fl

        # Walk this collection's feature value caps looking for the
        # usages that define a real LampArray.
        # offset 60 = NumberFeatureValueCaps (same offset the main
        # discovery path uses; do not change without checking HIDP_CAPS)
        $nfc=[int][BitConverter]::ToUInt16($c,60)
        if ($nfc -le 0) { return $res }
        $n=[uint16]$nfc; $buf=New-Object byte[] (72*$nfc)
        if ([HidNative]::HidP_GetValueCaps(2,$buf,[ref]$n,$tpp) -ne $HIDOK) { return $res }

        $seen=@{}
        for ($i=0;$i -lt [int]$n;$i++) {
            $o=$i*72
            if ([BitConverter]::ToUInt16($buf,$o) -ne 0x59) { continue }
            $isR=$buf[$o+12]
            $u1=[int][BitConverter]::ToUInt16($buf,$o+56)
            $u2=if ($isR -ne 0) { [int][BitConverter]::ToUInt16($buf,$o+58) } else { $u1 }
            for ($u=$u1; $u -le $u2; $u++) { $seen[$u]=$true }
        }
        $sc=0
        if ($seen.ContainsKey($U_LAMPCOUNT)) { $sc+=4 }   # attributes report
        if ($seen.ContainsKey($U_RED))       { $sc+=3 }   # an update report
        if ($seen.ContainsKey($U_LAMPID))    { $sc+=2 }
        if ($seen.ContainsKey($U_AUTONOMOUS)){ $sc+=2 }   # control report
        if ($seen.ContainsKey($U_POSX))      { $sc+=1 }   # attributes response
        $res.Score=$sc
        # Require at least a lamp count and a colour channel to qualify.
        $res.Ok = ($seen.ContainsKey($U_LAMPCOUNT) -and $seen.ContainsKey($U_RED))
    }
    finally {
        [void][HidNative]::HidD_FreePreparsedData($tpp)
        [void][HidNative]::CloseHandle($t)
    }
    return $res
}

$devPath=$null; $devName=$null; $bestScore=-1
$cands=@()
foreach ($d in (Get-CimInstance Win32_PnPEntity -Filter "PNPDeviceID LIKE 'HID%'" -ErrorAction SilentlyContinue)) {
    $id=$d.PNPDeviceID
    if ([string]::IsNullOrWhiteSpace($id)) { continue }
    $p='\\?\'+$id.Replace('\','#').ToLower()+'#'+$HIDGUID
    $r=Test-LampCandidate $p
    if ($r.Score -gt 0) { $cands+=[pscustomobject]@{Name=$d.Name;Path=$p;Score=$r.Score;Ok=$r.Ok;FeatLen=$r.FeatLen} }
    if ($r.Ok -and $r.Score -gt $bestScore) { $bestScore=$r.Score; $devPath=$p; $devName=$d.Name }
}

if ($cands.Count -gt 1) {
    Say ("  {0} lighting-page collections found; picking the best." -f $cands.Count) 'DarkGray'
    foreach ($c in ($cands | Sort-Object -Property Score -Descending)) {
        $mark=if ($c.Path -eq $devPath) { '->' } else { '  ' }
        Say ("   {0} score {1}  featlen {2}  {3}" -f $mark,$c.Score,$c.FeatLen,$c.Name) 'DarkGray'
    }
}

if (-not $devPath) { Write-Host "  No LampArray HID interface found." -ForegroundColor Red; return }
Say ("  Device: {0}" -f $devName) 'Green'

$h=[HidNative]::CreateFileW($devPath,$GENRW,$SHARERW,[IntPtr]::Zero,$OPENEXIST,[uint32]0,[IntPtr]::Zero)
if ($h -eq $INVALID) { $h=[HidNative]::CreateFileW($devPath,$GENW,$SHARERW,[IntPtr]::Zero,$OPENEXIST,[uint32]0,[IntPtr]::Zero) }
if ($h -eq $INVALID) {
    Write-Host ("  Cannot open device (err {0}). Run PowerShell as Administrator." -f [Runtime.InteropServices.Marshal]::GetLastWin32Error()) -ForegroundColor Red
    return
}

$pp=[IntPtr]::Zero
[void][HidNative]::HidD_GetPreparsedData($h,[ref]$pp)
$caps=New-Object byte[] 64
[void][HidNative]::HidP_GetCaps($pp,$caps)
$featLen=[int][BitConverter]::ToUInt16($caps,8)
$outLen =[int][BitConverter]::ToUInt16($caps,6)

$reports=@{}
function Read-ValueCaps([int]$type,[int]$count) {
    if ($count -le 0) { return }
    $n=[uint16]$count; $buf=New-Object byte[] (72*$count)
    if ([HidNative]::HidP_GetValueCaps($type,$buf,[ref]$n,$script:pp) -ne $script:HIDOK) { return }
    for ($i=0;$i -lt [int]$n;$i++) {
        $o=$i*72
        if ([BitConverter]::ToUInt16($buf,$o) -ne 0x59) { continue }
        $rid=[int]$buf[$o+2]; $rc=[int][BitConverter]::ToUInt16($buf,$o+20)
        $bits=[int][BitConverter]::ToUInt16($buf,$o+18)
        $logicalMax=[int][BitConverter]::ToInt32($buf,$o+44)
        $isR=$buf[$o+12]
        $u1=[int][BitConverter]::ToUInt16($buf,$o+56)
        $u2=if ($isR -ne 0) { [int][BitConverter]::ToUInt16($buf,$o+58) } else { $u1 }
        $key="{0}:{1}" -f $type,$rid
        if (-not $script:reports.ContainsKey($key)) {
            $script:reports[$key]=@{Type=$type;Rid=$rid;Usages=@{};BitSizes=@{};LogicalMax=@{}}
        }
        for ($u=$u1;$u -le $u2;$u++) {
            $script:reports[$key].Usages[$u]=$rc
            $script:reports[$key].BitSizes[$u]=$bits
            $script:reports[$key].LogicalMax[$u]=$logicalMax
        }
    }
}
Read-ValueCaps 2 ([int][BitConverter]::ToUInt16($caps,60))
Read-ValueCaps 1 ([int][BitConverter]::ToUInt16($caps,54))

function Find-Report([int[]]$must,[int[]]$mustNot) {
    foreach ($k in ($script:reports.Keys|Sort-Object)) {
        $r=$script:reports[$k]; $good=$true
        # LampArray reports are Feature reports. Do not hand an Output report
        # to the compiled writer's HidD_SetFeature path just because IDs match.
        if ($r.Type -ne 2) { continue }
        foreach ($m in $must) { if (-not $r.Usages.ContainsKey($m)) { $good=$false;break } }
        if ($good -and $mustNot) { foreach ($m in $mustNot) { if ($r.Usages.ContainsKey($m)) { $good=$false;break } } }
        if ($good) { return $r }
    }
    return $null
}
$rAttr =Find-Report @($U_LAMPCOUNT) @($U_RED)
$rCtrl =Find-Report @($U_AUTONOMOUS) @()
$rRange=Find-Report @($U_IDSTART,$U_IDEND,$U_RED) @()
$rMulti=Find-Report @($U_RED,$U_LAMPID) @($U_IDSTART)
$rReq  =Find-Report @($U_LAMPID) @($U_RED,$U_POSX)
$rResp =Find-Report @($U_POSX) @()

function Rpt-Len($r) { if ($r.Type -eq 2) { return $script:featLen } else { return $script:outLen } }
function New-Rpt($r) { $b=New-Object byte[] (Rpt-Len $r); $b[0]=[byte]$r.Rid; return ,$b }
function Set-Val($r,$buf,[int]$usage,[int]$value) {
    [void][HidNative]::HidP_SetUsageValue($r.Type,0x59,0,[uint16]$usage,[uint32]$value,$script:pp,$buf,[uint32]$buf.Length)
}
function Send-Rpt($r,$buf) {
    if ($r.Type -eq 2) { return [HidNative]::HidD_SetFeature($script:h,$buf,$buf.Length) }
    $w=[uint32]0
    return [HidNative]::WriteFile($script:h,$buf,[uint32]$buf.Length,[ref]$w,[IntPtr]::Zero)
}
function Get-Val($r,$buf,[int]$usage) {
    $v=[uint32]0
    if ([HidNative]::HidP_GetUsageValue($r.Type,0x59,0,[uint16]$usage,[ref]$v,$script:pp,$buf,[uint32]$buf.Length) -ne $script:HIDOK) { return $null }
    return [int]$v
}

$U_MINUPD=0x08
$lampCount=0; $RMAX=255;$GMAX=255;$BMAX=255;$IMAX=255; $minUpdUs=0
if ($rAttr) {
    $b=New-Rpt $rAttr
    if ([HidNative]::HidD_GetFeature($h,$b,$b.Length)) {
        $v=Get-Val $rAttr $b $U_LAMPCOUNT; if ($v) { $lampCount=$v }
        # The device declares how fast it can actually accept updates.
        # Pushing faster than this is what causes visible flicker.
        $v=Get-Val $rAttr $b $U_MINUPD;    if ($v) { $minUpdUs=$v }
    }
}
if ($lampCount -le 0) { $lampCount=16 }

$order=@(0..($lampCount-1))
$posX=New-Object int[] $lampCount
$posY=New-Object int[] $lampCount
for ($i=0;$i -lt $lampCount;$i++) { $posX[$i]=$i*1000; $posY[$i]=0 }
if ($rReq -and $rResp) {
    $pos=New-Object object[] $lampCount
    for ($i=0;$i -lt $lampCount;$i++) {
        $q=New-Rpt $rReq; Set-Val $rReq $q $U_LAMPID $i; [void](Send-Rpt $rReq $q)
        $rb=New-Rpt $rResp; $x=$i*1000; $y=0
        if ([HidNative]::HidD_GetFeature($h,$rb,$rb.Length)) {
            $gx=Get-Val $rResp $rb $U_POSX; if ($null -ne $gx) { $x=$gx }
            $gy=Get-Val $rResp $rb $U_POSY; if ($null -ne $gy) { $y=$gy }
            if ($i -eq 0) {
                $v=Get-Val $rResp $rb $U_REDLVL; if ($v) { $RMAX=$v }
                $v=Get-Val $rResp $rb $U_GRNLVL; if ($v) { $GMAX=$v }
                $v=Get-Val $rResp $rb $U_BLULVL; if ($v) { $BMAX=$v }
                $v=Get-Val $rResp $rb $U_INTLVL; if ($v) { $IMAX=$v }
            }
        }
        $posX[$i]=$x; $posY[$i]=$y
        $pos[$i]=[pscustomobject]@{Idx=$i;X=$x}
    }
    $order=@($pos|Sort-Object X|ForEach-Object{$_.Idx})
}
$RMAX=[Math]::Max(1,$RMAX); $GMAX=[Math]::Max(1,$GMAX)
$BMAX=[Math]::Max(1,$BMAX); $IMAX=[Math]::Max(1,$IMAX)

if ($rCtrl) { $b=New-Rpt $rCtrl; Set-Val $rCtrl $b $U_AUTONOMOUS 0; [void](Send-Rpt $rCtrl $b) }

if ($Restore) {
    if ($rCtrl) { $b=New-Rpt $rCtrl; Set-Val $rCtrl $b $U_AUTONOMOUS 1; [void](Send-Rpt $rCtrl $b)
        Say "  Autonomous mode restored." 'Green' }
    [void][HidNative]::HidD_FreePreparsedData($pp); [void][HidNative]::CloseHandle($h); return
}

# ---- resolve the multi-update byte layout ----
$slots=1; $offId=-1;$offR=-1;$offG=-1;$offB=-1;$offI=-1;$offCnt=-1;$offFlg=-1; $fast=$false
function Probe-Off($r,[int]$usage,[int]$val) {
    $len=Rpt-Len $r
    $b=New-Object byte[] $len; $b[0]=[byte]$r.Rid
    if ([HidNative]::HidP_SetUsageValue($r.Type,0x59,0,[uint16]$usage,[uint32]$val,$script:pp,$b,[uint32]$len) -ne $script:HIDOK) { return -1 }
    $offset=-1
    for ($i=1;$i -lt $len;$i++) {
        if ($b[$i] -eq 0) { continue }
        # A one-bit probe must land on a byte boundary and identify one field.
        if ($b[$i] -ne $val -or $offset -ge 0) { return -1 }
        $offset=$i
    }
    return $offset
}
function Resolve-MultiReport($r) {
    if ($null -eq $r -or $r.Type -ne 2) { return $null }
    # The fast writer stores whole-byte count/flags/RGBI and 16-bit IDs.
    # Refuse incompatible bit fields rather than corrupt adjacent channels.
    $widths=@{3=8;0x55=8;0x21=16;0x51=8;0x52=8;0x53=8;0x54=8}
    foreach ($u in $widths.Keys) {
        if (-not $r.BitSizes.ContainsKey($u) -or $r.BitSizes[$u] -ne $widths[$u]) { return $null }
    }
    $capacity=0
    if ($r.LogicalMax.ContainsKey($U_LAMPCOUNT)) { $capacity=[int]$r.LogicalMax[$U_LAMPCOUNT] }
    return [LampReportLayout]::Resolve(
        (Rpt-Len $r), $capacity,
        (Probe-Off $r $U_LAMPCOUNT 1), (Probe-Off $r $U_FLAGS 1),
        (Probe-Off $r $U_LAMPID 1), (Probe-Off $r $U_RED 1),
        (Probe-Off $r $U_GREEN 1), (Probe-Off $r $U_BLUE 1), (Probe-Off $r $U_INTENSITY 1))
}
$interleaved=$false
$multiLayout=Resolve-MultiReport $rMulti
if ($null -ne $multiLayout) {
    $slots=$multiLayout.Slots; $offCnt=$multiLayout.OffCount; $offFlg=$multiLayout.OffFlags
    $offId=$multiLayout.OffId; $offR=$multiLayout.OffR; $offG=$multiLayout.OffG
    $offB=$multiLayout.OffB; $offI=$multiLayout.OffI; $interleaved=$multiLayout.Interleaved
    $fast=$true
    $kind=if ($interleaved) { 'Interleaved' } else { 'Planar' }
    Say ("  {0} layout, {1} lamps per report (verified descriptor/probes)." -f $kind,$slots) 'DarkGray'
}

# ============================================================================
# COLOUR
# ============================================================================
function ConvertFrom-Hex([string]$hex) {
    $s=$hex.Trim().TrimStart('#')
    if ($s.Length -eq 3) { $s="$($s[0])$($s[0])$($s[1])$($s[1])$($s[2])$($s[2])" }
    if ($s.Length -ne 6) { throw "Bad colour '$hex'. Use #RRGGBB." }
    return ,@([Convert]::ToInt32($s.Substring(0,2),16),
              [Convert]::ToInt32($s.Substring(2,2),16),
              [Convert]::ToInt32($s.Substring(4,2),16))
}

$stops=@()
foreach ($cs in ($Colors -split ',')) { if ($cs.Trim()) { $stops+=,(ConvertFrom-Hex $cs) } }
if ($stops.Count -eq 0) { $stops=@((ConvertFrom-Hex $Color),(ConvertFrom-Hex $Color2)) }
# The palette is cyclic now, so a repeated first/last colour would double up.
if ($stops.Count -gt 2 -and
    $stops[0][0] -eq $stops[-1][0] -and
    $stops[0][1] -eq $stops[-1][1] -and
    $stops[0][2] -eq $stops[-1][2]) {
    $stops=@($stops[0..($stops.Count-2)])
}
if ($stops.Count -eq 1) { $stops=@($stops[0],$stops[0]) }

# ============================================================================
# CUSTOM EFFECT  (stays on the PowerShell path)
# ============================================================================
if ($Custom) {
    if (-not (Test-Path $Custom)) { Write-Host ("  Custom file not found: {0}" -f $Custom) -ForegroundColor Red; return }
    $CustomBlock = [scriptblock]::Create((Get-Content -Raw $Custom)).Invoke() | Select-Object -Last 1
    if ($CustomBlock -is [System.Management.Automation.PSObject]) { $CustomBlock=$CustomBlock.BaseObject }
    if ($CustomBlock -isnot [scriptblock]) {
        Write-Host "  Custom file must end with a scriptblock: { param(`$t,`$N) ... }" -ForegroundColor Red
        return
    }
    Say ("  Custom effect: {0}  (PowerShell path, slower than built-ins)" -f (Split-Path -Leaf $Custom)) 'Yellow'

    $fr=New-Object int[] $lampCount; $fg=New-Object int[] $lampCount; $fb=New-Object int[] $lampCount
    function Convert-Hsv([double]$hd,[double]$s,[double]$v) {
        $hd=$hd%360.0; if ($hd -lt 0) { $hd+=360.0 }
        $c=$v*$s; $x=$c*(1.0-[Math]::Abs((($hd/60.0)%2.0)-1.0)); $m=$v-$c
        switch ([int][Math]::Floor($hd/60.0)) {
            0 {$r=$c;$g=$x;$b=0} 1 {$r=$x;$g=$c;$b=0} 2 {$r=0;$g=$c;$b=$x}
            3 {$r=0;$g=$x;$b=$c} 4 {$r=$x;$g=0;$b=$c} default {$r=$c;$g=0;$b=$x}
        }
        return ,@([int](255*($r+$m)),[int](255*($g+$m)),[int](255*($b+$m)))
    }
    function Set-Zone([int]$slot,[double]$r,[double]$g,[double]$b) {
        if ($slot -lt 0 -or $slot -ge $script:lampCount) { return }
        $q=$slot
        if ($script:Mirror) {
            $half=[int][Math]::Ceiling($script:lampCount/2.0)
            $q=if ($slot -lt $half) { $half-1-$slot } else { $slot-$half }
            if ($q -ge $script:lampCount) { $q=$script:lampCount-1 }
        }
        $i=$script:order[$q]; $k=$script:Brightness
        $rr=[int]($r*$k); $gg=[int]($g*$k); $bb=[int]($b*$k)
        if($rr -lt 0){$rr=0}elseif($rr -gt 255){$rr=255}
        if($gg -lt 0){$gg=0}elseif($gg -gt 255){$gg=255}
        if($bb -lt 0){$bb=0}elseif($bb -gt 255){$bb=255}
        $script:fr[$i]=$rr; $script:fg[$i]=$gg; $script:fb[$i]=$bb
    }
    $mbuf=$null
    if ($fast) { $mbufs=@(); for ($bi=0;$bi -lt [Math]::Ceiling($lampCount/[double]$slots);$bi++) {
        $bb2=New-Object byte[] (Rpt-Len $rMulti); $bb2[0]=[byte]$rMulti.Rid
        $first=$bi*$slots; $n=[Math]::Min($slots,$lampCount-$first); $bb2[$offCnt]=[byte]$n
        for ($s=0;$s -lt $n;$s++) { $lid=$first+$s
            $bb2[$offId+$s*2]=[byte]($lid -band 0xFF); $bb2[$offId+$s*2+1]=[byte](($lid -shr 8) -band 0xFF)
            if ($interleaved) { $bb2[$offI+$s*4]=[byte]$IMAX } else { $bb2[$offI+$s]=[byte]$IMAX } }
        $mbufs+=,$bb2 } }
    $sw=[Diagnostics.Stopwatch]::StartNew()
    $ms=[int](1000/$Fps)
    try {
        while ($true) {
            $t=$sw.Elapsed.TotalSeconds*$Speed
            & $CustomBlock $t $lampCount
            if ($fast) {
                $lastB=$mbufs.Count-1
                for ($bi=0;$bi -le $lastB;$bi++) {
                    $bb2=$mbufs[$bi]; $first=$bi*$slots
                    $n=[Math]::Min($slots,$lampCount-$first)
                    for ($s=0;$s -lt $n;$s++) { $i=$first+$s
                        $st=if ($interleaved) { $s*4 } else { $s }
                        $bb2[$offR+$st]=[byte](($fr[$i]*$RMAX)/255)
                        $bb2[$offG+$st]=[byte](($fg[$i]*$GMAX)/255)
                        $bb2[$offB+$st]=[byte](($fb[$i]*$BMAX)/255) }
                    if ($bi -eq $lastB) { $bb2[$offFlg]=[byte]1 } else { $bb2[$offFlg]=[byte]0 }
                    [void][HidNative]::HidD_SetFeature($h,$bb2,$bb2.Length)
                }
            }
            Start-Sleep -Milliseconds $ms
        }
    } finally {
        if ($rCtrl) { $b=New-Rpt $rCtrl; Set-Val $rCtrl $b $U_AUTONOMOUS 1; [void](Send-Rpt $rCtrl $b) }
        [void][HidNative]::HidD_FreePreparsedData($pp); [void][HidNative]::CloseHandle($h)
    }
    return
}

# ============================================================================
# COMPILED ENGINE PATH
# ============================================================================
if (-not $fast) {
    Write-Host "  Could not resolve the multi-update report layout." -ForegroundColor Red
    Write-Host "" -ForegroundColor Red
    Write-Host "  Diagnostic detail:" -ForegroundColor Yellow
    Write-Host ("    feature report length : {0}" -f $featLen)
    Write-Host ("    output report length  : {0}" -f $outLen)
    Write-Host ("    lamp count            : {0}" -f $lampCount)
    if ($rMulti) {
        Write-Host ("    multi-update report   : id {0}, type {1}, len {2}" -f $rMulti.Rid,$rMulti.Type,(Rpt-Len $rMulti))
        Write-Host ("    slots (red count)     : {0}" -f $slots)
        Write-Host ("    expected len for spec : {0}" -f (3 + $slots*2 + $slots*4))
        Write-Host ("    probed offsets        : cnt={0} flg={1} id={2} r={3} g={4} b={5} i={6}" -f `
                    $offCnt,$offFlg,$offId,$offR,$offG,$offB,$offI)
    } else {
        Write-Host "    multi-update report   : NOT FOUND" -ForegroundColor Red
    }
    Write-Host ("    reports discovered    : {0}" -f (($reports.Keys | Sort-Object) -join ', '))
    Write-Host ""
    Write-Host "  Copy the lines above and send them to me." -ForegroundColor Yellow
    [void][HidNative]::HidD_FreePreparsedData($pp); [void][HidNative]::CloseHandle($h)
    return
}

# Build the "autonomous mode off" report now, while the preparsed data is
# still valid, so the engine can re-send it on its own handle.
$ctrlOffBuf = $null
if ($rCtrl) {
    $ctrlOffBuf = New-Rpt $rCtrl
    Set-Val $rCtrl $ctrlOffBuf $U_AUTONOMOUS 0
}

# PowerShell's handle is no longer needed; the engine opens its own.
[void][HidNative]::HidD_FreePreparsedData($pp)
[void][HidNative]::CloseHandle($h)

$eng = New-Object LampEngine
$eng.DevicePath = $devPath
$eng.LampCount  = $lampCount
$eng.Order      = [int[]]$order
$eng.ReportId   = $rMulti.Rid
$eng.Slots      = $slots
$eng.ReportLen  = (Rpt-Len $rMulti)
$eng.CtrlOff    = $ctrlOffBuf

# Own the HID endpoint outright when nothing else already holds it. The engine
# still falls back to a shared open, so this can only ever add ownership, never
# lose the lighting. KBL_EXCLUSIVE_LOCK=0 opts out without a rebuild.
$eng.WantExclusiveLock = -not ($env:KBL_EXCLUSIVE_LOCK -eq '0')

# Animation time follows elapsed seconds, not a count of delivered frames.
# KBL_FIXED_STEP=1 explicitly opts into the old nominal-stride behavior.
$eng.FixedStep = ($env:KBL_FIXED_STEP -eq '1')

# --- optional data sources -------------------------------------------
# Only started when an effect actually needs them, so the idle cost of a
# plain gradient stays exactly what it was.
$script:Sys = New-Object SysInfo
$script:Sys.Poll()
$eng.Sys = $script:Sys
$script:Audio  = $null
$script:Screen = $null

function Need-Audio  { param($e) return @('spectrum','vumeter','beat','pulsebass') -contains $e }
function Need-Screen { param($e) return ($e -eq 'ambient') }

# Either group can demand a source, so decide from both at once.
function Sync-Sources2 {
    param([bool]$wantAudio, [bool]$wantScreen)
    if ($script:Audio -and $script:Audio.Stopped) {
        $script:Audio.Stop(); $eng.Audio = $null; $script:Audio = $null
    }
    if ($wantAudio) {
        if (-not $script:Audio) {
            $script:Audio = New-Object AudioCap
            if ($script:Audio.Start()) {
                $eng.Audio = $script:Audio
                Say "  Playback monitor: all active output devices (no microphone)" 'DarkGray'
            } else {
                Say ("  Audio capture failed: " + $script:Audio.Err) 'Yellow'
                $script:Audio.Stop()
                if ($script:Audio.Stopped) { $script:Audio = $null }
            }
        }
    } elseif ($script:Audio) {
        $eng.Audio = $null
        if ($script:Audio.Status -ne 'stopping') { $script:Audio.Stop() }
        if ($script:Audio.Stopped) { $script:Audio = $null }
    }

    if ($wantScreen) {
        if (-not $script:Screen) {
            $script:Screen = New-Object ScreenCap
            $script:Screen.Start()
            $eng.Screen = $script:Screen
            Say "  Screen sampling: on" 'DarkGray'
        }
    } elseif ($script:Screen) {
        $script:Screen.Stop(); $eng.Screen = $null; $script:Screen = $null
    }
}

function Sync-Sources {
    param($tok)
    Sync-Sources2 (Need-Audio $tok) (Need-Screen $tok)
}
$eng.Interleaved = $interleaved
$eng.Equalise   = ($Equalise -eq 'on')
$eng.OffCount   = $offCnt
$eng.OffFlags   = $offFlg
$eng.OffId      = $offId
$eng.OffR       = $offR
$eng.OffG       = $offG
$eng.OffB       = $offB
$eng.OffI       = $offI
$eng.MaxR       = $RMAX
$eng.MaxG       = $GMAX
$eng.MaxB       = $BMAX
$eng.MaxI       = $IMAX
$eng.Effect     = $Effect
$eng.Speed      = $Speed
$eng.Brightness = $Brightness

# Configure the safety ceiling once; live requests never overwrite this cap.
function Set-UpdateSchedule {
    param($engine,[int]$requested,[int]$minimumUs)
    $cap=250
    if ($minimumUs -gt 0) {
        $reported=[int][Math]::Floor(1000000.0 / $minimumUs)
        if ($reported -ge 1) { $cap=$reported }
    }
    $engine.DeviceFpsCap=$cap
    $engine.RequestedFps=$requested
    $engine.Fps=[Math]::Min($requested,$cap)
}
Set-UpdateSchedule $eng $Fps $minUpdUs
Say ("  Update target {0}/s, scheduled {1}/s (device min interval {2} us)." -f $Fps, $eng.Fps, $minUpdUs) 'Gray'

# Gap between the batched reports of one frame. Back-to-back control transfers
# can share a 1 ms USB frame and the EC can drop one, which shows up as the
# deck missing frames while the bar keeps up. KBL_REPORT_PACE_US tunes it
# without a rebuild; 0 turns pacing off.
$paceUs = 1000
if ($env:KBL_REPORT_PACE_US -match '^\d+$') { $paceUs = [int]$env:KBL_REPORT_PACE_US }
if ($paceUs -gt 20000) { $paceUs = 20000 }
$eng.ReportPaceUs = $paceUs
Say ("  Report pacing {0} us between the {1} transfers of each frame." -f `
     $paceUs, [Math]::Ceiling($lampCount/[double]$slots)) 'Gray'

# The colour range the DEVICE reported, read from lamp 0 and applied to all of
# them. Worth stating out loud because it settles an argument the timings never
# can: if the deck only accepts a handful of levels per channel then no frame
# rate or pacing will make a gradient smooth, and the trade-off moves to the
# panel's Smooth colour toggle instead. It also decides whether UseDither turns
# itself on, and on four big zones that carry the same colour dithering reads
# as a lockstep shimmer rather than as extra depth.
Say ("  Device colour range R{0} G{1} B{2} I{3}; temporal dither {4}." -f `
     $RMAX, $GMAX, $BMAX, $IMAX, $(if ($eng.UseDither) { 'ON' } else { 'off' })) 'Gray'

# ---- where each zone sits, as a number the effects can travel along ----
#
# -Layout across : left-to-right only. Zones stacked at the same X (the
#                  light-bar corners) therefore all share a colour.
# -Layout loop   : distance walked around the CHASSIS PERIMETER. This is
#                  what makes a gradient actually circle the light bar
#                  instead of flashing the whole bar at once.
$xs = @($order | ForEach-Object { $posX[$_] })
$ys = @($order | ForEach-Object { $posY[$_] })
$xmin = ($xs | Measure-Object -Minimum).Minimum
$xmax = ($xs | Measure-Object -Maximum).Maximum
$ymin = ($ys | Measure-Object -Minimum).Minimum
$ymax = ($ys | Measure-Object -Maximum).Maximum
$spanX = $xmax - $xmin
$spanY = $ymax - $ymin

$sp = New-Object double[] $lampCount

# Both layouts are always computed so the control panel can switch between
# them live without restarting the engine.
$spAcross = New-Object double[] $lampCount
for ($s=0; $s -lt $lampCount; $s++) {
    if ($spanX -gt 0) { $spAcross[$s] = ($xs[$s] - $xmin) / [double]$spanX }
    elseif ($lampCount -gt 1) { $spAcross[$s] = $s / [double]($lampCount-1) }
    else { $spAcross[$s] = 0.0 }
}

$spLoop = $null
if ($spanX -gt 0 -and $spanY -gt 0) {
    $perimA = 2.0 * ($spanX + $spanY)
    $innerA = 0.12 * [Math]::Min($spanX, $spanY)
    $spLoop = New-Object double[] $lampCount
    for ($s=0; $s -lt $lampCount; $s++) {
        $x = $xs[$s] - $xmin
        $y = $ys[$s] - $ymin
        $dT = $y; $dB = $spanY - $y; $dL = $x; $dR = $spanX - $x
        $mm = [Math]::Min([Math]::Min($dT,$dB),[Math]::Min($dL,$dR))
        if     ($mm -gt $innerA) { $spLoop[$s] = $x / $perimA }
        elseif ($mm -eq $dT)     { $spLoop[$s] = $x / $perimA }
        elseif ($mm -eq $dR)     { $spLoop[$s] = ($spanX + $y) / $perimA }
        elseif ($mm -eq $dB)     { $spLoop[$s] = ($spanX + $spanY + ($spanX - $x)) / $perimA }
        else                     { $spLoop[$s] = ($spanX + $spanY + $spanX + ($spanY - $y)) / $perimA }
    }
}

if ($Layout -eq 'loop' -and $spanX -gt 0 -and $spanY -gt 0) {
    # Walk the rectangle clockwise from the top-left corner.
    $perim = 2.0 * ($spanX + $spanY)
    $d = New-Object double[] $lampCount
    # Zones sitting well inside the rectangle are the keyboard deck, not the
    # light bar. Nearest-edge would scatter that row around the loop, so
    # project interior zones onto the top edge by X and keep the row intact.
    $inner = 0.12 * [Math]::Min($spanX, $spanY)
    for ($s=0; $s -lt $lampCount; $s++) {
        $x = $xs[$s] - $xmin
        $y = $ys[$s] - $ymin
        $dTop = $y; $dBot = $spanY - $y; $dLeft = $x; $dRight = $spanX - $x
        $m = [Math]::Min([Math]::Min($dTop,$dBot),[Math]::Min($dLeft,$dRight))
        if     ($m -gt $inner)  { $d[$s] = $x }                                      # interior
        elseif ($m -eq $dTop)   { $d[$s] = $x }
        elseif ($m -eq $dRight) { $d[$s] = $spanX + $y }
        elseif ($m -eq $dBot)   { $d[$s] = $spanX + $spanY + ($spanX - $x) }
        else                    { $d[$s] = $spanX + $spanY + $spanX + ($spanY - $y) }
    }
    for ($s=0; $s -lt $lampCount; $s++) { $sp[$s] = $d[$s] / $perim }
    Say "  Layout: loop (gradient travels around the chassis)." 'DarkGray'
}
else {
    for ($s=0; $s -lt $lampCount; $s++) {
        if ($spanX -gt 0) { $sp[$s] = ($xs[$s] - $xmin) / [double]$spanX }
        else {
            $sp[$s] = if ($lampCount -gt 1) { $s / [double]($lampCount-1) } else { 0.0 }
        }
    }
    if ($Layout -eq 'loop') { Say "  Layout: loop requested but zones are in a line; using across." 'Yellow' }
}
$eng.SlotPos       = $sp
$eng.SlotPosAcross = $spAcross

# ---- split the lamps into deck and light bar -------------------------
# A zone well inside the chassis rectangle is a keyboard-deck key; one
# hugging an edge is part of the light bar. Same interior test the loop
# layout already uses, so the two always agree.
$deckIdx = New-Object System.Collections.ArrayList
$barIdx  = New-Object System.Collections.ArrayList
if ($spanX -gt 0 -and $spanY -gt 0) {
    $innerSplit = 0.12 * [Math]::Min($spanX, $spanY)
    for ($s = 0; $s -lt $lampCount; $s++) {
        $x = $xs[$s] - $xmin
        $y = $ys[$s] - $ymin
        $mm = [Math]::Min([Math]::Min($y, ($spanY - $y)), [Math]::Min($x, ($spanX - $x)))
        if ($mm -gt $innerSplit) { [void]$deckIdx.Add($s) } else { [void]$barIdx.Add($s) }
    }
}
# If the geometry does not separate (some firmware reports everything on
# one line), fall back to a single group so nothing breaks.
if ($deckIdx.Count -eq 0 -or $barIdx.Count -eq 0) {
    $deckIdx = New-Object System.Collections.ArrayList
    for ($s = 0; $s -lt $lampCount; $s++) { [void]$deckIdx.Add($s) }
    $barIdx = New-Object System.Collections.ArrayList
}

function New-Zone {
    # $UseListOrder: take the travel order straight from the order the
    # members were listed in, rather than from the geometry the driver
    # worked out. This is what makes a hand-written ring order in
    # zonemap.json actually do something - without it the members were
    # reordered by their computed positions and the list was ignored.
    param([string]$Name, $Members, [switch]$UseListOrder)
    $z = New-Object Zone
    $z.Name = $Name
    $z.Idx  = [int[]]@($Members)
    $n = $z.Idx.Length
    if ($n -eq 0) { return $z }

    if ($UseListOrder) {
        # Spread evenly along the sequence given. On a ring the last lamp
        # must not land on 1.0 - it sits one step before the seam, so the
        # pattern carries on round instead of snapping back.
        $acrL = New-Object double[] $n
        $lopL = New-Object double[] $n
        for ($k = 0; $k -lt $n; $k++) {
            if ($n -gt 1) { $acrL[$k] = $k / [double]($n - 1) } else { $acrL[$k] = 0.0 }
            $lopL[$k] = $k / [double]$n
        }
        $z.PosAcross = $acrL
        $z.PosLoop   = $lopL
        $z.Pos       = $acrL
        $z.Alloc()
        return $z
    }

    # Re-normalise both travel maps so each group spans a full 0..1 on its
    # own. Without this the deck would only ever use the 0.05..0.23 slice
    # of a gradient and look almost static.
    $acr = New-Object double[] $n
    $lop = New-Object double[] $n
    $aVals = @(); $lVals = @()
    foreach ($m in $z.Idx) { $aVals += $spAcross[$m]; if ($spLoop) { $lVals += $spLoop[$m] } else { $lVals += $spAcross[$m] } }
    $aMin = ($aVals | Measure-Object -Minimum).Minimum
    $aMax = ($aVals | Measure-Object -Maximum).Maximum
    $lMin = ($lVals | Measure-Object -Minimum).Minimum
    $lMax = ($lVals | Measure-Object -Maximum).Maximum
    for ($k = 0; $k -lt $n; $k++) {
        if ($aMax -gt $aMin) { $acr[$k] = ($aVals[$k] - $aMin) / ($aMax - $aMin) }
        elseif ($n -gt 1)    { $acr[$k] = $k / [double]($n - 1) }
        else                 { $acr[$k] = 0.0 }
        # The loop map is a CLOSED ring: the first and last lamps are
        # physically next to each other at the seam. Stretching them to
        # exactly 0 and 1 puts them at opposite ends of the gradient, so
        # the pattern ran 0..1 across the bar and then snapped back -
        # which made the first colour appear to last far longer than the
        # second. Normalise over the full ring instead, leaving one step
        # of room for the seam so the pattern carries on around evenly.
        if ($lMax -gt $lMin -and $n -gt 1) {
            $lSpan = ($lMax - $lMin) * $n / [double]($n - 1)
            $lop[$k] = ($lVals[$k] - $lMin) / $lSpan
        }
        elseif ($n -gt 1)    { $lop[$k] = $k / [double]$n }
        else                 { $lop[$k] = 0.0 }
    }
    $z.PosAcross = $acr
    $z.PosLoop   = $lop
    $z.Pos       = $acr
    $z.Alloc()
    return $z
}

# A correction saved by Zones.ps1 wins over automatic detection. This is
# the escape hatch for a machine whose zones are grouped or ordered wrongly.
$zoneMapFile = Join-Path $env:LOCALAPPDATA 'KeyboardLighting\zonemap.json'
$zoneRingOverride = $null
$zoneOrderFromUser = $false
$barListOrder = $false
if (Test-Path $zoneMapFile) {
    try {
        $zm = Get-Content $zoneMapFile -Raw | ConvertFrom-Json
        $okK = @(); $okB = @()
        foreach ($v in @($zm.Kbd)) { $iv = [int]$v; if ($iv -ge 0 -and $iv -lt $lampCount) { $okK += $iv } }
        foreach ($v in @($zm.Bar)) { $iv = [int]$v; if ($iv -ge 0 -and $iv -lt $lampCount) { $okB += $iv } }
        # Ignore a map that would leave nothing to light, or double up a zone.
        $both = @($okK) + @($okB)
        $uniq = @($both | Select-Object -Unique)
        if ($both.Count -gt 0 -and $both.Count -eq $uniq.Count) {
            $deckIdx = New-Object System.Collections.ArrayList
            foreach ($v in $okK) { [void]$deckIdx.Add($v) }
            $barIdx = New-Object System.Collections.ArrayList
            foreach ($v in $okB) { [void]$barIdx.Add($v) }
            if ($null -ne $zm.BarRing) { $zoneRingOverride = [bool]$zm.BarRing }
            $zoneOrderFromUser = $true
            Say "  Using your saved zone map (Zones.ps1). Delete zonemap.json to go back." 'Yellow'
        } else {
            Say "  Saved zone map looks wrong (empty or repeated zones); ignoring it." 'Yellow'
        }
    } catch {
        Say "  Could not read zonemap.json; ignoring it." 'Yellow'
    }
}

# The firmware's reported coordinates for the light bar do not describe
# the real strip: ordering by them puts lamps that are physically next to
# each other at opposite ends, so a pattern jumps about instead of
# travelling. Measured against the true order on this hardware, the
# firmware's own path is 1.8x shorter than reality - it is not a
# description of the bar at all.
#
# Real two-sided bars run up one side and back down the other, with the
# two sides interleaved in the numbering. Use that unless the user has
# saved their own order.
if (-not $zoneOrderFromUser -and $barIdx.Count -gt 3) {
    # One side carries the odd offsets, the other the even ones. Run up the
    # first side, then back down the second. The lowest-numbered lamp is the
    # LAST stop on the way back, not the first: it sits next to the start, so
    # putting it first would make the return leg climb 4 -> 14 before
    # descending, which is not how the strip runs.
    $sorted = @($barIdx | Sort-Object)
    $loB = $sorted[0]
    $sideA = @($sorted | Where-Object { ($_ - $loB) % 2 -eq 1 })
    $sideB = @($sorted | Where-Object { ($_ - $loB) % 2 -eq 0 } | Sort-Object -Descending)
    $ringOrder = @($sideA + $sideB)
    if ($ringOrder.Count -eq $barIdx.Count) {
        $barIdx = New-Object System.Collections.ArrayList
        foreach ($v in $ringOrder) { [void]$barIdx.Add([int]$v) }
        $barListOrder = $true
        Say ("  Light bar path: " + ($ringOrder -join ' ')) 'DarkGray'
    }
}

$zDeck = New-Zone 'deck' $deckIdx -UseListOrder:$zoneOrderFromUser
$zBar  = New-Zone 'bar'  $barIdx  -UseListOrder:($zoneOrderFromUser -or $barListOrder)

if ($barIdx.Count -gt 0) { $eng.Groups = [Zone[]]@($zDeck, $zBar) }
else                     { $eng.Groups = [Zone[]]@($zDeck) }
Say ("  Groups: keyboard {0} zones, light bar {1} zones." -f $deckIdx.Count, $barIdx.Count) 'DarkGray'

if ($spLoop) { $eng.SlotPosLoop = $spLoop } else { $eng.SlotPosLoop = $spAcross }
$eng.Mirror     = [bool]$Mirror
$eng.Reverse    = [bool]$Reverse
$eng.PalR       = [int[]]@($stops | ForEach-Object { $_[0] })
$eng.PalG       = [int[]]@($stops | ForEach-Object { $_[1] })
$eng.PalB       = [int[]]@($stops | ForEach-Object { $_[2] })

# ---- seed each group ------------------------------------------------
# Bar settings fall back to the keyboard's when not given, so a plain
# command line behaves exactly like it did before groups existed.
$palR = [int[]]@($stops | ForEach-Object { $_[0] })
$palG = [int[]]@($stops | ForEach-Object { $_[1] })
$palB = [int[]]@($stops | ForEach-Object { $_[2] })

function Parse-Stops {
    param([string]$csv)
    if (-not $csv) { return $null }
    $out = @()
    foreach ($tok in ($csv -split ',')) {
        $t = $tok.Trim()
        if (-not $t) { continue }
        try { $out += ,(ConvertFrom-Hex $t) } catch { }
    }
    if ($out.Count -eq 0) { return $null }
    return $out
}

# Relative band widths, as a CSV of numbers matching the colour count.
# Anything unparseable, negative, or the wrong length is dropped and the
# zone falls back to even bands.
function Parse-Widths {
    param([string]$csv, [int]$want)
    if (-not $csv) { return $null }
    $out = @()
    foreach ($tok in ($csv -split ',')) {
        $t = $tok.Trim()
        if (-not $t) { continue }
        $v = 0.0
        if (-not [double]::TryParse($t, [ref]$v)) { return $null }
        if ($v -lt 0) { $v = 0.0 }
        $out += $v
    }
    if ($out.Count -ne $want) { return $null }
    $sum = 0.0; foreach ($v in $out) { $sum += $v }
    if ($sum -le 0) { return $null }
    return [double[]]$out
}

function Seed-Zone {
    param($z, $eff, $spd, $brt, $mir, $rev, $equ, $lay, $stopsIn, $on, $widthsIn)
    if ($z.Idx.Length -eq 0) { return }
    $z.Effect     = $eff
    $z.Speed      = [double]$spd
    $z.Brightness = [double]$brt
    $z.Mirror     = [bool]$mir
    $z.Reverse    = [bool]$rev
    $z.Equalise   = ($equ -eq 'on')
    $z.Enabled    = [bool]$on
    $z.Loop       = ($lay -eq 'loop')
    if ($z.Loop -and $z.PosLoop) { $z.Pos = $z.PosLoop } else { $z.Pos = $z.PosAcross }
    if ($stopsIn) {
        $z.PalR = [int[]]@($stopsIn | ForEach-Object { $_[0] })
        $z.PalG = [int[]]@($stopsIn | ForEach-Object { $_[1] })
        $z.PalB = [int[]]@($stopsIn | ForEach-Object { $_[2] })
    } else {
        $z.PalR = $palR; $z.PalG = $palG; $z.PalB = $palB
    }
    $z.PalW = Parse-Widths $widthsIn $z.PalR.Length
}

if ($Master -lt 0) { $Master = 0.0 }
if ($Master -gt 1) { $Master = 1.0 }

# keyboard deck
Seed-Zone $zDeck $Effect $Speed $Brightness $Mirror $Reverse $Equalise $Layout $null (-not $KbdOff) $Widths

# light bar: use its own switches where supplied
$barEff = $Effect;     if ($BarEffect)              { $barEff = $BarEffect }
$barSpd = $Speed;      if ($BarSpeed      -gt 0)    { $barSpd = $BarSpeed }
$barBrt = $Brightness; if ($BarBrightness -ge 0)    { $barBrt = $BarBrightness }
$barEqu = $Equalise;   if ($BarEqualise)            { $barEqu = $BarEqualise }
$barLay = $Layout;     if ($BarLayout)              { $barLay = $BarLayout }
$barStops = Parse-Stops $BarColors
$barWid = $Widths; if ($BarWidths) { $barWid = $BarWidths }
Seed-Zone $zBar $barEff $barSpd $barBrt ($BarMirror.IsPresent) ($BarReverse.IsPresent) $barEqu $barLay $barStops (-not $BarOff) $barWid

# A saved zone map is the user telling us the real shape of their hardware,
# so it wins over the panel's Wrap-around box. This has to run after
# Seed-Zone, which sets Loop from -BarLayout and would otherwise wipe it.
# Only apply saved ring override when no explicit -BarLayout was requested
if ($null -ne $zoneRingOverride -and -not $PSBoundParameters.ContainsKey('BarLayout')) {
    $zBar.Loop = $zoneRingOverride
    if ($zBar.Loop -and $zBar.PosLoop) { $zBar.Pos = $zBar.PosLoop } else { $zBar.Pos = $zBar.PosAcross }
    Say ("  Light bar ring: {0} (from your saved zone map)." -f $(if ($zBar.Loop) { 'on' } else { 'off' })) 'Yellow'
}

function Read-OutputBalance {
    param($block, $fallback)
    # Missing/invalid members preserve the current complete snapshot. A legacy
    # theme or a brightness-only write must not silently reset calibration.
    $values = @(100,100,100)
    if ($null -ne $fallback) { $values = @($fallback.Red,$fallback.Green,$fallback.Blue) }
    $keys = @('WhiteRed','WhiteGreen','WhiteBlue')
    for ($c=0; $c -lt 3; $c++) {
        $value=0
        if ($null -ne $block -and $null -ne $block.($keys[$c]) -and
            [int]::TryParse([string]$block.($keys[$c]),[ref]$value) -and $value -ge 0 -and $value -le 100) {
            $values[$c]=$value
        }
    }
    return New-Object OutputBalance($values[0],$values[1],$values[2])
}

# Legacy Tray/manual starts also retain saved calibration. Explicit native/CLI
# gains win. Read only these six fields; never change effects or grant inputs.
function Set-StartupOutputBalance {
    param($zones, [string]$path, $overrides)
    $saved=$null
    try { $saved=Get-Content $path -Raw -ErrorAction Stop | ConvertFrom-Json } catch { }
    $blocks=@($saved.Kbd,$saved.Bar)
    for ($z=0; $z -lt [Math]::Min(2,$zones.Count); $z++) {
        $point=Read-OutputBalance $blocks[$z] $null
        $values=@($point.Red,$point.Green,$point.Blue)
        $keys=@('WhiteRed','WhiteGreen','WhiteBlue')
        for ($c=0; $c -lt 3; $c++) {
            $key=$(if ($z -eq 1) { 'Bar' } else { '' })+$keys[$c]
            if ($null -ne $overrides -and $overrides.ContainsKey($key)) { $values[$c]=$overrides[$key] }
        }
        $zones[$z].Balance=New-Object OutputBalance($values[0],$values[1],$values[2])
    }
}
Set-StartupOutputBalance @($zDeck,$zBar) (Join-Path $env:LOCALAPPDATA 'KeyboardLighting\panel.json') $PSBoundParameters

function Set-StartupPreferences {
    param($engine, $zones, [string]$steady)
    foreach ($z in $zones) { $z.SoftBlend = ($steady -ne 'off') }
    $engine.DitherMode = if ($steady -eq 'on') { 0 } elseif ($steady -eq 'off') { 1 } else { -1 }
}
foreach ($z in @($zDeck, $zBar)) { $z.Master = [double]$Master }
# Restore BEFORE the first render frame, not only on a later theme timestamp.
Set-StartupPreferences $eng @($zDeck, $zBar) $Smooth

# The panel draws the accepted rendered palette before hardware correction,
# not a reproduction of the effect. Set before anything drives the device
# so Blank()/Solid() and the very first frames are all published.
$frameFile = Join-Path $env:LOCALAPPDATA 'KeyboardLighting\frame.txt'
try {
    $fd = Split-Path -Parent $frameFile
    if (-not (Test-Path $fd)) { New-Item -ItemType Directory -Force -Path $fd | Out-Null }
    $eng.FramePath  = $frameFile
    $eng.LayoutPath = Join-Path $fd 'layout.txt'
    $eng.FrameHz    = 20
} catch { }

# ---- hand over from an engine that is still alive ---------------------
# Two engines pushing frames at the same keyboard is contention that no
# host-side timing can fix: each runs its own 60 fps loop and the deck shows
# both, which reads as visible stepping, while the twelve bar lamps average the
# interleaving out and still look smooth. That is the reported symptom, and the
# log backs it up - an exclusive open refused, "lock SHARED, fallbacks 1", with
# an older engine still writing.
#
# The panel stops its own engine before starting another, but an update, a crash
# or a second launch can leave one behind, and the engine only ever OVERWROTE
# engine.pid without reading it, so it never knew. Ask the previous one to stop
# and wait for it here, before taking the device, so the exclusive open below
# has a real chance of succeeding.
#
# One-shot diagnostics deliberately skip this: they must never tear down the
# engine the owner is actually using. Write-Log does not exist yet this early,
# so anything worth logging is queued and written once the log is open.
$script:StartupWarns = @()
$script:PrevEngineStoodDown = $false
if (-not ($Restore -or ($ZoneTest -ne '') -or $ChaseTest)) {
    $prevPidFile = Join-Path $env:LOCALAPPDATA 'KeyboardLighting\engine.pid'
    $prevPid = 0
    try {
        if (Test-Path $prevPidFile) {
            $praw = (Get-Content $prevPidFile -Raw -ErrorAction SilentlyContinue)
            if ($praw) { $praw = $praw.Trim() }
            if ($praw -match '^\d+$') { $prevPid = [int]$praw }
        }
    } catch { }
    if ($prevPid -gt 0 -and $prevPid -ne $PID) {
        $prevProc = $null
        try { $prevProc = [System.Diagnostics.Process]::GetProcessById($prevPid) } catch { $prevProc = $null }
        if ($prevProc) {
            Say ("  A previous lighting engine (pid {0}) is still running; asking it to stop." -f $prevPid) 'Yellow'
            $prevFlag = Join-Path $env:LOCALAPPDATA 'KeyboardLighting\stop.flag'
            try { Set-Content -Path $prevFlag -Value '1' -Encoding ASCII -ErrorAction SilentlyContinue } catch { }
            $prevDeadline = [DateTime]::UtcNow.AddMilliseconds(2500)
            while ([DateTime]::UtcNow -lt $prevDeadline) {
                try { if ($prevProc.HasExited) { break } } catch { break }
                Start-Sleep -Milliseconds 50
            }
            $prevGone = $true
            try { $prevGone = $prevProc.HasExited } catch { $prevGone = $true }
            # Clear it here. The main loop below polls this same file, and if it
            # were left behind this engine would immediately stop itself.
            try { Remove-Item $prevFlag -Force -ErrorAction SilentlyContinue } catch { }
            if ($prevGone) {
                $script:PrevEngineStoodDown = $true
                $script:StartupWarns += ("previous engine pid {0} was still alive at startup; it stopped on request" -f $prevPid)
            } else {
                $script:StartupWarns += ("previous engine pid {0} did NOT stop within 2.5s - two engines are writing to the keyboard, run Restart.bat" -f $prevPid)
            }
        }
    }
}

if (-not $eng.Open()) {
    Write-Host ("  Engine could not open the device. {0}" -f $eng.LastError) -ForegroundColor Red
    Write-Host "  Run PowerShell as Administrator." -ForegroundColor Red
    return
}

Say ("  {0} zones, {1} per transfer, {2} transfers/frame, {3} colours (cyclic)" -f `
     $lampCount, $slots, [Math]::Ceiling($lampCount/[double]$slots), $stops.Count) 'Green'

if ($eng.ExclusiveLock) {
    Say '  Device owned exclusively - nothing else can write frames over ours.' 'DarkGray'
} else {
    Say '  Device opened SHARED: another program already holds it and can write' 'Yellow'
    Say '  frames over ours at any time, which on its own makes the deck step.' 'Yellow'
    Say '  Close Armoury Crate / ASUS lighting services, or KBL_EXCLUSIVE_LOCK=0.' 'Yellow'

    # Name the likely culprit instead of leaving it to guesswork. Process NAMES
    # only, and no process-table WMI query on purpose: enumerating command
    # lines can hang for seconds after a sleep/wake or during a Windows Update,
    # and this sits on the startup path of the thing that is supposed to make
    # the keyboard behave. Our own previous instance is already accounted for above through
    # engine.pid, so whatever still holds the device here is somebody else's.
    # This runs once, only on the path that already means something is wrong,
    # and every part of it is optional: failing to enumerate must never stop
    # the lighting from starting.
    $rivals = @()
    foreach ($n in 'ArmouryCrate','ArmouryCrate.Service','LightingService',
                   'ASUSLiveUpdate','ATKOSD2','GHelper','OpenRGB','SignalRGB') {
        try { if (Get-Process -Name $n -ErrorAction SilentlyContinue) { $rivals += $n } } catch { }
    }
    if ($rivals.Count -gt 0) {
        Say ("  Also running: {0}. Close these, then restart the lighting." -f ($rivals -join ', ')) 'Yellow'
        $script:StartupWarns += ('vendor lighting processes running while the device was shared: ' + ($rivals -join ', '))
    } elseif ($script:PrevEngineStoodDown) {
        Say '  A previous engine was stopped, yet the device is still shared.' 'Yellow'
        Say '  Run Restart.bat to force-stop every instance and start one clean.' 'Yellow'
        $script:StartupWarns += 'the device was still shared after the previous engine stopped - run Restart.bat'
    } else {
        Say '  No known lighting software found, so a stale engine is likely.' 'Yellow'
        Say '  Run Restart.bat to force-stop every instance and start one clean.' 'Yellow'
        $script:StartupWarns += 'the device was shared and no known lighting process was found - run Restart.bat to clear a stale engine'
    }
}

if ($Effect -eq 'off') {
    $eng.Blank(); $eng.Close()
    Say "  OFF applied." 'Green'
    return
}

# Zones.ps1 uses this: walk the light bar's ring order one lamp at a time
# so the travel path can be watched directly. Prints each lamp as it lights
# so what is on screen and what is on the keyboard can be compared.
if ($ChaseTest) {
    $grp = $zBar
    if ($ChaseWhich -eq 'kbd') { $grp = $zDeck }
    if ($grp.Idx.Length -eq 0) {
        $eng.Close(); Say "  That group has no zones." 'Red'; exit 4
    }
    # Walk in travel order: sort the slots by the position actually in use.
    $pairs = @()
    for ($k = 0; $k -lt $grp.Idx.Length; $k++) {
        $pairs += [pscustomobject]@{ Slot = $k; Lamp = $grp.Idx[$k]; P = $grp.Pos[$k] }
    }
    $walk = @($pairs | Sort-Object P)
    Say ("  Travel order: " + (($walk | ForEach-Object { $_.Lamp }) -join ' -> ')) 'Cyan'
    Say ("  Ring: " + $(if ($grp.Loop) { 'yes, it closes back to the start' } else { 'no, it is a straight run' })) 'Cyan'
    Say "" 
    $rgbC = ConvertFrom-Hex $Color
    $laps = 2
    for ($lap = 0; $lap -lt $laps; $lap++) {
        foreach ($w in $walk) {
            $eng.Blank()
            $eng.SetOne($w.Lamp, $rgbC[0], $rgbC[1], $rgbC[2])
            $eng.Flush()
            Say ("  lit zone {0}" -f $w.Lamp) 'Gray'
            Start-Sleep -Milliseconds ([int]($HoldSeconds * 1000))
        }
    }
    $eng.Blank(); $eng.Close()
    Say "" 
    Say "  Done." 'Green'
    return
}

# Zones.ps1 uses this: light only the zones asked for, hold, then hand the
# keyboard straight back. Lets the user see which physical light is which.
if ($ZoneTest) {
    $want = @()
    foreach ($tok in ($ZoneTest -split ',')) {
        $tk = "$tok".Trim()
        if ($tk -eq '') { continue }
        $iv = 0
        if ([int]::TryParse($tk, [ref]$iv) -and $iv -ge 0 -and $iv -lt $lampCount) { $want += $iv }
    }
    if ($want.Count -eq 0) {
        $eng.Close()
        Say ("  No valid zone numbers in '$ZoneTest' (device has $lampCount zones, 0..$($lampCount-1)).") 'Red'
        exit 3
    }
    $rgb = ConvertFrom-Hex $Color
    $eng.Blank()
    foreach ($z in $want) { $eng.SetOne($z, $rgb[0], $rgb[1], $rgb[2]) }
    $eng.Flush()
    $ms = [int]($HoldSeconds * 1000); if ($ms -lt 50) { $ms = 50 }
    Start-Sleep -Milliseconds $ms
    $eng.Blank()
    $eng.Close()
    Say ("  Lit zones: " + ($want -join ', ')) 'Green'
    return
}
# NOTE: 'static' deliberately falls through to the normal run loop. It used
# to paint once and exit, which meant the app could not change the colour,
# brightness or effect afterwards without killing and relaunching. The
# render loop handles it through the default branch (solid palette[0]) and
# costs nothing, so live control keeps working.
if ($Effect -eq 'static' -and $NoLive) {
    $eng.Solid($stops[0][0],$stops[0][1],$stops[0][2]); $eng.Close()
    Say "  Solid colour applied." 'Green'
    return
}

Say ""
Say (" Running at {0} fps on a compiled thread. Ctrl+C to stop." -f $eng.Fps) 'Green'

Say ""

$aud = @('spectrum','vumeter','beat','pulsebass')
# A saved Music/screen effect hidden by linked Alive is not a source request,
# including at startup before the consent-aware supervisor's first poll.
$linkedAlive = $false
foreach ($z in $eng.Groups) {
    if ($z.Enabled -and $z.Effect -eq 'alive') { $linkedAlive = $true }
}
if (-not $linkedAlive) {
    Sync-Sources2 (($aud -contains $Effect) -or ($aud -contains $barEff)) (($Effect -eq 'ambient') -or ($barEff -eq 'ambient'))
}
$eng.Start()

# ---------------------------------------------------------------------------
# LIVE CONTROL
#
# Two ways to change brightness while the effect is running:
#
#  1. The keyboard's own backlight keys. ASUS fires WMI events 0xC4 (up),
#     0xC5 (down) and 0xC7 (toggle) from the ATK driver. We watch for those
#     and move our own brightness, so the hardware keys keep working even
#     though the firmware is not driving the LEDs any more.
#
#  2. A tiny state file the control panel writes. Lets the panel change
#     brightness without killing and relaunching the engine.
# ---------------------------------------------------------------------------
$stateDir  = Join-Path $env:LOCALAPPDATA 'KeyboardLighting'
if (-not (Test-Path $stateDir)) { New-Item -ItemType Directory -Force -Path $stateDir | Out-Null }
# Next to the program, matching the panel. $Here is set at the top of this
# script, where the cached Engine.dll is looked for. Same writability
# fallback as the panel: if the program folder cannot be written to, use
# AppData rather than lose the log.
$logDir = Join-Path $Here 'logs'
try {
    if (-not (Test-Path $logDir)) { New-Item -ItemType Directory -Force -Path $logDir -ErrorAction Stop | Out-Null }
    $probe = Join-Path $logDir '.writetest'
    Set-Content -Path $probe -Value 'x' -ErrorAction Stop
    Remove-Item $probe -Force -ErrorAction SilentlyContinue
} catch {
    $logDir = Join-Path $stateDir 'logs'
    try { if (-not (Test-Path $logDir)) { New-Item -ItemType Directory -Force -Path $logDir | Out-Null } } catch { }
}
$engLog     = Join-Path $logDir 'engine.log'
$liveFile   = Join-Path $stateDir 'live.txt'
$themeFile  = Join-Path $stateDir 'theme.json'
$fnStampFile = Join-Path $stateDir 'fnstamp.txt'

# Same shape as the panel's logger, including the trim: this file is
# appended to for as long as the engine runs, and without a cap it would
# grow without bound on a machine left on for weeks.
function Write-Log($msg, $level = 'INFO') {
    $line = '{0}  {1,-5}  {2}' -f (Get-Date).ToString('yyyy-MM-dd HH:mm:ss'), $level, $msg
    try {
        Add-Content -Path $engLog -Value $line -Encoding UTF8 -ErrorAction SilentlyContinue
        $fi = Get-Item $engLog -ErrorAction SilentlyContinue
        if ($fi -and $fi.Length -gt 262144) {
            $keep = Get-Content $engLog -Tail 400 -ErrorAction SilentlyContinue
            Set-Content -Path $engLog -Value $keep -Encoding UTF8 -ErrorAction SilentlyContinue
        }
    } catch { }
}
# Queued before the log was open: the handover from a previous engine, and
# whatever was found holding the device when the exclusive open was refused.
# WARN because each of these means two writers were fighting over the keyboard.
try {
    foreach ($w in $script:StartupWarns) { Write-Log $w 'WARN' }
} catch { }

# Which of the usual suspects is running, for the periodic status line. A
# shared handle is only half a diagnosis: it says something else has the
# device but not what. Naming it in the line that is already written once a
# minute means the answer is in the log the owner actually pastes, instead of
# in startup output that scrolled away hours earlier.
#
# Process NAMES only, and no process-table WMI query on purpose - enumerating
# command lines can hang for seconds after a sleep/wake or during a Windows
# Update, and this runs every minute for as long as the engine lives. Must
# stay in step with the startup list above; a test compares the two.
function Get-LightingRivals {
    $found = @()
    foreach ($n in 'ArmouryCrate','ArmouryCrate.Service','LightingService',
                   'ASUSLiveUpdate','ATKOSD2','GHelper','OpenRGB','SignalRGB') {
        try { if (Get-Process -Name $n -ErrorAction SilentlyContinue) { $found += $n } } catch { }
    }
    if ($found.Count -eq 0) { return '; no known vendor lighting process is running' }
    return ('; also running: ' + ($found -join ', '))
}

$script:SysTick = 0
$script:GateTick = 0
$script:LastAc  = $null
$script:LastPct = 100

# ---- keeping G-Helper contained ---------------------------------------
#
# Setup sets skip_aura and pins G-Helper's brightness gate and idle timers
# once, at install time, and nothing ever looked again. So a G-Helper update,
# or a single click in its keyboard panel - which writes the moment you click,
# because lighting has no Apply button - silently undid the containment and the
# two apps went back to fighting over the keyboard.
#
# The engine now re-checks the same keys once a minute and, when they have
# drifted, does what Setup does: rewrite them, restart G-Helper, then rewrite
# them again. The restart is not optional pedantry - G-Helper only reads this
# file at startup and saves its in-memory copy back over it on exit, so a
# rewrite on its own gets undone the next time G-Helper closes.
#
# Restarting someone else's program is not free: G-Helper holds fan curves and
# performance modes, and relaunching it from this elevated process brings it
# back elevated. So it is rate limited to once every ten minutes, only ever
# fires on real drift, and logs every attempt. KBL_GHELPER_WATCHDOG=0 disables
# the whole thing.
$script:GhWatchdogOn  = -not ($env:KBL_GHELPER_WATCHDOG -eq '0')
$script:GhCfgPath     = Join-Path $env:APPDATA 'GHelper\config.json'
$script:GhNextCheck   = [DateTime]::UtcNow
$script:GhNextRestart = [DateTime]::UtcNow
$script:GhRepairs     = 0
$script:GhGaveUp      = $false
# The keys Setup writes, and the only values that count as contained.
$script:GhWant = @{
    'skip_aura'              = 1
    'keyboard_brightness'    = 3
    'keyboard_brightness_ac' = 3
    'max_brightness'         = 3
    'keyboard_timeout'       = 0
    'keyboard_ac_timeout'    = 0
}

function Get-GHelperDrift {
    # Returns '' when G-Helper is absent, unreadable, or correctly contained,
    # and a description of what drifted otherwise. A string rather than an
    # array, so an empty result cannot be mistaken for a one-element one.
    if (-not (Test-Path $script:GhCfgPath)) { return '' }
    $cfg = $null
    try {
        $raw = Get-Content $script:GhCfgPath -Raw -ErrorAction Stop
        if (-not $raw -or -not $raw.Trim()) { return '' }
        $cfg = $raw | ConvertFrom-Json -ErrorAction Stop
    } catch { return '' }
    if (-not $cfg) { return '' }
    $bad = @()
    foreach ($k in $script:GhWant.Keys) {
        $v = $cfg.$k
        if ($null -eq $v) { $bad += ($k + ' missing'); continue }
        $iv = $null
        try { $iv = [int]$v } catch { $iv = $null }
        if ($null -eq $iv) { $bad += ($k + ' not a number') }
        elseif ($iv -ne $script:GhWant[$k]) { $bad += ($k + '=' + $v) }
    }
    if ($bad.Count -eq 0) { return '' }
    return ($bad -join ', ')
}

function Repair-GHelper {
    param([string]$Drift)
    $script:GhRepairs++
    Write-Log ("G-Helper containment had drifted ({0}); repairing" -f $Drift) 'WARN'

    $cfg = $null
    try {
        $cfg = (Get-Content $script:GhCfgPath -Raw -ErrorAction Stop) | ConvertFrom-Json -ErrorAction Stop
    } catch { }
    if (-not $cfg) { Write-Log 'G-Helper config could not be parsed; left alone' 'WARN'; return }

    foreach ($k in $script:GhWant.Keys) {
        if ($null -ne $cfg.$k) { $cfg.$k = $script:GhWant[$k] }
        else { Add-Member -InputObject $cfg -MemberType NoteProperty -Name $k -Value $script:GhWant[$k] -Force }
    }
    $json = ($cfg | ConvertTo-Json -Depth 10)

    $ghPath = $null
    try {
        $gp = Get-Process -Name 'GHelper' -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($gp) { $ghPath = $gp.Path }
    } catch { }

    try { Copy-Item $script:GhCfgPath ($script:GhCfgPath + '.bak') -Force -ErrorAction SilentlyContinue } catch { }
    try { $json | Set-Content -Path $script:GhCfgPath -Encoding UTF8 -ErrorAction Stop }
    catch { Write-Log ('could not rewrite G-Helper config: ' + $_.Exception.Message) 'WARN'; return }

    if (-not $ghPath) {
        Write-Log 'G-Helper config repaired; it was not running so no restart was needed'
        return
    }
    if ([DateTime]::UtcNow -lt $script:GhNextRestart) {
        Write-Log 'G-Helper config repaired; restart skipped, one happened within the last 10 minutes' 'WARN'
        return
    }
    try {
        Get-Process -Name 'GHelper' -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
        Start-Sleep -Milliseconds 900
        # G-Helper saves its config on the way out, which would put the old
        # values straight back, so write them a second time now it is gone.
        $json | Set-Content -Path $script:GhCfgPath -Encoding UTF8 -ErrorAction SilentlyContinue
        Start-Process -FilePath $ghPath -WorkingDirectory (Split-Path -Parent $ghPath)
        $script:GhNextRestart = [DateTime]::UtcNow.AddMinutes(10)
        Write-Log 'G-Helper restarted with the keyboard containment re-applied'
    } catch {
        Write-Log ('could not restart G-Helper: ' + $_.Exception.Message) 'WARN'
    }
}

# ---- the keyboard's own backlight level ---------------------------------
#
# This is a different thing from the colours, and missing it is why the
# keyboard could come back from a closed lid dark until F3 was pressed.
#
# The colours we send are per-LED data over HID. On top of that the
# machine's embedded controller keeps a master backlight level, 0 to 3 -
# the one Fn+F3 raises and Fn+F2 lowers. At level 0 the LEDs are simply
# off, whatever colours we are sending them. So the engine could be
# running perfectly, pushing a correct frame sixty times a second, into a
# keyboard the controller had switched off.
#
# Windows leaves that level at 0 across suspend on this hardware family -
# the same behaviour is documented against USB id 0B05:19B6, and the Linux
# kernel carries a fix that re-asserts it on resume for exactly this
# reason. Nothing in the app ever set it, so the only thing that brought
# it back was pressing the key by hand.
#
# Reading the level back is unreliable here (the firmware reports it as
# absent on several models even though setting it works), so we set it
# rather than test it first.
$script:AtkInst  = $null
$script:AtkTried = $false
$script:AtkRetryAt = [DateTime]::MinValue
function Set-KbdBacklight([int]$level) {
    if ($level -lt 0) { return $false }        # negative means leave it alone
    if ($level -gt 3) { $level = 3 }

    if (-not $script:AtkInst -and [DateTime]::UtcNow -ge $script:AtkRetryAt) {
        $firstProbe = -not $script:AtkTried
        $script:AtkTried = $true
        try {
            $script:AtkInst = @(Get-CimInstance -Namespace 'root/wmi' `
                -ClassName 'AsusAtkWmi_WMNB' -ErrorAction Stop)[0]
        } catch { $script:AtkInst = $null }
        if ($script:AtkInst) { Write-Log 'hardware backlight level: control available' }
        elseif ($firstProbe) { Write-Log 'hardware backlight level: ASUS ATK WMI not present - leaving it to the Fn keys' 'WARN' }
        # Re-probe slowly instead of giving up for the whole session: one
        # transient ACPI error must not leave the EC 0..3 gate unpinned
        # forever, or the keyboard dims on its own and can then never
        # brighten again until the engine is restarted.
        if (-not $script:AtkInst) { $script:AtkRetryAt = [DateTime]::UtcNow.AddSeconds(60) }
    }
    if (-not $script:AtkInst) { return $false }

    try {
        # Device 0x00050021 is the backlight level. The top bit of the
        # value is a "set this" flag, so level 3 goes out as 0x83.
        $arg = 0x80 -bor ($level -band 0x7F)
        [void](Invoke-CimMethod -InputObject $script:AtkInst -MethodName 'DEVS' `
            -Arguments @{ Device_ID = 0x00050021; Control_status = $arg } -ErrorAction Stop)
        return $true
    } catch {
        Write-Log ("could not set hardware backlight level: {0}" -f $_.Exception.Message) 'WARN'
        # Drop the interface but keep the door open - re-probe in a minute.
        # The old give-up-forever behaviour left the EC gate unpinned after a
        # single hiccup: the lights could be dimmed but never brightened.
        $script:AtkInst = $null
        $script:AtkRetryAt = [DateTime]::UtcNow.AddSeconds(60)
        return $false
    }
}

$script:LiveLevel = [int]([Math]::Round($Master * 1000))
# Last level the lights were on at, so the toggle key can come back to it
# instead of always jumping to full.
$script:LastOnLevel = if ($script:LiveLevel -gt 0) { $script:LiveLevel } else { 1000 }
# Ignore whatever theme file is already on disk: the arguments we were
# launched with already describe it. Only react to later writes.
$script:ThemeStamp = 0
if (Test-Path $themeFile) {
    try { $script:ThemeStamp = (Get-Item $themeFile).LastWriteTimeUtc.Ticks } catch { }
}

# live.txt is the one master channel. Theme edits never override it in a
# native-owned engine. Mirroring a level is read-only; Fn actions publish a new
# level atomically, with retry rather than a truncate/readback feedback loop.
$script:LiveWritePending = $false
function Publish-Live {
    $tmp = $liveFile + '.' + $PID + '.tmp'
    try {
        [IO.File]::WriteAllText($tmp, ([string]$script:LiveLevel + "`r`n"), [Text.Encoding]::ASCII)
        if ([IO.File]::Exists($liveFile)) { [IO.File]::Replace($tmp, $liveFile, [System.Management.Automation.Language.NullString]::Value) }
        else { [IO.File]::Move($tmp, $liveFile) }
        $script:LiveWritePending = $false
    } catch { $script:LiveWritePending = $true }
}

function Sync-Live {
    if ($script:LiveWritePending) { Publish-Live; return }
    try {
        $txt = (Get-Content $liveFile -Raw -ErrorAction Stop).Trim()
        $val = 0
        if (-not [int]::TryParse($txt, [ref]$val) -or $val -lt 0 -or $val -gt 1000) { return }
        if ($val -eq $script:LiveLevel) { return }
        $script:LiveLevel = $val
        if ($val -gt 0) { $script:LastOnLevel = $val }
        foreach ($z in $eng.Groups) {
            $z.LiveMaster = $val
            $z.LiveDirty = $true
        }
    } catch { }
}

function Set-Live([int]$level) {
    if ($level -lt 0)    { $level = 0 }
    if ($level -gt 1000) { $level = 1000 }
    $script:LiveLevel = $level
    # Fn keys are a master control: they scale every group without
    # touching each group's own brightness setting.
    foreach ($z in $eng.Groups) {
        $z.LiveMaster = $level
        $z.LiveDirty = $true
    }
    Publish-Live
    # Raising the software master is pointless while the EC 0..3 gate sits
    # low - the hardware range would clamp it. Re-assert the full gate so
    # "up" always actually goes up, but rate limited: the fine ramp calls this
    # dozens of times a second, and every re-assert is a WMI call plus a HID
    # feature report competing with the frame writes for the endpoint. Half a
    # second is far faster than anything that can pull the gate down.
    if ($level -gt 0 -and [DateTime]::UtcNow -ge $script:GateReassertAt) {
        $script:GateReassertAt = [DateTime]::UtcNow.AddMilliseconds(500)
        [void](Set-KbdBacklight 3)
        [void]$eng.PinGate(3)
    }
}

function Get-BrightRampStep([int]$direction) {
    if ($direction -gt 0) { return $rampUpStep }
    return $rampStep
}

function Step-BrightRamp([int]$direction) {
    $amount = Get-BrightRampStep $direction
    Set-Live ($script:LiveLevel + $direction * $amount)
    if ($script:LiveLevel -gt 0) { $script:LastOnLevel = $script:LiveLevel }
}

# Optional physical sensors are owned by this engine only. Preferences grant
# demand, not permission to bypass Windows privacy, lock state or device errors.
$script:RoomCamera = $null
$script:HeadTracker = $null
$script:Microphone = $null
$script:NextCameraTry = [DateTime]::MinValue
$script:NextMicrophoneTry = [DateTime]::MinValue
$script:NextSensorPoll = [DateTime]::MinValue
$script:NextSensorStatus = [DateTime]::MinValue
$script:CameraWanted = $false
$script:MicrophoneWanted = $false
$script:AliveAudioDemand = $false
$script:AliveScreenDemand = $false
$script:NextPlaybackTry = [DateTime]::MinValue

function Set-AliveOptions {
    param($theme)
    if ($null -eq $theme.PSObject.Properties['Inputs']) { return }
    $o = New-Object AliveOptions
    $src = $theme.Inputs
    foreach ($name in 'Computer','Playback','Microphone','Camera','AutoBrightness','CameraMirror','Clock','HeadTracking') {
        if ($null -ne $src -and $null -ne $src.PSObject.Properties[$name]) {
            # A string such as "false" must NEVER become microphone/camera consent.
            $o.$name = ($src.$name -is [bool] -and [bool]$src.$name)
        }
    }
    foreach ($name in 'Floor','Ceiling','Dark','Bright') {
        $value = 0
        $limit = if ($name -eq 'Floor' -or $name -eq 'Ceiling') { 100 } else { 1000 }
        if ($null -ne $src -and [int]::TryParse([string]$src.$name,[ref]$value) -and $value -ge 0 -and $value -le $limit) { $o.$name = $value }
    }
    foreach ($name in 'NightStart','NightEnd','BarFront') {
        $value = 0; $limit = if ($name -eq 'BarFront') { 999 } else { 23 }
        if ($null -ne $src -and [int]::TryParse([string]$src.$name,[ref]$value) -and $value -ge 0 -and $value -le $limit) { $o.$name = $value }
    }
    if ($o.Floor -gt $o.Ceiling) { $o.Floor = $o.Ceiling }
    $eng.Inputs = $o # one immutable-after-publication options snapshot
}

function Load-AlivePreferences {
    param([string]$path)
    # Saved global input options are not CLI animation arguments. Restore ONLY
    # these options, never a stale theme's master, zone flags or saved rate.
    $eng.Inputs = New-Object AliveOptions
    try {
        $saved = Get-Content -LiteralPath $path -Raw -ErrorAction Stop | ConvertFrom-Json -ErrorAction Stop
        Set-AliveOptions $saved
    } catch { } # old/missing/malformed preferences remain opt-out
}

function Sync-AliveSources {
    $now = [DateTime]::UtcNow
    if ($now -lt $script:NextSensorPoll) { return }
    $script:NextSensorPoll = $now.AddMilliseconds(250)
    $options = $eng.Inputs
    $lit = $false; $alive = $false; $face = $false; $audio = $false; $screen = $false
    foreach ($z in $eng.Groups) {
        if ($z.Enabled -and $z.Effect -eq 'alive') { $alive = $true }
        if ($z.Enabled -and $z.Master -gt 0 -and $z.Brightness -gt 0) {
            $lit = $true
            if ($z.Effect -eq 'facetrack' -and $options.HeadTracking) { $face = $true }
        }
    }
    if (-not $alive) {
        foreach ($z in $eng.Groups) {
            # A saved Music/screen effect resumes its original source semantics
            # only when it is not visually overridden by the linked creature.
            if (Need-Audio $z.Effect) { $audio = $true }
            if (Need-Screen $z.Effect) { $screen = $true }
        }
    }
    $alive = $alive -and $lit
    if ($null -ne $eng.Sys) {
        $gpuWanted = $false
        if ($alive -and $options.Computer) {
            try { $gpuWanted = -not [AuraPowerWatch]::SensorsPaused -and [SensorSession]::Allowed() } catch { }
        }
        $eng.Sys.Gpu.SetDemand($gpuWanted)
    }
    $allowed = $false
    if ($lit -and (($options.Camera -and ($alive -or $face -or $options.AutoBrightness)) -or ($alive -and ($options.Microphone -or $options.Playback)))) {
        try { $allowed = -not [AuraPowerWatch]::SensorsPaused -and [SensorSession]::Allowed() } catch { }
    }
    $demand = [AliveMath]::Demand($allowed,$lit,$alive,$options.Camera,($options.AutoBrightness -or $face),$options.Microphone,$options.Playback)
    $wantCamera = ($demand -band 1) -ne 0
    $wantMicrophone = ($demand -band 2) -ne 0
    if ($wantCamera -and -not $script:CameraWanted) { $script:NextCameraTry = [DateTime]::MinValue }
    if ($wantMicrophone -and -not $script:MicrophoneWanted) { $script:NextMicrophoneTry = [DateTime]::MinValue }
    $script:CameraWanted = $wantCamera; $script:MicrophoneWanted = $wantMicrophone
    $wantHead = $wantCamera -and ($alive -or $face) -and $options.HeadTracking
    $eng.HeadPaused = -not $wantHead
    $headSourceStopped = -not $script:RoomCamera -or $script:RoomCamera.Stopped -or $script:RoomCamera.Status -eq 'stopping'
    if ($script:HeadTracker -and (-not $wantHead -or $headSourceStopped -or $script:HeadTracker.Stopped)) {
        if ($script:RoomCamera) { $script:RoomCamera.Tracker = $null }
        $script:HeadTracker.Stop()
        if ($script:HeadTracker.Stopped) { $script:HeadTracker = $null; $eng.Head = $null }
    }
    if ($script:RoomCamera -and (-not $wantCamera -or $script:RoomCamera.Stopped)) {
        $eng.Camera = $null
        if ($script:RoomCamera.Status -ne 'stopping') { $script:RoomCamera.Stop() }
        # A driver still closing must not be overlapped with a new instance.
        if ($script:RoomCamera.Stopped) { $script:RoomCamera = $null }
    }
    if ($wantCamera -and -not $script:RoomCamera -and $now -ge $script:NextCameraTry) {
        $script:NextCameraTry = $now.AddSeconds(10)
        $script:RoomCamera = New-Object RoomCamera
        $script:RoomCamera.Start()
        $eng.Camera = $script:RoomCamera
    }
    if ($wantHead -and $script:RoomCamera -and -not $script:RoomCamera.Stopped -and
        $script:RoomCamera.Status -ne 'stopping' -and -not $script:HeadTracker) {
        $script:HeadTracker = New-Object HeadWorker
        $script:HeadTracker.Start()
        $eng.Head = $script:HeadTracker
    }
    if ($script:RoomCamera) {
        $script:RoomCamera.Tracker = if ($wantHead -and $script:HeadTracker -and -not $script:HeadTracker.Closing) { $script:HeadTracker } else { $null }
    }
    if ($script:Microphone -and (-not $wantMicrophone -or $script:Microphone.Stopped)) {
        $eng.Microphone = $null
        if ($script:Microphone.Status -ne 'stopping') { $script:Microphone.Stop() }
        if ($script:Microphone.Stopped) { $script:Microphone = $null }
    }
    if ($wantMicrophone -and -not $script:Microphone -and $now -ge $script:NextMicrophoneTry) {
        $script:NextMicrophoneTry = $now.AddSeconds(10)
        $candidate = New-Object AudioCap -ArgumentList $true
        if ($candidate.Start()) { $script:Microphone = $candidate; $eng.Microphone = $candidate }
        else { $candidate.Stop() }
    }
    $audio = $audio -or (($demand -band 4) -ne 0)
    if ($audio -ne $script:AliveAudioDemand -or $screen -ne $script:AliveScreenDemand -or
        ($script:Audio -and ($script:Audio.Stopped -or $script:Audio.Status -eq 'stopping')) -or
        ($audio -and -not $script:Audio -and $now -ge $script:NextPlaybackTry)) {
        $script:AliveAudioDemand = $audio; $script:AliveScreenDemand = $screen
        $script:NextPlaybackTry = $now.AddSeconds(10)
        Sync-Sources2 $audio $screen
    }
    if ($now -lt $script:NextSensorStatus) { return }
    $script:NextSensorStatus = $now.AddMilliseconds(250)
    $cameraState = 0; $micState = 0; $light = -1
    if ($options.Camera -and $lit -and ($alive -or $face -or $options.AutoBrightness)) {
        $cameraState = if ($allowed) { 4 } else { 5 }
        if ($script:RoomCamera) {
            switch ($script:RoomCamera.Status) {
                'opening' { $cameraState = 1 }
                'warming' { $cameraState = 2 }
                'stopping' { $cameraState = 6 }
            }
            $sample = $script:RoomCamera.Latest
            if ($wantCamera -and $sample -and [AliveMath]::Fresh([RoomCamera]::Clock() - $sample.Stamp)) {
                $cameraState = 3; $light = [int][Math]::Round($sample.Light * 1000)
            }
        }
    }
    if ($options.Microphone -and $alive) {
        $micState = if ($allowed) { 4 } else { 5 }
        if ($script:Microphone) {
            if ($script:Microphone.Status -eq 'opening') { $micState = 1 }
            if ($script:Microphone.Status -eq 'stopping') { $micState = 6 }
            if ($wantMicrophone -and $script:Microphone.Ok) { $micState = 3 }
        }
    }
    # Off requests release; they do not prove a slow driver's release finished.
    # Show Stopping even after the option is unchecked, until its thread exits.
    if ($script:RoomCamera -and -not $script:RoomCamera.Stopped -and $script:RoomCamera.Status -eq 'stopping') {
        $cameraState = 6; $light = -1
    }
    if ($script:Microphone -and -not $script:Microphone.Stopped -and $script:Microphone.Status -eq 'stopping') {
        $micState = 6
    }
    # Numeric status only, never images/audio. The panel rejects stale status.
    $headState = 0
    if ($options.HeadTracking -and $options.Camera) {
        $headState = if ($wantHead) { 4 } else { 5 }
        if ($wantHead -and $script:HeadTracker) {
            $headState = $script:HeadTracker.State
            $headSample = $script:HeadTracker.Latest
            if ($headSample -and -not [AliveMath]::HeadFresh([RoomCamera]::Clock() - $headSample.Stamp)) { $headState = 8 }
        }
    }
    if ($script:HeadTracker -and $script:HeadTracker.Closing -and -not $script:HeadTracker.Stopped) { $headState = 6 }
    $status = [pscustomobject]@{CameraState=$cameraState;MicState=$micState;Light=$light;HeadState=$headState;
        Factor=[int][Math]::Round($eng.RoomFactor * 1000);Mood=[int]$eng.AliveMood;
        KeysMode=[int]$eng.AliveKeysMode;BarMode=[int]$eng.AliveBarMode;
        Activity=[int][Math]::Round($eng.AliveActivity * 1000);Sound=[int][Math]::Round($eng.AliveSound * 1000);
        Movement=[int][Math]::Round($eng.AliveMovement * 1000)}
    $path = Join-Path $env:LOCALAPPDATA 'KeyboardLighting\sensor-status.json'
    $tmp = $path + '.' + $PID + '.tmp'
    try {
        [IO.File]::WriteAllText($tmp, ($status | ConvertTo-Json -Compress), [Text.Encoding]::ASCII)
        if ([IO.File]::Exists($path)) { [IO.File]::Replace($tmp,$path,[System.Management.Automation.Language.NullString]::Value) }
        else { [IO.File]::Move($tmp,$path) }
    } catch { Remove-Item -LiteralPath $tmp -Force -ErrorAction SilentlyContinue }
}

function Stop-AliveSources {
    if ($null -ne $eng.Sys) { $eng.Sys.Gpu.SetDemand($false) }
    if ($script:RoomCamera) { $script:RoomCamera.Tracker = $null }
    if ($script:HeadTracker) {
        $script:HeadTracker.Stop()
        if ($script:HeadTracker.Stopped) { $script:HeadTracker = $null; $eng.Head = $null }
    }
    $eng.Camera = $null; $eng.Microphone = $null
    if ($script:RoomCamera) {
        $script:RoomCamera.Stop()
        if ($script:RoomCamera.Stopped) { $script:RoomCamera = $null }
    }
    if ($script:Microphone) {
        $script:Microphone.Stop()
        if ($script:Microphone.Stopped) { $script:Microphone = $null }
    }
    Remove-Item -LiteralPath (Join-Path $env:LOCALAPPDATA 'KeyboardLighting\sensor-status.json') -Force -ErrorAction SilentlyContinue
}

function Apply-LiveTheme {
    param($j)
    $hz=0
    if ($null -ne $j.UpdateHz -and [int]::TryParse([string]$j.UpdateHz,[ref]$hz) -and
        $hz -ge 5 -and $hz -le 240) { $eng.RequestedFps=$hz }
    # A cadence-only message must not round master, reset flags or change an
    # effect/palette. Invalid cadence-only messages are equally non-destructive.
    if ($null -ne $j.PSObject.Properties['UpdateHz'] -and @($j.PSObject.Properties).Count -eq 1) { return }
    Set-AliveOptions $j
    if ($null -ne $j.PSObject.Properties['Inputs'] -and @($j.PSObject.Properties).Count -eq 1) { return }

    # Smooth is engine-wide rather than per-group: it
    # controls how colours are written to the hardware, not
    # what any one zone is showing. Absent means auto.
    if ($null -ne $j.Smooth) {
        $eng.DitherMode = $(if ($j.Smooth) { 0 } else { 1 })
    } else {
        $eng.DitherMode = -1
    }

    $grp = @()
    if ($eng.Groups.Length -gt 0) { $grp += ,@($eng.Groups[0], $j.Kbd, $j) }
    if ($eng.Groups.Length -gt 1) { $grp += ,@($eng.Groups[1], $j.Bar, $j) }

    foreach ($pair in $grp) {
        $z    = $pair[0]
        $blk  = $pair[1]
        $root = $pair[2]
        # fall back to the root object for old-format files
        if (-not $blk) { $blk = $root }

        $ef = $null
        if ($blk.Effect) { $ef = [string]$blk.Effect }
        elseif ($root.Effect) { $ef = [string]$root.Effect }
        if ($ef) {
            $z.LiveEffect = $ef
        }

        $sv = $null
        if ($null -ne $blk.Speed) { $sv = [double]$blk.Speed }
        elseif ($null -ne $root.Speed) { $sv = [double]$root.Speed }
        if ($null -ne $sv) { $z.LiveSpeedMilli = [int]([Math]::Round($sv * 1000)) }

        $cv = $null
        if ($blk.Colors) { $cv = [string]$blk.Colors }
        elseif ($root.Colors) { $cv = [string]$root.Colors }
        if ($cv) {
            $ns = @()
            foreach ($cstr in ($cv -split ',')) {
                if ($cstr.Trim()) { $ns += ,(ConvertFrom-Hex $cstr) }
            }
            if ($ns.Count -eq 1) { $ns = @($ns[0], $ns[0]) }
            if ($ns.Count -gt 2 -and
                $ns[0][0] -eq $ns[-1][0] -and
                $ns[0][1] -eq $ns[-1][1] -and
                $ns[0][2] -eq $ns[-1][2]) {
                $ns = @($ns[0..($ns.Count-2)])
            }
            if ($ns.Count -gt 0) {
                # Widths have to line up with the palette as
                # the engine ended up holding it, not as the
                # panel sent it: a single colour is doubled
                # and a repeated last colour is dropped just
                # above, so the counts can differ.
                $wv = $null
                if ($null -ne $blk.Widths) { $wv = [string]$blk.Widths }
                $wOut = $null
                if ($wv) {
                    $tmp = @()
                    $bad = $false
                    foreach ($wtok in ($wv -split ',')) {
                        $wt = $wtok.Trim()
                        if (-not $wt) { continue }
                        $wd = 0.0
                        if ([double]::TryParse($wt, [ref]$wd)) {
                            if ($wd -lt 0) { $wd = 0.0 }
                            $tmp += $wd
                        } else { $bad = $true }
                    }
                    if (-not $bad -and $tmp.Count -eq $ns.Count) {
                        $tot = 0.0; foreach ($wd in $tmp) { $tot += $wd }
                        if ($tot -gt 0) {
                            $wOut = [double[]]@($tmp | ForEach-Object { [double]$_ })
                        }
                    }
                }

                # Build the whole palette first, then hand it
                # over in ONE assignment. Assigning the three
                # colour arrays separately let the render
                # thread catch the set half-swapped and draw a
                # frame with new reds against old blues - a
                # visible flash on every colour change. Null
                # widths mean even bands.
                $z.LivePal = New-Object PalSet(
                    [int[]]@($ns | ForEach-Object { $_[0] }),
                    [int[]]@($ns | ForEach-Object { $_[1] }),
                    [int[]]@($ns | ForEach-Object { $_[2] }),
                    $wOut)
            }
        }

        $fl = 0
        $mv = $blk.Mirror;   if ($null -eq $mv) { $mv = $root.Mirror }
        $rv = $blk.Reverse;  if ($null -eq $rv) { $rv = $root.Reverse }
        $qv = $blk.Equalise; if ($null -eq $qv) { $qv = $root.Equalise }
        $lv = $blk.Loop;     if ($null -eq $lv) { $lv = $root.Loop }
        $sbv = $root.Smooth; if ($null -ne $blk.SoftBlend) { $sbv = $blk.SoftBlend }
        if ($null -eq $sbv) { $sbv = $true }
        if ([bool]$mv)  { $fl = $fl -bor 1 }
        if ([bool]$rv)  { $fl = $fl -bor 2 }
        if ([bool]$qv)  { $fl = $fl -bor 4 }
        if ([bool]$lv)  { $fl = $fl -bor 8 }
        if ([bool]$sbv) { $fl = $fl -bor 16 }
        $z.LiveFlags = $fl
        $point=$z.LiveBalance
        if ($null -eq $point) { $point=$z.Balance }
        $z.LiveBalance=Read-OutputBalance $blk $point

        $onv = $blk.On
        if ($null -eq $onv) { $onv = $true }
        if ([bool]$onv) { $z.LiveEnabled = 1 } else { $z.LiveEnabled = 0 }

        $bv2 = $null
        if ($null -ne $blk.Brightness) { $bv2 = [double]$blk.Brightness }
        elseif ($null -ne $root.Brightness) { $bv2 = [double]$root.Brightness }
        if ($null -ne $bv2) {
            $bi = [int]([Math]::Round($bv2 * 1000))
            if ($bi -lt 0) { $bi = 0 }
            if ($bi -gt 1000) { $bi = 1000 }
            $z.LiveBrightness = $bi
        }

        $z.LiveDirty = $true
    }

    # Master brightness still drives the Fn keys and the
    # shared live file.
    if (-not $NativeBrightness -and $null -ne $j.Brightness) {
        $bv = [int]([Math]::Round([double]$j.Brightness * 1000))
        if ($bv -lt 0) { $bv = 0 }
        if ($bv -gt 1000) { $bv = 1000 }
        Set-Live $bv
    }

    # The one source owner decides after ApplyLive consumes the mailboxes.
    # A full colour/speed theme must not drop Alive playback or a still-closing
    # input just because it is not one of the older audio effects.
    $script:NextSensorPoll = [DateTime]::MinValue
}

Load-AlivePreferences (Join-Path $stateDir 'panel.json')

# --- wake from sleep -------------------------------------------------
# On resume the USB port has been power-cycled: the handle is dead and the
# firmware is back in autonomous mode. The render loop notices failed
# writes on its own, but this makes it immediate rather than ~8 frames
# later, and covers the case where the device stops ACKing without
# actually failing.
$resumeOk = $false
try {
    [AuraPowerWatch]::Start()
    $resumeOk = $true
} catch {
    Say "  Sleep/resume watch: unavailable." 'DarkGray'
}

# --- hardware backlight keys via ASUS ATK WMI ---
$wmiOk = $false
try {
    Register-WmiEvent -Class AsusAtkWmiEvent -Namespace 'root\wmi' `
        -SourceIdentifier 'AuraAtk' -ErrorAction Stop | Out-Null
    $wmiOk = $true
    Say "  Keyboard backlight keys: active (Fn brightness keys adjust this effect)." 'Green'
} catch {
    Say "  Keyboard backlight keys: unavailable (ASUS ATK WMI not present)." 'DarkGray'
}

# Report the real cost of talking to the device, once, after the loop has
# settled. This is the number that decides whether a frame rate is
# achievable: two synchronous feature reports per frame, and if that pair
# costs more than the frame budget the light cannot land evenly no matter
# what rate is requested.
$script:TimingAt = [DateTime]::UtcNow.AddSeconds(5)
$script:TimingDone = $false

# A TAP is deliberately coarse: 50/1000 = 5% per press, so a single keypress
# reads as an instant response. A held key then uses smaller timed steps.
$step = 50
# M4 lowers at 1% per 30ms; M5 raises at 1.5% per 30ms so the upward glide
# is noticeably faster without making the slider jump. rampMs must stay at
# least as long as the main loop sleep or that extra resolution is lost.
$rampStep = 10
$rampUpStep = 15
$rampMs = 30
# Fresh hold tokens arrive on the 15ms pump timer, with a 30ms repeat target.
# The engine keeps moving for this short grace period after the last token;
# it bridges one delayed UI tick without a long glide after release.
$loopMs = 30
# The app asks us to stop by creating this file. Being killed outright
# skips the cleanup below, which is what used to leave the last frame
# frozen on the keyboard.
$stopFile = Join-Path $stateDir 'stop.flag'
if (Test-Path $stopFile) { Remove-Item $stopFile -Force -ErrorAction SilentlyContinue }
# One-shot brightness taps written by KeyboardLighting.exe -BrightUp / -BrightDown
# (the G-Helper M4/M5 'Custom' actions). The first token is an immediate 5%
# step; continued tokens keep a 30ms fine ramp alive without restarting its
# clock. M4 moves down 1% per step and M5 moves up 1.5%. Never touches
# G-Helper's 4-step gate - the software master is the only brightness that moves.
$brightUpFile = Join-Path $stateDir 'bright_up.flag'
$brightDownFile = Join-Path $stateDir 'bright_down.flag'
$brightHoldMs = 120
$holdModeFile = Join-Path $stateDir 'hold_mode.txt'
# Seed with the CURRENT token values so a restart never replays the last
# press as a phantom tap (that was the 'slider moves on its own' bug).
$script:brightUpSeen = ''
$script:brightDownSeen = ''
try {
    $t = (Get-Content $brightUpFile -Raw -ErrorAction Stop).Trim()
    if ($t) { $script:brightUpSeen = $t }
} catch { }
try {
    $t = (Get-Content $brightDownFile -Raw -ErrorAction Stop).Trim()
    if ($t) { $script:brightDownSeen = $t }
} catch { }
$script:brightRampDir = 0
$script:brightRampNext = [DateTime]::UtcNow
$script:brightRampLast = [DateTime]::UtcNow
$script:GateReassertAt = [DateTime]::UtcNow
$script:brightPending = $false
$script:brightBurst = 0
$script:brightLatch = $false
$enginePidFile = Join-Path $stateDir 'engine.pid'
try { Set-Content -Path $enginePidFile -Value $PID -Encoding ASCII -ErrorAction SilentlyContinue } catch { }

# Take a handle to the owning app once, so the check in the loop is a cheap
# flag read rather than a process lookup sixty times a second. If the owner
# has already gone by the time we get here, treat it as no owner: a one-shot
# launched by an app that has since exited should still finish its job.
$ownerProc = $null
if ($OwnerPid -gt 0) {
    try { $ownerProc = [System.Diagnostics.Process]::GetProcessById($OwnerPid) }
    catch { $ownerProc = $null; Write-Log ("owner pid {0} not found at startup" -f $OwnerPid) }
    if ($ownerProc) { Write-Log ("watching owner pid {0}" -f $OwnerPid) }
}
$ownerNext = [DateTime]::UtcNow.AddSeconds(1)

# ---- waking back up -----------------------------------------------------
#
# Coming back from a closed lid is not one moment, it is a short untidy
# period: the USB port is still powering up, the firmware has taken its
# lighting back, and the backlight level may have been zeroed. A single
# repair attempt is a guess at when that has finished, and the old code
# guessed once, 800ms in, having blocked the loop with a sleep to get
# there. If the port was not ready yet the attempt was wasted and the
# keyboard stayed dark until something else happened to poke it - which is
# why it came back "eventually", or not until a key was pressed.
#
# So: try several times over the first few seconds, and never block.
# Repeating a repair that already worked costs one HID write and is
# invisible; missing the one chance is what the user actually notices.
$repairAt = New-Object System.Collections.ArrayList
function Schedule-Repair {
    $repairAt.Clear()
    $n = [DateTime]::UtcNow
    foreach ($ms in 0, 400, 1200, 2500, 5000) {
        [void]$repairAt.Add($n.AddMilliseconds($ms))
    }
}
# Assert the level once at startup too. If the app is launched while the
# level happens to be 0 - after a crash, or straight from a cold boot -
# the lighting would otherwise never appear at all.
[void]$repairAt.Add([DateTime]::UtcNow)

# Watched so a reopen can trigger the same repair a wake does.
$lastReopens = 0
try { $lastReopens = $eng.Reopens } catch { }

try {
    while ($true) {
        if (Test-Path $stopFile) {
            Remove-Item $stopFile -Force -ErrorAction SilentlyContinue
            Say "  Stop requested." 'Yellow'
            break
        }

        # Observe external/native input before computing any relative Fn or
        # legacy action. Applying a master never echoes its rounded projection.
        Sync-Live
        try { Sync-AliveSources } catch { Write-Log ('optional input sync failed: ' + $_.Exception.Message) }
        if (-not $NativeBrightness) {
        # --- M4/M5 brightness taps: paced like screen brightness -------
        $nowU = [DateTime]::UtcNow
        $tapDir = 0
        if (Test-Path $brightUpFile) {
            $tok = ''
            try { $tok = (Get-Content $brightUpFile -Raw -ErrorAction Stop).Trim() } catch { }
            if ($tok -ne '' -and $tok -ne $script:brightUpSeen) {
                $script:brightUpSeen = $tok
                $tapDir = 1
            }
        }
        if (Test-Path $brightDownFile) {
            $tok = ''
            try { $tok = (Get-Content $brightDownFile -Raw -ErrorAction Stop).Trim() } catch { }
            if ($tok -ne '' -and $tok -ne $script:brightDownSeen) {
                $script:brightDownSeen = $tok
                $tapDir = -1
            }
        }
        if ($tapDir -ne 0) {
            # Hold modes (hold_mode.txt, written by KeyboardLighting.exe
            # -HoldMode): tap sweeps only while fresh hold tokens arrive;
            # latch toggles a continuous glide; burst runs a fixed 20% glide.
            $mode = 'tap'
            try {
                $m = (Get-Content $holdModeFile -Raw -ErrorAction Stop).Trim()
                if ($m -eq 'tap' -or $m -eq 'burst' -or $m -eq 'latch') { $mode = $m }
            } catch { }
            if ($mode -eq 'latch') {
                if ($script:brightRampDir -eq $tapDir -and $script:brightLatch) {
                    $script:brightRampDir = 0
                    $script:brightLatch = $false
                    $script:brightPending = $false
                    $script:brightBurst = 0
                } else {
                    Set-Live ($script:LiveLevel + $tapDir * $step)
                    if ($script:LiveLevel -gt 0) { $script:LastOnLevel = $script:LiveLevel }
                    $script:brightRampDir = $tapDir
                    $script:brightRampNext = $nowU.AddMilliseconds($rampMs)
                    $script:brightLatch = $true
                    $script:brightPending = $false
                    $script:brightBurst = 0
                }
            } elseif ($mode -eq 'burst') {
                Set-Live ($script:LiveLevel + $tapDir * $step)
                if ($script:LiveLevel -gt 0) { $script:LastOnLevel = $script:LiveLevel }
                $script:brightRampDir = $tapDir
                $script:brightRampNext = $nowU.AddMilliseconds($rampMs)
                # The initial 5% plus 15% of fine steps makes one smooth 20% glide.
                $burstStep = Get-BrightRampStep $tapDir
                $script:brightBurst = [int][Math]::Ceiling(150.0 / $burstStep)
                $script:brightLatch = $false
                $script:brightPending = $false
                $script:brightRampLast = $nowU
            } else {
                # The first token of a gesture is the immediate 5% tap. Later
                # tokens only refresh the held deadline; they must NOT restart
                # the ramp clock, or a token arriving on every engine tick
                # continually postpones the next step and the level barely moves.
                $gapMs = ($nowU - $script:brightRampLast).TotalMilliseconds
                $continuing = ($tapDir -eq $script:brightRampDir -and
                               $script:brightPending -and $gapMs -le $brightHoldMs)
                if (-not $continuing) {
                    Set-Live ($script:LiveLevel + $tapDir * $step)
                    if ($script:LiveLevel -gt 0) { $script:LastOnLevel = $script:LiveLevel }
                    $script:brightRampNext = $nowU.AddMilliseconds($rampMs)
                    $script:brightPending = $true
                    $script:brightRampDir = $tapDir
                } elseif ($nowU -ge $script:brightRampNext) {
                    if (($tapDir -gt 0 -and $script:LiveLevel -lt 1000) -or
                        ($tapDir -lt 0 -and $script:LiveLevel -gt 0)) {
                        Step-BrightRamp $tapDir
                        $script:brightRampNext = $nowU.AddMilliseconds($rampMs)
                    } else {
                        $script:brightPending = $false
                        $script:brightRampDir = 0
                    }
                }
                $script:brightLatch = $false
                $script:brightBurst = 0
                $script:brightRampLast = $nowU
            }
        } elseif ($script:brightRampDir -ne 0) {
            if ($script:brightBurst -gt 0) {
                if ($nowU -ge $script:brightRampNext) {
                    Step-BrightRamp $script:brightRampDir
                    $script:brightBurst--
                    $script:brightRampNext = $nowU.AddMilliseconds($rampMs)
                }
            } elseif ($script:brightLatch) {
                if ($nowU -ge $script:brightRampNext) {
                    if (($script:brightRampDir -gt 0 -and $script:LiveLevel -lt 1000) -or
                        ($script:brightRampDir -lt 0 -and $script:LiveLevel -gt 0)) {
                        Step-BrightRamp $script:brightRampDir
                        $script:brightRampNext = $nowU.AddMilliseconds($rampMs)
                    } else {
                        $script:brightRampDir = 0
                        $script:brightLatch = $false
                    }
                }
            } elseif ($script:brightPending) {
                if ($nowU -ge $script:brightRampLast.AddMilliseconds($brightHoldMs)) {
                    $script:brightPending = $false
                } elseif ($nowU -ge $script:brightRampNext) {
                    if (($script:brightRampDir -gt 0 -and $script:LiveLevel -ge 1000) -or
                        ($script:brightRampDir -lt 0 -and $script:LiveLevel -le 0)) {
                        $script:brightPending = $false
                        $script:brightRampDir = 0
                    } else {
                        Step-BrightRamp $script:brightRampDir
                        $script:brightRampNext = $nowU.AddMilliseconds($rampMs)
                    }
                }
            }
        }

        }

        # The app that owns us has gone. Leave by the same door as a normal
        # stop, so -OnExit is honoured and the device is released instead of
        # being left frozen on the last frame.
        if ($ownerProc -and [DateTime]::UtcNow -gt $ownerNext) {
            $ownerNext = [DateTime]::UtcNow.AddSeconds(1)
            $gone = $false
            try { $gone = $ownerProc.HasExited } catch { $gone = $true }
            if ($gone) {
                Say "  The app that started us has closed. Shutting down." 'Yellow'
                Write-Log ("owner pid {0} exited - stopping" -f $OwnerPid)
                break
            }
        }

        # Sampled repeatedly rather than once. The interesting number is
        # not the steady state - that has measured fine - but the rare
        # stall, and a single reading five seconds in cannot show whether
        # those are isolated or building up. Each line resets the worst
        # and late counters so every entry describes its own interval.
        if ([DateTime]::UtcNow -gt $script:TimingAt) {
            $script:TimingAt = [DateTime]::UtcNow.AddSeconds(60)
            $budget = [int](1000000 / [Math]::Max(1, $eng.Fps))
            $msg = ('device write {0} us/frame (worst {1}), budget {2} us at {3} fps, late frames {4}, failed writes {5}, reopens {6} in last interval; lock {7}, fallbacks {8}, dither {9}, range R{10}/G{11}/B{12}, lock retries {13}{14}' -f `
                    $eng.WriteUs, $eng.WriteUsMax, $budget, $eng.Fps, $eng.LateFrames, $eng.WriteFails, $eng.Reopens, `
                    $(if ($eng.ExclusiveLock) { 'exclusive' } else { 'SHARED' }), $eng.LockFallbacks, `
                    $(if ($eng.UseDither) { 'on' } else { 'off' }), $eng.MaxR, $eng.MaxG, $eng.MaxB, `
                    $eng.LockRetries, $(if ($eng.ExclusiveLock) { '' } else { (Get-LightingRivals) }))
            if (-not $script:TimingDone) {
                $script:TimingDone = $true
                Say ("  Timing: {0}" -f $msg) 'DarkGray'
            }
            # A shared handle is the one reading here that means another program
            # is writing frames over ours, so it should not sit at INFO among
            # the ordinary timings where it is easy to scroll past.
            if ($eng.ExclusiveLock) { Write-Log $msg } else { Write-Log $msg 'WARN' }
            $eng.WriteUsMax = 0
            $eng.LateFrames = 0
            $eng.WriteFails = 0
        }
        # --- resume from sleep / display wake / session switch ---
        if ($resumeOk) {
            if ([AuraPowerWatch]::ConsumeWakes() -gt 0) {
                Write-Log 'wake/session event - scheduling lighting repair'
                Schedule-Repair
            }
        }

        # --- system info + automatic overlays ---
        $script:SysTick++
        if ($script:SysTick -ge 4) {          # four supervisor passes; nominal 120ms, work can delay
            $script:SysTick = 0
            $script:Sys.Poll()

            if ($OverlayOn) {
                $b   = $script:Sys.Battery
                $ac  = $script:Sys.OnAc
                $now = $eng.Now

                # power cable plugged in or pulled out
                if ($script:LastAc -ne $null -and $ac -ne $script:LastAc) {
                    $eng.OverlayMode  = 1
                    $eng.OverlayUntil = $now + 4.0
                }
                $script:LastAc = $ac

                # crossed a low-battery threshold on battery power
                if (-not $ac -and $b -ge 0) {
                    foreach ($thr in 20, 10, 5) {
                        if ($b -le $thr -and $script:LastPct -gt $thr) {
                            $eng.OverlayMode  = 1
                            $eng.OverlayUntil = $now + 5.0
                        }
                    }
                }
                # charging milestones: show the fill while it climbs past
                # 80% and again when it reaches full
                if ($ac -and $b -ge 0) {
                    foreach ($thr in 80, 100) {
                        if ($b -ge $thr -and $script:LastPct -lt $thr) {
                            $eng.OverlayMode  = 1
                            $eng.OverlayUntil = $now + 5.0
                        }
                    }
                }
                if ($b -ge 0) { $script:LastPct = $b }
            }
        }

        # --- the device itself came back ---
        # A reopen means the handle died and was re-established: the port
        # was power-cycled, or the keyboard re-enumerated. The firmware
        # reverts to running its own lighting across that, and the backlight
        # level can come back at zero, so this needs the same repair as a
        # wake. It is also the reliable signal - it fires when the device is
        # genuinely back, however long that took, rather than at a time we
        # guessed in advance. The counter only moves on a successful reopen,
        # so a device that is really gone cannot spin this.
        $rc = $lastReopens
        try { $rc = $eng.Reopens } catch { }
        if ($rc -ne $lastReopens) {
            $lastReopens = $rc
            Write-Log ("device reopened ({0}) - scheduling lighting repair" -f $rc)
            Schedule-Repair
        }

        # --- run any repair that has come due ---
        if ($repairAt.Count -gt 0) {
            $nowU = [DateTime]::UtcNow
            $due  = $false
            # RemoveAt shrinks the list every pass, so this always ends.
            while ($repairAt.Count -gt 0 -and $nowU -ge $repairAt[0]) {
                $due = $true
                $repairAt.RemoveAt(0)
            }
            if ($due) {
                [void](Set-KbdBacklight $KbdBacklight)
                [void]$eng.PinGate(3)
                $eng.ReAssert()
                foreach ($z in $eng.Groups) { $z.LiveDirty = $true }
            }
        }

        # --- G-Helper containment watchdog, once a minute ---
        if ($script:GhWatchdogOn -and [DateTime]::UtcNow -ge $script:GhNextCheck) {
            $script:GhNextCheck = [DateTime]::UtcNow.AddSeconds(60)
            try {
                # Stand down rather than fight. If five repairs have not made the
                # containment stick then something else keeps rewriting that
                # file, and restarting G-Helper every ten minutes forever is
                # worse than leaving it alone and saying so once, loudly.
                if ($script:GhRepairs -ge 5 -and -not $script:GhGaveUp) {
                    $script:GhGaveUp = $true
                    Write-Log 'G-Helper containment did not stick after 5 repairs; watchdog standing down. Run Setup.bat or set it by hand' 'WARN'
                }
                if (-not $script:GhGaveUp) {
                    $ghDrift = Get-GHelperDrift
                    if ($ghDrift) { Repair-GHelper $ghDrift }
                }
            } catch { }
        }

        if ($wmiOk) {
            $ev = Get-Event -SourceIdentifier 'AuraAtk' -ErrorAction SilentlyContinue
            while ($ev) {
                $code = 0
                try { $code = [int]$ev.SourceEventArgs.NewEvent.EventID } catch { }
                Remove-Event -EventIdentifier $ev.EventIdentifier -ErrorAction SilentlyContinue
                # One physical press must move the level exactly once. The
                # same keys also arrive on the app's ASUS HID listener, so
                # whoever gets there first stamps fnstamp.txt and the other
                # path stands down instead of double-stepping.
                $fnNow = [DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds()
                $fnDup = $false
                if (Test-Path $fnStampFile) {
                    try {
                        $fnPrev = [long]((Get-Content $fnStampFile -Raw -ErrorAction Stop).Trim())
                        if ($fnPrev -gt 0 -and ($fnNow - $fnPrev) -lt 200) { $fnDup = $true }
                    } catch { }
                }
                if (-not $fnDup) {
                    try { Set-Content -Path $fnStampFile -Value $fnNow -Encoding ASCII -ErrorAction SilentlyContinue } catch { }
                    switch ($code) {
                        0xC4 {
                            Set-Live ($script:LiveLevel + $step)
                            if ($script:LiveLevel -gt 0) { $script:LastOnLevel = $script:LiveLevel }
                        }
                        0xC5 {
                            Set-Live ($script:LiveLevel - $step)
                            if ($script:LiveLevel -gt 0) { $script:LastOnLevel = $script:LiveLevel }
                        }
                        0xC7 {
                            if ($script:LiveLevel -gt 0) {
                                $script:LastOnLevel = $script:LiveLevel
                                Set-Live 0
                            } else {
                                Set-Live $script:LastOnLevel
                            }
                        }
                    }
                }
                # G-Helper and similar tools hear these same keys and step the
                # EC's own 0..3 backlight gate - which gates EVERYTHING (its
                # level 0 blacks the keyboard out under us) and is exactly the
                # clashing the smooth master is meant to replace. Pin the gate
                # back to full now, and again shortly after, so our software
                # master stays the only brightness that moves.
                [void](Set-KbdBacklight 3)
                [void]$eng.PinGate(3)
                [void]$script:repairAt.Add([DateTime]::UtcNow.AddMilliseconds(200))
                [void]$script:repairAt.Add([DateTime]::UtcNow.AddMilliseconds(600))
                $ev = Get-Event -SourceIdentifier 'AuraAtk' -ErrorAction SilentlyContinue
            }
        }

        # Keep the EC 0..3 backlight gate pinned at full. G-Helper's 4-step
        # keys and its idle-timeout timer can drop that gate at any moment,
        # and the smooth master needs the whole range underneath at all
        # times - so lock it on a slow cycle as well as on every Fn event.
        # The HID gate pin is a cheap 51-byte feature report: hold it every
        # tick so G-Helper's Fn steps and idle timer never win the 0..3 gate
        # for more than a blink. The WMI pin stays on the slower cycle.
        [void]$eng.PinGate(3)
        $script:GateTick++
        if ($script:GateTick -ge 8) {
            $script:GateTick = 0
            [void](Set-KbdBacklight 3)
        }

        # --- full live theme: effect, colours, speed and the toggles ---
        # The control panel writes this whenever anything changes, so the
        # lighting follows along without being torn down and restarted.
        if (Test-Path $themeFile) {
            try {
                $stamp = (Get-Item $themeFile -ErrorAction Stop).LastWriteTimeUtc.Ticks
                if ($stamp -ne $script:ThemeStamp) {
                    # Parse BEFORE recording the stamp. Recording it first
                    # meant a read that failed - an empty or half-written
                    # file - consumed the change: the stamp said "seen" but
                    # nothing had been applied, and the update was lost
                    # until something else happened to touch the file. The
                    # panel now writes atomically, so this should not
                    # trigger, but a dropped settings change is bad enough
                    # to be worth being certain about.
                    $raw = Get-Content $themeFile -Raw -ErrorAction Stop
                    if (-not $raw -or -not $raw.Trim()) { throw 'empty theme file' }
                    $j = $raw | ConvertFrom-Json
                    $script:ThemeStamp = $stamp

                    # The panel writes one block per group. Anything the bar
                    # block leaves out inherits the keyboard's value, so an
                    # old single-group theme file still works unchanged.
                    Apply-LiveTheme $j
                }
            } catch {
                Write-Log ('theme apply failed: ' + $_.Exception.Message)
            }
        }

        Start-Sleep -Milliseconds $loopMs
    }
}
finally {
    Stop-AliveSources
    try { if ($script:Audio) { $script:Audio.Stop() }; if ($script:Screen) { $script:Screen.Stop() } } catch { }
    try { [AuraPowerWatch]::Stop() } catch { }
    Unregister-Event -SourceIdentifier 'AuraAtk' -ErrorAction SilentlyContinue
    Say ""
    switch ($OnExit) {
        'white'    { Say "  Stopping. Leaving the keyboard plain white." 'Yellow' }
        'firmware' { Say "  Stopping. Handing lighting back to the keyboard firmware." 'Yellow' }
        default    { Say "  Stopping. Turning the lighting off." 'Yellow' }
    }
    $eng.Stop()
    # Leave the keyboard in the state the user asked for. 'white' keeps the
    # keys readable in the dark once the app is gone.
    if ($OnExit -eq 'white') { $eng.Solid(255,255,255) } else { $eng.Blank() }
    $eng.Close()
    # Blank() publishes an all-off frame, but once we exit nothing is
    # driving the keyboard at all. Remove the file so the panel shows its
    # idle state rather than a stale frame.
    try {
        $ff = Join-Path $env:LOCALAPPDATA 'KeyboardLighting\frame.txt'
        if (Test-Path $ff) { Remove-Item $ff -Force -ErrorAction SilentlyContinue }
        $ep = Join-Path $env:LOCALAPPDATA 'KeyboardLighting\engine.pid'
        if (Test-Path $ep) { Remove-Item $ep -Force -ErrorAction SilentlyContinue }
    } catch { }
    # Only hand control back to the keyboard's own firmware when that is
    # what was asked for. Re-enabling autonomous mode makes the firmware
    # repaint immediately, which would wipe the off/white we just set.
    $h2 = $INVALID
    if ($OnExit -eq 'firmware') {
        $h2=[HidNative]::CreateFileW($devPath,$GENRW,$SHARERW,[IntPtr]::Zero,$OPENEXIST,[uint32]0,[IntPtr]::Zero)
    }
    if ($h2 -ne $INVALID) {
        $pp2=[IntPtr]::Zero
        if ([HidNative]::HidD_GetPreparsedData($h2,[ref]$pp2)) {
            if ($rCtrl) {
                $cb=New-Object byte[] $featLen; $cb[0]=[byte]$rCtrl.Rid
                [void][HidNative]::HidP_SetUsageValue(2,0x59,0,[uint16]$U_AUTONOMOUS,[uint32]1,$pp2,$cb,[uint32]$cb.Length)
                [void][HidNative]::HidD_SetFeature($h2,$cb,$cb.Length)
            }
            [void][HidNative]::HidD_FreePreparsedData($pp2)
        }
        [void][HidNative]::CloseHandle($h2)
    }
}
