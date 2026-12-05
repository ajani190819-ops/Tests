# Alive and optional room brightness

**Alive is one shared creature with four activities: Tracking, Playing,
Resting and Listening.** Selecting it on either enabled output temporarily
makes all enabled Keys/Bar outputs show that activity, even if the peer has a
different saved effect. Disabled/Off outputs stay Off. No saved effect,
palette, speed, direction, brightness or sensor permission is overwritten.

The native **Alive activity** card shows **Energy / Interest**,
what it is doing, and a short reason. These are animation states, not a
measurement of a person's attention, fatigue, mood or emotions. The old
moving neural-diagnostic wall is no longer the default view.

## Controls

In the native Prism panel, scroll to **Alive inputs & room brightness**.
The legacy panel has **Alive / room inputs...**, with an explicit Apply button.
Inputs are global. Selecting Alive on either enabled output temporarily links
both enabled outputs; separate saved effects return when neither selects Alive.

- **Computer**: use CPU and reliably exposed built-in Windows GPU load,
  battery state and time since last input as coarse activity signals, plus the
  optional local-clock sleep preference. No load reading is called temperature. No typed
  text, foreground app names, game classification, location, identity/emotion recognition or speech understanding. Legacy Context
  labels are input heuristics; separate Alive labels report animation states.
- **Playback**: let Alive use sound energy from all active Windows output
  devices (games, music and videos together). This is NOT the microphone. The
  Music patterns keep independent playback demand when actually rendered. A
  peer's saved Music effect is not rendered and cannot demand capture while
  shared Alive overrides it. See [playback scope and limitations](PLAYBACK.md).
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
canonical perimeter path. Default 500 leaves that path unchanged; it is not a
measured physical front or a certified first lamp/seam. Native presets step by 12.5% and
fine actions by 1%; the legacy number editor accepts any 0..999 value. This
remaps only Alive sampling, never lamp order or another effect. Shared Alive
uses a closed perimeter and an open keyboard-width view, without rewriting
saved Loop/Mirror/Reverse choices. Those choices resume with separate effects.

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
The activity card shows tracked horizontal position and age, not a wall of
network diagnostics. The numeric preview retains the raw frame rectangle,
candidate count and age. Steering maps the rectangle's available horizontal
travel: `(centre - width/2) / (1 - width)`, clamped to 0..1. A full-frame-width
face has no lateral travel and maps to centre; invalid geometry is unavailable.
A box touching either frame edge therefore reaches the corresponding tracking
endpoint without the former extra aim/deadband margins. Raw rectangle telemetry
is unchanged. Camera Mirror then transforms that normalized input **once**;
keyboard-width and perimeter-front views map the same creature separately.
The Bar's tracking bounds remain its front half (logical 0.25..0.75 once the
existing smooth front-focus blend settles), not the full ring. Its configured
front anchor still rotates the Alive sampling map without reordering lamps.
Vertical position is not a second LED steering axis. A keyboard has four broad
zones, not per-key tendrils.

Face Tracking uses PD steering at the same fixed 120Hz substeps: proportional
error gain 4 and damping gain 4 on current velocity, with acceleration capped at
0.45 normalized units/s/s and the existing pace-dependent speed cap. This is
critically damped near the target; saturation bounds larger moves. Derivative
on velocity avoids a kick from stepped detector destinations. Integral gain is
zero: this animation pose has no constant physical load to cancel, so an
integrator would add wind-up rather than calibration. Goal smoothing remains,
but no face deadband leaves edge goals inset. Arrival cannot cross a held goal;
reversals brake, and revocation leaves an edge pose smoothly rather than snapping
to the normal roaming inset. No new persistent control state, settings UI or
permission. Other activities retain their existing steering.

Detection runs on a separate below-normal worker. The capture callback makes
an aspect-preserving Gray8 copy no larger than 320x240, drops superseded work,
and never waits for detection. Used/pending pixel buffers are cleared. A face
position is current only while both consents, lit Alive or Face Tracking, session and capture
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

## Independent Face Tracking

The effect selector also offers **Face Tracking** (`facetrack`, appended after
Alive without changing prior indices). It reuses only the fixed-step damped
pose controller, not the Alive policy, Energy/Interest, sleep or autonomy. Its
steady local palette holds on detection loss, clears on revocation and retains
each output's own palette/brightness/white balance. The peer's unrelated effect
is not linked. Existing Alive still takes precedence if selected on either
enabled output; change both selectors away from Alive for face-only operation.

The native shared panel then has face-only status and both position lanes,
without Alive gauges. Optional checked F1 pose telemetry follows the unchanged
553-byte A4 record; no new sensor/history stream. Settings, age, owner, consent,
Off and session gates remain authoritative. See [setup and behavior](README.md#face-tracking-only-separate-effect).
Sound-only direction is [conditional, not a loudness proxy](SOUND-DIRECTION.md).

## Four activities and two gauges

- **Tracking** follows fresh, separately permitted face position or the
  existing permitted camera movement regions. CPU load has no spatial
  direction and cannot pretend to be a camera target. A moving face renews
  interest; loss/familiarity can release it rather than parking forever.
- **Playing** deliberately chooses and travels between destinations, with
  short arrival/dwell periods, gathering and splitting. It works without
  sensors and explores the full keyboard/perimeter rather than mostly
  sitting at the centre or waiting for input.
- **Resting** settles low/exhausted animation energy into drowsy, light/deep
  rest and recovery, then wakes. The current pose and Bar front projection
  stay fixed: a local pool breathes there using the existing Breathing curve,
  slowed to a five-second cycle, rather than roaming or washing the whole
  output. Entry and wake blend smoothly; saved standalone Breathing is intact.
  Quiet allows recovery. Meaningful sustained sound can keep a tired creature
  awake or interrupt rest; no energy floor or free-energy grant is added to
  conceal exhaustion.
- **Listening** holds a nondirectional focus with gentle sway for steady
  sound, more rhythmic movement/colour for regularly timed pulses, and a
  restrained recoil for a new sustained very-loud event. The startle changes
  pose/pace, not manual gain, and does not invent a sound direction.

**Energy** is the creature's animation reserve, separate from **Interest**:
current stimulation after accumulated familiarity/repetition. Meaningful
changes renew Interest without refilling Energy. Staying with one activity
wears its appeal down, even when a continuously moving face or regular sound
keeps producing a signal; focus eventually releases rather than tracking
forever. A genuinely stronger new source may still earn attention. Autonomous
Playing also grows familiar across turnarounds instead of resetting boredom
at each destination. Exhausted Energy needs rest; low Interest needs a change.

Boredom/habituation stay internal, not a second overlapping visible gauge.
Both gauges come from one checked runtime snapshot. One shared **Alive activity**
panel below separate Keyboard and Light Bar colour previews shows Doing, State,
Energy / Interest, both Current/Destination lanes and Why. Awake state explains
face position/age, coarse camera movement or nondirectional sound when relevant;
sleep state explicitly says breathing in place. These are authored animation
states, not human emotion. The Keyboard/Bar settings tabs still edit saved
output choices, not a second creature; both coordinate lanes remain visible.
Off, stopped, stale, mismatched-owner or invalid snapshots stay unavailable.

## Computer arousal: load, not heat or emotion

Only built-in Windows CPU and optional GPU-engine counters are used. GPU
sampling starts lazily on a below-normal background worker, only for Computer
ON plus lit shared Alive in an allowed session. It samples about once a second;
rendering/UI do not open or wait for PDH. CPU and GPU readings older than three
seconds (or dated in the future) are ignored. Process contributions are summed
only within the same physical GPU engine, then the busiest engine and CPU are
combined by **maximum**, never by adding parallel percentages. Missing, denied
or unsupported GPU counters stay unavailable; CPU/other inputs still work.
Failures back off for 30 seconds. Off/session pause clears publication, cancels
the worker, and never overlaps a still-closing owner. No driver, monitoring
software, admin access, process-name tracking or temperature inference is added.
Actual temperature remains unavailable, not relabelled load.

Sustained heavy load gradually builds authored arousal (six-second rise and
18-second recovery time constants). Ordinary low load and a brief spike cannot
instantly turn it red. It makes travel more restless, changes body separation/
sway, and warms the chosen colours toward red by at most 28 percent. The
original palette stays recognizable, black stays black, and the saved colours
are not rewritten. The palette returns smoothly as pressure subsides. A small,
continuous **dim-only shimmer, at most 3.5 percent**, adds texture, not a strobe,
random flash or gain boost. All manual brightness/Off/safety limits still apply.
These are authored animation responses, not real stress or emotion detection.

## Shared activity, geometry and saved choices

The first enabled output selecting Alive owns the shared palette (**Keys wins
if both select it**), even when that selector is dimmed to zero and its enabled
peer is lit. All enabled/lit outputs use one normal-speed elapsed-time
controller, palette and phase. Saved peer effects, palettes, speed, Reverse,
Mirror and Loop do not split it into unrelated animations. Their values are
retained and resume when neither enabled output selects Alive. A disabled
Alive selector cannot commandeer an otherwise independent effect.

Each output still uses its own manual **Master / Brightness / Off** and the
normal output gain/curve, Steady/dither, hardware pacing and safety boundaries.
Alive never enables an Off output or raises a saved gain to force visibility.
All outputs muted clears transient activity; no lit output means no Alive-only
sensor demand. Save, bindings and the working M4 behavior are unchanged.

The keyboard view uses its **width**, with the middle corresponding to the
creature centre. The bar view uses the laptop **perimeter**: Tracking smoothly
narrows its aim toward the front half nearest the user/palm rest; Playing can
traverse the whole ring. A 0.65-second front-focus smoothing constant avoids a
teleport between these mappings. Drowsy/light/deep rest holds that projection
at its entry value, so a stationary logical pose cannot slide around the Bar
when Tracking ends. The normal projection transition resumes on waking.
Bar front alignment rotates only Alive's sampling on the existing lamp order. The published preview layout is the
canonical map actually rendered; leaving Alive restores the saved map.
Camera Mirror still flips incoming camera positions. Physical seam/start lamp,
bar count/order and left/right alignment are not certified by software tests.

## Listening and the chosen noise behavior

**Noise keeps it awake** means meaningful sustained sound can delay/interfere
with rest, not that every faint background hum or single spike does so.
Only enabled, permitted, fresh playback/microphone summaries contribute; if
both are permitted, their strongest fresh level and beat are used, not a
summed or diluted mix. Revocation, stale sources, lock and unused inputs clear
current sound/rhythm/startle cues, including a zero-elapsed-time frame. Body
momentum/history may settle without pretending a source is still live.

The authored hearing gate runs at 20Hz: a slowly adapting low-level floor
(minimum gate 0.065, or floor + 0.035) and about 300ms of substantial evidence
admit ordinary sustained sound. Tested low steady backgrounds and a 50ms loud
spike are ignored. Repeated pulses 0.24..1.5 seconds apart must have consistent
timing before rhythmic animation appears; sparse/irregular/tiny pulses are not
labelled rhythm. A normalized level above 0.82 for at least 100ms can produce a
startle, with a six-second holdoff and a **new threshold crossing** required.
A continuously held loud level cannot repeatedly startle after cooldown.
These are normalized signal heuristics, not calibrated decibels, melody/music
classification, speech understanding or emotion recognition. Music FFT/response
equations are unchanged. Startle adds no gain flash.

## Local controller, memory and recovery

The frozen local **10 inputs -> 12 tanh units -> 7 outputs / 223 parameters**
and trainer are unchanged. Four learned scores and three shape/motion values
remain inputs to an authored supervisor, not a restriction to the old visible
behaviors. Computer activity/load, permitted sound/four-region movement,
low-battery context, curiosity and goal distance are bounded/masked; face
position is a separate authored supervisory channel, not a new neural input.
There is no runtime training, service, external model, recording or owner data.

One transient shared controller keeps focus, habituation, fading interest,
pose/goal/velocity, energy and sleep state. Minimum leases and a three-second
loss grace prevent random-looking switches; meaningful fresh competition or
energy needs can interrupt. Autonomous Playing changes destination after
travel/short dwell instead of repeatedly waiting through a long idle lease.
There is no forced equal occupancy or semantic scene recognition.

Animation energy starts at 0.78 and drains while awake. After at least three
minutes awake, quiet low energy (or a quiet low-energy night preference) can
start rest. Drowsiness, light/deep sleep and waking have elapsed-time progression
and depth-dependent sustained wake thresholds. Sleep restores energy and can
end naturally or once sufficiently recovered. Admitted sustained sound does
not become harmless just because it was present at sleep entry. A louder event
can interrupt deep rest without manufacturing energy. This is animation design,
not a human sleep model or a request to suspend Windows.

At sleep entry the old destination becomes the current pose and velocity clears.
A fixed-width local envelope, using the loop's shortest distance where needed,
reuses the original sine-squared Breathing curve with its nonzero trough. A
shared two-second time constant fades the rendering into that pool and back to
awake output; it uses wall time, not saved speed. It adds no gain and preserves
palette ownership and each output's brightness/Off/calibration. Reset/manual
zero clears the blend. No extra A4 fields or persistent history are added.

Perception/hearing use 20Hz decisions with shared **120Hz wall-time substeps**.
Saved speed does not advance sleep, hearing or activity differently per output.
Catch-up uses the latest fresh summary, never invented samples, and is bounded
to finite positive gaps <=1.5 seconds; invalid/suspend gaps do not jump timers.
Losing the shared Alive source clears its clock/remainder/hearing. Revocation is
immediate even without elapsed time. Memory is transient RAM, not saved history.

## Checked live activity preview

The accepted intended-colour preview appends `\nA4:` plus 136 four-hex-digit words,
a rolling 16-bit check and newline (**553 bytes**). The first 129 A3 words stay
in order; seven words add palette owner, admitted sound, rhythm, startle,
Listening style, internal Boredom and combined Interest (the last word retains
its legacy `Engagement` field name for wire compatibility). Existing input/model/supervisor/head
numbers remain available for regression checks, not a moving diagnostic wall.
The count/RGB prefix shape and legacy readers remain compatible. Its RGB now
means intended rendered palette/effect/brightness, not post-calibration HID
codes. Pre-gain staging and a separate accepted snapshot retain colours even
when gains are zero. The snapshot promotes only on a complete successful or
unchanged transaction; failed/partial transfers cannot promote it. Encoding
uses display-range RGB directly, independent of hardware maxima/dither. The
HID cache and its retry/locking/pacing rules are unchanged.

The up-to-20/s latest-only async writer does not move file I/O onto rendering.
The visible native panel polls at 45ms; partial/corrupt/future/older-than-500ms,
stopped-engine, consent/Clock/front/head/Camera-Mirror or owner mismatches do
not become live. Head freshness includes async/file delay. Parser rejection is
atomic and all appended fields have independent bounds and permission gates.
The separate 11-field lifecycle/status bridge retains capture states and the
four named actions, while the native card presents only Energy / Interest.
At low render/device rates, snapshots are necessarily less frequent; these
intervals are not an LED-latency promise.

### Separate output previews and shared activity

The native overview keeps separate **Keyboard** and **Light Bar** panels for
lamps with the intended pre-calibration RGB above. The third, full-width
**Alive activity** panel underneath contains action/state, exactly Energy /
Interest, both labelled Current/Destination lanes and a short reason. It does
not follow the selected settings tab. Manual master and input-consent controls
remain separate; the former duplicate lower inspector is removed. Reducing physical Blue/Green does not make onscreen
white pink. The Bar loop is horizontally mirrored for the owner by reflecting
only drawn X coordinates; Y/front, canonical lamp IDs/order, configured front,
saved output geometry and the already-applied Camera Mirror are not reversed.
Each output's lane labels **Current (blue)** and **Destination (gold ring)**. The smaller filled marker remains visible inside the larger
outline when both positions coincide. Keyboard coordinates use width; bar
coordinates invert the same canonical ring/front sampling map used by shared
Alive, with 0 = 100 percent at the seam. The front value is configured, not
measured hardware alignment. Saved Reverse/Mirror/Loop do not alter these
shared-Alive coordinates; Camera Mirror still affects incoming position.
Stop, Off, zero manual brightness, stale trace, wrong owner or wrong shared
geometry blanks that output's lane instead of leaving an old moving target.
Each colour panel independently honours its output's On/brightness and the
shared manual Off/master. Missing fresh colours show waiting, never guessed
lamps. Native layout tests record the actual overview paint caller as well as
its helpers at multiple widths, DPI values, scroll offsets and both tabs; this
is not a substitute for installed Windows text/pixel/interaction acceptance.

The separate [colour/palette library and output RGB calibration](README.md#named-colour--palette-library)
keep authored RGB, widths, effects and per-output device balance distinct. Shared
Alive uses its palette owner's colours but each destination's own calibration.
Neutral 100/100/100 calibration leaves the prior output path unchanged; reductions
happen after the same brightness curve, without rewriting the palette or master.
The white-point/appearance of physical LEDs is not established by this display.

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

Portable tests execute production hearing, the frozen forward pass, shared
controller, actual Frame/helpers/shader/trace and checked native activity view.
Synthetic C#5 replays also cover actual palette/Fade/manual gain/quantized HID
bytes, source lifecycles and face rectangles. They are software checks, not
proof of physical light, face accuracy, driver sharing or end-to-end latency.
The current verification record is in
[the lighting runbook](../.agent/runbooks/test-lighting-input.md).

## What visibly reacts

- **Typing / mouse use:** Computer input now lifts the whole group's glow
  promptly instead of remaining almost unchanged for a minute. Recent-input
  influence falls over a three-second window; fresh CPU/GPU load adds a separate
  lift and sustained heavy use adds the gradual arousal described above.
  It uses last-input time, not individual keys or their contents. Continuous
  typing tends to hold the glow up; this is not a per-keystroke flash effect.
- **Sound:** meaningful opted-in playback or microphone energy is admitted
  after the Alive-only background/spike gate. It then lifts the shared glow
  and can choose Listening or interfere with rest, without a gain-flash startle. The existing
  Music FFT/response equations and playback/microphone separation are retained;
  playback routing now covers all active outputs.
- **Movement:** small changes in a camera region receive more emphasis, giving
  that side a brighter highlight instead of a barely measurable global change.
  Noise and uniform exposure rejection remain; regions are not hand tracking.
- **Face/head position**: when separately enabled and actually tracked, Alive's
  head follows the measured horizontal position while its behaviour supervisor
  can stay interested, look away, listen or nap. This is not identity or gaze.

After sound qualification, reactive input lift has a quick, eased attack
(0.12-second time constant) and a soft 0.9-second release. The separate hearing
envelope uses 0.18/0.65-second attack/release. These are elapsed-time constants, not completion deadlines
or a promise of physical LED latency. The small background wave remains quiet;
the new traveling shape redistributes it without diluting same-phase input lift.
No target rate, saved setting or manual master is rewritten. While linked,
both enabled outputs show the one shared Alive activity/palette instead of
their separate effects; leaving Alive restores those effects.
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
Actually rendered Music effects demand playback independently of Alive's
opt-in; a saved Music or Screen mirror effect hidden by shared Alive cannot
start or retain that capture. Leaving Alive restores its normal demand without
editing saved settings. Playback includes all active output devices, not just
the default one.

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

The saved 5-240 updates/second target, group phase/speed/palettes/transforms,
Balance/Steady/dither choices, exact master, bindings and working M4 are retained.
Linked Alive uses one palette and elapsed clock instead of separate saved
motion/colour settings; each output still honors its own manual brightness,
Master and Off. Other effects resume unchanged when Alive is left.
Higher targets sample the same motion more finely. Device intervals, HID costs,
pacing/retries, unchanged-frame skipping and sustained-load backoff still apply;
144/240 requested is not guaranteed hardware FPS. Camera/audio processing may
add system load; no hardware throughput or physical flicker claim is made.

Portable production-math/control/state regressions and synthetic C#5/PowerShell
replays exercise policy and lifecycles without devices. They do not establish
Windows privacy prompts, real driver compatibility, camera calibration quality,
left/right physical mapping, microphone operation or LED appearance on your
laptop. Those remain optional owner-use checks. Fresh logs are never a gate.
