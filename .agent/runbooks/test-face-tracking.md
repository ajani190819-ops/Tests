# Standalone Face Tracking and Notes recovery

## Product / safety contract

- `facetrack` is appended at effect index23; Alive remains22 and keeps its
  shared-creature precedence. A non-Alive peer remains independent. Saved
  effects, palettes, speeds, phases and geometry are not rewritten.
- The separate `faceFollow` uses only the existing fixed120Hz damped steering
  (P4/D4/I0, bounded acceleration), not policy `Advance`, sleep, Energy/Interest,
  CPU, movement-region, hearing or autonomous palette travel. Frame edges reach
  the full tracking endpoints; CameraMirror applies once; Bar follows its
  configured front half. The Bar picture remains X-mirrored only.
- A detected position needs existing explicit Camera + HeadTracking consent,
  a lit selected output and an allowed session. Loss holds still, with velocity
  cleared; opt-out, pause, unused/unlit selection or Alive precedence resets
  the transient standalone pose. Source ownership/cancellation/Stopping and
  no-overlap rules remain. No identity, gaze, recording, upload or face history.
- Each output retains its own palette, fades, white balance, brightness and
  Off. The separate room-brightness switch remains separately controlled.
  The face-only shared card has both Current/blue and Destination/gold-ring
  lanes and Following/Holding/Waiting, not Alive gauges.
- The existing A4 record remains136words/553bytes. Optional F1 is five numeric
  words/29bytes, separately checksummed and bounded, after A4. Inconsistent,
  stale, corrupt, unready, consent/owner/settings-mismatched data cannot claim
  current position. No invented live lamp/face animation when data is missing.

## Verified software boundaries (synthetic, not hardware)

- Eight Windows cross-build targets pass. Lighting is 651776 bytes,
  SHA-256 `2ac10c536496ad0e6bfd30129349098e2155232d294d12ec74eeed72e4070e34`. Its RCDATA3 is the exact
  360532-byte Aura script,
  SHA-256 `c65df76179db1835098d8ddcf56257ead9f153926dd4ce412c6ccfc8a30ff0ae`. The other seven EXEs, Hub2.8.75,
  frozen policy/trainer, shared emblem/icons and protected review patches stay
  unchanged from `8f89d91054bc775eb8c7cb659f5f5eba6c053bf7`.
- Full repository checks pass with and without optional geometry dependencies;
  382 Windows-app methods. Supplemental UBSan:214 lighting-related methods,
  14 native compilations, no failures/errors/skips. Actual C#5 production
  (237265 characters/165 references) compiles unmodified;
  all seven supplemental CoreCLR replays pass. This is not stock Windows
  Framework/PowerShell or physical acceptance; the stock CI route remains
  `tests/lighting_engine_state.ps1` / `lighting_colour_state.ps1` /
  `lighting_alive_state.ps1` and the same embedded replay fixtures.
- Real controller/Frame/view/shader/encoder and native parser/preview/drawing
  exercise5/60/144/240Hz, both owners and both selectors, independent palettes/
  gains/maps/fades, full edges/CameraMirror/front projection, held loss versus
  revocation, all output zeros, no unrelated reactions and Alive precedence.
  F1 covers checksum/ranges/truncation/trailing bytes/atomic rejection, A4
  configuration/owner matching, capture age plus async-file latency, no fake
  fallback and both lanes at96-192DPI/644-1144 widths. Windows source-lifecycle
  replays additionally demand camera/head only, never Alive sound merely from
  selecting Face Tracking, and reject an unlit face selector via a lit peer.

## Full mutation / restoration record

All previous1518 IDs, labels, order and test routes are retained. Five equivalent
source-needle ports: `kbl-alive-43`, `kbl-trace-36`, `kbl-head-34`, `kbl-head-84`,
`kbl-linked-61`.67 new `kbl-face-only-00` through `kbl-face-only-66` cases cover
independent pose, revocation/demand, output-owned views, shader, telemetry and
native currentness. Existing Alive needles still target Alive, not an earlier
lookalike line introduced for Face Tracking.

- Full1585/1585 detected;0 survivors/stale/mutation or gate errors, no skips or
  infrastructure verdicts. Clean525-test pre/post gates pass.
- 433-file independent byte audit and
  98-registered-source restoration pass. Protected
  patches remain unchanged. One worker, no verdict cache; report
  1646.565s / wall 1646.756s. No source/test/repository-
  document edits occurred during the sweep.
- Raw registry SHA-256: `44fbdfedcee2c5474539fa8e9cd74a0208c619b0a1fb908f3578a6378c8e1efa`.
- Canonical registry SHA-256: `70c0c86cfa44b920f29e17cf1cb2d88d14f1a8bb5690fdd2af49a32b4e9125e8`.
- Mutated-source fingerprint: `aee291f40d21ffc8abc9b618580372f9bd9728e6e42267e09e18c0d937783c7d`.

Repeat required gates before a commit:

```sh
python3 tools/build_windows.py && python3 tools/check_all.py
python3 tools/mutate.py
```

The full mutation run needs the normal development dependencies (including
NumPy for the frozen-policy validation), not a cached detection verdict.

## Stock Windows fixture follow-up

The first published-tip CI run (`47485299505`) compiled the C# and parsed the
PowerShell, then found retained synthetic camera retry bookkeeping between the
preceding Alive fixture and the new face-only fixture. Resetting that fixture's
wanted/deadline state after its explicit full stop makes it an independent
engine fixture, not a simulated live effect switch. All positive camera/head
start and negative sound/consent/unlit-peer assertions are retained. Production
engine/binary bytes and the full mutation proof above are unchanged; use the
subsequent exact-tip CI result for stock Windows acceptance of the adapters.

## Notes and directional audio

The absent receiver/stale sandbox discovery were identified separately from
Face Tracking. The API-only receiver is reused on0.0.0.0:8765, discovery follows
the current sandbox/active branch, and a synthetic Saved -> actual inbox
checkpoint -> Read round trip passed. That is not public/native-device delivery
proof. [Drive fallback](../../agent-notes/README.md#live-session-recovery-and-drive-fallback)
is owner-authorized: append[NEW]...[END], explicit Read only after actual reading.
Saved is not Read; no instant blocking-tool interruption or idle-session polling
promise. Native outbox/receipt/wait/startup/opt-in sound behavior is unchanged.

ASUS specifies a built-in microphone array for the G615JPR family. Exact count,
independent raw capture/geometry and usable installed-driver direction remain
unverified. [Sound-direction feasibility](../../keyboard-lighting/SOUND-DIRECTION.md)
is conditional; no RMS/loudness/duplicated-mono radar is exposed. No owner logs
or diagnosis are required for this release.

Real Windows appearance/camera availability/accuracy/feel/sharing, physical
colour/white/brightness/front/order/flicker and microphone direction remain
open. Keep the retained queue: physical/capability/mapping -> Balance/Steady ->
independent Tray audits -> processed preview. Icons/renumbering PAUSED, Orca
research PARKED, optimization DEFERRED; Save/M4/Open/startup/UAC approvals and
missing-request reconciliation are unchanged.
