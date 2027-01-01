# Hub v3 controls: verification and acceptance boundary

Scope: [control/process inventory](../../docs/HUB-CONSOLIDATION-PLAN.md) and
[implemented controls/protocol](../../docs/HUB-CONTROLS.md). Source selects Hub
3.0.0; app delivery is identified only by `.agent/RELEASED`. Public checkpoints
are inert. Preserve all20 parent IDs/history and reconciliation OPEN.

## Repeatable local gates

```
python tools/build_windows.py
python -m unittest -q tests.test_hub_controls
python tools/test_hub_controls_windows.py --compile-only --output <new-external-directory>
python tools/agent_map.py
python tools/check_all.py --no-cache
python tools/mutate.py --check
python tools/mutate.py --report <external-report.json>
```

`tests.test_hub_controls` is included in normal checks and clean pre/post full
mutation suites. Portable C fixtures execute production model, server/client
state machines, Hub command composition and app adapters. Their OS/controller
I/O substitutions are **not** real named-pipe authentication, COM/HID/provider,
Windows threading or installed acceptance. Source assertions check integration
and security wiring, not a certified trust boundary.

Coverage includes exact sizes/UTF-8/row uniqueness, per-op and privilege policy,
expiry, duplicate sequence after40 later commands/lost reply, retained replies,
malformed/partial messages, canceled/late I/O and owned buffers. Hub cases cover
explicit numeric helper arguments, UAC cancel/reentrant page change, exact
673 master, strict edit/overflow parsing, stale process identity and unknown
acknowledgment. Owner fixtures cover linked/scoped Lighting, native-only input
setups, pending saves, same-name/PID recycled Audio sessions, exact identity
boundary, remembered-level failure/partial role switch and missing point odds
versus secondary regional percent. They perform no external app/device change.

New deliberate faults are `hub-v3-01`..`hub-v3-68`. All2578 prior IDs/order remain;
`pilot-open-17` retains its shutdown-admission objective with the new pipe-close
hooks. The new suite is not excluded from full clean gates or fallback runs.

## Actual Windows fixture

```
python tools/test_hub_controls_windows.py --output <new-external-directory>
```

Linux permits **compile-only** and records native=false/scenarios=0. Only native
Windows, exit0, the exact20-scenario sentinel and empty stderr count as native
execution. Runner tests mock successes/failures and must not be reported as real
Windows results. Both identical CI workflow copies invoke without compile-only
and retain JSON plus compile/fixture/error logs.

The isolated fixture uses the actual Windows local pipe, process/token/image
checks, elevated-non-DNS refusal, malformed/stalled clients, retained reply,
duplicate command, wrong image/creation identity and a differently named child.
Its only mutating controller writes fixture memory. UI checks exercise F7 entry,
repeat-open identity, nine pages, native controls/paint, exact-number refusal, selection generation, private/
security/host limits, 980x740 and800x620 layouts, smaller scroll/focus recovery,
and pending OVERLAPPED cancellation during teardown. It does not launch installed
apps, request elevation, change DNS/registry/devices, use providers or edit owner
configuration. Native test success is not installed visual/accessibility/UAC,
network, HID or owner acceptance.

## Current verification record

- All eight Windows target outcomes pass. Five EXEs change: Hub, DNS, Lighting,
  Audio and Weather. Guard, Notes and App Review are unchanged.
- Uncached `check_all.py --no-cache` passes every repository suite and consistency
  gate in both optional-dependency states. The controls suite has 30 methods;
  the 20-scenario Windows fixture cross-compiles locally, native=false/zero
  executed scenarios. Mocked runner sentinels are not native execution.
- All **40 gated production-C ASan/UBSan/leak processes** pass: model, owned I/O,
  workspace requests/number parsing/reply age and four owner adapters. They use
  fake OS/controller I/O, not real COM/HID/provider or Windows threading.
- Full registry campaign: **2646/2646 detected**, zero survivors, stale entries,
  mutation errors or gate/configuration errors; **2627.285 seconds**, restored=true.
  Clean **879-test preflight and postflight** both pass. An independent manifest
  confirms all **562 frozen files** unchanged before these final evidence/inert
  metadata edits. No mutation verdict or compiled-harness cache is used.
- All 2578 earlier IDs/order remain. Only prior `pilot-open-17` is adapted for
  the existing shutdown-admission objective. All **69 new/adapted faults** (68
  `hub-v3-*` plus that prior fault) are targeted assertion detections, without
  setup/test errors or full-suite fallback. The retained legacy registry has
  **60 unittest-error detections**; they are not represented as new assertions.
- Initial scoped 67 campaign had 66 detections and one survivor: **not a pass**.
  Its restarted-process negative fixture was still marked unavailable. The
  fixture now separately checks changed creation identity and PID. One other
  fault first caused a compiler/setup failure; its substitution was made
  compile-safe. The repaired **67/67 replay passes in 194.443 seconds**, with
  clean 879-test pre/post and 562 independently unchanged files. Snapshot-age
  and F7 coverage were added afterward and both are detected by the full run.
  An earlier all-registry run was intentionally interrupted for the F7 entry
  correction, cleanly restored and not counted as completed; no verdicts reused.
- Final release-source reproduction: a separate 562-file snapshot, fresh target
  and compiler caches and forced compilation of every target reproduce all
  **eight canonical EXEs byte-for-byte**, without changing the canonical tree.
  Hub RCDATA91 contains the exact **19261-byte verification/85 feed** and
  RCDATA90 the exact rebuilt DNS payload. Uncached checks pass again afterward.
- Guide and Master release sections are synchronized from verified Git: eight
  localized replacements each, fresh revision guards and successful readbacks.
  Completed design, all20 stable IDs, approvals/history and pending/parked work
  are preserved. Missing-request reconciliation remains OPEN. Cross-compilation
  alone never establishes native execution or installed acceptance.

## Public release and native verification

- Verified implementation: `c3785ad0be3cb76f41fa8283fbd157eb3214a0bb`.
  Separate marker: `6fa10f2fe8e3b436360734e364b46fed8d038ffd`, hub=3.0.0.
  Both were pushed together to `arena/5a040876-tests`, without a main merge,
  force-push, new PR or settings/startup/security/input migration.
- Anonymous immutable archives match all562 Git blobs/eight EXEs:66917081
  implementation payload bytes and66917080 marker payload bytes. The later
  fixture-only tip22dc3e3 also matches all562 blobs/eight unchanged EXEs.
- The full2646 campaign preceded native-fixture-only corrections. App sources,
  all eight EXEs, protocol, versions and RELEASED are unchanged by those fixes.
  They correct fixture assumptions, not production policies: pump and rearm
  the real nonblocking listener between clients (ERROR_PIPE_BUSY was not an
  identity verdict), check no selection plus hidden controls rather than a
  hidden control's unrelated enabled bit, and explicitly create a small test
  viewport instead of having Windows clamp it to the large runner monitor.
  Failure text now reaches the existing CI annotation filter. No assertion of
  peer identity, stale-generation refusal or scroll/focus behavior is removed.
- Final post-correction replay: **69/69 detected in189.186 seconds**, all targeted
  assertions, zero survivors/stale/errors/fallbacks, restored=true; clean879-test
  pre/post and562 independently unchanged files. Uncached checks pass again.
- Exact-head [CI53047771328](https://github.com/ajani190819-ops/Tests/actions/runs/53047771328)
  at `22dc3e399a5809ba5209fe23ca3d2792fe94178f` passes both jobs/all22 steps.
  The Windows native group invokes the strict20-scenario controls fixture
  without compile-only and fails on nonzero exit, wrong sentinel or stderr.
  This is the same app source/eight EXEs as the released implementation;
  subsequent changes are fixture assertions/setup and generated navigation only.
  Earlier failed fixture runs are not counted as passes.
- One unrelated unchanged Lighting synthetic face-ABI probe failed before native
  controls; its bounded rerun reached the controls fixture without changing or
  skipping that old gate. No owner camera, app, network, physical capture or
  security change is involved. Hosted log/artifact downloads are unavailable
  from this environment; annotations, exact-head job/step status and committed
  strict runners are the available CI evidence, not independently inspected
  artifact payloads. None closes installed or physical acceptance.
- The shipped fallback remains the exact verification/85 snapshot. Final online
  completion uses only the approved inert JSON/TSV publication path, without
  rebuilding an app, moving RELEASED or creating another application update.

## Installed acceptance remains open; no new log request

Do not relaunch security-blocked Guard, alter security/UAC/startup/input consent,
install protected workers or retry the blocked hosted Notes service for evidence.
Pilot UAC and Lighting Open/use/Save/M4 approvals stand. No additional log request.

When normally using the released build, the relevant acceptance remains:

- Existing single-instance/reveal/modal/tray behavior and native fallback;
  update Hub plus the four companions normally, preserving stop-before-replace.
- App controls resize/DPI/keyboard/screen reader and unavailable/old build states;
  app close/restart, page changes during reads/UAC, stale controls, UAC cancel and
  canceled/lost acknowledgment without silent retry.
- DNS accepted versus completed operation and existing pause/failure safeguards;
  actual network outcome is not established by controller-admission fixtures.
- Lighting exact manual master/linked outputs/save pending and single engine;
  sensor-enabled or input-reactive setups stay native-only. No physical LED
  measurement or mic bearing is claimed.
- Real Audio hotplug/session lifetime/default-role/remembered-level behavior and
  Weather provider/cache/place/radar behavior through their existing owners.

APP-05 unified-tray acceptance is separate from independent Lighting Tray.
Workers/capture and LEDs/Bar/face remain owner-handled/nonblocking; Balance/Steady/
backups and independent Tray deferred. Automatic processed-current-slice preview
is blocked on supported Orca handoff; genuine mic direction needs capability
plus separate consent; neural work is unstarted. Icons/renumbering PAUSED,
ORCA-04/05 PARKED and further optimization DEFERRED. Nothing here closes them.
