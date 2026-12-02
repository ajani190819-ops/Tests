# Alive and optional room brightness

**Alive is an additional pattern, not a replacement for any existing effect.**
Select it independently for Keys or Light Bar. It uses that group's palette,
Effect Speed, direction, Mirror/Loop, brightness and enabled state. Broad pools
of light now roam, stretch, gather and split even with every input disabled.

## Controls

In the native Prism panel, scroll to **Alive inputs & room brightness**.
The legacy panel has **Alive / room inputs...**, with an explicit Apply button.
Inputs are global; each group still selects its own effect and colour settings.

- **Computer**: use CPU load, battery state and time since last input as coarse
  activity signals. No typed text, foreground app names, game classification,
  location, face/emotion recognition or speech understanding. Context labels
  such as resting, active, busy and sound are heuristics, not scene detection.
- **Playback**: let Alive use sound energy from all active Windows output
  devices (games, music and videos together). This is NOT the microphone. The
  Music patterns retain their separate playback demand; this switch does not
  disable their source. See [all-playback scope and limitations](PLAYBACK.md).
- **Microphone**: use the default Windows capture endpoint's sound energy.
- **Camera**: use the first enumerated Windows video camera for approximate
  image brightness and coarse left/right movement. The camera's global
  **Mirror** option reverses these regions for a selfie view.
- **Room brightness**: separate optional gain for **any pattern**. It requires
  the camera and is not dependent on selecting Alive.

Computer context defaults on. Playback, microphone, camera and automatic room
brightness default OFF. Choosing Alive, loading a colour preset or updating
Prism never grants camera/microphone consent. Enabling either physical input
asks for confirmation with No selected. Windows privacy settings remain in
charge: missing, busy, denied, disconnected or unsupported devices are allowed
outcomes, not a reason to bypass permission settings.

## Autonomous motion

Alive now moves like a soft shifting body rather than a nearly stationary
wave: one broad pool slides across the group while a second stretches away,
catches up and merges. Their widths keep changing, so this is not a rigid
repeating comet or an all-zone breathing pulse. The palette flows through the
shape more visibly too. A one-colour palette still shows the moving body through
its light/dark distribution; a lit floor prevents black gaps between pools.

Reverse reverses the whole motion. Mirror folds it symmetrically; Loop carries
it across the group's seam instead of jumping. Keys and Bar retain their own
speed and elapsed phase: a rate change samples the same motion more or less
finely, not faster or slower. Changing the other group's effect/settings does
not restart it. No new control or saved preference is needed.

This motion is generated locally without camera, microphone or playback input.
Its spatial envelope multiplies the existing reactive glow instead of replacing
it: Computer/Sound/Movement still lift the same part of the motion at the same
phase, including with a one-colour palette. It does not raise the manual gain,
change the brightness curve or override Off. No other pattern is retuned.

On the G615JPR this is **four broad keyboard zones**, not literal per-key
symbiote tendrils. Bar movement uses only its existing mapped positions; this
change does not establish the physical lamp count/order or fix mapping/flicker.

## What visibly reacts

- **Typing / mouse use:** Computer input now lifts the whole group's glow
  promptly instead of remaining almost unchanged for a minute. Recent-input
  influence falls over a three-second window; CPU load adds a separate lift.
  It uses last-input time, not individual keys or their contents. Continuous
  typing tends to hold the glow up; this is not a per-keystroke flash effect.
- **Sound:** opted-in playback or microphone energy produces a stronger lift,
  including ordinary levels well below full scale. A small noise floor and an
  Alive-only response curve avoid treating silence as activity. The existing
  Music FFT/response equations and playback/microphone separation are retained;
  playback routing now covers all active outputs.
- **Movement:** small changes in a camera region receive more emphasis, giving
  that side a brighter highlight instead of a barely measurable global change.
  Noise and uniform exposure rejection remain; regions are not hand tracking.

Inputs have a quick, eased attack (0.12-second time constant) and a soft
0.9-second release. These are elapsed-time constants, not completion deadlines
or a promise of physical LED latency. The small background wave remains quiet;
the new traveling shape redistributes it without diluting same-phase input lift.
No target rate, saved speed, palette, manual master or other effect is changed.
This is a separate Alive response correction, not a fix claim for the existing
gradient flicker or hardware mapping audits.

The input card now shows **Computer / Sound / Movement** live response meters;
the legacy dialog shows the same percentages. These are relative response
strengths, **not CPU utilisation, measured volume, lux or recognition**. A zero
means no contribution from that source (including disabled, stale or unused
inputs). The native panel shows `--` if current meter status is unavailable.
The bridge refreshes at most four times per second; panel polling/Windows work
can add delay. Capture-state indicators remain separate from response strength.

To see the default response without enabling a sensor: select Alive for Keys,
leave Computer on, pause typing/mouse use for about five seconds, then resume.
The Computer meter and glow should lift, then settle after you stop. This is an
optional visual check, not a new log or settings-reset requirement. Very low
manual/zone brightness or an all-black palette can naturally hide a response;
Prism never raises your saved master or overrides Off to force one visible.

## Darker room = brighter lights

The optional relationship is deliberately inverse: a darker camera estimate
raises the lights; a brighter estimate dims them. The saved manual master is
the maximum, not an automatically rewritten slider. Manual 0% stays off.
The per-group brightness still multiplies that master through the same existing
brightness curve. Automatic readings never feed back into saved MasterLevel or
live.txt, so an automatic dim cannot become the next manual brightness input.

The initial limits are **100% of manual master in a dark room** and **30% in a
bright room**. These are configurable implementation defaults, not a calibrated
measurement of your room. Use **Limits / Calibrate** for native limit presets,
or the legacy dialog's numeric limits. Explicitly switching automation off
restores the exact manual path immediately.

For relative calibration, enable and allow the camera to warm, then learn a
DARK view and a BRIGHT view. Their relative readings must differ by at least
5% of the camera's range. Reset calibration does not change permissions.
Tiny target changes have a deadband and output follows a five-second time
constant to avoid hunting. A time constant is not a fixed five-second completion
deadline. Smoothing uses elapsed time, not the selected update rate.

**This is a camera estimate, NOT lux or an ambient-light sensor.** Auto-exposure,
a bright display, scene content, a privacy shutter, an occluded lens and camera
position can all mislead it. A covered lens may look dark and raise output up
to the saved master. If camera exposure hides room changes or calibration is
unusable, leave this optional feature off and use manual brightness.

## Privacy, status and fallback

Camera frames and short audio-analysis buffers stay in memory. No video/audio
recording, transcription or upload is implemented. The camera reduces a frame
to a fixed luminance grid and four movement regions, with exposure-change
rejection, eight-sample warmup and at most four analyses per second. The owner
selected camera/microphone support as build scope, not permission for the agent
to activate a device; all automated checks use synthetic sources.

The panel and tray tooltip show opening, warming, active and stopping capture
states. The camera/OS indicator may remain on during opted-in use, including
while Prism is in the tray. The numeric sensor-status.json bridge contains only
camera/mic states, relative luminance, gain, a coarse mood and three relative
input strengths. It contains no key identities, image/audio samples or history.
Panels reject a status older than four seconds or timestamped in the future;
meters cannot retain a stale nonzero reading after that fallback.

Optional physical inputs are detached/stopped when the session locks,
disconnects or suspends, all lights are disabled/zero, their switches are off,
or no selected effect/automatic mode needs them. Source demand is polled about
every quarter second; actual device shutdown still depends on Windows/driver
response. A still-closing capture is retained, not overlapped with a new one.
Unavailable devices retry slowly. Closing Prism stops its owned sources.
Music effects continue to demand playback independently of Alive's opt-in;
that capture now includes all active output devices, not just the default one.

Camera data older than two seconds, a future timestamp or an unavailable camera
is not treated as darkness. Alive settles to its autonomous bed; enabled room
automation gently returns toward the manual level. Stale audio energy is ignored.
Saved opt-ins restore on restart without applying a stale theme's brightness,
zone flags or update rate. Existing/unknown preference members are preserved.

## Releasing the camera and microphone

Turning either input Off revokes Prism's capture, not just its lighting effect.
An opening camera is cancelled at acquisition boundaries. Cleanup explicitly
shuts down its media source and the activation object's cached source, drains
any outstanding callback buffer, then releases reader/type/attribute/source and
enumeration references before ending its Media Foundation/COM session.
Microphone capture stays **WASAPI shared mode**, separate from playback. Off
cancels late opening, stops its client and releases capture/client interfaces.
No other application's devices, volume, routing, privacy or exclusive-mode
settings are changed. No app-detection or automatic priority/yield rule is added.

**Stopping means release is still in progress**, even if its switch is already
unchecked. A first Stop waits at most 800ms for the camera or 400ms for audio
on the supervisor; cleanup continues on the owning worker, with no repeated
wait on each poll. These are responsiveness bounds, not a device-release deadline.
A stuck driver/callback can leave Stopping visible; Prism retains that owner and
will not start an overlapping capture if the switch is turned back on.

When inputs are On, concurrent use by a calling/recording app still depends on
Windows, its camera frame server and the driver. Camera sharing is not guaranteed;
a missing/busy/denied device falls back without forcing it open. To reserve a
physical input for another app, leave that Prism input Off. There is no need to
enable a sensor to use playback-reactive Music effects.

The release replay executes actual camera and microphone lifecycle code with
synthetic native/COM factories: normal release, Off during setup, acquired-pointer
failure cleanup, slow shutdown, a delayed callback, repeated Off and non-overlap.
Separate fake other-app leases are invariants, **not a real interoperability test**.
Actual camera/microphone sharing or release alongside Zoom or another app remains
an owner-use acceptance check; no physical device or call was activated by these
regressions. No fresh log or settings reset is required.

## Hardware and verification boundary

The owner's G615JPR keyboard specification is four broad RGB zones, not per-key
lighting. Camera regions are coarse inputs to the existing zone map; they do
not establish lamp IDs/order, create additional keyboard zones or prove the
light-bar segment count. The previous mapping/capability and physical-flicker
audits remain open.

The saved 5-240 updates/second target, independent group phase/speed, palettes,
Balance/Steady/dither choices, exact master, bindings and working M4 are retained.
Higher targets sample the same motion more finely. Device intervals, HID costs,
pacing/retries, unchanged-frame skipping and sustained-load backoff still apply;
144/240 requested is not guaranteed hardware FPS. Camera/audio processing may
add system load; no hardware throughput or physical flicker claim is made.

Portable production-math/control/state regressions and synthetic C#5/PowerShell
replays exercise policy and lifecycles without devices. They do not establish
Windows privacy prompts, real driver compatibility, camera calibration quality,
left/right physical mapping, microphone operation or LED appearance on your
laptop. Those remain optional owner-use checks. Fresh logs are never a gate.
