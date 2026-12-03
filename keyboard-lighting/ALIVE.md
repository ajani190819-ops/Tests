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
  location, face/emotion recognition or speech understanding. Legacy Context
  labels are input heuristics; separate Alive labels report animation states.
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

## Tiny local controller and autonomous motion

Alive has a small real neural controller between its existing numerical inputs
and the moving body: **10 inputs -> 12 tanh units -> 7 outputs**, with **223 fixed
parameters including biases**, evaluated locally in C#5. No Python, model
download, service, recording or background training is needed. It does not
recognize scenes, games, people or emotions, or learn about the owner.

The ten bounded inputs are Computer activity, CPU load, sound energy, four
coarse camera movement regions, low-battery context, and two internal values:
curiosity/time since a destination choice and distance to that goal. Computer
Off masks activity/load/battery; optional features reach inference only if
enabled and fresh. Missing/stale sources become zero, not a request to open
another source. Sound retains playback/mic separation; curiosity adds no sensor.

Four learned scores select an **animation behaviour**, not a detected emotion:

- **rest**: settle locally with gentle organic motion;
- **explore**: choose roaming destinations as curiosity grows;
- **attend**: gather toward permitted coarse movement, or the centre under load;
- **listen**: sound-led roaming with different separation and pace.

Three sigmoid outputs supply aim, separation and pace. A bounded steering layer
turns them into a destination, damped velocity and gathering/splitting pools.
A 0.3-real-second acquisition hold, 0.8-second return-to-rest hold and 0.18
score margin avoid chatter. It never writes brightness, speed, preferences or
device commands. Perception now runs at 20 decisions per wall-clock second,
independent of Effect Speed; 120 wall-time integration substeps scale only
travel, autonomous dwell and shape smoothing by that group's speed (integration
capped at 8x; the saved value stays intact). A slow speed no longer means waiting
seconds for inference. At low render rates, substeps catch up using the latest
available input, not imaginary intermediate sensor readings. 5/60/144/240 targets
sample the same elapsed-time trajectory more or less finely. Sleep/invalid time
is excluded and catch-up work is bounded.

The old deforming pools remain as procedural muscle and a fallback. A smooth
crossfade of their **envelopes**, not circular coordinates, lets neural intent
steer most of the shape without an antipode snap on a loop. Widths keep moving,
the pools merge/split and a lit floor remains, even with a one-colour palette.
The envelope still multiplies the reactive glow, retaining meaningful
Computer/Sound/Movement contrast without raising the manual master.
Once neural control is ready, palette colour follows its centre rather than
scrolling continuously underneath it. A loop wraps by exactly one palette turn,
so a centre crossing does not introduce a hue jump. The pools still deform;
this is not a frozen gradient or an instruction to increase brightness.

In **attend**, the neural aim becomes the destination directly. **Explore** and
**listen** hold a bounded destination near that aim, offset toward the opposite
half with a small seeded variation (explore reach 0.30-0.44; listen 0.18-0.36).
They choose again on a state transition or after arrival/dwell, not every frame.
**Rest** holds the current position on entry. Damped velocity moves toward the
chosen goal; Loop takes the short way across its seam. Computer is scalar
activity/load, not a mouse-position tracker. These are authored animation
behaviours guided by the frozen network, not autonomous understanding.

Pose, goal, velocity, curiosity and a small seeded random sequence are per-group
transient RAM state. Unused, disabled, non-Alive or zero-brightness/master groups
clear it. No input/action history is saved. Input Off removes new influence at
the next input step; momentum settles rather than teleporting. All optional
inputs Off still permits autonomous rest/explore.

Keys/Bar keep independent palettes, saved speed/phase, direction, Mirror/Loop,
brightness and enablement. Reverse reflects neural coordinates and signs the
procedural muscle; camera coordinates compensate for Reverse and global camera
Mirror. Group Mirror still folds sampling positions; Loop closes the distance,
colour and glow seams. The G615JPR remains four broad keyboard zones, not
per-key tendrils. This does not establish the physical bar count/order/map.

Native status reports **Alive Keys / Bar: rest, explore, attend, listen or off**
separately from the compatible old **Context** indicator. The slow numeric
lifecycle bridge retains its two current state IDs and stale/future/engine-Off
fallback. The new fast inspector is described below.

## Live inputs -> network -> movement inspector

Scroll below the input switches to **Alive decision inspector**. Its **Keys / Bar**
buttons also select the main editing tab. This is a view of the running engine,
not a decorative network animation or a second simulation:

- **10 sampled inputs** are the exact bounded values used by the last inference.
  Camera A-D are in that group's transformed feature order, not a camera image.
  Curiosity and goal distance are internal state, not extra sensors.
- **12 hidden units** show their signed tanh activations (-1..+1), with a zero
  axis. These numbers are not a causal explanation or named recognizers.
- **7 outputs** show four sigmoid-scaled state scores (not probabilities), then
  aim, split target and pace target. `>` marks the selected state. The header
  separately shows the network winner when hysteresis holds a different state.
- A **blue neural-centre dot**, **gold destination ring**, heading and current
  smoothed split/pace connect the decisions to movement. Reverse is applied;
  Mirror shows both folded copies and Loop can travel across the seam. These
  are effect coordinates, not a claim of physical lamp mapping or an exact
  brightness peak: the secondary pool and procedural muscle also contribute.

The existing post-Push preview now appends one versioned numeric snapshot:
`\nA1:` + 78 fixed four-hex-digit words + rolling 16-bit check + newline (321
extra bytes). It contains enabled-input bits, three current relative meters and
both groups' state/winner/pose/goal/momentum, features, activations and outputs.
It carries no raw audio/video, typed text, image, app name or history. It replaces
only the latest preview; there is no recording, telemetry upload or training.
The original count/RGB prefix and legacy readers remain compatible. The separate
10-field `sensor-status.json` lifecycle/Context bridge is unchanged.

Publication reuses the existing up-to-20/s snapshot and latest-only background
writer; no disk I/O moves onto the renderer. The visible native panel consumes it
on its existing 45ms preview timer instead of waiting for the 600ms lifecycle
poll and 250ms supervisor publication. Meters do not add display easing. Unknown,
partial, corrupt, future, older-than-500ms, stopped-engine or permission-mismatched
snapshots are not shown as live. Unavailable Alive output stays neutral rather
than pretending to be a scrolling gradient. At a low render/device rate, updates
are necessarily less frequent; none of these intervals guarantees LED latency.

Computer's cheap existing last-input summary also gets a demand-gated 50ms
render-loop poll while Alive/Computer are in use. CPU/power remain on the slower
supervisor path (four passes, nominally 120ms plus work), not every render frame.
Capture lifecycle/tray notifications still use their original slow path. No new
sensor source, permission or input-content collection is introduced.

### Offline training and verification boundary

`python3 tools/train_alive_policy.py --train` distils an explicit authored
animation policy from 6,144 seeded synthetic examples over 2,400 Adam epochs.
There are no owner/device recordings or external datasets. The teacher and
training procedure are in that tool; `keyboard-lighting/alive-policy.json`
records architecture, parameters, provenance, checksum and validation. Only its
generated scalar constants are embedded in `Aura-Background.ps1`. Runtime never
reads the JSON or invokes the trainer.

`python3 tools/train_alive_policy.py --check` verifies the artifact, embedded
constants and held-out metrics without training or writes. On 4,096 separately
seeded examples the shipped network agrees with the **authored teacher** on
97.29% of state winners; action mean absolute error is 0.00776 on the 0..1 scale.
These measure distillation fidelity, not real-world intelligence, owner
preference or physical appearance.

Portable tests execute the actual forward pass, agent, input snapshot,
per-group integration and shader after mechanical syntax adaptation. They
check JSON/runtime parity, gating, history-dependent goals, state dwell,
bounded momentum, resets, independent speed, loop continuity and shape changes.
Actual C#5 Frame -> palette/Fade/master -> quantized Push replays cover neural
steering/output/state/reset at 5/60/144/240 as well as the original strong
response thresholds and organic gathering/splitting. Stock Windows
Framework/PowerShell CI is distinct from supplemental Linux CoreCLR replay;
neither proves real LED appearance, driver sharing or physical mapping.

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
The native meters now follow the fast preview/inspector path described above.
The compatible legacy dialog still uses its 250ms status polling; it does not
have the native inspector. Capture-state indicators remain separate from
response strength and retain their slower lifecycle cadence.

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
camera/mic states, relative luminance, gain, coarse input context, current
per-group behaviour IDs and three relative input strengths. It contains no key identities, image/audio samples or history.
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
