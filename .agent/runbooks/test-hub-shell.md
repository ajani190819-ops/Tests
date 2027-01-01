# One-window Hub shell: verification and remaining acceptance

Hub3.0.1 shell, the first code chunk of the corrected single-window suite.
Exact published implementation/version comes only from `.agent/RELEASED`.
[Scope and next chunks](../../docs/HUB-CONSOLIDATION-PLAN.md).

## Implemented boundary

One root/title bar contains Home/catalogue, all three existing project/report
views, the explicitly **partial** app-controls surface and Settings. Pages are
our own native children, not foreign reparenting. Navigation retains page
controls/filter/details/local edits and per-page focus/outer scroll. Project
persistence/order/pins/hidden-item behavior and Copy request are unchanged.
Home paint/hit-testing is inactive on another page. Real native dialogs use the
root owner. Stable status refresh avoids redundant MoveWindow/drag cancellation.

Ctrl+Tab / Ctrl+Shift+Tab cycle; Alt+Home returns Home. F6/Ctrl+U/Ctrl+P/F7 select
the same in-place pages. Esc first cancels a project drag or combo dropdown,
otherwise returns Home. Root-modal admission is checked before shortcuts/page
creation. Parent shell owns child position/DPI; small viewports scroll Projects
and Settings, while app controls retain their own scroller without nesting.
Existing main instance/reveal/tray/startup/update/stop-before-replace paths stay.

**Not completed:** the actual Notes composer/queue and remaining normal app
interfaces, suite-wide repeated-UAC diagnosis/repair, installed UX/accessibility,
real mixed-monitor DPI, network/hardware or owner acceptance. The shell plus four
bounded adapters is not the requested complete app integration. Only Hub changes
payload; Notes and companion owners/formats/engines/consent are unchanged.

## Local automated gates

- `python3 -m unittest tests.test_hub_shell`:20 tests. Ten extracted production
  C/fake-OS cases cover offset/reveal/DPI/root owner, retained navigation/focus,
  failed/disabled admission, shortcuts and Escape precedence; six integration
  contracts plus four strict-runner/CI tests. Fake OS and mocked runner success
  output are not native execution.
- `python3 tools/mutate.py --check`:2692 registered faults, including46 new
  `hub-shell-*` faults; earlier2646 IDs/order retained. Existing `set-16` follows
  the shared root's dark frame, rather than requiring a second Settings frame.
- First scoped46/46 run detected every fault in153.542s with clean899-test
  pre/post and restored bytes, but five detections were test/setup errors:
  two compile-unsafe substitutions and three unchecked substring lookups.
  Those substitutions/assertions are corrected before the required full run;
  that first attempt is not represented as46 new behavioral assertions.
  No mutation verdict or compiled-harness cache is used.
- Uncached `python3 tools/check_all.py --no-cache` passes both dependency states.
  The first attempt exposed an old catalogue harness without shell globals,
  an obsolete Settings modal-owner expectation and an absent external PGlite
  installation. Adapted harness/expectation, reinstalled the existing pinned
  test-only dependency; no product failure was hidden or gate removed.
- Full campaign: **2692/2692 detected in2458.632s**, zero survivors, stale
  entries, mutation or gate/config errors; clean **899-test pre/post** suites.
  Independently **568 frozen files** hash-match after restoration. All46 new
  shell faults plus adapted `set-16` are single targeted assertion detections,
  without test/setup errors or fallback. The retained registry has60 legacy
  unittest-error detections, not represented as new behavioral assertions.
  No mutation verdict or compiled-harness cache is used.
- Latest eight-target build succeeds (Hub rebuilt; seven unchanged cache hits).
  All three adapted Windows runners cross-compile the latest sources; none has
  executed locally. Ten shell C cases pass ASan/UBSan with leak detection.
  Build/compile-only are not runtime.
- Post-campaign fixture review found that its cleanup required a DNS INI which
  programmatic combo selection never creates. The fixture now seeds an existing
  disposable INI and asserts navigation preserves its exact bytes; no product
  source/payload or mutation definition changes. This is a setup correction,
  not a claimed native failure/pass or permission to save owner preferences.
- Final source reproduction: a separate568-file snapshot, fresh target/compiler
  caches and forced builds reproduce **all eight canonical EXEs byte-for-byte**
  in133.210s, with no canonical or snapshot-file changes. Only Hub differs from
  the prior implementation; seven companion payloads remain unchanged. Hub
  RCDATA90 exactly matches222720-byte Pilot and RCDATA91 the unchanged19337-byte
  inert feed. No owner files or private Notes data enter the snapshot.
- After the disposable-INI fixture correction,116 shell/project/controls tests
  pass and all three current native fixtures cross-compile; native=false and
  zero local native scenarios. Mocked native-pass/FAILED/error messages in the
  runner unit tests are deliberate negative cases, not Windows execution.

## Isolated real-Windows fixture

```
python tools/test_hub_shell_windows.py --output <fresh-external-directory>
```

Runs20 isolated scenarios on native Windows. On Linux `--compile-only` can
check SDK compatibility, but reports compiled=true, native=false and scenarios=0.
The strict runner requires exit0, the exact complete sentinel and empty stderr;
compiler/fixture/runner errors cannot pass. It stores source hashes, JSON and
logs. Both identical CI workflow copies invoke it without compile-only and
retain its evidence alongside the existing project and controls fixtures.

The fixture creates the actual child pages in one temporary root. It checks
page reuse and one top-level identity; all three project views; temporary draft
persistence/filter retention; Settings choices and dropdown-close retention;
small-viewport scroll/focus; one controls scroller; Escape/shortcuts/disabled-root
refusal; stable-layout drag retention; same-DPI relayout and cleanup. It uses
embedded feed and disposable local files. No normal Hub startup/feed worker,
installed app start, receiver/hosted Notes request, device or elevation occurs.
This is not a visual, screen-reader, mixed-monitor or installed-app test.

## Published first chunk and native CI

- Implementation `02b8643bd15be8e57e23109bb1740c061594a14b`; separate marker
  `f00281c83d76d7d4b03ce50cb9f6e884b3257117`, hub=3.0.1. Pushed together to
  `arena/5a040876-tests`; draft PR18 stays open/unmerged. Only Hub's EXE changes.
- Anonymous immutable implementation/marker archives each match all568 Git
  blobs/eight EXEs/67028936 payload bytes. Production source/payload bytes remain those
  verified by the full campaign and isolated fresh-cache reproduction.
- Exact marker-head [CI53190701955](https://github.com/ajani190819-ops/Tests/actions/runs/53190701955)
  passes both jobs/all22 steps. Windows job164715148442 passes its bundled
  native-fixture step, which executes the committed strict20-scenario shell
  runner and adapted40-scenario Projects/20-scenario controls fixtures without
  compile-only. Shell stderr, nonzero exit or a wrong sentinel fail that step.
  Local native execution is still zero; CI step results and the committed
  strict runner are the evidence, not independently downloaded artifact payloads.
  Isolated native execution does not establish installed visual, screen-reader,
  mixed-monitor, network, HID, physical capture or owner acceptance.

## Installed acceptance remains OPEN; no additional log request

Normal use of the released update must still establish the single-window
appearance, long/small/high-DPI labels, Tab/arrows/shortcuts and screen readers;
modal blocking/focus; page retention during refresh/resize; tray/reveal/update
lifecycle and real monitor transitions. Do not relaunch blocked Guard, install
workers, alter UAC/security/startup/input consent or gather extra owner logs.
A modal-owner correction does not diagnose or fix repeated UAC prompts.

NEXT: actual Notes composer, durable queue and pairing/Saved/Read interface in
the shell through its lifetime one-writer owner; then further app workflows.
Workers/capture/LED/face remain owner-handled/nonblocking; backups/Balance/Steady
and independent Lighting Tray deferred; Orca handoff and microphone capability/
separate consent blocked; neural unstarted, icons paused, ORCA-04/05 parked and
optimization deferred. All20 parents/32 known items/history/approvals retained;
missing-request reconciliation OPEN. Draft PR18 remains unmerged.
