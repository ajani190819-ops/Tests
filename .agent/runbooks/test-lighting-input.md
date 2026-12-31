# KBL-01 - brightness rebuild and saved-state restoration

## Current priority reconciliation

Owner says LED/Bar/face-follow concerns are mostly handled/nonblocking, and is
not currently concerned about Balance/Steady/manual backups or independent Tray:
those follow-ups are DEFERRED, not newly verified. No repeat logs/acceptance
matrix is scheduled. Genuine direction still requires supported capability and
separate explicit consent. Automatic preview no longer waits behind those items;
its remaining blocker is the Orca final processed-output handoff. Neural and
Hub-consolidation planning remain retained, not input/training/merger approval.
Historical "next after Prism" statements below describe their release time, not
the current order. [Current plan](../../docs/REMAINING-WORK-REPORT.md#current-priority-reconciliation).

## Separate output panels / shared Alive / sleeping breath (current)

Owner asks for separate Keyboard and Light Bar preview panels, then a third
shared Alive panel below with Current/Destination, current action, energy,
state and interest. Sleeping should visibly perform Breathing at its current
position, not continue roaming or breathe across the whole output.

Native overview now has distinct Keyboard/Light Bar intended-colour panels,
then one shared activity card: Doing, State, exactly Energy / Interest, both
labelled Current/blue and Destination/gold-ring paths, and Why. The settings
tab no longer selects or hides shared state. Awake context distinguishes fresh
face position/age, coarse camera movement and nondirectional sound; sleeping
states explicitly say breathing in place. These are authored animation states,
not human moods. Input-consent controls remain separate; the old lower duplicate
inspector is removed. Master stays below the shared card. Real accepted colours,
per-output Off/manual limits, no guessed lamps and X-only Bar mirroring remain.

Drowsy/light/deep rest holds the entry pose/goal, clears velocity, and retains
the entry Bar front projection. The existing sine-squared Breathing curve with
nonzero trough is slowed to five seconds in a fixed local Gaussian pool; shortest
loop distance preserves the seam. A shared two-second wall-time constant blends
entry/wake without gain boost. Saved standalone Breathing/effects/palettes/speed/
phase/Reverse/Mirror/Loop remain unchanged, as do energy drain/recovery, sleep
thresholds/clock/depth and meaningful-sound wake policy. Reset/manual0 clears
the blend; both output views copy it. A4 stays136words/553bytes. No new permissions,
recordings, runtime learning, heat estimate or guessed device calibration.

Optional installed use (not a log, reset, measurement or diagnosis prerequisite):
- Both colour panels remain visible above shared state when changing settings
  tabs. Both position lanes stay labelled; coincident markers remain distinct.
- A muted/Off output blanks its own lane/lamps, not the lit peer's shared state.
  Stop/stale/owner/geometry rejection must not leave old animated markers.
- Drowsy/light/deep rest should hold its location and breathe locally; wake
  eases back out. Ordinary effects and the saved Breathing pattern stay intact.
- Windows normal/high DPI, scrolling/text/interaction, physical LED breathing,
  white/front/order/flicker and real camera/GPU/driver feel remain OPEN.

Verified software: all8 Windows cross-build targets and full uncached repository
checks in both dependency states.376 Windows-app methods pass.208 lighting-related
methods (including native input/controller checks) pass with14 native compilations
under UBSan;0 failures/errors/skips. Actual overview paint placement plus drawing
helpers cover96..192DPI/644..1144 widths/scroll0..700/both tabs, own RGB/counts,
correct panel titles, independent Energy/Interest fills, peer-only state and
Off/stale/owner/geometry rejection. These record native drawing calls, not Windows
pixels/font metrics or physical LEDs.

Unmodified232489-character production C# compiles with explicit C#5 syntax/
165 references; all7 actual supplemental CoreCLR replays pass, including the
new actual Frame sleep episode for both owners at5/240Hz. It holds Keys0.23/
Bar0.3515/projection0.9 through65s rest, samples a5s stationary pulse, checks
nonzero trough/>3x summed RGB contrast, smooth4s wake, saved settings and manual0.
Portable actual controller/shader tests add5/60/144/240Hz, loop/seam/reverse/mirror,
entry positions0/0.23/0.98, wall-time blends at speed0.1/8, invalid gaps/reset,
locality/palette/pressure and preserved standalone Breathing. CoreCLR uses only
synthetic OS/COM/HID/time boundaries (Linux COM release forwards the same fake
IUnknown slot); this is NOT local stock Framework/PowerShell5.1 or hardware proof.
Stock Windows CI/public readback are separate post-push gates; their exact-tip
receipts belong in the Drive Guide, not inferred from supplemental local runs.

Full1518/1518 registered mutations detected;0 survivors/stale/errors/skips;
519-test clean pre/post gates. All1472 previous IDs/order/labels/routes retained,
46 appended kbl-panels-rest cases;5 equivalent needle ports: kbl-trace-33/34/36,
kbl-linked-81 and kbl-library-white-40. A preliminary51-case sweep exposed three
missing drawing assertions (swapped titles, real paint caller placement and
Interest fill); runtime coverage was added, not mutations removed/weakened.
Independent432-file byte audit plus98-source restoration;1462.531s report/
1462.711s wall,one worker/no verdict cache/no source edits during sweep.
Raw registry SHA256
`0de3e6bd8e8766ca9c192fe65fdb7a195b9528452920c51816a3949eb6330a2f`;
canonical registry SHA256
`5bb1a5449fc76af119466a4d28435824b2e48407392fd9cf78a293f2a5cb88cd`;
98-source SHA256
`fc5994f43d55fb5bb6251715753e7439f21ddd20f6a0ea9c8e4872706e6e9128`.
Lighting643072bytes SHA256
`2183f4cd93de1291dfc5416d6f6a714a53bbe20d805989b635e6124713719e43` embeds exact
355576-byte Aura SHA256
`0532088bd4de45672c0a90abe3271a82a3785bf3dc42a1e6bbafd9adf2b7febe`. Other7 EXEs/frozen model/trainer/
shared emblem/icons/protected patches match the baseline. Temporary compiler/
replay tooling and detailed reports remain outside Git, not product dependencies.

Preserve Keys palette ownership/one creature, own gains/Off/manual master/curve,
pre-correction palette preview including zero gains, full reachable face range,
front-half Tracking/full-ring Playing, bounded face PD/revocation,32-entry library,
source consent/freshness/pause/Stopping/non-overlap, Save/working M4, HID monitor/
pacing/PinGate/single-engine, ASCII/C#5 and prove-stopped replacement. Hub2.8.75,
other7 EXEs/model/trainer/Tri-Spoke/art unchanged. NEXT physical/flicker/capability/
lamp order/Bar mapping -> Balance/Steady -> independent Tray audits -> processed
preview (native preferred/separate acceptable). Icons/renumbering PAUSED; Orca
PARKED; optimization DEFERRED; missing-request reconciliation OPEN. No additional
owner-log request or owner-diagnosis gate. Prior release records below are history.

## Prior palette preview / face range / mirrored Bar / damped steering (historical)

Owner asks for palette colours independent of LED compensation, usable face
edges reaching the Bar tracking bounds, mirrored Bar preview, and PID-style
overshoot control. Palette/library/whole looks and camera permissions unchanged.

Palette preview captures rendered RGB after effect/ordinary curve/brightness,
before own device gains/channel maxima/dither. Separate accepted snapshot only
promotes after complete successful or unchanged Push. Failed/partial reports
retain the last accepted preview. Zero gains can leave HID unchanged while new
palette colours still promote; do not divide corrected RGB by gains. White
remains neutral onscreen under Green/Blue reductions, not a physical white-point
claim. Static/leave-white and raw checker/Blank have explicit staging too.
Native title says Palette preview; lamps plus Current/Destination remain.

Bar preview reflects only drawn X, not Y/front/IDs/order/physical output, saved
geometry or incoming CameraMirror. Layout angles/colour ownership stay intact;
canonical numeric path lane is not a second left/right transform. No fresh Bar
frame still means no invented ring lamps.

Face steering maps normalized rectangle centre/width as
(centre-width/2)/(1-width), clamped; full-width box -> centre, invalid -> absent.
Raw selection/telemetry remains raw; existing CameraMirror applied once. Remove
extra0.08/0.84 aim inset and face goal deadband. Shared logical face bounds0..1
project smoothly into Bar0.25..0.75 front half; Playing still roams the ring.
P4/D4/I0 steering uses fixed120Hz substeps, bounded0.45 acceleration + existing
pace cap, derivative on velocity, no integral history/wind-up and no held-goal
crossing. Reversals brake; revocation cannot snap an edge pose to roam inset.
Other steering/model/consent/freshness/loss/interest/energy behavior stays.

Optional installed checks (not a log/measurement prerequisite):
- Use a white palette; lower output Green/Blue, including0. Preview stays white
  while physical output changes. Normal brightness/effect animation still shows.
- With both existing camera + face consents enabled, move a detected face box
  to either frame edge; its width should no longer leave an extra unused range.
  Watch Bar front endpoints and a left/right reversal/settle. CameraMirror is
  still the input switch; the display mirror must not reverse hardware again.
- Off/stale/pause/revoke should clear current evidence and release focus as
  before, without teleporting the pose. Windows pixels/interaction, real face
  accuracy/feel, physical front/order/flicker and LED white remain OPEN.

Verification to date: all8 builds/full uncached checks in both dependency states,
372 Windows-app methods;166 lighting methods/13 UBSan native compilations;
unmodified230987-character C#5 compile/165 references + all7 CoreCLR replays.
Actual Frame tests cover intended RGB under independent/zero calibration, mixed
63/127/255 maxima/dither, failed/partial/unchanged transfers, Off/Blank/static/raw,
both palette owners, multiple face sizes,5/60/144/240Hz, camera mirror, endpoint
reach and smooth revocation. Native real drawing tests cover mapped/nonuniform
loop colour IDs/direction at96..192DPI/644..1144 widths. PD tests exercise braking,
arrival, reversal, jitter, velocity/acceleration caps, reset and no wind-up.
Full1472/1472 mutations detected;0 survivors/stale/errors/skips;515-test clean
pre/post gates. All1426 previous IDs/order/labels/routes retained,46 appended;
3 equivalent needle ports: kbl-quant-10/kbl-head-48/kbl-head-50.
Independent432-file byte audit +98-source restoration;1154.128s,one worker,
no verdict cache/no source edits during sweep. Canonical registry SHA256
`1e4f7c5cf7621c7cd81e20b28b68a1981afa8c8129568a2c80479713d2304c41`;
98-source SHA256
`7dbe69c5cb27fcf73ca5c4e91ebf5e11e41d65ac4e2803e6bae93f55e758433f`.
Lighting643072bytes SHA256
`6ac20106effb446b98a95868e25ddd006f7ae1c923bd00ecdddca98084a974c0` embeds exact
354074-byte Aura SHA256
`8ab8ba93964aa77cf84a648c61e929b9490b32c590089f121d6543d7e036e1ba`.

Keep shared activity/Keys ownership, exactly Energy/Interest, own Off/brightness/
calibration, library/whole-look/picker storage, saved geometry/effects, all source
privacy/lifecycle, exact master/curve/HID lock/pacing/PinGate/single-engine and
ASCII/C#5. Hub2.8.75 and other7 EXEs/model/trainer/shared art unchanged. Separate
implementation then RELEASED marker commits, both build/check-gated and pushed
together on current Arena branch; no main merge/force-push. Prove stopped before
replacement. Exact-tip Windows CI/public readback are post-push evidence, not
inferred from local compilation. NEXT physical/Bar checks -> Balance/Steady ->
Tray audits -> processed preview. Icons/renumbering PAUSED; Orca PARKED;
optimization DEFERRED; reconciliation OPEN; no additional owner-log request.

## Prior LED preview, named library and output white balance (historical)

Owner chose LED preview + current/destination lane, and a clearer named colour/
palette library, not a restart-loss diagnosis. White report concerns actual LEDs
at pure white/zero saturation/max brightness, not the cropped UI screenshot.
Affected outputs and measured gains are unspecified. Defaults remain neutral;
no physical root cause, measured profile or full-brightness recovery is claimed.

Native live-lighting card keeps actual post-Push lamp colours and adds a labelled
blue Current/gold-ring Destination lane for the selected Alive output. Width or
canonical loop/front coordinates, seam0=100%; front not measured. Off/Stop,
zero manual brightness, stale/owner/geometry mismatch blank markers. No guessed
12-lamp placeholder without a fresh frame. Existing Energy/Interest/four actions,
palette ownership, frozen model, source consent/lifecycle and saved restore stay.

Native Colour library/Save palette actions are outside elevation gating.32 named
entries;47 UTF16 units;1..8 RGB stops, widths0.25..4; Unicode hex/ASCII/checksum.
New never replaces a selection/full slot. Confirmed Update keeps name, Rename
keeps RGB/widths, confirmed Delete leaves current output. Use a colour only on
its target band; palette use/Link copies only colours/widths, preserving each
output's effect/Off/brightness/motion/calibration. Separate local profile file;
legacy whole looks and picker custom boxes are unchanged. Fresh-read/snapshot
conflict refusal protects sequential external edits, not simultaneous writers.
Corrupt/unreadable/newer files and failed writes do not claim success/overwrite.

Per-output WhiteRed/Green/Blue0..100 are saved in panel.json/theme and sent at
native startup; legacy/manual startup reads saved values with explicit CLI wins.
Invalid/missing startup values are neutral. Partial/legacy live themes retain
other/pending gains. One immutable snapshot applied at render boundary, own
balance retained through shared Alive. Attenuation after unchanged curve/clamp,
before channel maxima/dither; no renormalisation/boost/palette/master mutation.
Static/leave-white calibrate too; raw lamp/chase checker intentionally bypasses.
Link/look/library do not copy calibration. Reset RGB affects the chosen output.

Optional installed use (not an owner-diagnosis/log gate):
- Verify Windows dialog text/tab navigation at ordinary/high DPI, scrolling and
  selected Keyboard/Bar. Watch both real lamp colours and Current/Destination.
- Name/save/reopen/apply a colour and a differently weighted palette; existing
  whole looks/custom boxes should remain. Update/Delete default No; a full or
  unwritable library should report failure without replacing another entry.
- Set Solid colour/FFFFFF; retain weak channel100, reduce stronger channels.
  Test Keys/Bar separately. Output correction leaves authored palette/brightness
  alone; total light can still fall because weak red cannot exceed hardware max.

Verified software: all8 Windows cross-builds/current embedded script, full
uncached repository checks in both dependency states;367 Windows-app methods.
161 lighting methods/13 UBSan native compiles pass. Actual store/parser/CRUD,
source-selected save/update/rename/delete and limited-scope Use helpers run
against deterministic disk/control boundaries, including full/failed I/O,
Unicode/precision, every truncation/byte corruption and sequential stale edits.
Native layout/position tests cover96..192DPI/644..1144 widths, front/seam,
coincident markers and Off/stale/owner/geometry rejection, not Windows pixels.
Unmodified228117-character production C#5 compile/165 references and all7 full
supplemental CoreCLR replays pass. Actual Frame/static/Alive/Equalise/mixed
63/127/255 maxima, palette/master invariance, mailbox/Off/one-shot output tests
use synthetic I/O; no physical sources/devices acquired. Stock Windows PS5.1
startup/live/legacy/invalid/partial/calibration checks are wired in the existing
CI entry; no local PowerShell. Exact-tip CI/public readback are separate
post-push evidence recorded in the Drive Guide, not inferred from local tests.

Full1426/1426 registered mutations detected;0 survivors/stale/errors/skips;
510-test clean pre/post gates. All1367 released IDs/files/labels/owners/order
retained,2 equivalent needle ports(kbl-linked-51/52),59 appended cases.
Exact98-source restoration plus independent432-file byte audit;1011.140s;
one worker/no verdict cache/no source edits during sweep. One preliminary
embedded-NUL survivor exposed a missing malformed-name fixture; that assertion
was added and the unchanged mutation then detected, not deleted or weakened.
Canonical registry SHA256
`24b4c8228b47b7f3a63a150ddc565bfb73f87243cf642773e3d073a8e42c35c7`;
98-source SHA256
`a1deffee5f0e4e3c34756fdd4aba8b8f844b09f8384ee087e7e2c2b573ff11a2`.
Lighting639488 bytes SHA256
`e540c4fd9de299a8619a8c3af0120c84e1e9c3136ffad3f4170c69ff68b701b8`
embeds exact351202-byte Aura SHA256
`d8109b2d964db4046ce85ccc3692947024ec410400cdcab0df585563c20a0402`.
Other7 EXEs/Hub2.8.75/model/trainer/shared artwork unchanged. Implementation and
separate RELEASED marker require their own build/check gates, then one push on
the active Arena branch with the normal stopped-app replacement; no main merge.
Physical LED white/front/order/flicker, Windows appearance/interaction and sensor
availability/accuracy/sharing remain OPEN; software/CI is not installed proof.
No additional log request. NEXT physical/flicker/capability/lamp order/Bar map
-> Balance/Steady -> independent Tray audits -> processed preview.
Icons/renumbering PAUSED; Orca PARKED; optimization DEFERRED; reconciliation OPEN.

## Prior Energy / Interest and built-in load release (historical)

Approved refinement: exactly Energy / Interest; boredom/habituation internal.
Meaningful face/signal changes renew remaining Interest, never refill Energy;
repetitive Tracking eventually disengages even if the face keeps moving.
Playing familiarity survives destination changes. Exhausted Energy needs rest,
not an invented energy floor. Four shared actions, hearing/background filters,
noise-interferes-with-rest, canonical geometry/owner and source permissions stay.
Icons PAUSED; no branding change.

Computer uses fresh CPU/reliable built-in Windows GPU load, max not sum;
unknown temperatures remain unavailable. Native GPU-engine PDH counters sum
process contributions only within the same physical engine, then take max.
Lazy below-normal1Hz worker, no rendering/UI native I/O;3s freshness;30s failure
backoff; demand follows Computer+lit shared Alive+allowed session. Off clears
publication immediately; pending owners cancel/dispose without overlap or join.
No drivers, monitor install, elevation, raw process names or other-app changes.
Six-second rise/18-second recovery constants build arousal under sustained heavy
load: bounded recognizable warm/red tint<=28%, restless travel/body separation/
sway and continuous dim-only shimmer<=3.5%, not random flashes/strobing. Manual
Master/Brightness/Off, black palette, exact saved colours/settings remain.
A4 stays136words/553bytes; last legacy Engagement slot carries combined Interest;
internal Boredom remains for compatibility, not a visible third gauge.

Current software: all8 cross-builds, normal checks/both dependency paths pass;
349 Windows-app methods. Actual source C/C++ counter aggregation/UTF16 bounds,
pressure/freshness/renewal/repetition/shader/card tests and143 lighting methods/
11 native UBSan compiles pass. Unmodified226602-character production C#5 engine
compiles against165 references; all7 full supplemental CoreCLR replays pass.
Actual C# PDH ABI/worker cancellation/backoff/Frame/shared RGB/palette recovery/
non-strobe bounds use synthetic queries, never actual GPU/device acquisition.
Stock Windows PS5.1 lifecycle fixture adds GPU demand/Computer Off/session/dark/
stop coverage and is wired in CI; not locally executed (no PowerShell here).
Physical Windows counter availability/performance, camera/head accuracy/sharing,
LED/front/order/flicker/fonts remain OPEN. These tests are not physical evidence.

Registry1367 retains all1319 previously released IDs/files/labels/owners; only
3 obsolete UI needles equivalently ported,48 new interest/load cases appended.
Focused51/51 and full1367/1367 kills;0 survivors/stale/mutation/gate errors/skips,
492-test clean pre/post gates, exact96-source restoration plus independent428-
file byte audit,958.445s,one worker/no verdict cache/no source edits during sweep.
Canonical registry SHA256
`27fb54e2b53ea63c291d7113ff57b556b3b56378d3c41004709668326d3a3f34`;
96-source SHA256
`858b75a5cc19a1d8e711061c899bf6e9754671639e72466168489f38eeeab24f`.
Lighting613888 bytes SHA256
`4e9184a0d995c575434b00b4b8c587a0383315f02f21c212d5c97e941098f7ac`
embeds exact347410-byte Aura SHA256
`67baf9d9a7c48130e23872f6bfc7b28e264310918728671600315ccdb5e29e39`.
Other7 EXEs/Hub2.8.75/model/trainer/shared artwork are unchanged. Delivery uses
the verified implementation plus separately build/check-gated RELEASED marker,
pushed together on the same active branch, never main/force-push. Exact public
readback/CI are separate publication evidence, not supplied by this local sweep.
Save/M4 confirmed. No additional log request. NEXT Prism physical/flicker/
capability/mapping -> Balance/Steady -> Tray audits ->
processed preview. Renumbering/icons PAUSED, Orca PARKED, optimization DEFERRED,
missing-request reconciliation OPEN. All20 task IDs/history/cause caveats retained.

## Prior shared four-action release (historical; three gauges superseded)

Owner scope: Tracking / Playing / Resting / Listening, synchronized across
all enabled outputs whenever either enabled group selects Alive. Concise
Energy / Boredom / Engagement. Noise keeps it awake: meaningful sustained
sound may delay/interrupt rest; ordinary background/tiny spikes are ignored.
No semantic melody/music/emotion inference or newly enabled sensor is claimed.
Save/M4 confirmed. No additional log request. No physical inputs opened.

One normal-speed120Hz wall controller and one palette (Keys wins when both
select Alive) drive keyboard width and perimeter geometry. A dimmed selector
can still drive a lit peer; disabled selector cannot commandeer it. Own manual
Master/Brightness/Off/curve and safety remain. Saved peer effects/palettes/
phase/speed/Reverse/Mirror/Loop are untouched, restored after leaving Alive.
Tracking follows fresh permitted face/movement, not spatial CPU; smoothed front
focus confines perimeter aim to its front, Playing traverses full ring. The
actual published map matches the canonical rendered map and restores afterward.
Playback/mic demand requires lit shared activity and consent/session; hidden
saved Music/screen cannot acquire capture, normal source demand resumes on exit.

20Hz hearing takes strongest fresh permitted level/beat. Adaptive low floor,
~300ms sustained admission, regular0.24..1.5s pulse timing and loud>0.82/100ms
new-event recoil are authored heuristics.6s holdoff plus edge latch prevents
held-loud repetition. Zero-time revocation clears rhythm/startle/pulse/style;
no-source clears hearing/clock/remainder. Quiet tired rest restores energy;
sound can keep it awake/interfere with rest without manufacturing energy.
Frozen10-12-7/223 model/trainer unchanged; interest/habituation/clock/night and
separately default-off consented Windows face-position/lifecycle remain.

A4=136words/553bytes preserves129 old words, appends owner, admittedSound,
rhythm,startle,ListeningStyle,Boredom,Engagement. Bounds/permissions/owner and
freshness reject atomically. Native card has four named activities/short reason,
exactly3 gauges plus sound/face/focus/geometry, not the neural diagnostic wall.
Current settings/owner/Off/stale mismatches stay unavailable. Sensors/room gain
stay opt-in; inverse manual-bounded room gain and all HID/update gates remain.

### Verified software / release boundary

All8 Windows cross-builds and normal repository checks/both dependency paths
pass;341 Windows-app tests,484-test clean mutation gates. A135-test lighting batch also passes with all11 native compilations using GCC
UBSan/fail-immediate. Current unmodified whole216835-character C#5 production
engine compiles against165 references.
All7 full supplemental Linux CoreCLR replays pass: colour/writer,cadence,
13-mode Frame/motion,Alive,all-output playback,camera release and head position.
The Linux camera-release boundary explicitly invokes the synthetic IUnknown
Release slot because CoreCLR lacks Marshal.Release COM support; production and
Windows replay are unchanged. This is not physical driver-release evidence.
Actual shared Frame/RGB/wire, either owner/conflicting saved settings/own gains,
canonical layout/restore and hearing/partial-consent/A4 clear pass. Original
strong mono-palette400ms RGB/wire limits after qualification at5/60/144/240 pass:
Computer1.231x/1.238x; playback/mic1.215x/1.238x; movement1.184x/1.190x.
Actual RGB/wire settling uses matched remembered body pose/clock, not a claim
that input history cannot change the later autonomous pose. Organic4-zone lead/
gather/split evidence remains15/11/40 at all4rates.

The actual PowerShell lifecycle fixture is extended for both owners, muted
selector/lit peer, hidden spectrum/ambient at pre-Start/runtime, consent opt-in/
out, saved-setting preservation/restoration. It is structurally checked, not
yet executed here: no stock PowerShell is installed. The Windows CI driver
includes it and the unchanged Framework C#5/PS5.1 platform/head API probes.
Exact pushed-tip CI must be distinguished from supplemental Linux checks.

Registry1319 retains all1227 released IDs/files/labels/test owners, with22
equivalent changed-syntax ports and92 appended kbl-linked-00..91 cases. Full
campaign1319/1319 detected,0 survivors/stale/mutation/gate errors/skips,
484-test clean pre/post gates, exact96-source restoration plus independent427-
tracked-file byte audit,830.389s. One worker/no cached verdicts; no source edits
during the campaign. The preliminary114-case sweep had4 independent A4 range
survivors hidden by the fixture's audio-consent rejection. Otherwise-valid
permitted endpoint/range regressions now kill all4 in the full campaign; no
production bound/assertion was weakened.

Lighting603648 bytes SHA256
`e7f32fb9ea1b8968096e1d02c38fed19d8065f5dabeef3513623cc03d85a6786`
embeds exact337306-byte Aura SHA256
`559a1ab02d81fbdbbf57874b174f961354b7d2754da294b27a8727099366991b`.
Other7 EXEs/Hub2.8.75/model/trainer/shared art unchanged. The separately gated
`.agent/RELEASED` marker names the verified implementation; update Lighting
through that SAME selected Hub branch and normal close/prove-stopped gates.
No main merge/force-push. Hybrid artwork remains unselected/not adopted and
never authorizes a production branding change.

Windows/device availability, face accuracy/latency/sharing, actual LED/front/
flicker/fonts/spin acceptance OPEN. NEXT Prism physical/flicker/capability/
lamp-order/Bar mapping -> Balance/Steady -> independent Tray audits -> processed
preview(native preferred/separate acceptable). Renumbering PAUSED, Orca research
PARKED, optimization DEFERRED, missing-request reconciliation OPEN. All20 IDs/
full history/owner approvals and historical cause caveats below are retained.
Older per-group/A3/neural-wall/CURRENT labels are superseded history, not a
reversal of this current scope or a new owner diagnosis/log/reset gate.


## Prior local face/head position (historical; platform boundary retained)

The owner explicitly requested face/head tracking, superseding the earlier
face-position deferral below. Separately consented/default-off `HeadTracking`
uses Windows' local FaceDetector on the existing opted-in camera frames, only
with lit Alive and an allowed session. Native Options / Front and legacy Apply
ask default-No face consent plus camera consent if needed. Existing saved
Camera permission is not migrated. Camera Off clears head permission; Face Off
leaves an independently demanded room/movement camera alone. Other apps/settings
and all original22 effects/shared Music are unchanged. No physical input opened.

Transient aspect-preserving Gray8<=320x240 feeds a below-normal/latest-only
worker; pixels are wiped, no image/template/history/upload/model download.
Largest/centre initial choice, then nearby/similar-size continuity and two hits
are geometry, not identity. Age<=750ms includes acquisition time, not completion;
Off/pause/failed capture clears publication. Separate states0..8 mean off,
opening, searching, tracked, unavailable, paused, stopping, acquiring, stale.
Unsupported/failure parks until Off, no retry loop. Stop is nonjoining; native
async cancellation drains before bitmap/COM release, retaining Stopping rather
than overlapping a closing worker. Numeric latest A3 preview is not recording.

The frozen10-12-7/223-parameter network/trainer is byte-identical. An authored
eighth supervisory presence/position channel steers target7 through Camera
Mirror/Reverse and existing Alive Bar-front mapping, not a new neural input.
Head following remains governed by habituation/interest/loss grace, stronger
sound interruption, energy/naps and protected sleep. Sound stays nondirectional.
Front means user/palm-rest perimeter edge, not an asserted lamp seam; first
palette colour stays head. No change to saved lamp order/Loop/Mirror/phase/speed,
exact master/curve/manual0, Balance/Steady/dither,5..240 target, M4/bindings or
HID exclusive lock/pacing/retry/backoff/PinGate(3)/single-engine safety.

A3=129words/525bytes: previous120 words unchanged in order, then separate head
consent/Camera Mirror/state/x/y/width/height/count/age-ms. Tracked geometry needs
both permissions, candidates, valid bounds/fresh age; nontracked coordinates
zero. Writer masks revocation; parser rejects atomically. Preview checks config
and sample+async-file age. Inspector distinguishes live position from remembered
focus and network/drive/selected state. Lifecycle status adds HeadState (11fields).

### Verified software / platform boundary

All8 Windows cross-builds and full uncached repository checks/both dependency
paths pass;329 Windows-app tests include71 Alive/policy/trace/head tests.
105 tests pass GCC UBSan/fail-immediate across9 portable harnesses (including
state/motion/cadence). The unmodified203572-byte whole C#5-language engine
compiles against165 references. Actual C# colour/writer/cadence/13-mode Frame,
12 focused Alive methods and head pixels/selection/WinRT ABI/worker/Frame pass
on supplemental Linux CoreCLR. Full-phase mono-palette RGB/wire response limits
are unchanged: at400ms each5/60/144/240, Computer1.250x/1.269x, sound1.165x/1.200x,
movement1.194x/1.200x. The Windows test driver also wires actual PowerShell head
consent/shared-camera/paused/stale/Stopping/lock/no-overlap scenarios and an
unmodified Windows API probe using a137x111 blank synthetic image, not capture.
Those platform replays are distinct from Linux compilation; consult the exact
pushed tip's Repository Checks, not a previous release's successful run.
CoreCLR cannot implement camera Marshal.Release; that raw-buffer replay is
reserved for stock Windows rather than weakening its ownership assertion.

Mutation registry retains all1127 released IDs/owners/labels and selectors:
1117 definitions unchanged,10 equivalent changed-syntax ports;100 appended head
cases. Full1227/1227 are detected, zero survivors/stale/mutation/gate errors or
skips;472-test clean pre/post gates, exact96-source restoration and independent
419-file fingerprint audit,834.533s. No source edits during the campaign; no
cached verdicts. Unrelated7 EXEs/Hub2.8.75/model/trainer/shared art unchanged.

Lighting595968 bytes SHA256
`f9ccf84e0d5e1b134d0c1c1e7e58aaa70f962461b304251591c7003d699b5156`
embeds exact323743-byte Aura SHA256
`ccdf8a8681963a6006405acc248398529297ec0b698f0cb32954c35f1ba07bc3`.
The separately gated `.agent/RELEASED` marker identifies the verified
implementation. Delivery stays on the active Arena branch with normal
close/prove-stopped replacement gates, never a main merge or forced update.
The preliminary99-case sweep found one survivor: state9 also failed rectangle
validation, hiding its missing independent range check. A zero-geometry atomic
range regression now exercises that boundary; no threshold/assertion was relaxed.

Windows API availability/recognition accuracy/latency/occlusion, actual camera
sharing/driver/game/LED alignment/flicker/fonts and installed/spin acceptance
remain OPEN. No real HID/camera/mic/playback opened. No additional log request.
NEXT remaining Prism physical/flicker/capability/lamp-order/Bar mapping,
Balance/Steady and independent Tray audits -> processed preview; renumbering
PAUSED, Orca research PARKED, optimization DEFERRED, reconciliation OPEN.
All20 task IDs/history and prior owner approvals/cause caveats retained.

SDK ABI reference, not a runtime dependency: Microsoft windows-rs commit
`1c6c2760f470d88c4f7810ce7f09d951ec8d6706`, Windows Media FaceAnalysis,
Graphics Imaging, Storage Streams and Foundation modules:
https://github.com/microsoft/windows-rs/tree/1c6c2760f470d88c4f7810ce7f09d951ec8d6706/crates/libs/windows/src/Windows

## Prior Alive engagement, energy, sleep and laptop-front alignment (historical)

Owner scope: Bar runs around the laptop; front is nearest user/palm rest.
Behaviour/clock/sleep comes first, using existing coarse movement. Actual face
position tracking is DEFERRED; no detector/new sensor/identity recognition.
Hardware seam/start lamp is uncertified. No additional log request.

The frozen10-12-7/223-parameter policy/model/trainer is unchanged. Authored
supervision holds a focus until interest fades, loss persists, a stronger fresh
stimulus earns interruption or energy requires rest. Rest/explore leases8..16s,
attend/listen6..12s are minimums, not switching schedules. Interest follows
habituation/loss; three-second loss grace and strength/novelty guards prevent
minor competitors stealing focus. Seeds vary lengths/destinations, never choose
states or force equal occupancy. Listen holds its entry point: sound has no
measured direction. Perimeter camera aim stays in the front half, not gaze.

Per-group designed energy starts0.78, drains awake, recovers asleep. After180s
awake it permits daytime naps; quiet/night preference can encourage earlier,
longer/deeper rest. Drowsy12s -> light -> optionally deep after32s more; wake
threshold/evidence depend on depth, deep requiring1.5s sustained strong new
input. Entry captures existing background; disappearance/unchanged sound cannot
instantly wake it. Five-second waking/recovery follows completion or stimulus.
Clock is a preference, not forced bedtime. Leases/energy/sleep/waking use120Hz
wall steps independent of speed/render count;20Hz inference/fast reactive glow
remain. Invalid/long dt is excluded, catch-up bounded1.5s/180steps. Manual Off
and revocation forget state immediately; sleep never defeats exact manual0.

Clock defaults ON, but Computer Off masks it. Configurable local23:00..07:00
hours have1h preference ramps; equal hours/unknown clock disable bias. These
are authored defaults, not owner-agreed hours or measurements of a person.
Native Options / Front and legacy Apply expose Clock/hours plus BarFront0..999
(default500 identity, not a measured physical front). Native coarse125/fine10
steps and legacy numeric editing change ONLY Alive sampling. Loop rotation or
nonloop piecewise map preserves saved lamp order/other effects; Mirror unfolds
before inspector inverse mapping. Head palette coordinate stays0, independent
of body/energy/room; two equal colours on Loop put colour2 opposite. No forced
Loop/Mirror/Reverse/phase/speed/master choice or actual physical map claim.

A2 trace is120 words/489 bytes:8 globals +2x56 group words, strict checked
ranges/all-or-nothing. It adds actual energy/interest/habituation/novelty,
sleep stage/depth/night, reasons/events, decisecond timers/focus and adjusted
drives alongside last-inference network values. Native drawing distinguishes
network/drive/selected state and protected sleep. Settings/permission/freshness
mismatches stay unavailable. Track heading is path direction, not a compass.
Latest-only async20Hz publication/45ms visible polling, legacy10-field status
and capture lifecycle/consent/Stopping/no-overlap paths remain unchanged.

### Current verified software

All8 Zig0.17.1 build targets and full uncached repository checks pass in both
dependency paths;313 Windows-app tests include55 Alive/policy/trace tests.
89 tests also pass GCC UBSan/fail-immediate across8 portable harnesses (the74
Alive/policy/trace/motion/cadence tests plus15 saved-state tests). Actual shader,
Frame/group integration, encoder/native parser/preview/settings/GDI scenarios
use synthetic I/O/time. No native-font, device or physical-front acceptance.

The unmodified182170-byte whole embedded C# engine compiles in C#5 language
mode against165 runtime references. Eleven focused actual Alive methods and
13-mode Frame/motion replay pass on supplemental Linux CoreCLR. New actual
Frame episodes cover day awake/night deep sleep, Clock/Computer/unknown-hour
masks, recovery/Off/trace and real head/back palette/Fade/master/quantized Push.
Original full-phase mono-palette RGB/wire thresholds remain unchanged. At400ms
and each5/60/144/240 target: Computer1.250x/1.269x, playback and mic1.165x/1.200x,
movement1.194x/1.200x. Retained48s replay visits all4 keyboard leaders with37
gather/6 split Bar samples per rate. Zero-channel RGB allows only preexisting
OKLab matrix roundoff(<0.0001 lamp code); wire endpoints must be exactly zero.
Stock Windows Framework C#5/PowerShell5.1 compile/AST/full synthetic replays,
including new PowerShell behaviour-option apply/invalid/bounds/default cases,
remain a distinct CI gate; Linux replay does not substitute for that platform.

Full1127/1127 mutation campaign detects: all1039 retained IDs/owners/labels,
1029 definitions unchanged,10 syntax needles ported to equivalent faults,88
new commitment/habituation/sleep/clock/front/settings/trace/drawing cases.
Zero survivors/stale/mutation/gate errors/skips;456-test clean pre/post gates,
exact96-source restoration plus independent417-tracked-file fingerprint audit;
703.791s. No source edits occurred during the sweep. The first invocation used
system Python without shapely and failed before any mutation; the complete
passing run used the external dependency venv, not a skipped or cached verdict.

Aura300476 bytes SHA256
`5cee91641b4f8697128f38b438e55b239c8257f45e1b6e844aeaa3ebc217d4f4`
is embedded exactly in Lighting569344 bytes SHA256
`3a868f946ec67afed2b4fd809bd1da04a515a385d0c4f2e99680e4229080484b`.
Only Lighting's EXE changes; other7 EXEs/Hub2.8.75/model/trainer/shared artwork
stay byte-identical. Original22 renderer cases/shared Music, independent group
choices, exact master/curve/zero, Balance/Steady/dither,5..240 target, M4/bindings
and HID locking/pacing/retry/backoff/PinGate(3)/single-engine remain protected.
Computer defaults on; physical sources/Alive Playback/room automation off;
consent/freshness, other-app settings, actual Off release/Stopping/no-overlap,
all-output playback versus mic/Music, inverse output-only room gain retained.

Physical HID/camera/mic/playback was never acquired for testing. Installed Alive
engagement/alignment/LED appearance, spinning-header acceptance and driver/game/
sharing remain OPEN. NEXT remaining Prism physical/flicker/capability/lamp-order/
Bar mapping, Balance/Steady and independent Tray audits -> processed preview.
Renumbering PAUSED, Orca research PARKED, further optimization DEFERRED; missing-
request reconciliation OPEN and all20 IDs/history retained. No reset/new log or
owner diagnosis gate. The records below are historical, not current claims.

## Prior Alive inspector and responsiveness follow-up (historical)

The native input card now combines real last-inference inputs, signed hidden
activations and the seven outputs with selected/winning state, transformed
neural centre/goal, heading and smoothed split/pace. Keys/Bar inspector buttons
select the matching editing tab. Scores are sigmoid displays, not probabilities
or explanations. Mirror shows both copies; coordinates are not a certified
physical lamp map. `keyboard-lighting/ALIVE.md` documents the exact goal rules.

Root causes addressed: slow250ms status publication plus600ms native polling;
perception slowed by saved effect speed; a continuously scrolling palette and
an offline preview that could also draw Alive as a gradient. The existing
async preview now carries a checked78-word/321-byte A1 numeric snapshot at up
to20/s; the visible45ms preview timer feeds the meters/inspector. Render-thread
disk I/O remains absent. Partial/corrupt/future/>500ms/stopped-engine/changed-
permission snapshots are not live. Missing Alive output is neutral, not a fake
network/lighting animation. The legacy250ms status dialog/10-field lifecycle
bridge are retained, with no extra tray notification churn.

Inference is20Hz WALL time with120 wall-time substeps; only travel/shape and
autonomous dwell scale with saved speed. Real-time holds0.3s acquisition/0.8s
return-to-rest plus margin0.18 retain hysteresis. Palette colour follows neural
pose with an integer-turn ring seam. Computer's cheap last-input summary is
sampled at50ms only during active Alive/Computer; CPU/power remain on the
supervisor (four passes, nominal120ms plus work). There is no new source,
permission, recording, history collection or runtime training. All old manual,
zero/off, consent/freshness, release/non-overlap, speed/phase, Music, Balance/
Steady/dither, HID/M4 and canonical Tri-Spoke safeguards remain.

### Verified software evidence

All8 Zig0.17.1 targets and full checks in both dependency states pass;301 Windows
app tests include43 Alive tests. All62 Alive/trace/motion/cadence tests also pass
with UBSan across7 portable C/C++ harnesses, including the actual encoder and
native decoder/preview/inspector with synthetic I/O/time/GDI. Drawing coverage
checks minimum/default/wide widths and96..192DPI, not native font appearance.
The unmodified168734-byte whole C# engine compiles in C#5 language mode;9 focused
Alive methods and actual13-mode Frame/motion replay pass on Linux CoreCLR.
Stock Windows Framework/PowerShell remains a distinct exact-tip CI gate.
The first exact-tip run47003645026 compiled production C#5 and parsed PowerShell,
but its replay driver still searched for non-partial SysInfo after adding the
synthetic activity shim. The boundary now matches the actual transformed class,
fails explicitly if missing, and has a portable transformation-parity guard.
Production/model/binaries and all1039 mutation definitions are unchanged by this
fixture-only correction; the full passing campaign below covers those exact
production bytes. Final stock Windows replay still requires exact-tip CI.

Original400ms RGB/wire lower bounds and full-phase sweeps are unchanged and
pass at5/60/144/240: Computer1.241x/1.222x, sound1.148x/1.154x, local movement
1.193x/1.192x. All4 keyboard leaders are visited in the retained48s replay, with
32 gathered/7 split bar samples at each rate. An initial faster shape-smoothing
trial weakened sound contrast; restoring the original shape time constants
resolved it without new gain or weaker assertions. Neural perception remains
fast and independent of saved motion speed.

Final full1039/1039 mutations detect:43 new + all996 original IDs (969 pre-neural
definitions identical; four neural clock needles ported to equivalent faults).
Zero survivors/stale/errors/skips,444-test clean pre/post gates, exact96-source
restoration,448.922s. The first full sweep found a dropped old meter-mapping
assertion; that original guard was restored before the passing full rerun.

Aura286746 bytes SHA256`0917bfff29800801f9dd87db843cc5bf5df9725dd1ee279bd9c0beb15f6d7f5b`
is embedded exactly in Lighting549376 bytes. Hub remains2.8.75; all other7 EXEs,
Tray/Zones helpers, original model/trainer and shared artwork are byte-unchanged.
The released marker/digest route delivers this Lighting update on the active
Arena branch without inventing a newer Hub version.

Installed native/LED appearance and actual source latency remain OPEN. No real
HID/camera/mic/playback was acquired; these results do not certify device FPS,
driver sharing, other-app coexistence, physical map/flicker or native UI fonts.
Next: remaining Prism capability/mapping/flicker, Balance/Steady and Tray audits,
then processed preview. Renumbering PAUSED, Orca research PARKED, optimization
DEFERRED, missing-request reconciliation OPEN;20 stable IDs retained. No reset,
fresh log or new sensor activation is required from the owner.

## Prior neural-controller follow-up (historical Hub2.8.75)

Alive's frozen local10-12-7 policy (223 parameters) connects existing enabled
numeric inputs to broad moving pools. Rest/explore/attend/listen and aim/split/
pace heads drive bounded, damped, per-group RAM steering. Native Keys/Bar modes
report that behaviour separately from the retained old input Context. These are
animation states, not emotions, scene/game classification or owner recognition.

`tools/train_alive_policy.py --check` validates JSON/checksum/embedded constants
and held-out authored-teacher fidelity (97.29% states, action MAE0.00776). The
seeded offline trainer uses only synthetic examples. There is no runtime
learning, recording, new source, permission, model download or Python requirement.
Flags/freshness mask features before inference; battery belongs to Computer.
Curiosity, goal and a seeded sequence are transient internal state, cleared when
unused/non-Alive/disabled/master0/zone0. Input Off removes new influence; inertia
can settle without teleporting. No sensor is opened by these tests.

5 decisions/120 damped steps per group-second follow saved speed and elapsed
time; 1.2 group-second dwell/margin prevents chatter. Envelope crossfading steers
the procedural muscle without ring antipode snaps. Existing palette/speed/phase/
Reverse/Mirror/Loop, strong multiplicative input lift, manual gain/zero, room gain,
Balance/Steady/dither and HID safeguards remain. Other effects, Music, acquisition/
release and Tri-Spoke art are untouched. G615JPR remains four broad zones, with
no newly certified physical bar geometry.

Portable C/C++ tests execute policy/agent/input tick/per-group control/shader;
actual C#5 Frame -> palette/Fade/master -> Push adds neural destinations/status/
quantized output at5/60/144/240 without weakening original contrast/organic
thresholds. Windows Framework/PowerShell CI remains distinct from supplemental
Linux CoreCLR; neither is real-driver/LED/visual acceptance.

Optional owner-use check: select Alive with physical inputs Off; status should
rest/explore while broad pools move. Independently opted-in sound may select
listen and movement/load attend. No reset, new log or sensor activation is needed.
Physical Alive appearance, mapping/flicker/capability, Balance/Steady and Tray
acceptance remain OPEN, then processed preview. Renumbering PAUSED; Orca research
PARKED; optimization DEFERRED; missing-request reconciliation OPEN;20 IDs retained.

### Neural-controller software verification (Hub2.8.75)

All8 Zig0.17.1 Windows targets and full uncached checks in both dependency states
pass:292 Windows-app tests, including35 Alive tests. All39 Alive+motion tests
also pass with UBSan across5 portable C/C++ harnesses. The164126-byte unmodified
whole engine compiles as C#5;8 focused Alive methods plus the actual13-mode
Frame/motion replay pass on Linux CoreCLR. Stock Windows Framework/PowerShell
and public-byte readback are separate exact-tip post-push gates.

Neural steering affects actual mono-palette RGB/quantized wire output at all4
rates; state/reset/source masking pass without real devices. The retained48s
organic replay reaches all4 keyboard leaders, with34 gathered/6 split bar
samples; trajectories match across rates. Retained400ms RGB/wire contrasts:
Computer1.241x/1.222x, sound1.164x/1.154x, movement1.193x/1.192x; original lower
bounds and full-phase sweeps remain, not weakened for the new controller.

27/27 new deliberate breaks and the full996/996 campaign detected; all969 prior
definitions are byte-for-object unchanged. Zero survivors/stale/errors/skips;
clean435-test pre/post gates, exact93-source restoration,559.231s. Seeded offline
retraining reproduces model/embedded engine byte-for-byte. Aura282099 bytes is
embedded exactly as RCDATA3 in Lighting536576 bytes. Hub2.8.75 accompanies it;
other6 EXEs, Tray/UI helpers, audio/SysInfo and Tri-Spoke source remain identical
to the baseline. No physical appearance/FPS/mapping/driver/sharing claim follows.

The first exact-tip Windows run46989165193 reached the PowerShell status replay
and caught its obsolete8-field whitelist after the two behaviour IDs were added.
The fixture now explicitly seeds/checks both IDs and exactly10 summary fields;
a portable schema-parity guard prevents another bridge/fixture mismatch. No
production engine, model, native source or binary changed for that correction.
Final exact-tip Windows success must be checked after publishing the correction.

### Prior Hub2.8.74 organic-motion verification (historical)

All8 Zig0.17.1 targets and full uncached repository checks pass in both dependency
states;284 Windows-app tests include27 Alive tests. All27 also pass with UBSan
on the3 portable Alive/control/status harnesses. Whole-engine C#5 language
compilation and7 focused actual Alive synthetic methods pass on Linux CoreCLR;
Windows COM callback/buffer/PowerShell tests remain the stock Windows CI gate.
The supplemental Linux full Alive run reached the COM Release boundary, which
Linux does not implement; it is not reported as a passing Windows COM replay.

At5/60/144/240 updates/s the actual mono-palette Frame/Push replay visits all4
brightest keyboard zones; each48s trajectory has25 gathered/20 split bar samples
at1s observation points and matches across rates. Original400ms response checks
remain: Computer RGB1.247x/wire1.238x, sound1.164x/1.143x, local movement1.198x/
1.190x in the synthetic fixture, plus unchanged lower-bound assertions swept
through48 phase units. These are fixture contrasts, not LED latency/appearance.

969/969 full registered mutations detected (19 new; all950 prior definitions
unchanged), zero survivors/stale/errors/skips, clean427-test pre/post gates,
exact restored source fingerprints;573.261s. Aura271142 bytes is embedded exactly
as RCDATA3 in the matching525824-byte Lighting EXE. Hub2.8.74 accompanies it;
other6 EXEs, Tray, UI helpers, audio/SysInfo, other effect cases and canonical
Tri-Spoke source remain byte-identical to the task baseline. Only Alive's case
and its new body helper change production engine/PowerShell code. Public-byte
and exact-tip Windows CI verification remain distinct release checks.

## Camera/microphone Off releases Prism ownership

The owner requires optional physical inputs not to override other apps,
particularly after Off. The microphone already requested WASAPI shared mode;
that mode and all other apps' settings stay unchanged. There is no new process
recognition, automatic yield/priority rule, forced permission, routing change or
exclusive-mode override. Concurrent On use remains Windows/driver-dependent.

Camera Off now cancels opening at acquisition boundaries and explicitly shuts
down both its IMFMediaSource and IMFActivate cached object. Its worker drains
outstanding callback buffers and releases reader/type/attributes/source/list,
then balances MF/COM startup. Late callbacks cannot republish Active/data.
Microphone Off cancels setup before further client acquisition/start and releases
capture/client references on its worker. Normal/partial-failure paths are covered
by actual-code synthetic COM/native-factory replays, not a real device/call test.

The supervisor detaches inputs immediately on its next demand poll (250ms), but
shows Stopping, including for unchecked switches, until the owning thread exits.
First Stop joins are bounded800ms camera/400ms audio; repeated Off does not wait
again on the same stalled driver. These are supervisor responsiveness limits,
not shutdown deadlines. Closing owners survive full-source cleanup and cannot
be overlapped on rapid re-enable. No sensor is opened when it is unused/off.
Existing opt-in/default-No confirmation, session/zero/unused gates and slow
unavailable retry remain. Playback/Music, effects, master and HID paths stay intact.

`tests/native/lighting_sensor_release_harness.cs.txt` executes actual camera
setup/release with synthetic vtables/refcounts, cancellation at activate/reader/
type, acquired-pointer failures, slow shutdown, a delayed callback, repeated
Off and Off-before-Start. The audio replay exercises actual shared microphone
opening/cancellation at discovery/activation/format/Initialize/GetService, slow
Stop and capture/client releases. The actual PowerShell supervisor replay covers
unchecked Stopping, repeat-stop suppression and retained/non-overlapping owners.
Synthetic independent other-app leases are not a Zoom interoperability result.
Stock Framework C#5/PowerShell5.1 CI is required in addition to supplemental
Linux CoreCLR replay; real camera/mic/call/HID/game/LED acceptance remains OPEN.

If the owner elects to check coexistence, leave Prism camera/mic Off and use the
other app normally. If already opted in, turn each off and allow Stopping to
finish; a persistent Stopping is a release still pending, not permission to claim
success. No reset, new log, privacy change or exclusive-mode change is required.
Queue: this software release check, then existing Prism physical/flicker/
capability/order, Balance/Steady and independent Tray audits, then processed
preview. Renumbering remains PAUSED; Orca research PARKED; further optimization
DEFERRED. All20 IDs/history retained; no extra hardware acceptance claimed.

### Device-release software verification

268 Windows-app tests (eight dedicated device-release regressions), the eight
Zig0.17.1 build targets and full uncached checks in both dependency states pass.
101 UBSan tests cover10 portable harnesses/82 executions, with no skips or
undefined-behavior diagnostics. All six actual C# synthetic replays pass;
baseline replay reproduced cached ownership, late setup, slow/repeated Stop,
outstanding callback and Off-before-Start regressions without real devices.
893/893 mutations detected (36 new;855 prior definitions unchanged, two adapted
only for the new guard/warmup context), zero survivors/stale/errors/skips,
clean411-test pre/post gates and exact source restoration;455.072s. The524288-byte
Lighting EXE embeds its exact269641-byte Aura; Tray/seven other EXEs/protected
patches and original audio analysis/SysInfo are unchanged. Stock Windows CI and
exact-tip public-byte release verification remain separate mandatory gates.

## All-output playback capture - games as well as music/video

Owner selected **all PC playback automatically**, including simultaneous sounds
across active output devices; no microphone permission is implied. Released
source captured only one default render endpoint, with no music-app whitelist.
That is a confirmed limitation, not proof of the exact Destiny/Call of Duty
cause. The new route enumerates active eRender endpoints every1s, deduplicates
IDs, and opens each on its own asynchronous pinned shared-loopback worker.
Every8ms the manager combines fresh Level/Bass/Beat and each spectrum band by
maximum, not raw unsynchronised samples or a sum. This merge policy is an
implementation choice, not a separate owner selection: quiet outputs do not
dilute sound and mirrored playback does not double it. All output spectra may
contribute; it is not a sample-accurate or additive remix.

Discovery failure retains healthy workers; invalidated/failed clients retry
independently. An output blocked in open/close cannot stall another. Public Stop
waits at most400ms, but the supervisor retains the manager until every child
actually exits, including a slow driver; reappearing IDs cannot overlap their
closing worker. Packet buffers release in finally, COM and format allocations
are owned by the worker, stale/failed summaries are excluded and teardown clears
samples/smoothing. Exact block alignment and float32/PCM16/24/32 (including full
extensible subtype/valid-bit checks) cover ordinary stereo/surround output.
Unsupported endpoints do not prevent another from contributing. Microphone
remains a separate explicitly opted-in default input with no loopback flag.

FFT/response equations, SysInfo, other effects, settings and HID paths are not
retuned. No game hooks/process recognition, microphone fallback, game/Windows
routing changes, recordings or uploads. Alive Playback remains opt-in; Music
effects request the same all-output source independently. Driver/OS limitations,
real games and physical LEDs still require owner-use acceptance, not a new log
gate. Usage and the optional no-settings-change check: `keyboard-lighting/PLAYBACK.md`.
The existing Prism audits remain next, followed by processed preview; other
paused/parked/deferred work and all20 stable task IDs/history stay retained.

### Playback software verification

The new endpoint-enumeration regression first failed against the released
single-default path, then passed with all-output capture.260 Windows-app tests
(now9 dedicated playback tests), all8 build targets and full uncached checks in
both dependency states pass.101 UBSan tests cover10 portable native harnesses
and82 scenario executions with no skips/undefined-behavior diagnostics.
Supplemental C#5-language compilation of the unmodified whole engine and all5
actual synthetic replays passes, including non-default game sound with silent
default output, all4 Music renderers, duplicate/unsupported outputs, discovery
failure, merge/staleness, hotplug/invalidation/throwing packet recovery,
blocked-open/slow-close isolation, PCM24 frame boundaries, surround/nonfinite
samples and actual explicit microphone flow/flags. The PowerShell supervisor
replay covers retained manager ownership through a slow stop/restart. The stock
Windows Framework C#5/PowerShell5.1 CI gate is still required; supplemental Linux
CoreCLR execution is not a replacement for it or proof of a real driver/game.

Full mutation campaign:857/857 detected (38 new, all819 previous definitions
byte-equivalent), zero survivors/stale/mutation/gate errors/skips, clean403-test
pre/post gates and exact restoration of87 source hashes;427.724s. Registry
normalized SHA256
`07d582ad4dd7c31df67623c58af070b78266b1b54f55066cec138313a4e6ebaf`;
mutated-source SHA256
`b0ef5aa8815cedce46bb3d712de99addc4c73d4c661ad622a5af159a2691ac8e`.
The521728-byte Lighting EXE embeds its exact267074-byte Aura; seven other EXEs
and both protected patches are unchanged. No real playback endpoint,
microphone, camera, HID device, game process or owner preference was opened or
changed. Real Destiny/Call of Duty behavior and LEDs remain OPEN.

## Current owner confirmation - M4 fix is working

The owner now confirms that the M4 fix is working.
Record the reported M4 issue as owner-confirmed resolved after the receiver
release. This supersedes earlier M4-failure/open-acceptance wording below;
do not request another M4 log or hold/input-status matrix. It is owner-use
confirmation, not independently executed hardware testing, installed-byte
proof, a newly isolated cause or fresh acceptance of M5/all modes.

Documentation-only receipt `59501ee` recorded that confirmation for release
`e664f7b8417ce788fe2f59b2421190a2416a9b90`, selected by marker `807d0ba`.
The following colour-output correction is a separate implementation, not a
new M4 repair or a claim that tests established the owner's physical cause.

The owner has removed the fresh-log prerequisite for Lighting edits. Logs are
optional diagnostic evidence, not an edit/release gate; no new log is requested
to continue. Earlier fresh-log conditions below are historical, not current.
This is removal of the standing rule, not a one-off waiver. AGENTS and current
style/roadmap/setup guidance no longer reinstate that prerequisite.

## Owner model verified - G615JPR keyboard has four RGB zones

The owner's supplied System Model screenshot identifies
`ROG Strix G16 G615JPR_G615JPR`. ASUS's US G615 specification table includes
G615JPR-WB74 and G615JPR-AS96; their Keyboard and Touchpad entries specify
**Backlit Chiclet Keyboard 4-Zone RGB**, not per-key RGB. Four broad keyboard
lighting zones is therefore the supported model specification, no longer just
an inference from Prism's four preview cells. It is separate from the light bar.

Sources checked:
- Manufacturer specifications:
  <https://rog.asus.com/us/laptops/rog-strix/rog-strix-g16-2025/spec/>.
  The table contains both four-zone and per-key G615 configurations; match the
  G615JPR entries, not the family name alone or the older G614 comparison.
- A matching G615JPR asusctl device report independently describes four keyboard
  zones and an N-KEY 0b05:19b6 controller:
  <https://github.com/OpenGamingCollective/asusctl/issues/398>.
  This is another owner's report, not a USB query of this owner's machine.

This verifies the model's keyboard-lighting specification, not the installed
HID lamp IDs, physical zone boundaries/order or a twelve-segment light-bar
count. The native live preview still assigns four lamps to the keyboard and
all remaining lamps to the bar in `PollLivePreviewFrame`; fallback preview
uses four plus twelve. That display cannot independently prove discovery or
mapping. Actual capability/position responses, fallback handling and saved
zone maps still need their existing audit. No claim that four-zone hardware
explains the rate-dependent pulsing; more temporal samples cannot create more
physical keyboard zones, but must not change the chosen animation's character.

That model-identification receipt was documentation only: engine, native app,
EXEs, settings and release marker were unchanged at047c4c4. At that point the
released implementation remained `2112e4985223b81f673c593512980ccf80befc04`.
The newer Alive implementation is recorded below; the factory specification
and remaining physical audit boundaries are unchanged. Logs remain optional and working M4
is not reopened. KBL-01 stays current for physical flicker, mapping/capabilities,
Balance/Steady acceptance and the independent Tray audit; processed preview is
next afterward, with the existing paused/parked/deferred queue unchanged.

## Alive pattern and optional inverse room brightness

Alive is an added effect after the existing22 numeric preset indices, not a
replacement for a released pattern. The owner selected a blend of coarse
context, left/right response and calm organic evolution, supporting camera,
microphone and computer. That selection grants build scope, NOT activation
permission. No owner sensor was opened in this work.

Native and legacy panels expose separate Computer, Playback, Microphone, Camera
and any-pattern Room brightness switches. Camera/mic/Playback/room automation
start off; Computer context starts on. Physical inputs require explicit
confirmation, active session, lit demand and an opted-in relevant use. Stops
retain closing captures to avoid overlap; missing/denied devices retry slowly.
Numeric local status expires in4s. Camera processing retains only an in-memory
luminance grid/four motion regions, rejects uniform exposure movement, warms8
samples and analyses at most4 times/s. Audio buffers stay in memory; no recording,
upload, speech, face/emotion, location or app/game recognition is implemented.
Actual source and buffer/endpoint ABI/lifetime paths are separate from their
synthetic test seams. Windows privacy remains authoritative.

Automatic room gain deliberately follows the owner's inverse direction:
**dark -> brighter, bright -> dimmer**. It is output-only after per-group x
manual master, before the same brightness curve. Manual master is the ceiling;
0 stays off; no automatic reading writes MasterLevel/live.txt. Default limits
30% bright-room /100% dark-room and dark100/bright800 relative calibration are
implementation defaults, not owner-selected calibration. Native presets/legacy
numeric limits, camera mirror and relative two-point learn/reset are provided.
Calibration needs >=5% range. Target hysteresis plus a5s elapsed-time smoothing
constant avoids cadence-dependent hunting. A stale/future/unavailable camera
returns gently toward manual output, never interprets absence as darkness;
explicit opt-out restores the exact manual path. Audio freshness is checked.
Camera auto-exposure, display light, shutter/occlusion and scene content can
mislead this estimate: it is NOT lux. Details: `keyboard-lighting/ALIVE.md`.

The engine's one source manager waits for live mailboxes instead of tearing
Alive playback down during unrelated full themes. Startup restores ONLY Inputs
from saved preferences, never stale master/zone/rate state. Existing Music
playback remains distinct from microphone input. Native three-way per-field
merge and unknown JSON members, independent groups, saved Balance/Steady/dither,
phase/speed/UpdateHz/exact master/curve, bindings/working M4 and the complete
HID lock/exclusive/pacing/retry/backoff/PinGate(3)/single-engine rules remain.

### Reactivity correction - response must be visible, not just nonzero

The owner could not tell that Alive was reactive. The initial source weighted
recent input over60s, then smoothed energy over1.2s; the autonomous wave could
mask a much smaller input change. Frozen-wave regressions failed against that
release: at400ms the linear glow rose only3.4% for recent input,0.5% for an
ordinary sound level and about0.4% locally for a small movement signal. That is
software evidence of weak contrast, not proof of the installed/hardware cause.

Alive now uses a3s recent-input window, independent CPU contribution,0.12s
attack/0.9s release, lifted sound and camera-region responses and a quieter
intentional background wave. Noise floors, source freshness and bounded output
remain. Continuous typing holds a group-level lift; no per-key recognition or
flash is claimed. Shared Music analysis and SysInfo polling are byte-identical.
All-off/unused frames clear old response energy. No other effect is retuned.

The source bridge adds only three bounded0..1000 relative response values:
Computer/Activity, Sound and Movement. Native bars and legacy numeric readouts
show them, separately from capture state and room output. These are not CPU%,
volume or lux. Status publishes at most4/s; native polling is600ms, legacy250ms,
not a physical timing promise. Invalid/missing native meters show --; stale or
future status expires instead of leaving an old nonzero response on screen.

The actual C# Frame/Fade/master curve/Push replay uses a single-colour palette
and paired quiet/stimulated engines at identical elapsed phases. At400ms:

| Synthetic input | Rendered RGB ratio | Quantized output-code ratio |
| --- | --- | --- |
| Recent typing/mouse time | 1.239x | 1.250x |
| Playback OR microphone Level0.08 | 1.159x | 1.143x |
| Camera region0.02, stimulated side | 1.192x | 1.179x |

These fixture numbers match at5/60/144/240/s, with master0.565, Keys brightness
0.77 and the other group's static output unchanged. They are not measured LED
brightness or hardware latency. Portable tests require minimum amplitude and
latency, local movement contrast, a soft tail/noise rejection, rate invariance,
opt-outs/manual0 and production numeric status parsing. Windows CI also runs
the actual PowerShell publisher/legacy reader with invalid, stale and future
meters. No real sensor, HID endpoint or owner preferences are used.

Current local verification:251 Windows-app Python tests (23 Alive), all8 build
targets and full uncached checks in both dependency states pass. Eight portable
harnesses/61 scenario executions pass GCC UBSan; supplemental C#5 compilation
and all synthetic C# replays pass under CoreCLR.819/819 mutations detected,
28 new, no survivors/stale/errors/skips, clean394-test pre/post gates and exact
source restoration;373.674s. Existing791 definitions retained, except the
computer-opt-out needle follows its extracted Activity helper. Registry SHA256
`c87f5bb85df8c266e764f065b8310f8f68ab2936218bd3d12f40a464f173d2c8`;
mutated-source SHA256
`cda5da9c63513f223745775418882bfa9ff43ea0db33f20a5e96367ee53ef014`.
The Lighting EXE embeds its exact matching Aura; seven other EXEs and protected
patches are unchanged. Stock Windows C#5/PS5.1 CI remains the Windows gate, not
replaced by the supplemental Linux runtime. Its first correction run compiled
successfully but caught an older five-field positive status fixture in the
startup adapter replay. The strict production reader correctly requires eight
fields. The fixture now carries/asserts the three relative meters; invalid
range/type examples include the other required fields so rejection remains
independent. Missing-meter, malformed, stale and future cases remain rejected.
A fail-first portable schema regression catches the old positive fixture before
Windows execution. This fixture-only repair changes no product/EXE bytes or
mutation targets. Real LED reactivity, consent/driver behavior and native layout
acceptance remain open; no new log is requested.

### Initial Alive release verification (historical)

Software verification for that change:245 Windows-app Python tests, the full
repository checks in both dependency states and all8 build targets pass (only
Lighting EXE rebuilt;7 unchanged EXE hashes and protected patches retained).
Full mutation campaign:791/791 detected,51 new, zero survivors/stale/errors/skips,
clean387-test pre/post gates and exact restoration;397.284s. Registry SHA256
`a1c1524efba3e9a6b02fc572842e5097bbcd5f785649e581d0504b6491cd353a`;
mutated-source SHA256
`1d9f2573530d6afb9a6ef1fb0681f3ad907b2d0879192fa768091aa6614c9e63`.
Production numerical/control/consent/state adapters run portably. Actual C#5
Frame/renderer/Push, camera fake-COM buffers/stride, asynchronous microphone
cancellation and source freshness run with synthetic I/O; the stock Windows CI
entry additionally compiles the unmodified whole engine with Framework C#5
and executes real PowerShell5.1 source/options/session lifecycle functions with
only device/session factories replaced. All55 portable scenarios also pass
GCC UBSan with immediate failure on undefined behavior. A supplemental Linux
CoreCLR smoke run is not a substitute for that Windows gate. None of these software checks
prove native dialogs, OS consent behavior, real driver/camera/microphone support,
calibration quality, spatial mapping or LED appearance on the owner's laptop.

KBL-01 stays CURRENT for that optional physical acceptance, the existing
flicker/capability/order/light-bar audit, Balance/Steady and independent Tray
rounded-master audit. Four camera regions do not establish physical lamps.
Logs remain permanently optional and M4 remains resolved. Processed preview is
NEXT after Prism repairs; renumbering PAUSED, ORCA-04/05 PARKED and further
PLAN-02 optimization DEFERRED. All20 task IDs/history stay retained.

## High-rate scrolling-gradient pulse correction

The owner reports candle-like pulsing at very high update targets, not simply
fast flicker. The requirement is the same animation sampled more finely, with
no reduction of the requested target, speed/brightness/palette changes, forced
Steady/Balance/dither toggle or preference reset. This follow-up reproduces a
host-output policy defect; it does not establish the complete physical cause.

The output writer decided whether a target was moving from a fixed 0.05-source-
byte change per rendered frame. That made its sensitivity depend on cadence:
3 source units/second at 60 Hz, 7.2 at 144 and 12 at 240. Replaying the identical
6-unit/second ramp over two seconds against the released writer produced:

| Sample rate | Samples using the permitted moving-dither path |
| --- | --- |
| 60 Hz | 120 / 120 |
| 144 Hz | 0 / 288 |
| 240 Hz | 0 / 480 |

Uneven delivery could alternate dithering and straight rounding, repeatedly
clearing the fractional carry. The phase/gradient was already elapsed-time
based; this later output-policy gate was not. The correction uses the actual
Frame sample timestamps, preserving the former 60 Hz sensitivity as 3 source
units/second. It does not use requested FPS, effective FPS or HID-write time.
The timestamp advances for every colour sample, including skipped and failed
transfers. First, nonadvancing/reset and >1.5-second-gap stamps retain the old
0.05 fallback, so legacy/direct Push calls do not divide by zero or lose their
noise floor. The normal render loop already pauses phase across wake gaps.

Saved explicit/auto dither policy remains authoritative. Held/off/near-black
colours still round and clear carry immediately; permitted moving colours keep
feedback, and neutral device-space RGB keeps shared codes. No brightness curve,
master, zone speed/phase, palette, UI, settings, receiver/bindings, M4, device
ceiling, deadline/backoff, pacing/retry, transaction lock, exclusive ownership,
PinGate(3), single-engine, vendor or startup behavior is changed.

Verification on this correction:
- The new portable replay fails against the released per-frame gate and passes
  after the correction. Identical wall-time ramps cover rising/falling motion
  at 0/1.5/2.9/3.1/6/30 source units/second, 5/30/60/144/240 Hz, explicit on/off
  and auto policy, full/coarse channel ranges, fractional-code mean, irregular
  2..400 ms intervals/live cadence switches, skipped writes, reset/duplicate
  clocks, neutral RGB, held colours and blackout.
- All 226 Windows-app Python tests and 43 GCC UBSan scenarios pass with
  warnings-as-errors: 12 output, 13 cadence, 4 motion, 4 report, 10 native state.
  All eight Windows build targets and full uncached repository checks pass in
  both dependency states; embedded Aura matches its EXE byte for byte.
- Full mutation campaign: 740/740 detected, including 12 new rate-policy cases;
  all prior 728 definitions unchanged. Zero survivors/stale/errors/skips, clean
  369-test pre/post gates, exact restoration, one worker, no verdict/artifact
  cache; 350.569 seconds. Registry SHA256:
  `f67510016e6f25d10b32dbe2ced40c5e6fe410cd899bdc53124bcafeaad30639`;
  mutated-source fingerprint:
  `51b51fc661309fa1a97b2a29ae3d369b5da5a7d12a08fbe869b83ee95a64c880`.
- The stock Framework C#5/PowerShell5.1 CI gate additionally executes the actual
  Frame -> gradient/palette/brightness -> Push pipeline at 5/60/144/240 Hz with
  all saved dither policies and both full/coarse ranges. It observes, rather
  than substitutes, the production policy decision at every sample. Actual C#
  analytic/jitter/skipped-write cases and the existing 12-mode renderer,
  Loop+Frame and isolated PowerShell adapters also run. Completed exact-tip CI
  results are a separate release-handoff check, not inferred from Linux tests.

Only Aura and its byte-matched Lighting EXE change among product files. Aura
is 226358 bytes, SHA256
`f1e2e08afc7352d53cb9002dafe2e094a633c15377d98a0b21362c0c1e3175dc`;
Lighting EXE is 467968 bytes, SHA256
`a5c24dde6b64e2ca73a22b889df99780de6f433c6b4d342369d73f6639727318`.
Tray, native panel/source, seven other EXEs and both protected review patches
are unchanged. Hub remains 2.8.72; plugins remain 0.0.58/0.4.13.
Verified implementation `2112e4985223b81f673c593512980ccf80befc04` is selected
by the separate release-marker commit. Update Prism Lighting through Project
Hub with the same active Arena branch selected; no main merge. Exact-tip CI
and anonymous public-byte checks are separate release-handoff verification.

This proves correction of a rate-dependent software path, not physical LED
acceptance or actual 144/240 Hz hardware delivery. KBL-01 stays CURRENT for that
outcome, capability/page/link and Balance/Steady acceptance, and the independent
Tray rounded-master audit. Logs remain permanently optional; working M4 is not
reopened. Processed preview NEXT after Prism; renumbering PAUSED, ORCA-04/05
PARKED, further PLAN-02 DEFERRED. All 20 known task IDs/history and earlier
current-use approvals are retained; missing-request reconciliation stays open.

## Independent lighting update target

The owner requested game-style frame-rate independence: the animation must keep
its selected speed while a separate schedule controls how often it is sampled.
The native panel now has **Target updates / second** and **Rate Presets** in the
motion card; the legacy panel has a global rate card. Both expose 5..240/s with
60 as the unchanged default and presets 5/15/30/60/90/120/144/165/200/240. One
root `UpdateHz` preference is shared by keyboard and bar; per-zone Effect Speed
continues to multiply only that zone's phase. Missing/invalid saved rates use
60. Save/reopen, external refresh and three-way merges retain the chosen target
and unknown fields without changing the other preferences.

Both launchers pass the saved target instead of a hardcoded 60. Live themes
publish a volatile requested-rate mailbox; only the render thread changes the
effective FPS and period, together at a frame boundary. The reported device
ceiling remains independent of that preference. A genuinely changed target
gets a new frame budget and resets the old overload qualification; repeated
identical theme writes cannot undo sustained-load backoff. Existing 120-costly-
miss qualification, 4/5 reduction, 15/s floor (never raising a lower device cap),
late-deadline resync, report pacing, retries and unchanged-frame write skipping
are retained. Selected 144 or 240 is not a promise of delivered hardware FPS.

Animation phase now defaults to measured elapsed seconds, preserving each
zone's speed and existing phase through cadence changes and missed frames.
Ordinary intervals through 1.5 seconds are no longer replaced by one nominal
step; longer wake pauses are excluded rather than producing a catch-up storm.
Physical decay and palette crossfades keep measured dt. The former even-stride
clock is an explicit `KBL_FIXED_STEP=1` legacy opt-in, not the default (unset/0
uses elapsed time); that opt-in can lag wall time under missed deadlines.
Preview/overlay time stays unscaled; the 20 Hz preview and UI timer are separate
from the hardware target. This clock-policy change is intentional, not an
unproven claim that higher FPS alone eliminates the remaining physical flicker.

The legacy rate-only action persists the target and sends only `UpdateHz`; it
does not route through the rounded percent master/apply path. Valid and invalid
cadence-only engine messages leave exact master, mode, both zone speeds,
palettes, flags, on/off and dither untouched. This protects the new action; it
is not completion of the separate Tray apply/refresh/resume rounded-master
audit. Native full-theme writes retain the exact master-channel protocol.

Rate-feature release verification boundary (prior baseline):
- 222 Windows-app regressions pass locally. The new portable replay executes
  actual Frame, PosOf, Hsv and the rainbow render branch, not only the existing
  scheduler's Frame stub. New timing and saved-rate UI/state contracts
  cover rate/speed separation, nonzero phase, missed deadlines, 60->144 and
  slower changes, caps/backoff, defaults/range and external merging.
- All 39 GCC UBSan scenarios pass with warnings-as-errors: eight output,
  thirteen cadence, four motion, four report and ten native state scenarios.
- Eight Windows targets build and full uncached repository checks pass in both
  dependency states. One initial concurrent timeout-fixture child-start race
  passed isolated and on the full rerun, with no unrelated fixture/code change.
- Final full mutation campaign: 728/728 detected, including 36 new rate cases;
  all prior 692 definitions unchanged. Zero survivors/stale/errors/skips, clean
  365-test pre/post gates, exact restoration, one worker, no verdict/artifact
  cache; 357.796 seconds. A first campaign exposed missing-file default
  coverage; that regression was added and the entire final campaign rerun.
  Registry SHA256:
  `adedaf108a3433c097dfefb36e88188408508c9c6dd32309314ea0378ac8fa75`;
  mutated-source fingerprint:
  `8e1177e023fb42a9822c4e52f8c2008eaefc2d23e99b4a788000d77431da0376`.
- Exact-tip Windows CI is a separate release check. The entry compiles the
  unmodified embedded engine with stock
  Framework C#5, replays the actual Frame/renderer over 12 deterministic modes
  and the actual Loop+Frame together under synthetic time, and executes actual
  isolated PowerShell startup/live/legacy-save adapters. No hardware, vendor
  software, owner files, engine threads or physical LED measurements are used.

For that rate-feature release, Lighting's Aura, its matched EXE and legacy Tray
product files changed; seven other EXEs, Hub 2.8.72 and plugins 0.0.58/0.4.13 stay
unchanged. Aura is 225635 bytes, SHA256
`8522855b53aca4f0dd60865668d35df673498a18401f604e5d205b424f99a1a7`;
Lighting EXE 467456 bytes, SHA256
`7683f053f7ff0f297e072feacf19ff821aa8032dfd6900d6e906af91469ecee5`;
Tray 104071 bytes, SHA256
`eb39249bddc2cb7cc7e5d3d83615f8eb38f22f7ae5e1f1c3a183017e84889776`.
 Preserve strict ASCII/C#5, complete-frame locking, exclusive ownership,
PinGate(3), exact master/brightness curve, selected Balance/Steady/dither,
independent zones, bindings and owner-confirmed M4. No vendor/startup change,
forced toggle, undocumented selector or settings reset is part of this feature.

Verified implementation `16d64d2e450bc18daf482cbd5bacbfe953223dc5` is selected by the
separate release marker. Update Prism Lighting through Project Hub with the same
active Arena branch selected. Exact-tip Windows CI/public-byte verification is
kept separate from the local results above and recorded in the release handoff.

KBL-01 remains current for the physical flicker outcome, zero/per-lamp capability,
returned LampId and page/link audit, Balance/Steady acceptance and independent
Tray rounded-master audit. No additional log request. PLAN-01 processed preview
is next after Prism (native preferred/separate acceptable); renumbering paused,
ORCA-04/05 parked, further PLAN-02 deferred. All 20 known IDs/history and prior
Save/Open/startup/UAC current-use approvals remain; missing-request reconciliation
is still open. Update delivery uses this branch's separate release-marker commit,
never a merge to main.

## Report-layout/control-routing correction - physical flicker still open

Continuing the Armoury/capability audit reproduced a report-layout defect in
released implementation `29e6b5d`. This is software evidence, not a measurement
of the owner's installed layout or proof of the physical flicker's cause.
Installed revision, live brightness and LED behavior are not newly established;
no fresh log is required, and working M4 is not reopened.

A GCC/UBSan replay of the released resolver produced these incompatible results
for an eight-slot interleaved report (count/flags at bytes 1/2):

| Transport length; ID and RGBI probe offsets | Released result |
| --- | --- |
| 51; ID 3; RGBI 19/20/21/22 | Slots 8, Interleaved=true, but planar RGBI 19/27/35/43 |
| 64; ID 3; RGBI 19/20/21/22 | Invents 10 slots from padding; negative RGBI offsets |
| 51; ID 17; RGBI 47/48/49/50 | Leaves last-instance ID 17 as the first ID offset |

The first result pairs planar offsets with a four-byte interleaved stride,
which can overlap intensity/other fields or exceed the buffer. The second
confuses the collection's maximum Feature report length with payload capacity.
The third fails to normalize repeated lamp IDs. These are independently
reproduced defects, not proof that any one occurred on the owner's keyboard.

`LampReportLayout.Resolve` now normalizes first/last ID and colour probes
independently, verifies the supported contiguous ID/RGBI geometry and bounds,
and passes one consistent set of offsets/stride to the unchanged writer.
LampCount's declared logical maximum must agree with geometry; if absent/zero,
only an unambiguous capacity is inferred. Trailing transport padding is not a
lamp. Missing, conflicting, shifted or multi-field probes and unsupported
widths reject rather than enabling the old guessed spec-layout fallback.

The actual PowerShell adapters retain field widths/logical maxima, require
8-bit count/flags/RGBI and 16-bit IDs, and select Feature reports for the
Feature-only compiled engine. An Output report with matching usages can no
longer shadow it. Device-attributes selection excludes colour-update reports,
which also contain LampCount. Usage-page filtering is retained; the separate
link-collection/capability-response audit is not claimed complete.

Verification on these product/test bytes:
- Five new report tests, all 208 Windows-app tests, the eight-target build,
  and full uncached repository checks in both dependency states pass.
- Eight output, seven cadence and four report scenarios pass GCC UBSan with
  warnings-as-errors (19 total). Portable report tests mechanically extract the
  production C# calculations, not a separately written resolver.
- All 692/692 registered mutations are detected, including 25 new report cases;
  prior 667 definitions are unchanged. Zero survivors/stale/errors/skips, clean
  351-test pre/post gates, exact restoration, one worker, no verdict/artifact
  cache; 342.983 seconds. Registry SHA256:
  `b2b62c702e3f69fc2fe72d1deecd7b40f6592392b55cecf32965c0e8a9a53dd8`;
  mutated-source fingerprint:
  `38e1476298efb07297b60f23cbb49d43b47cdab36f9274a9ca33de2efa788418`.
- Windows CI's existing stock Framework C#5/PowerShell5.1 entry additionally
  runs the actual resolver/writer over both layouts, first/last probes and
  51/64-byte reports, and AST-isolated actual PowerShell discovery/handoff
  adapters over synthetic caps/probes. Published-tip CI status is separate from
  Linux portability checks and hardware acceptance. No devices, owner files,
  UI or lighting threads are started by these new replays.

The entire compiled LampEngine/render/brightness body remains byte-identical
to `29e6b5d`; only the new resolver and discovery adapters change in Aura.
Master/curve, effects, chosen speed/dither, all Balance/Steady combinations,
M4/M5 receiver/bindings, single-engine, exclusive-lock, pacing and PinGate(3)
are preserved. No forced toggle, setting reset or vendor/startup change.
Only Aura and its exactly matched Lighting EXE differ among product deliveries;
Tray and the other seven EXEs are byte-identical. Aura SHA256:
`7ce7135762ce6752448565b9f48e9c439a118e80b5610c9d4fb13a526f9f6ccd`;
Lighting EXE 465920 bytes, SHA256:
`e62889c7707786b2490f3c29572d134a0b97cb98c97aaa3de6c89fb22a77426f`.
Verified implementation `91f30c7a5330741c6c584933fae16e8641a613e0` is
selected by a separate release-marker commit. Update Prism Lighting through
Project Hub with this same active Arena branch selected; no main merge is
needed. Hub remains 2.8.72 and plugins remain 0.0.58/0.4.13.

KBL-01 remains CURRENT for the physical outcome and remaining capability audit:
zero/per-lamp ranges, returned LampId validation and page/link routing. USB
LevelCount is an inclusive maximum (0 unsupported, 1 permits off/on), not
count-minus-one. Independent intensity may collapse into the same firmware
8-bit PWM; do not ship an unproven brightness representation change. Balance/
Steady restoration acceptance and the independent Tray rounded-master audit
remain open, not established causes. Processed preview NEXT after Prism;
renumbering PAUSED, ORCA-04/05 PARKED, further PLAN-02 DEFERRED. All 20 IDs and
prior approvals/history are retained; no repeated M4/log matrix is requested.

## Prior Armoury Crate research - physical flicker still open (2026-11-16)

At research-only checkpoint `6549f21`, the owner still reported substantial
flicker after the cadence release. That checkpoint was not a shipped correction
or hardware acceptance; installed revision and live brightness were not newly
established. No fresh log was required. Engine/EXE/settings and working M4
remained unchanged at that checkpoint; the layout correction above follows it.

- ASUS's [SDK 3.1 tips](https://www.asus.com/microsite/aurareadydevportal/tips.html)
  recommend controls around 60ms and say its own software used 64ms (15.625Hz).
  This is older SDK-era guidance, NOT a measured/current Armoury Crate rate,
  safe HID rate for this keyboard, or a reason to replace Prism's 60 FPS.
- ASUS's [Apply contract](https://www.asus.com/microsite/aurareadydevportal/interface_aura_service_lib_1_1_i_aura_sync_device.html)
  and [C# tutorial](https://www.asus.com/microsite/aurareadydevportal/tutorial_csharp.html)
  compose LED colours before applying a device. Apply always returns S_OK;
  neither this API nor a successful HID transfer proves physical smoothness.
  Public documentation does not establish current proprietary interpolation,
  PWM depth/frequency, dithering, or a notebook-specific anti-flicker algorithm.
- Firmware presets and host-streamed effects are different paths. Do not claim
  Armoury Crate always offloads: [liquidctl's pinned guide](https://github.com/liquidctl/liquidctl/blob/292dc561361cfbc0cdee155c26662131fe160989/docs/asus-aura-led-guide.md)
  documents continuous Armoury direct-mode streaming on specific motherboards,
  not this notebook. [Pinned G-Helper LampArray](https://github.com/seerge/g-helper/blob/064cd7e39ee37477fcb433c8d2d15bef081d7d5f/app/USB/AsusLampArray.cs)
  uses a vendor-channel selector plus autonomy control, RGB with full intensity,
  and COMPLETE on the last batch. These are comparison evidence, not permission
  to inject its model-specific selector into Prism or substitute a preset.
- The [LampArray standard](https://www.usb.org/sites/default/files/hutrr84_-_lighting_and_illumination_page.pdf)
  separates RGB levels, intensity gain, per-lamp attributes and minimum update
  interval; COMPLETE applies buffered batches together. Prism already batches
  this way. Microsoft documents [collection-scoped HID opens](https://learn.microsoft.com/en-us/windows-hardware/drivers/hid/opening-hid-collections):
  an exclusive handle does not exclude unrelated vendor or WMI paths. This
  scope caveat is not evidence that a competing writer is actually present.

Prism's released `SetZoneG` dims encoded RGB before quantization; report intensity
stays at `MaxI`. Discovery currently uses lamp 0's RGB/I maxima for every lamp,
although the standard permits per-lamp capabilities. These are verified code
properties, not a measurement of this keyboard's intensity/PWM implementation.

A numerical replay extracted SetZoneG/SeedLamp from released engine `29e6b5d`
and reused the committed LightingColourTests extractor for UseDither/Dither/Push.
Only C#-to-C syntax and synthetic I/O/time were substituted. GCC warnings-as-errors
and UBSan passed. With channel maxima 255, full intensity, Steady rounding and 4,097 input
samples from 0..255, the CURRENT dimming formula gives:

| Combined group brightness x master | Unrounded white target | Distinct channel codes, including off |
| --- | --- | --- |
| 100% | 255.000000 | 256 |
| 50% | 66.413943 | 67 |
| 30% | 24.881367 | 26 |
| 10% | 3.415853 | 4 |
| 4% | 1.039190 | 2 |
| 1% | 0.593032 | 2 |

This is a software precision budget, NOT measured LED output or the owner's
current settings/cause. It follows `gain = 0.0022*ramp + 0.9978*pow(br,1.95)`;
old nearby comments about linear-light dimming do not describe executable code.
In a separate synthetic eight-second/60 FPS rising fade, explicit dither still
had zero carry at 10%/4%/1% because per-frame motion stayed below 0.05. At 30% it
produced reverse one-code steps. Neither increasing FPS nor forcing dither is a
universal remedy; selected policy and the brightness curve remain unchanged.

NEXT within KBL-01: audit capability-gated brightness representation and proper
per-lamp ranges/control routing before another patch. Independent intensity is
worth evaluating only where supported; firmware may multiply back into the same
8-bit PWM, so retaining more RGB codes alone cannot prove smoother light. Do
not silently change master/curve, toggle dithering, offload a different effect,
remove pacing/PinGate(3), or alter vendor/startup settings. Balance/Steady
restoration acceptance and the independent Tray rounded-master audit stay open.

## Continuing flicker: frame transaction and cadence follow-up

The owner reports residual per-update flicker after the Steady-policy release,
especially a half-speed scrolling gradient. That is a continuing failure report,
not physical acceptance of the earlier correction. No new log is required.

Verified wiring: the native and legacy Tray launchers request `-Fps 60`
independently of animation speed. Group speed changes phase advance, not the
HID deadline. Device minimum-interval caps and qualified overload backoff still
apply. The examined G-Helper snapshot (`064cd7e`, 2026-11-16) uses firmware
commands for its legacy standard-effect route, plus Windows Dynamic Lighting on
configured models; its `ApplyGradient` is static, not Prism's streamed scrolling
gradient. This comparison does not identify the owner's firmware/build or prove
a hardware limitation. Sources: [pinned Aura](https://github.com/seerge/g-helper/blob/064cd7e39ee37477fcb433c8d2d15bef081d7d5f/app/USB/Aura.cs),
[maintainer's firmware distinction](https://github.com/seerge/g-helper/issues/3410).

The follow-up corrects independently reproduced software faults:

- The render thread and PowerShell maintenance poller shared a HID handle but
  not a transaction lock. A controlled two-thread replay placed `PinGate(3)` or
  ownership repair between a colour batch and COMPLETE; forced invalidation
  could also be overwritten by in-flight cache promotion. One monitor now covers
  the whole `Push` transaction, gate/ownership writes and open/reopen/upgrade/
  close lifetimes. The exclusive OS handle alone never serialized these two
  threads within our own process. Maintenance is retained, not disabled.
- Successful frames did not reset overload qualification. Isolated costly misses
  could accumulate to 120 and permanently reduce FPS. On-time frames and late
  frames with cheap HID now reset the run. A genuine 120-frame costly run still
  backs off; the integer rate and deadline period agree, clamp at 15 FPS, and
  never raise a lower device-reported cap.
- Unchanged frames clear `WriteUs`, rather than attributing an earlier slow
  transfer to a later frame that sent nothing.
- `Now`/preview/overlay timers receive unscaled stopwatch time. Previously the
  startup speed also scaled this clock, slowing preview publication and
  stretching overlays. This was separate from the physical HID deadline.
  Group position, chosen speeds and measured-dt decay behavior are unchanged.

Before correction, the new 17-test focused replay had nine assertion failures;
all 17 pass after it. The portable fixtures mechanically execute production
output/maintenance methods and the complete `Loop`, substituting only platform
I/O, clock/render workload and exception syntax. Concurrency and virtual timing
are not a model of the owner's EC/USB implementation. Windows CI compiles the
unmodified embedded engine with Framework `/langversion:5`, then executes the
actual C# output, transaction and full-loop replay under PowerShell 5.1 with the
same synthetic seams. Test worker threads are not a started engine or device.

All 203 Windows-app tests and full uncached repository checks pass in both
dependency states. All eight output and seven cadence scenarios also pass GCC
UBSan. All 667/667 registered mutations are detected, including 19 new cases;
the prior 648 definitions remain unchanged. Zero survivors/stale/errors/skips,
clean 346-test pre/post gates, exact restoration, one worker/no verdict or
artifact cache; 327.550 seconds. Registry SHA256:
`86af1ea0b56fdbeea3820d7bd908d105e83c6cc33b7dbcbc94bcd80df4dbadc0`;
mutated-source fingerprint:
`ff42b0cb4d1919b8d1076f7a5bb1ffc2da80b1135313eab5c172e52207d397b7`.
Reports/scratch stay outside Git. CI status is attached to the published tip;
Linux syntax trees are not stock Framework execution or hardware acceptance.

Only Aura and its exactly matched Lighting EXE change among product deliveries;
Tray and the other seven EXEs remain byte-identical. Verified implementation:
`29e6b5dfd8b1cf8b30bf765a2fa4bac0eecc906c`; a separate marker commit selects it.
Update via Project Hub on the same active Arena branch. Lighting EXE: 463360
bytes, SHA256 `1f4f9498f3406490d1aebbe03058f0e413f5ceb5ee9134c23032098c31ffb804`;
Aura SHA256 `71d4a8b7276714ffbb81744b5abf1a4bd6a597e652c891871f38f8e554123dea`.
Hub remains 2.8.72; plugins remain 0.0.58/0.4.13. No forced toggle, palette/speed
change, global dither disable, preference reset, input remap or vendor/startup
change. Preserve exact brightness/master, working M4/M5, all eight Balance/
Steady combinations, `PinGate(3)`, exclusive lock, pacing/retries and one engine.

These are verified software fixes, not proof the remaining physical flicker is
gone or that any one fault caused this owner's symptom. KBL-01 remains CURRENT
for the installed outcome, Balance/Steady restoration acceptance and independent
Tray apply/refresh/resume rounded-master audit. Logs remain optional; no repeated
M4 matrix. Processed G-code preview NEXT after Prism; renumbering PAUSED,
ORCA-04/05 PARKED, further PLAN-02 DEFERRED. All 20 IDs remain retained.

## Colour-transition software correction

`LampEngine.Push` formerly enabled temporal error feedback for a moving target
below peak14 even when `UseDither` was false. Thus saved Steady (`DitherMode=0`)
could still emit alternating/reverse adjacent codes during an increasing fade.
The smallest correction requires `UseDither` AND motion AND a non-black target
at every brightness. Dither is not globally disabled: explicit on and coarse
Auto remain available. Held/off/black targets round straight and clear carry.
Neutral device-space RGB still shares one error and code. Staged promotion only
after every report succeeds, retry/loss accounting, report flags, force/skip
behavior, interleaved/planar layout and between-batch pacing are unchanged.

The new production-method replay failed twice on the old code and passes the
correction. All 37 focused Lighting input/state/output tests and 193 Windows-app
tests pass; all eight owner-handoff tests pass. Six output scenarios exercise
rising/falling fades across the old threshold, full/coarse/mixed channel scales,
live policy changes, held/black/neutral output, partial/failed batches, forced
frames and pacing. The portable C replay mechanically adapts the actual getter,
quantizer and Push body; it is not a separate quantizer implementation. Windows
CI's existing PS5.1 entry also compiles the unmodified full embedded engine with
Framework `/langversion:5`, then executes actual C# methods with only HID/pacing
shims. Neither replay opens devices, starts engine threads or reads owner files.

All 648/648 registered mutations are detected, including 16 output regressions
and the revoked-policy regression; the prior 631 definitions are unchanged.
Zero survivors/stale/errors, 336-test clean pre/post gates, exact restoration,
one worker/no verdict or artifact cache; 240.012 seconds. Canonical registry
SHA256 `14093d93cc01646be9c763138b417597576a4160b3b8b72743646a95629c3490`;
mutated-source fingerprint
`d9a07732a21a76f9a03448a8da12db5841e81b209d8d3c4fe51dc094f6426915`.
Full reports and scratch binaries stay outside Git. All six output scenarios
also pass GCC UBSan. The eight-target cross-build and full uncached repository
checks pass in both dependency states. Only Aura and the matched Lighting EXE
change among delivered product files; Tray and the other seven EXEs are byte-
identical. The separate release marker selects verified implementation
`bd331b919768d70f651f2f1d965a6e44723ace3d` on the active Arena branch.
Update Prism Lighting through Project Hub with that same branch selected;
Hub remains 2.8.72 and plugins remain 0.0.58/0.4.13. No merge to main is needed.

Saved modes, all eight Balance/Steady combinations, exact master, distinct M4/M5
bindings/rates, exclusive lock and single-engine protections are preserved.
No forced toggle, speed tuning, preference reset or vendor/startup change.
This establishes a software policy defect and tested correction, not physical
flicker acceptance or proof of the owner's particular hardware cause.

Balance/Steady restoration acceptance and the separate Tray apply/refresh/
resume rounded-master audit remain open. Orca Save stays owner-confirmed fixed.
Processed preview follows Prism; renumbering PAUSED, ORCA-04/05 PARKED and
further PLAN-02 DEFERRED. All 20 task IDs and prior history remain retained.

## Owner-approved receiver correction release (publication checkpoint)

The owner approved publishing the verified input receiver correction first,
without remapping M4/M5, changing speeds or resetting saved choices. The source
implementation is `5e9abad05f786bbda07d8757b2921f8497493c81`; this publication
only updates release documentation and the separate `.agent/RELEASED` marker.
Product/test/registry bytes remain identical to that verified implementation.
Hub stays 2.8.72 and plugins stay 0.0.58/0.4.13. Only Lighting EXE differs from
the prior released rebuild; Aura/Tray and all other binaries are unchanged.

At publication, the focused installed check was one M4 hold then release:
initial 5% tap, fine dimming while physically held, then stop on release in the
existing sweep mode, preserving the owner's saved mode and bindings. M4
acceptance was open then; the subsequent owner confirmation above now resolves
the reported M4 issue. Balance/Steady acceptance remains separate and open.
This is not a renewed mode/log/input-status matrix or proof of a specific
installed byte identity/cause. No firmware/vendor change or glide substitute
is authorized.

The prior 631/631 mutation campaign and 17+9 synthetic UBSan scenarios below
apply to these identical product/test bytes; publication does not count them
as newly executed. Recheck build, full repository tests, registry/source
fingerprints and public marker/artifact bytes for delivery. Windows CI and
installed physical behavior remain distinct gates. The current marker names
the complete verified release commit, including these delivery notes.

## Engine-9 received - startup/status only, not key evidence

Fully scanned the owner's new `engine-9.log`: 220292 bytes, 866 UTF8-sig
lines; SHA-256
`a6636c238f43a7372df35a836b2601e94eccd4d389d50ffeb81594280965cacb`.
Its first 219809 bytes are byte-identical to engine-8; exactly 483 bytes/four
lines are appended. Those add a shared-device/vendor-process notice, an owner
watch notice, available hardware-backlight control and one device-write sample.
All 848 device samples report SHARED with zero failed writes/reopens; the file
has 854 WARN and 12 INFO lines. The last 60fps sample reports four late frames,
not a failed write. There is no key-down/up/repeat, Custom, WM_INPUT, binding,
mode, saved Equalise/Smooth or implementation-identity trace.

This confirms an appended startup/status group, not physical M4 delivery, an
owner-specific cause, absent hardware release signals, simultaneous engines or
saved-state acceptance. SHARED/GHelper and late frames do not establish a hold
cause or authorize vendor changes. The log gate remains satisfied; no further
engine log or old input-status/hold matrix is requested. At that receipt-only
checkpoint the M4 failure remained unresolved and the receiver was unreleased;
product code, preferences, bindings, rates and marker were unchanged by review.
Publication was subsequently approved as recorded above, not by the log itself.
The raw attachment remains private; only these aggregate findings are recorded.

## Prior owner result - M4 held dimming failed after the rebuild

After the earlier published rebuild, the owner reported that holding M4 did
not produce smooth dimming. The outcome was FAILED at that checkpoint; the
later owner confirmation above supersedes that M4 result after the receiver
release. Prior automated/Windows adapter passes were not hardware acceptance.
The earlier report did not identify exact installed bytes, M5/tap behavior or
Balance/Steady restoration. No equivalent log or old input-status matrix is
requested. Engine-8 met that input-scope gate. No mode/binding/vendor reset.

Read-only upstream review is pinned to G-Helper commit
`a3c3ccae51f005d92d8d4ee161e6661ab511274d`:
https://github.com/seerge/g-helper/tree/a3c3ccae51f005d92d8d4ee161e6661ab511274d/app/Input
`KeyboardListener` passes positive eight-bit 0x5A event IDs, excluding 0xEC;
`MKeyControl` can route a Strix physical M-key software action through event
181 (0xB5). That does not identify the owner's G-Helper build or emitted code.
The pre-correction released decoder turned every unlearned high-bit event
into a release and masked off bit 7; even a saved high-bit binding matches its
own invented release form. The new 0xB5 production-receiver regression went red
against that code before the correction. This establishes an unsupported parser
assumption, independent of ramp speed, not the owner's emitted code or cause.

The owner-approved receiver release corrects the following input defects:

- Preserve all eight event bits. Ignore non-0x5A, missing-device and 0xEC action
  reports. Retain an ignored-event barrier so a later zero cannot be paired
  across it. Pair real zero frames with the most recent report on that same
  raw device, never another device or a guessed press|0x80 code.
- `M4HidRelease/M5HidRelease=2` identifies an observed zero-frame format.
  Preserve old value1, but it can include guessed releases and cannot authorize
  HID hold. A keyboard up or silence timeout does not establish this format.
  No scan/HID binding or mode/preference is reset or copied across directions.
- Prefer a live keyboard source over duplicate HID reports. A remembered but
  inactive keyboard binding neither grants release capability to a HID-only
  gesture nor lets its unrelated VK cancel a verified HID hold.
- A lone press without release capability remains one 5% tap. Genuine repeat
  reports can sustain bounded fine steps; 300ms silence retires that gesture
  without claiming a physical release. A new Custom launch cannot be swallowed
  by the expired gesture, in either Custom/raw queue order. Pending learning
  must not reattach it to the consumed gesture rejected by token arbitration.
- Rates, 30ms pacing, 120ms controller freshness, 10s ceiling, exact master,
  saved state, ASCII/C#5 and exclusive/single-engine safeguards are unchanged.

Important input-contract limit: upstream `KeyboardListener` only forwards zero
release events for Ally, and `RunKeyCommand`/`CustomKey` launch a command without
a corresponding key-up callback. Upstream maintainer explanation of one-shot
software actions versus firmware-held keys:
https://github.com/seerge/g-helper/issues/3653#issuecomment-2614482854
https://github.com/seerge/g-helper/issues/3653#issuecomment-5159250410
These references do not prove that the owner's physical M4 supplies no other
input. They do prove that Custom launch alone cannot satisfy while-held/stop-
on-release behavior. Do not invent a held state, switch to latch/burst, remap
firmware/vendor settings or request another equivalent log/matrix to hide it.
Physical M4 acceptance was open at publication; the owner now confirms that
the fix is working. Do not reopen M4 or demand another input source/matrix on
that superseded failure report. A future regression would need actual input
evidence rather than speed tuning or fabricated hold. Publication and synthetic
checks alone were not proof of the owner's usable hold/release stream.

### Receiver implementation verification (synthetic input, not acceptance)

- The 0xB5 action-ID regression failed against the released decoder. Separate
  legacy-release and silent-gesture tests also failed before their repairs.
  An added Custom-before-raw case exposed pending learning reattaching a new
  command to the already-consumed old gesture; that regression now passes.
- All 30 focused input/state tests and all 186 Windows-app tests pass. All 17
  receiver plus 9 state scenarios pass UBSan with synthetic host I/O. Full
  uncached repository checks pass in both dependency states; eight-target
  Windows cross-build succeeds, with only Lighting EXE changed.
- All 631/631 deliberate breaks detected, no survivors/stale/errors, clean
  328-test pre/post suites, exact source restoration; 255.814s, one worker,
  no verdict cache. All 19 new input-contract mutations also pass their
  separate targeted run. Reports are external at `lighting-m4-physical/`.
- Receiver-release EXE: 462336 bytes, SHA-256
  `078cefd4dcd71830f6bb6d221418b72aaa76208692ffaf39f38af72debb42a74`.
  Aura/Tray remain byte-identical to the prior release; only the separate
  delivery marker advances after verification and the owner's approval.
  Windows CI is a separate adapter gate; even a pass is not owner-device input
  delivery. No owner-specific cause or successful physical hold is established.
- The separate Tray apply/refresh/resume rounded-master audit remains open;
  it is not established as M4's cause and is not changed by this input patch.

## Prior owner request - rebuild; engine-8 received

The owner reports no observable benefit from the previous brightness attempts
and requests rebuilding the brightness adjustment system from the ground up.
They also reopen saved-state restoration: Balance Colours and/or Steady Colours
turn back on after restart; which one is uncertain. Do not require them to
identify the toggle or keep the older broad preferences approval as current.
Orca Save remains resolved; app autorun/Open/UAC reports are not reopened.

The owner retained the fresh-log rule and has now supplied engine-8.log. The
edit gate is satisfied. All 862 lines/219809 bytes were scanned: 847 SHARED
status samples, zero failed writes/reopens, no per-key or saved-toggle trace.
SHA-256: b4c8f96fa8949ec1debfd80d4468850bbaf4d1f2aefd1381c8166727b295856b.
The raw private log is not in Git. Receipt does not prove key delivery or cause.
No further log, old hold/input-status matrix or toggle identification is needed.
The native rebuild/restore implementation is complete; release verification is
recorded below. Owner acceptance remains open. The prior mode guard below is
history, not an owner-accepted repair.

Replace the split brightness command/hold path coherently,
rather than equating another rate/mode patch with the requested rebuild. Keep
M4 decreasing/M5 increasing, a consistent authoritative master level, real
release handling, bounded repeats and existing mode choices unless the owner
explicitly approves a behavior change. Cover command delivery through slider/
engine readback, delayed or duplicate input, bounds and stop/restart behavior.
For persistence, exercise independent Balance/Steady on/off combinations through
change, save, close and reopen, plus external Hub/tray writes and later saves.
Preserve false values, unrelated preferences, zone separation and legacy files;
do not solve restoration by forcing both defaults off. Existing controlled
parser/stale-state findings below are leads, not the owner configuration/cause.
Retain strict ASCII/C# 5.0, pacing, exclusive lock and single-engine safeguards.

Queue: Prism brightness rebuild + preference restore CURRENT; processed preview
NEXT (native preferred/separate acceptable). Renumbering PAUSED; ORCA-04/05
PARKED; further PLAN-02 DEFERRED.

## Rebuilt native master and saved-state path

- `brightness_controller.h` owns exact 0..1000 master state: 0=M4/down,
  1=M5/up, 5% initial tap, then 1% down/1.5% up per 30ms. Real Custom
  commands are presses; raw keyboard/HID reports only confirm held/released
  state. A tap without hold evidence has no trailing glide. Keep distinct
  bindings, numeric/PID tokens, latch stop, exact 20% burst, rails, 120ms
  freshness, no catch-up bursts and the 10s ceiling. New commands after a
  consumed release cannot be swallowed just because their raw event is late.
- `brightness_master.c` publishes immediately and retries failed writes.
  Strict numeric readback is non-echoing; rounding is display-only. Registered
  hotkeys and slider use the same absolute setter. External Fn input cancels
  an old glide. Startup publishes saved master before accepting stale live.txt;
  stop/restart flushes pending state without restarting a gesture.
- Native launches pass `-NativeBrightness`, so Aura mirrors the canonical
  channel instead of consuming Custom tokens a second time. Fn/WMI and
  standalone legacy input can still publish. Theme-only edits never republish
  an old master. No vendor software, startup preference, lock or pacing reset.
- `panel_config.c` scopes direct JSON members independently of property order,
  preserves false/legacy/unknown data, and saves by patching the latest valid
  object after a baseline three-way merge. `MasterLevel` preserves half-percent
  input without breaking legacy percent writers. Invalid/unreadable settings
  are not treated as missing. Failed saves retain local changes for retry.
- Tray uses recursive three-way merging and atomic saves; external preferences
  refresh existing controls, so a second unrelated UI save cannot restore stale
  Balance/Steady/master values. Startup passes Smooth through to Aura, which
  sets SoftBlend/DitherMode before the first frame. Both zones remain separate;
  no defaults are forced off.
- The native EXE embeds its exact Aura script as RCDATA3. Start/off prefer a
  byte-identical adjacent script, otherwise atomically materialize the separate
  `%LOCALAPPDATA%\KeyboardLighting\Aura-Native-Background.ps1`. Do not overwrite
  a legacy Aura file or fetch another branch's protocol. DLL freshness uses the
  actual executing script path. Build caching depends on Aura's source bytes.
- Local diagnostics are now `tests.lighting-input.v2`, with native
  `hold_steps_down/up` instead of synthetic repeat-token writes. Aggregate-only
  privacy, bounded atomic snapshots and the existing one-minute interval remain.

## Rebuild verification and limits

Native input/state harnesses execute production functions with synthetic clock,
Win32 events and disk I/O. Initial saved-state tests went red against the old
parser/ownership path, and a Custom-before-raw regression also went red before
its repair. Coverage includes all eight Smooth x Kbd.Equalise x Bar.Equalise
combinations, scoped/legacy/BOM files, unknown fields/custom slot positions,
Hub/Tray changes followed by later saves, exact master/slider/registered-hotkey
adapters, stale restart input, failed saves/publications, first-token learning,
delayed/duplicate commands, physical release, modes and bounds.

`tests/lighting_engine_state.ps1` AST-imports actual Aura/Tray functions without
starting devices, UI or an engine thread. It exercises startup/live flags, exact
master readback, relative Fn actions, legacy saves, external merges and actual
control adapters for all eight combinations. Stock PowerShell 5.1 execution is
wired into Windows CI; it is not executed by the Linux C harness/source checks.
The matching embedded resource has a byte-for-byte regression. Runtime Windows
resource materialization, WMI, true concurrent processes, installed reopen and
physical M4/M5 are not established by these local tests. No owner-specific
hardware cause or acceptance is inferred. Do not ask for another equivalent log
or the old input-status matrix.

Local verification of this rebuild:

- Eight Windows targets cross-build successfully; only Lighting EXE changes.
  Lighting is 462336 bytes, SHA-256
  `77fa549a2f0f73c472c6935a73e3c6cfaac418ea74e6af9e23f4f11a4f30b5bc`.
  Bundled/adjacent Aura is 222681 bytes, SHA-256
  `1730bd61c386a11ac0cd24d4d0d4e12334b2f172b4b0a2c07795c5986eca6be6`.
- All 26 focused input/state tests and all 182 Windows-app module tests pass.
  All 13 input + 9 state harness scenarios also pass with UBSan; this is still
  synthetic host I/O, not native key or device execution.
- Full repository `check_all.py` passes in both dependency states, including the
  synchronized CI copy, ASCII, code-map, context and protected behavior checks.
- Full mutation campaign: 612/612 detected, zero survivors/stale/mutation or
  gate errors, 324-test clean pre/post suites, restored source bytes, one
  worker, no verdict cache; 259.950 seconds. Report is in the external host
  cache at `lighting-rebuild/mutations-framework-final.json`, not committed owner evidence.
- The first actual Windows adapter execution (run 45665741010) exposed an
  atomic-write compatibility bug: Framework received an empty backup filename
  from plain PowerShell `$null`. Both panel and live replacements now use
  explicit `System.Management.Automation.Language.NullString.Value`. The
  existing runtime test overwrites files through these actual functions; two
  extra deliberate breaks prevent reintroducing this source defect. This is
  the cause of that CI failure, not proof of the owner's original cause.
- Stock PowerShell 5.1 execution is a separate Windows CI gate. Local Linux
  verification does not establish it; CI and installed/physical acceptance
  must be reported separately. Use the active branch's `.agent/RELEASED`
  implementation SHA for the actual delivered build. Hub stays 2.8.72.

## Prior owner status - M4/M5 reopened

The owner says the earlier items are verified and now prioritizes M4/M5:
mirror working M5 brightness-up behavior for M4 brightness-down. Treat earlier
Save/startup preferences as owner-reported verified, not a new code repair,
installed-build identity or independently executed matrix. Processed preview
follows M4/M5; renumbering remains paused and parked/deferred scope is unchanged.

Read-only source review finds a shared native receiver (`PressSignal`,
`ReleaseSignal`, `HoldPump`) and shared engine `Step-BrightRamp` for both
keys. M4/down is direction index 0 and M5/up is index 1, with distinct learned
scan/HID bindings and token files. The engine applies 1% down versus 1.5% up
per 30 ms, both after the same immediate 5% tap. Mirroring speed alone would
not repair missing press/repeat/release input. Do not copy M5's physical key
binding to M4, infer a hardware cause, reset bindings/mode/preferences, or
remove release, pacing and ten-second safety guards to fake a working hold.
Earlier, all eight production-receiver regression tests passed with synthetic
Win32 I/O without exercising native repeats against latch/burst consumption.
Passing those tests did not establish the owner's M4 signal or physical hold.

## Prior mode-conflict correction - reproduced, not hardware-certified

Fresh owner `engine-7.log` satisfied the prior receiver-mode edit gate.
Its complete 828-line, 211614-byte content was scanned: the 816 device-write
status samples report shared ownership with zero failed writes/reopens.
There is no individual M4/M5 press/repeat/release trace. These engine records
cannot establish a per-key hold cause. Do not request another equivalent
engine log, `engine-6.log`, `input-status.txt` or the old hold/input matrix.
Keep private logs and their raw contents out of Git/Drive.

A new production-receiver test reproduced a real mode interaction: `HoldPump`
previously wrote 30 ms repeat tokens regardless of the saved mode. The engine
interprets each token as a toggle in `latch` (press-to-glide) mode and as a fresh
5% tap/restarted 20% movement in `burst` mode. Consequently a learned physical
key can repeatedly cancel/restart its glide while an unlearned key delivering
only its Custom action appears to work. This is a supported theory for the
asymmetry, not proof of the owner's selected mode, current bindings or cause.

`HoldPump` now reads the existing saved mode when a stream is active and clears
both native repeat streams outside `tap`. It does not consume or rewrite the
real Custom tokens, reset bindings, save a preference or force another mode.
HID-down state remains intact so real releases are still observed and learned.
`tap` keeps first-token learning, physical release, 30 ms repeats and the 10 s
ceiling. The direction/rate constants and the PowerShell/C# engine are unchanged.

The added regression failed against the prior production receiver at the
unexpected repeat-token assertion, then passed with the guard. It covers
both keys, raw-keyboard and HID repeats, latch/burst, no mode/profile/token
rewrites, release learning, simultaneous streams and switching from an active
tap hold to latch and back for a fresh hold. Nine `LightingInputTests` now pass.
Six new mode-guard mutations cover disabled/partial/wrong guards, the M5 stream
and accidental HID release-state loss. A first full campaign exposed a gap in
release-state coverage; the test now asserts live HID-down state on every tick
and exercises both high-bit and zero release reports.

### Prior correction verification

- Eight-target Windows cross-build passes with Zig 0.17.1. Only
  `KeyboardLighting.exe` changes: 233984 bytes, SHA-256
  `a12bf2ce378089f349ded4e74c43b148a7637ca9b4f0281e322eb90852c75bb9`.
  Other seven EXEs, engine, tray, CLI, manifests and workflows are unchanged.
- Nine `LightingInputTests` pass; all eight native receiver scenarios also pass
  with undefined-behavior sanitization. The exact prior HEAD receiver fails
  the new unexpected-repeat assertion, rather than a compile/setup error.
- Full uncached repository checks pass with and without optional geometry
  dependencies; the uncached geometry suite takes 45.468 s on this host.
  CODEMAP, ASCII, whitespace and the 14963-character default context pass.
- Final full mutation campaign: 572/572 detected; zero survivors/stale/mutation
  or gate errors, 307-test clean pre/post gates, exact source restoration,
  one worker, no verdict cache, 273.544 s. Reports/scratch binaries stay outside
  Git under the agent cache; no owner evidence is published.
- Delivery uses the active branch's separate `.agent/RELEASED` marker commit;
  Hub remains 2.8.72 and plugins remain 0.0.58/0.4.13. Synthetic I/O and
  cross-builds are not Windows delivery, physical hold or owner-cause proof.

## Prior startup-preference investigation - subsequently reopened

The owner had reported **Balance Colours / Steady Colours start enabled despite
saved off choices**. Broad verification temporarily superseded that unresolved
status, without establishing a cause. The latest request above REOPENS restore.
No Lighting product edits or resets were made in that earlier investigation.
At that earlier rebuild checkpoint the owner retained a fresh-log prerequisite;
it was not a request to repeat the old startup/config collection matrix.
That prerequisite has since been removed, as recorded in the current section.

Read-only replay of the production C parser/default/load/save functions under
GCC ASan/UBSan confirms order-sensitive `Smooth` parsing, nested `Equalise`
shadowing and ignored legacy flat `Equalise`. Native-order direct false values
load correctly. A controlled external panel-file edit followed by a native
save without reloading overwrites the edit with stale in-memory values. These
are synthetic parser/state cases, **not the owner's configuration or established
installed cause**. Preserve saved choices, unrelated preferences, ASCII/C# 5.0,
exclusive-lock, pacing and single-engine safeguards; do not force defaults off.

The previous generally-good/M4/M5 status below is historical. No separate
physical-hold test, installed-build identity or hardware cause is claimed.

## Evidence received; actual hardware cause still open

The owner supplied a fresh `engine-6.log`; do not ask for the same prerequisite
again. The complete 839-line, 213998-byte file was scanned. Its own wall clocks
span 2026-11-22 11:32:44 through 2026-11-23 01:15:46; this is log metadata, not
an established build identity or a claim about the investigation date.

- All 824 device-write status warnings report **SHARED** ownership. Every sample
  reports zero failed writes and zero reopens; that does not prove smooth or
  correct lighting. The worst reported write is 814675 us against a 16667 us
  budget at 60 fps. Late-frame values are interval counters, not additive totals.
- Shared ownership, GHelper's presence in several warnings and write latency are
  leads, not proof that it holds the lighting interface or caused the key issue.
  The log does not establish why exclusive opens failed or which process owns
  the endpoint. No other software was stopped, restarted or reconfigured for
  this investigation. Existing engine/vendor behavior is unchanged by this fix.
- The engine log contains no raw-input registration, binding or hold-state
  diagnostics. That absence does not prove no physical M4/M5 events occurred.
  No owner-hardware reproduction or successful hold is claimed.

Private logs, raw input, user/device paths and settings stay out of public
Git/Drive. The owner's shorthand `2/3. kindarandom/ all` is retained without
assigning it to a specific UAC executable or assuming Hub was running during
APP-05's multi-icon condition.

## Small receiver change, not an engine-timing or vendor repair

`m4_m5_hold.c` previously assigned a second `GetRawInputDeviceList` result to an
unsigned count and iterated it. If devices change between sizing and filling,
Windows can return UINT_MAX for failure; this is not a device count and could
walk beyond the 64-entry stack array. The receiver now checks both API returns,
uses the full bounded fill capacity, rejects oversized counts and keeps the
existing generic-keyboard fallback. Exactly 64 devices is supported. An invalid
window is rejected rather than registering a sink against NULL.

The receiver also writes one local `input-status.txt` after registration and
at most once per minute from the existing housekeeping timer. It atomically
replaces this one small file in `%LOCALAPPDATA%\KeyboardLighting`; it does not
append a history or upload anything. Path/format overflow skips the write. An
unwritable directory does not stop input or create a retry loop.

The status contains a schema, panel PID/sample uptime, receiver registration
success/errors, requested/registered usage counts, aggregate keyboard/ASUS
report counts, observed brightness-token/successful repeat-write counts, and
bound/release-source/active booleans for each direction. Token observations can
include repeats written by the panel itself; they are not a count of physical
presses. Counters start again with each panel process. The snapshot does not
contain typed characters, scan/virtual-key values, HID report payloads, device
identities, user paths or configuration contents. Do not infer release behavior
from a zero counter in one snapshot alone.

No low-level hook, synthetic input, extra timer/engine, startup registration,
manifest/elevation change, hold-mode/profile reset, lighting rebranding or
PowerShell/C# engine change is included. Existing 15 ms input timer, 30 ms repeat
pacing, physical-release polling and 10 s ceiling remain intact, as do engine
exclusive-lock, pacing, single-engine and strict ASCII/C# 5.0 contracts.

## Earlier M4/M5 evidence boundary - no repeated collection request

The owner does not want another log/reproduction loop. The former focused
`input-status.txt` observation request is superseded, not silently left pending.
Lighting Open and general Lighting use are now owner-reported good. The prior
silent failure and 2.8.72 offscreen source regression remain history, not proof
of an established owner cause. No separate physical-hold test or engine repair
is inferred. This is not a request for another engine log or the old full
matrix. Do not ask again for
`input-status.txt` as the next step, or change GHelper/security/mode/startup to
force evidence. Existing diagnostics remain local and optional to inspect.

## Automated verification boundary

`tests/native/lighting_input_harness.c` executes the production receiver with
synthetic Win32 I/O only. `LightingInputTests` covers:

- stable/deduplicated usage registration, the 64-device boundary, failed initial
  enumeration, failed/growing fills and invalid/oversized returns;
- keyboard fallback success/failure, real reported errors and invalid windows;
- first-token learning, both directions, paced repeats, release and HID batches;
- physical polling, the safety ceiling, modes and failed repeat writes;
- snapshot size/path/scalar allowlist, no preferences/input writes, refresh
  limit, unwritable output and long-path refusal;
- initial setup and housekeeping wiring, keeping disk snapshots off the fine
  input timer.

An isolated red-baseline probe using the exact prior `InitRawInput` enters the
invalid-list path when a fill reports a list-growth error. The corrected
receiver passes the focused tests. This establishes a source regression, not
what the owner's keyboard emitted. Run full build/check/mutations and regenerate
CODEMAP before committing; cross-build/mock results do not prove Windows raw
input delivery, physical M4/M5 hold, brightness smoothness or startup behavior.


## Prior receiver-only release verification record

- Eight-target Windows cross-build passes with Zig 0.17.1. Only
  `KeyboardLighting.exe` changes: 232960 bytes, SHA-256
  `07d50e455a3b31f4a6403db328bb9dcab79b4e8e47cdeaff0455f9b0e8248d8b`.
  The other seven shipped EXEs, engine, manifests and workflows are unchanged.
- Twelve focused lighting tests pass (eight new receiver tests plus the four
  existing input/hold contracts); all seven native receiver scenarios also pass
  with undefined-behavior sanitization. These execute synthetic host-C mocks,
  not Windows raw input or owner hardware.
- Full uncached repository checks pass with and without optional geometry
  dependencies. The handoff contract now retains all 20 IDs, actual broad
  owner approval and fresh-log receipt instead of obsolete blanket-pending
  wording. CODEMAP and the 14983-character default context check pass.
- Full mutation campaign: 423/423 detected, zero survivors/stale/mutation or
  gate errors; 247-test clean pre/post gates, exact source-byte restoration,
  one worker, no verdict cache, 202.743 seconds on this host.
- Use the active branch's `.agent/RELEASED` implementation SHA for delivery.
  That receiver-only release kept Hub at 2.8.70; the later 2.8.71 Open follow-up
  is documented separately in `test-hub-open-to-front.md`. Build/check gates
  must precede implementation and the
  separate marker commit. Native Windows delivery and physical M4/M5 hold,
  smoothness, Open, startup-tray and UAC results are not certified here.
