# Alive and optional room brightness

**Alive is an additional pattern, not a replacement for any existing effect.**
Select it independently for Keys or Light Bar. It uses that group's palette,
Effect Speed, direction, Mirror/Loop, brightness and enabled state. Broad pools
of light can roam, stretch, gather, split, stay engaged and rest even with every
physical input disabled. Sleep and energy below are animation state, not human
fatigue or a request to suspend Windows.

## Controls

In the native Prism panel, scroll to **Alive inputs & room brightness**.
The legacy panel has **Alive / room inputs...**, with an explicit Apply button.
Inputs are global; each group still selects its own effect and colour settings.

- **Computer**: use CPU load, battery state and time since last input as coarse
  activity signals, plus the optional local-clock sleep preference. No typed
  text, foreground app names, game classification, location, identity/emotion recognition or speech understanding. Legacy Context
  labels are input heuristics; separate Alive labels report animation states.
- **Playback**: let Alive use sound energy from all active Windows output
  devices (games, music and videos together). This is NOT the microphone. The
  Music patterns retain their separate playback demand; this switch does not
  disable their source. See [all-playback scope and limitations](PLAYBACK.md).
- **Microphone**: use the default Windows capture endpoint's sound energy.
- **Camera**: use the first enumerated Windows video camera for approximate
  image brightness and four coarse left/right movement regions. The camera's
  global **Mirror** option reverses these regions for a selfie view. This is
  still four-region motion, not a face detector. Face position has its own
  separate consent below; existing Camera permission never enables it.
- **Face/head position**: in **Options / Front**, separately opt into Windows'
  local face detector using the same permitted camera frames, only for a lit
  Alive group. Follow horizontal position, not identity, gaze or head rotation.
  The legacy Apply dialog has the equivalent separate checkbox.
- **Room brightness**: separate optional gain for **any pattern**. It requires
  the camera and is not dependent on selecting Alive.
- **Options / Front** (native) opens the local-clock switch, night start/end
  hours and Alive-only Bar front alignment, alongside existing room limits and
  calibration. The legacy dialog exposes the same values with Apply.

**Clock** defaults ON but requires Computer ON. The configurable default night
window is **23:00 to 07:00 local time**, with one-hour preference ramps at its
edges; equal start/end hours disable the bias. Unknown time has no night bias.
These are authored defaults, not owner-agreed hours or a forced sleep schedule.
Clock use does not enable the camera, microphone or playback.

**Bar front** means the laptop's perimeter edge nearest the user/palm rest, not
the keyboard's left-to-right axis. Its 0..999 value is a point on the existing
saved Bar path. Default 500 leaves that path unchanged; it is not a measured
physical front or a certified first lamp/seam. Native presets step by 12.5% and
fine actions by 1%; the legacy number editor accepts any 0..999 value. This
remaps only Alive sampling, never lamp order or another effect. Loop closes
the path; non-Loop retains open-path behavior, and Mirror keeps two copies.
Aligning the head does not force a change to those saved choices.

Computer context defaults on. Playback, microphone, camera, face position and
automatic room brightness default OFF. Choosing Alive, loading a colour preset or updating
Prism never grants camera/microphone consent. Enabling either physical input
asks for confirmation with No selected. Face position asks for its own
confirmation (also No selected), and camera confirmation too if needed.
Camera Off also unchecks face position; Face position Off need not stop an
independently demanded room/movement camera. Windows privacy settings remain in
charge: missing, busy, denied, disconnected or unsupported devices are allowed
outcomes, not a reason to bypass permission settings.

## Optional local face/head position

This is real rectangle detection by the built-in Windows
`Windows.Media.FaceAnalysis.FaceDetector`, not a renamed movement meter.
It cannot identify a person, estimate gaze, head rotation or emotions. There
is no new camera session, external model download, cloud/service, recording,
face template, saved history or runtime learning. Only the latest numerical
rectangle is exposed in the existing preview; no images leave transient RAM.

Initial selection prefers the largest face (centre breaks close ties). Two
geometrically consistent sightings are required; a nearby similarly sized box
is retained briefly rather than immediately jumping to a larger newcomer.
This continuity is geometry, not recognition, identity or a confidence score.
The native inspector shows raw frame x/y, box size, candidate count and age;
Camera Mirror and each group's Reverse/Mirror/front transform the movement,
not those raw camera coordinates. Vertical position is displayed, not a second
LED steering axis. A keyboard has four broad zones, not per-key tendrils.

Detection runs on a separate below-normal worker. The capture callback makes
an aspect-preserving Gray8 copy no larger than 320x240, drops superseded work,
and never waits for detection. Used/pending pixel buffers are cleared. A face
position is current only while both consents, lit Alive, session and capture
remain valid, and its capture age is at most 750ms. No face/searching, first
sighting/acquiring, tracked, stale, unavailable, paused and stopping are distinct
states, alongside Off/opening. Unsupported/failed detection stays unavailable
until Off/re-enable; it never substitutes guessed coordinates or opens another
source. Other permitted Alive inputs and autonomous behaviour still work.

Off, lock/suspend or losing capture detaches the sink and clears publication.
Stop does not join the detector from capture/render/UI. A native async call is
cancelled and drained before releasing its bitmap/COM ownership; a genuinely
stalled call can retain a **Stopping** owner, never an overlapping replacement.
Real Windows API availability, face accuracy/lighting/occlusion, camera driver
sharing, performance and physical alignment still require platform/device
acceptance. Synthetic rectangles and a blank-image OS probe cannot prove them.

## Tiny local controller and slower behavioural memory

Alive retains its frozen **10 inputs -> 12 tanh units -> 7 outputs**, with
**223 fixed parameters including biases**, evaluated locally in C#5. No Python,
model download, service, recording or runtime learning is needed. The policy does not
recognize scenes, games, identity or emotions, or learn about the owner. The
separate optional Windows detector supplies position only.

The ten bounded inputs are Computer activity, CPU load, sound energy, four
coarse camera movement regions, low-battery context, curiosity and goal
distance. Computer Off masks activity/load/battery/clock; optional features
reach inference only if enabled and fresh. Missing/stale sources become zero,
not a request to open another source. Playback and mic remain separate opt-ins;
curiosity, interest and animation energy add no sensor.

Four learned scores propose an **animation behaviour**, not a detected emotion:

- **rest**: settle locally with gentle organic motion;
- **explore**: choose a roaming destination, then travel/arrive/dwell;
- **attend**: gather toward a permitted coarse movement region or Computer load;
- **listen**: remain at the entry position; sound has no measured direction.

Three outputs supply aim, separation and pace. An authored supervisor adds
commitment, habituation and energy around these unchanged network outputs.
It does not replace them with random state switching or force equal time in
all behaviours. A seeded sequence varies lease/roam lengths, never the state.
The controller never writes brightness, speed, preferences or device commands.

### Stay engaged, then lose interest

A target is Computer, Sound or one of Move A-D, not a recognized object/person.
On entry, Alive captures its focus and destination. Initial acquisition still
has a 0.3-second floor (return-to-rest 0.8 seconds) and a 0.18 score margin.
Rest/explore minimum leases are 8..16 real seconds; attend/listen 6..12 seconds.
An interesting target can hold **past** its minimum lease. It is not a timer
that periodically makes Alive run to a new state.

Interest fades as an unchanged source becomes familiar. A short disappearance
keeps its target/destination through a three-second loss grace; another camera
region cannot silently steal that focus. A genuinely stronger fresh competing
stimulus can interrupt, subject to a short acquisition guard and enough energy.
Loss, faded interest, stronger interruption and need for rest have distinct
runtime reasons. Those thresholds are authored animation defaults, not a
claim to measure human attention or natural tiredness.

Attend normally uses the network aim as its destination. Separately permitted,
fresh detected face position supplies an explicit authored eighth supervisory
stimulus and measured horizontal aim, not an eleventh network feature or a
retrained model. On Bar, both face and coarse movement aim are restricted to
the **front half of the perimeter**, rather than mapping the user across the
back. Mirror, Reverse and saved Bar front remain meaningful. Face following
retains interest/loss grace/habituation, stronger-stimulus interruption, energy
and naps; it does not force permanent attention or fake a live box during loss. Explore
chooses a bounded destination near the network aim, offset toward the opposite
half, and changes it only on entry or arrival/dwell after its lease. Rest and
listen hold their entry position. Damped velocity moves toward the destination;
Loop takes the short signed route across its seam.

### Animation energy, daytime naps and protected sleep

Each group starts with animation energy 0.78. Awake behaviour consumes it,
rest more slowly than active behaviour; sleep restores it. After at least
three minutes awake, low energy can lead to a daytime nap. Quiet low-energy
night preference encourages an earlier, longer, deeper rest, but active input
can keep Alive awake. There is no hard bedtime or equal-state occupancy rule.

The default progression is drowsy (12s), light sleep, then deep sleep after
another 32s if night-biased or especially low on energy. A sleep episode lasts
roughly 2..9 minutes depending on night bias, entry energy and bounded seeded
variation. The existing background at entry is remembered so unchanged sound
or movement does not immediately undo sleep. Light sleep needs a stronger
new signal than drowsiness; deep sleep needs an even stronger signal sustained
for 1.5s. Brief/weak stimuli and clock changes alone do not wake it. Natural
completion or a sufficient stimulus enters a five-second waking/recovery phase.

Sleep depth slows travel/procedural motion and dims the envelope within the
existing manual gain. It never raises the master or defeats zero/Off. These
are designed animation timings, not a model of the owner's body or sleep.
Clock, night hours, Bar front and separate face-position consent are explicit
settings; behavioural timings are authored defaults, not inferred preferences.

### Fast perception, independent motion and honest colour

Perception stays at 20 decisions per wall-clock second with 120 integration
substeps. Commitment, interest, energy, sleep and wake timers use elapsed wall
time, not Effect Speed or render count. Saved group speed scales only travel,
autonomous arrival/dwell and body smoothing (integration capped at 8x; the saved
value is untouched). Catch-up uses the latest available input, not invented
sensor readings, and is bounded to 1.5s/180 substeps. Invalid/long suspend gaps
are excluded. Local clock/DST changes cannot skip an elapsed sleep timer.

The old deforming pools remain procedural muscle/fallback. Crossfading their
envelopes, not circular coordinates, avoids an antipode snap. Widths change,
pools merge/split, and a lit floor remains with a one-colour palette. The
reactive glow still multiplies this envelope: noticing input quickly need not
mean abandoning an interesting target or immediately waking from deep sleep.

Once control is ready, the **first palette colour belongs to the head**, not
a scrolling conveyor or an energy-driven hue shift. With two equal palette
colours on a Loop, the second colour is opposite it. Reverse, Mirror, Loop,
weights and blending remain the owner's choices; the broad secondary pool
means the head coordinate is not necessarily the brightest physical lamp.
A loop wraps by exactly one palette turn, retaining hue continuity.

All memory is independent per-group transient RAM: focus, adaptation baselines,
pose/goal/velocity, interest, energy and sleep. Unused, disabled, non-Alive or
zero-master/zone groups clear it. Permission revocation immediately forgets
the associated focus/memory; output smoothing and momentum can settle without
pretending an unchecked source is still sampled. Manual Off stays immediate.
There is no saved input/action history. All optional inputs Off still permits
autonomous rest/explore and energy-driven naps.

Keys/Bar keep independent palettes, speed/phase, direction, Mirror/Loop,
brightness and enablement. Reverse reflects neural coordinates and signs the
procedural muscle; camera features compensate for Reverse/global camera Mirror.
Group Mirror folds sampling positions. G615JPR remains four broad keyboard
zones, not per-key tendrils. Neither effect coordinates nor the new alignment
control certify the physical Bar's lamp count, seam or mapping.

Native/legacy slow status retains **Alive Keys / Bar: rest, explore, attend,
listen or off**, separate from the old input Context label. Sleep stages,
focus, energy and hold/interruption reasons are in the native inspector below.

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
  aim, split target and pace target. The four state rows also show the
  memory-adjusted drives; `>` marks the selected state. The header separates
  selected state/sleep stage, raw network winner and supervised drive winner.
- A **blue neural-centre dot**, **gold destination ring**, heading and current
  smoothed split/pace connect the decisions to movement. Reverse is applied;
  Mirror shows both folded copies and Loop can travel across the seam. These
  are effect coordinates, not a claim of physical lamp mapping or an exact
  brightness peak: the secondary pool and procedural muscle also contribute.
- **Animation energy, focus interest, habituation, novelty, sleep stage/depth
  and night preference** are the actual supervisor values, not simulated meters
  or measurements of a person. Current hold reason, last change and its age,
  remaining minimum hold, focus/loss age and sleep time explain why it stays or
  interrupts. Displayed timers are bounded to 600s. Bar track positions invert
  the Alive front map; its heading says path direction, not a physical compass.

The existing post-Push preview now appends one versioned numeric snapshot:
`\nA3:` + 129 fixed four-hex-digit words + rolling 16-bit check + newline (525
extra bytes): the previous eight globals/two 56-word group records, followed by
head consent, Camera Mirror, detector state, x/y/width/height/count/age-ms. It contains
enabled-input bits, three current relative meters, Clock/night hours/Bar front,
and both groups' state/winners/pose/goal/momentum, last-inference features/net
values and current supervisor energy/interest/sleep/reasons/timers/focus/drives.
It carries no raw audio/video, typed text, image, app name or history. It replaces
only the latest preview; there is no recording, telemetry upload or training.
The original count/RGB prefix and legacy readers remain compatible. The separate
`sensor-status.json` lifecycle/Context bridge adds numeric `HeadState` (11
fields total), never raw video or a history.

Publication reuses the existing up-to-20/s snapshot and latest-only background
writer; no disk I/O moves onto the renderer. The visible native panel consumes it
on its existing 45ms preview timer instead of waiting for the 600ms lifecycle
poll and 250ms supervisor publication. Meters do not add display easing. Unknown,
partial, corrupt, future, older-than-500ms, stopped-engine, permission-mismatched
or Clock/night/front/head-consent/Camera-Mirror-mismatched snapshots are not live.
Face freshness additionally includes time spent in the async preview/file;
nontracked geometry is zero, and revocation masks previously detected boxes. Unavailable Alive output stays neutral rather
than pretending to be a scrolling gradient. At a low render/device rate, updates
are necessarily less frequent; none of these intervals guarantees LED latency.

Computer's cheap existing last-input summary also gets a demand-gated 50ms
render-loop poll while Alive/Computer are in use. CPU/power remain on the slower
supervisor path (four passes, nominally 120ms plus work), not every render frame.
Capture lifecycle/tray notifications still use their original slow path.
Face detection uses the existing separately permitted camera, not another
source or background input-content collection.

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
- **Face/head position**: when separately enabled and actually tracked, Alive's
  head follows the measured horizontal position while its behaviour supervisor
  can stay interested, look away, listen or nap. This is not identity or gaze.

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
