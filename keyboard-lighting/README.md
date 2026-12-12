# Keyboard Lighting

The executable, configuration, and strict compatibility constraints remain in Git; this page keeps the owner-facing diagnostics needed offline.

## Persistence and slider follow-up

Native preference-only saves now retry transient failures on the existing UI
clock, including Balance/Steady changes without a master-brightness action.
Malformed external settings are left intact for repair; local edits remain
pending. Three-way merge now also retains an external face-tracking preference,
without granting camera or microphone consent.

The native slider's painted centre and hit mapping share a fixed DPI-scaled
thumb inset; hover no longer moves its value. Mouse-up, cancel and capture loss
end a drag once without releasing another window's capture or saving at quit.
These are not a demonstrated fix for physical PrintScreen/ordinary Snipping Tool.

Independently, legacy `Tray.ps1` now retains canonical `MasterLevel`0..1000 on
load, merge/save, live messages, full themes and engine startup. The integer
percentage slider is display-only during unrelated apply. Only an explicit
master-slider event intentionally chooses a whole percentage; a suppressed UI
refresh does not. Old percentage-only files still load; stale `live.txt` is
not startup authority. Existing native tests do not certify this separate path:
`tests/lighting_engine_state.ps1` executes its actual PowerShell adapters in
stock Windows CI. Linux source checks are only wiring checks for that script.

Physical full-white/front/order/flicker, real face-follow feel, microphone
direction and physical PrintScreen remain OPEN. No calibration, capture/remap,
launcher, UAC/security or consent workaround is introduced; logs remain optional.

## Windows capture shortcuts

Prism's configurable brightness bindings leave **Print Screen**, **Win+Shift+S**
and **Win+Shift+R** to Windows, even when an older or externally edited
`presets.ini` requests one. Such a binding uses the existing Ctrl+Alt+F5/F6
fallback without rewriting the file. Default Ctrl+Alt+Up/Down is unchanged.
There is no screenshot button, capture launcher, permission or Windows-setting
change. This prevents a possible binding conflict; it is **not a verified fix**
for the reported normal Snipping Tool failure over suite windows or dialogs.
That compatibility issue remains open; [scope and verification limits](../.agent/runbooks/test-windows-snipping.md).

## Separate output previews and shared Alive activity

The native overview has separate **Keyboard** and **Light Bar** preview panels,
with one **Alive activity** panel underneath. That shared panel shows **Doing**,
**State**, **Energy / Interest**, **Why**, and both outputs' **Current (blue)** /
**Destination (gold ring)** lanes. Changing the Keyboard/Bar settings tab does
not hide the peer's position or create another creature. The manual master is
below the shared information; input permissions remain in their own controls.

Each **Palette preview** shows the engine's intended rendered colours,
**before LED white-balance correction**. White stays white onscreen when you
reduce output Green/Blue, even to zero. Effect animation and ordinary brightness
still appear; hardware channel maxima and dithering do not tint this display.
It is not a measurement of the physical LEDs. Failed/partial transfers retain
the last accepted preview; unchanged hardware codes still accept new palette
colours, including when zero calibration gains hide a change from the LEDs.

The Bar loop is **horizontally mirrored for the owner's view**. This changes
only the picture, not lamp IDs, physical direction, saved geometry or Camera
Mirror. The two labelled position lanes are in the shared panel below, not
packed into either lamp image. Keyboard coordinates run left to right; the bar
lane shows canonical loop-path progress (0 = 100 percent), not a second left/right
camera transform. Its configured front is shown explicitly, not claimed as
measured alignment. Off, zero manual brightness, stale or mismatched activity
blanks that output's markers. Unavailable colours do not invent lamp counts.
Real LED-colour previews remain alongside the position information.

For separately permitted **face tracking**, a detected face rectangle touching
either camera-frame edge now aims at the corresponding tracking endpoint.
Mapping accounts for the face's width instead of treating its inset centre as
full-frame travel. The Bar still tracks across its front half, not around the
back. Bounded, damped **PD control** brakes before arrival and suppresses target
overshoot; the integral term is deliberately zero to avoid wind-up. No new
consent, gain knobs, saved palette changes or automatic hardware profile.

## Face Tracking only (separate effect)

Choose **Face Tracking** in the Keyboard and/or Bar effect selector. In the
**Face Tracking / Alive / room inputs** card, enable **Camera**, then use
**Options / Front -> Face/head position for Alive / Face Tracking** and confirm
the separate face-position opt-in. Choosing an effect does not enable either
permission. For face-only, make sure **neither** effect selector is set to
Alive: an enabled Alive selector still links the outputs under the existing
shared-Alive rule. An unrelated peer effect otherwise keeps running independently.

This mode moves one steady, localized palette with the damped horizontal
face-follow controller. It does not run Alive roaming, Playing/Listening,
Energy/Interest, sleep, CPU reactions, microphone reactions or a timed colour
conveyor. Both selected outputs follow the same pose but keep their **own
palettes, white balance, manual brightness and Off**. Saved speed, phase,
Reverse/Mirror/Loop and effects are not rewritten. The existing separate room
brightness option remains separate; leave it off for no ambient dimming.

The shared information panel becomes **Face Tracking only**, showing both
Current (blue) / Destination (gold ring) lanes and Following / Holding / Waiting
status, not Alive gauges. A detected face at either frame edge reaches the
tracking endpoint. Camera Mirror sets direction once; the Bar follows its
configured front half, and the Bar picture's X mirror remains display-only.

Missing, occluded or stale detections hold the last position **still**, without
roaming. Before the first usable face there is only a steady low palette glow,
not an invented face target. Camera/face opt-out, session pause, no lit selected
output or leaving the mode clears its transient pose. No identity, gaze,
head-rotation, recording, upload or face history is added. Existing two-hit,
750ms freshness, cancellation/Stopping and no-overlapping-camera rules remain.
Native previews reject stale, corrupt or mismatched pose data.

Synthetic controller/render/preview and C# replay checks are not proof of real
Windows camera accuracy, feel, appearance or physical alignment. Fresh logs
remain optional. See [sound-direction feasibility](SOUND-DIRECTION.md): ASUS
specifies an array, but usable Windows sound direction is not established and
no loudness-as-direction Sound Tracking mode is offered.

## Microphone direction capability (no capture)

In **Face Tracking / Alive / room inputs -> Options / Front**, choose
**Microphone direction capability...**. The background, one-off check lists
active capture endpoints, the default input, the shared-format channel count
and any validated driver-reported physical array geometry. It does not change
lighting/consents/default devices or initialize/start an audio stream. Reports
stay in memory; Close cancels/discards, and Check again takes a fresh snapshot.
Unknown geometry is **unknown**, not proof of a single microphone. Geometry,
endpoint names and channel counts never become a sound bearing. Direction and
independent raw capture remain **NOT VERIFIED**; no Sound Tracking is enabled.
Existing opted-in Alive capture is separate. See [limits and the real-direction
requirements](SOUND-DIRECTION.md#in-app-capability-check-metadata-only).

## Named colour / palette library

Below the palette, choose **Colour library...** or **Save palette...**. Enter a
name and choose **Save palette (new)** for the output's colours plus band widths,
or **Save colour (new)** for the chosen source band. The library holds up to
32 named entries, shared for reuse across Keyboard and Bar. Unicode names are
supported (up to 47 UTF-16 units). Save new never overwrites a selected entry;
a full library asks you to delete one or explicitly update it.

Select an entry and use **Use selected entry** (or double-click). A colour
replaces only the chosen target band's RGB; a palette replaces its colours and
widths. With Link enabled only that colour/width palette is also copied to the
peer. Effect, On/Off, brightness, speed and device calibration are not changed.
**Update selected** explicitly replaces the saved colours, retaining the name;
**Rename** keeps the saved colours, and **Delete** leaves current lighting alone.
Update and Delete require confirmation with No as the default.

The checksummed/versioned file is
`%LOCALAPPDATA%\KeyboardLighting\colour-library.txt`. Failed writes do not
claim success, and corrupt/unreadable/newer files are not silently replaced.
Fresh reads retain unrelated sequential external edits; changing a selected
entry outside the dialog requires reopening it. This is not a cross-process
file-locking guarantee. Existing whole-look `presets.ini` and Windows picker
custom-colour boxes keep their previous format and are not migrated or deleted.

## Physical LED white balance

A blue-looking physical white is different from an on-screen preview problem.
The checked software path sends neutral RGB for a pure-white palette, including
Balance Colours on/off, but that does not measure your LEDs or diagnose their
white point. No guessed device correction is applied automatically.

Scroll to **Output white balance - Keyboard / Bar**. Each output has separate
Red / Green / Blue reductions, initially **100 / 100 / 100**. Select **Solid
colour**, set white (`FFFFFF`), and keep your normal brightness. Keep the weakest
channel at 100 percent and reduce the stronger channels until the physical white
looks neutral to you. **Reset RGB** restores just that output to 100/100/100.
Link and library/whole-look operations do not copy calibration between outputs.
Judge these controls on the actual LEDs: the palette preview intentionally does
not display their compensating RGB reductions.

Calibration is saved separately from authored colours and applies live, after
the unchanged master/zone/room brightness curve and before channel scaling and
quantisation. Static and optional leave-white output use their own destination
balance too; raw lamp/chase diagnostics intentionally remain raw. Legacy/manual
engine startup reads saved calibration; explicit WhiteRed/WhiteGreen/WhiteBlue
and BarWhiteRed/BarWhiteGreen/BarWhiteBlue arguments take precedence. Missing or
invalid startup values stay neutral; partial live updates preserve other gains.

This can retain the maximum available red channel rather than dimming it with
an overall brightness correction. It cannot drive red beyond the hardware
maximum: reducing blue/green can still reduce total light. Real white-point,
brightness and Windows appearance acceptance remain open, not certified by
synthetic tests. No measurements, reset or additional logs are required.

## Audio-reactive patterns: all PC playback

Spectrum, VU Meter, Beat Flash and Bass Pulse now monitor **all active Windows
output devices automatically**: games, music, videos and simultaneous playback,
including a game routed to a non-default headset. There is no app whitelist,
game hook or required microphone. Your output routing/settings stay unchanged.
New outputs and reconnects are discovered automatically. Alive uses the same
playback summary only when its separate Playback switch is enabled.

The confirmed old limitation was capture of only one default output; it was not
proof of the exact Destiny/Call of Duty symptom. Real game/driver and LED
acceptance remain open. See [playback scope, limitations and verification](PLAYBACK.md).

## Alive and room brightness

**Alive** has four activities: **Tracking / Playing / Resting / Listening**.
Choose it on either enabled output to share one activity/palette across enabled
Keys and Bar, overriding their separate effects only visually. The keyboard
uses its width; Tracking maps to the perimeter's user-facing front, while
Playing explores the full ring. Saved effects/settings resume when Alive is
left. Each output keeps its own Master/Brightness/Off; no sensor is enabled by
choosing the effect.

While drowsy or sleeping, the creature **holds its current position and breathes
there** instead of continuing to roam or breathing across the entire output.
The existing Breathing curve is slowed to a five-second cycle in a local light
pool, blending smoothly in and back out on waking. The Bar's front projection
also stays fixed while asleep. Saved effects/palettes and the standalone
Breathing pattern are not replaced or changed.

The native **Alive activity** card shows the action, awake/drowsy/light-sleep/
deep-sleep/waking state and a short reason, rather than a neural-diagnostic wall.
These are authored animation states, not measured human moods. Listening uses
gentle sway, measured regular-pulse rhythm and a restrained
new loud-event recoil, not semantic music/emotion recognition. **Noise keeps it
awake:** meaningful sustained sound can delay/interrupt recovery; ordinary
background and brief spikes are filtered.

Interest combines current stimulation with gradually accumulated repetition;
meaningful changes renew it, not Energy. Sustained heavy CPU/reliable built-in
GPU load gradually adds palette-preserving warm/red tint, restless travel/body
shape and restrained dim-only shimmer, recovering smoothly afterward. Unknown
temperature is not guessed. No extra monitor, driver or admin access is needed.

Scroll to **Alive inputs & room brightness**, or use **Alive / room inputs...**
in the legacy panel. Computer defaults ON; Playback, microphone, camera and
face/head position are separate opt-ins, default OFF. Face position under
**Options / Front** uses Windows' local detector plus separate default-No
consent; existing Camera permission is not enough. Position is not identity,
gaze, head rotation or emotion. See [controls, privacy and verification](ALIVE.md).

The separate **Room brightness** switch works with any pattern: darker room
means brighter lights; brighter room means dimmer lights, within configurable
limits relative to the unchanged manual master. Manual Off always wins.
Synthetic software tests do not establish real driver sharing, face accuracy,
physical mapping/flicker or LED appearance. No additional log request.

Switching a camera/microphone input Off now cancels opening and releases Prism's
capture interfaces. **Stopping** remains visible while cleanup is unfinished,
even with the switch unchecked; a slow driver is not treated as already released.
Microphone uses shared mode. Prism does not alter other apps' settings; sharing
while On still depends on Windows/driver support. See [release and coexistence
limits](ALIVE.md#releasing-the-camera-and-microphone).

## Open the existing panel

The Hub 2.8.71 follow-up adds Lighting's own show-only reveal handler for an
existing, possibly elevated panel. Hub card/tray, fallback tray, first launch
and existing-instance signals preserve maximized placement and an active dialog.
A direct second Open delegates foreground permission before signaling the
running panel. No extra panel/engine is started merely to reveal the window.
**Unfreeze** is a separate restart, not a required part of Open.

Only the registered show-only message is permitted on this window across UIPI;
it carries scalar ticks, expires after one second and rejects newer input.
Engine/input behavior, settings and existing elevation contracts are unchanged.
Controlled production-C tests are not native Windows acceptance or proof of the
owner's exact intermittent failure. The prior report that Open did nothing
visible is now superseded: the owner says Lighting is fine and UAC/startup seem
fixed. Record current-use approval, not a permanent-cause diagnosis or a new
Guard outcome. No additional log/test request. The 2.8.72 follow-up adds recovery
for a fully offscreen normal
panel/dialog on the nearest monitor's work area, retaining its size and leaving
connected/partial or maximized placement alone. The Hub no longer counts an
offscreen active window as completed Open. This source regression is not proof
that the owner's window was offscreen. See the [Open record](../.agent/runbooks/test-hub-open-to-front.md).

### Fresh-input handoff (Hub 2.8.80 + matching Prism update)

A pending Prism Open now stops on newer/unavailable input even while Hub/Prism
still owns foreground. Advertised current receivers use one guarded owning-UI
request carrying the original Open input, with no parallel foreign async reveal.
A direct duplicate no longer also leaves a delayed `show.flag`/event; a rejected
current post does not echo through a fallback timer. Older receivers retain
compatibility. Hardware/engine/input, settings, startup and privilege contracts
are unchanged. This is a reproducible source focus-handoff repair, **not proof
that physical PrintScreen/ordinary Snipping Tool now works**.
[Scope and verification limits](../.agent/runbooks/test-windows-snipping.md).

## Scrolling-gradient cadence

Use **Target updates / second** in the native panel's motion card (scroll if
needed), or the global rate card in the legacy tray panel. The slider accepts
**5-240 updates/second**; **Rate Presets** includes **60** (the unchanged default)
and **144**. One saved target applies to both keyboard and light bar. Their
separate **Effect Speed** settings still control how fast each effect moves.

For example, leave an effect at 1.0x and select 144 instead of 60: it samples the
same animation more often, not 2.4 times faster. The change applies live without
restarting the engine, resetting phase or replacing zone preferences. Animation
motion now uses elapsed time by default, including ordinary missed frames;
palette transitions and physical decays also retain elapsed-time timing. Wake
pauses above 1.5 seconds are not replayed as a catch-up burst. The old nominal
stride is available only with an explicit `KBL_FIXED_STEP=1` legacy opt-in; it
can lag wall time under missed deadlines and is not the normal timing mode.

This is a **target**, not guaranteed hardware FPS. The reported device minimum
interval, synchronous report cost, pacing/retries and sustained-load backoff can
reduce delivered cadence. Re-sending the same target does not erase backoff;
unchanged/quantized-identical colours still skip unnecessary HID writes. The
20 Hz preview and its UI timers are not the selected hardware update rate.
The continuing-flicker follow-up serializes whole colour/COMPLETE transactions
against our gate/wake writes and handle changes. Isolated slow frames can no
longer accumulate into a permanent FPS reduction; unchanged frames report zero
HID cost. Preview and timed overlays now use a speed-independent wall clock.

The high-rate pulse follow-up also makes the moving/held output decision use
actual elapsed sample time. A fixed per-frame threshold previously made the
same fade use permitted dithering at 60 Hz but straight rounding at 144/240 Hz;
uneven timing could alternate those paths and clear carry repeatedly. The
correction retains the old 60 Hz motion sensitivity in units/second, including
skipped HID writes. It honors saved dither/Steady policy, keeps held/off/black
quiet and does not lower your target. See the [software reproduction and
verification](../.agent/runbooks/test-lighting-input.md#high-rate-scrolling-gradient-pulse-correction).

Settings, selected speeds, exact brightness, working M4 controls, gate pin,
report pacing/retries and selected dithering remain unchanged. These software
regressions do not prove physical flicker is eliminated. The owner still reports
flicker after the earlier Steady-policy fix. See the [investigation and test
boundary](../.agent/runbooks/test-lighting-input.md#continuing-flicker-frame-transaction-and-cadence-follow-up).

## Hardware diagnostic

- `lock SHARED` says this engine fell back from exclusive to shared access. It does not identify the other handle owner or prove a flicker/hold cause. A process name in the log is a lead, not a diagnosis; do not reconfigure other software on that evidence alone.
- A `range` below 255 means the device has fewer native colour steps, so a smooth animation can show visible stepping even when the app is sending frames correctly.
- `%LOCALAPPDATA%\KeyboardLighting\input-status.txt` is one small local receiver-health snapshot, written after raw-input registration and at most once per minute. It contains registration errors, aggregate report/Custom-token/fine-step counts and bound/release/active booleans, never typed characters, learned key codes, raw HID payloads, device identities or settings. Counts reset with the panel process. Nothing is uploaded.
- **The owner now confirms the released M4 fix is working.** The earlier reported M4 failure is superseded by that owner-use result, not by automated tests or publication alone. No further M4 log or `input-status.txt` matrix is requested. This does not establish a new M5 or Balance/Steady restoration outcome. See the [owner confirmation and test boundary](../.agent/runbooks/test-lighting-input.md).
- **Colour-transition correction:** moving low-brightness output now respects the saved Steady/dither choice instead of overriding it below peak14. Dither remains available when selected; neutral RGB, safe batch promotion/retry and pacing are retained. Settings, modes, speeds and working M4 controls are unchanged. Automated replays establish the software defect/correction, not physical flicker acceptance. The owner removed the fresh-log prerequisite permanently: logs are optional diagnostics, not a requirement for Lighting edits or release. See the [verification boundary](../.agent/runbooks/test-lighting-input.md#colour-transition-software-correction).
- The released receiver correction treats ASUS 0x5A byte1 as a full-byte action ID, including high-bit presses. A matching zero from the same raw device establishes HID release; guessed high-bit key-ups and old guessed-release metadata do not. A Custom launch alone cannot say whether M4 is still physically held. Without a separate release or genuine repeat stream, one press must remain a tap, not an invented glide. Update Prism Lighting through Project Hub with the same active Arena branch selected. Bindings, saved choices and rates are preserved; owner confirmation is not a universal hardware/hold guarantee.

The full installation guide, controls, calibration narrative, and history are preserved in the [Tests Repository Documentation Archive](https://docs.google.com/document/d/1XTRAFNzKzrKLyo5BrGinvtbg-RQoNAymHIWEg6Ba7io/edit?usp=drivesdk). Git retains only material required to build, run, test, release, or recover the project offline.
