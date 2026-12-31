# Hub project visibility: verification and acceptance

Applies to Hub 2.8.84; prior-release evidence is retained below. Published app
release authority remains `.agent/RELEASED`; public metadata is inert and has no
install, permission, task-completion approval or remote prompt-start authority.
[Design, privacy and publication contract](../../docs/HUB-PROJECT-VISIBILITY.md).

## Local software gates

- `python3 -m unittest -q tests.test_hub_project`: production C parser,
  acceptance, search/category/state/order and local-draft serialization through
  ctypes; reviewed publisher/CLI; extracted real transport and worker functions
  through deterministic OS adapters; native-runner and UI integration contracts.
- Reorder replay executes the actual UI neighbor/candidate/save/drag/subclass
  functions through fake Win32 boundaries in29 scenarios: native-click fallthrough,
  threshold/no-op, cross-category/filtered insertion, pins, Escape/capture/focus/
  destruction, stale branch/revision/source/read-only state, checked-save failure,
  timer/capture failure, edge scroll, outside release, DPI and insertion drawing.
  It is not real mouse input, Windows paint, screen-reader or OS-capture proof.
- Transport replay has 21 scenarios: complete/split/exact-cap bodies, partial
  error/oversize/empty, HTTP/refusal/header failures, stop/deadline/redirect policy,
  session/connect/request/send/receive/timeout failures, rejected branch paths
  and handle cleanup. These are mocked WinHTTP calls, not network access.
- Worker replay has 16 scenarios: embedded/cache/network promotion, refusal
  retaining last good state, deterministic branch-switch interleavings, late
  generation/closing refusal, invalid-selection clearing, start failures and
  stop/join timeout/WAIT_FAILED ownership. It executes production functions but
  uses fake OS boundaries, no real threads. Not a concurrency/WinHTTP proof.
- `tests/native/hub_project_model.c` with `HP_MODEL_MAIN` runs every truncation,
  12,000 deterministic byte mutations and local-state roundtrips against the
  production model, plus maximum120-live-item and invalid-reorder replay. Replay
  it and the HTTP/worker/reorder executables with ASan/UBSan
  and leak detection; keep compiled binaries and reports outside Git.
- Run the normal eight-app build, uncached `tools/check_all.py`, registry drift
  check and full `tools/mutate.py` campaign. A registry check is not a mutation
  execution. Preserve all earlier mutation IDs and report any boundary migration,
  survivor or setup-error attempt honestly; verify restored source bytes.

## Isolated Windows fixture

```
python tools/test_hub_project_windows.py --output <new-external-output-directory>
```

Requires native Windows. On Linux only `--compile-only` is allowed: a successful
cross-build reports native=false and zero scenarios, never execution. A native
pass requires exit 0 plus the exact completion sentinel. The retained JSON names
source hashes, scenario count and explicit false installed-visual acceptance;
compile/fixture/error logs are retained by both identical CI workflow copies.

The 40 isolated scenarios use real controls, DIB paint and temporary local files:
single owned window/reopen; three views at 820x560, 980x720 and 1280x900 logical
outer sizes; search/filter reset; native detail End/Home/arrow ownership; selected
list/button paint; Unicode local-file roundtrip; invalid-file refusal and
edit-disable on reopen; excessive-path refusal; disk-failure preservation; and
branch-mismatch snapshot/edit rejection. The20 added checks cover cross-category
arrows/section-edge eligibility, both drag directions, pin boundaries/inside-pin
moves, threshold/Escape/capture/focus/cancel/filter/revision/branch/read-only
handling, edge auto-scroll, outside release, failed/successful disk persistence,
filtered hidden-row insertion and local-draft ordering/removal. Geometry checks
include More and disjoint toolbar/footer controls at all three sizes.
No installed app enumeration/start,
clipboard, network, device, task, registry, Notes receiver or settings operation.
These are isolated hidden-control checks, not a screenshot/desktop acceptance.

## Safe installed acceptance (still open)

No additional owner log collection is required. Do not run a security-blocked
Guard or change security, UAC, startup, input consent or suite preferences.

- Update Hub normally on the selected branch, preserving close/prove-stopped
  replacement and single-instance/tray/reveal behavior. Only Hub needs an update
  for this feature; Pilot and the other companion payloads are unchanged.
- Visually check the fixed rounded strip above General apps and unchanged top
  controls/Tri-Spoke. Scroll cards without moving the strip. F6/click opens the
  current request, with last/next actions only in the details view.
- Open Updates/Ctrl+U and Project plan/Ctrl+P, including the utility menu. Check
  resize, DPI/monitor changes, Tab/arrows/Esc, focus, long text and screen-reader
  output. Left and right panes scroll independently. Updates app filters change
  counts and Added/Changed/Fixed content; planned/source-only labels stay honest.
- Check Remaining/All/category/search filters, accepted history, all 20 stable
  IDs plus retained subitems, paused/parked/deferred work and reconciliation OPEN.
  Reorder across categories by grip/buttons/Ctrl+Up/Down, within an explicit
  pinned section. Confirm the sky drop line, edge scrolling, filtered hidden-row
  behavior and Escape/capture-loss cancellation. Add/rename/remove a local draft
  and reopen Hub. More > Reset local priority and pins preserves drafts.
  Keep selected details stable and confirm failed saves retain the previous view.
- Copy request only on an explicit click/shortcut. Review and paste it into Arena
  yourself; the app must never claim it sent a prompt or started a turn.
- With normal offline/reconnect conditions, cached snapshots retain original
  publication age. A poll cannot advance progress or make an old checkpoint new.
  Switching branches cannot show the old branch as current. Reject incomplete,
  invalid, rollback or future-clock data without dropping the last good view.

Installed layout, keyboard/accessibility, real online refresh, upgrade/soak and
owner acceptance remain separate from portable tests and isolated Windows CI.
Physical PrintScreen, protected-worker integration, mic direction, LEDs/Bar/face,
Balance/Steady, backups, independent Lighting Tray, automatic slice preview and
future neural work are not performed or closed by this feature. The later
owner priority change makes worker/capture and LED/face follow-up mostly handled/
nonblocking, and backups/Tray deferred. Automatic preview is selected but lacks
a supported final host handoff; direction remains support/consent-gated. Explicit
Hub consolidation has a [planning-first control/process proposal](../../docs/HUB-CONSOLIDATION-PLAN.md),
now followed by owner-authorized [v3 controls](test-hub-controls.md);
the planning-only restriction is superseded, not the acceptance limits. [Current plan](../../docs/REMAINING-WORK-REPORT.md#current-priority-reconciliation).

## 2.8.84 priority repair: verification record

-65 focused methods pass:28 model (including an independent200-insertion list
  oracle and maximum120 live items),7 publisher/CLI,6 integration,5 HTTP methods/
  21 scenarios,8 worker methods/16 scenarios,8 reorder methods/29 fake-OS scenarios
  and3 native-runner contracts. Mocked runner output is not native execution.
-46 new deliberate faults are registered. All2532 prior IDs/order remain; the
  2440 pre-visibility definitions are unchanged. Seven previous Hub definitions
  are adapted to global ordering, candidate/no-op semantics, renamed tests and
  the expanded native scenario count. No previous boundary/ID is dropped.
- Eight-app build and uncached broad gates pass. Only Hub EXE changes; the other
  seven EXEs and main catalogue/settings/branding are byte-identical (apart from
  the Hub version constants). **53/53 scoped** faults pass in155.388s;
  **2578/2578 full** in2542.902s, with847 clean tests before/after,
  zero survivors/stale/mutation/gate errors and545 independently restored files
  before these evidence/publication edits. Each of the46 new and7 adapted faults
  is caught by one targeted assertion, no setup/test error or fallback. The
  retained registry has60 legacy unittest-error detections; no new fault is
  counted that way. An initial system-Python start failed before any mutation
  because Shapely was absent; the external venv rerun above is the passing one.
- **68 gated ASan/UBSan/leak processes** pass: the complete model replay for each
  of the two actual embedded PE feeds,21 HTTP,16 worker and29 reorder scenarios.
  Both Hub/native RCDATA91 transports match the reviewed14629-byte testing/70
  snapshot exactly. This compiled fallback stays honest and unchanged while
  later inert metadata completes delivery; no rebuild solely for checkpoints.
- The40-scenario Windows fixture cross-compiles locally with native=false and
  zero executed cases. Published-head CI, artifact payload inspection and
  installed layout/accessibility/online/upgrade/owner acceptance are separate.

## Prior 2.8.83 verified local evidence

- **47 new methods** pass:19 production-model,7 publisher/CLI,5 integration,
  5 transport methods/21 scenarios,8 worker methods/16 scenarios and3 runner
  contracts. Mocked runner successes are not Windows execution.
- **38 gated actual-C ASan/UBSan/leak processes** pass: the model's complete
  truncation/12,000-mutation/local replay,21 HTTP and16 worker scenarios.
  Actual PE RCDATA91 bytes in Hub and the cross-built native fixture were also
  extracted, compared exactly with their expected transports, and accepted by
  the production sanitized model. This is embedding/interoperability proof,
  not native Win32 execution.
- **92/92 scoped** faults detected in162.798s; **2532/2532 full** in2441.239s.
  No survivors, stale entries, mutation/gate/config errors, skips or
  infrastructure failures.829 clean tests before/after each campaign. All544
  tracked/new frozen files independently hash-match after the full campaign,
  before final evidence-document/publication-metadata edits.
- All2440 previous definitions/IDs/order are unchanged;92 added:40 model,
  16 worker,9 HTTP,16 publisher,5 UI,6 native-runner/CI. Each new fault is
  caught by one executed targeted assertion, no compiler/setup/test errors or
  full-suite fallback. The retained legacy registry includes60 unittest-error
  detections; no new Hub fault is counted that way.
- The initial raw scoped92 was **not a clean pass**:2 survivors,3 test/fixture
  errors and2 positive-fixture setup detections. The same fault boundaries were
  retained, independent framing/publication-time regressions strengthened and
  substitutions made compile-safe before the final92/full2532 replays. No fault
  was dropped or weakened to produce a passing campaign.
- The **20-scenario Windows fixture cross-builds only locally**; its local JSON
  says compiled=true, native=false, scenarios=0. Both workflow copies invoke it
  without compile-only and retain metadata/logs. Inspect exact-published-head
  CI separately; local cross-compilation is not a CI/installed acceptance claim.

The shipped fallback may describe the publishing checkpoint. Later reviewed
metadata can mark public delivery/CI/Guide/Master completion without rebuilding
an app, advancing RELEASED or closing native/owner acceptance. Consult the live
feed, marker and GitHub checks for those later publication facts.

## Completed-checkpoint fixture maintenance

A completion-publication dry run exposed a test-only assumption: changing the
request state to complete is not invalid when its stage/percentage already
match. No production app defect or EXE change was involved. The existing method
now checks all28 stage/state combinations, both mismatch directions and7
in-range-but-wrong percentages; successful CLI fixtures derive a later time
from their snapshot rather than assuming one publication day.

All47 methods pass on the completed snapshot. A further92/92 scoped campaign
passes in168.382s with829 clean tests before/after,544 independently restored
frozen files and one targeted assertion-only detection per new fault. All2440
earlier registry definitions remain unchanged. The26 model/publisher methods
also pass on six active/complete fixtures spanning midnight and a later year.
Normal build and uncached broad gates cover the separate test-only maintenance
commit; it does not move the already verified app release or rebuild its
fallback for the later metadata checkpoint. The full2532 result above remains
the application-release campaign, not a claimed second full campaign.
