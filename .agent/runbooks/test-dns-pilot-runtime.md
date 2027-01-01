# DNS Pilot testing / Auto-Pilot / interval repair (Hub 2.8.82)

## Owner request and acceptance boundary

The owner intermittently sees testing fail to finish and cannot use Auto
selection / interval. This is a symptom report, not a diagnosed network or UAC
cause. The current repair addresses reproducible source failure paths; it does
not claim a reproduction on that PC. Pilot UAC remains owner-reported good.
No new logs, owner diagnosis, security changes or repeat UAC test are required.

Neural-network experiments and possible later app integration are deferred
until current items are finished. No neural experiment is part of this repair.

## Changed runtime

- UDP and TCP sockets stay nonblocking after checked setup. One monotonic
  deadline covers connect, send, TCP length and the complete response. TCP
  handles split reads/writes; it never uses blocking `MSG_WAITALL`. Readiness
  waits observe quit in at most 50ms slices, subject to normal OS scheduling.
  UDP replies are restricted to the selected numeric peer. Reply ID/header and
  TCP buffer bounds remain checked; all created probe sockets are closed.
- Up to eight owned benchmark workers publish completed row snapshots through
  Interlocked release/acquire. The UI alone copies rows, ranks and finishes a
  run. Existing timers poll handles with **zero** wait; there is no detached
  coordinator, infinite join or untagged completion message to lose/misapply.
  Zero worker starts leaves a clear retryable error, not a permanent busy flag.
- A full run has a **45-second cooperative budget**, with each query capped
  by the remaining time. Partial results remain visible but do not authorize
  automatic changes. Handles/storage stay owned until actual worker exit;
  timeout/WAIT_FAILED is not invented proof of termination. A late UI poll does
  not expire workers that already completed within budget. A failed OS wait
  can keep a job pending; this is not a hard kill or universal OS-hang guarantee.
- Auto and interval controls stay usable during network/DNS work. Button,
  tray and Hub toggle routes share current-intent handling. Enabling Auto
  during a test uses that run when complete; saved Auto also covers the initial
  startup rank, without changing the saved permission or startup route.
  Disabling Auto cancels queued automatic-only tests, not an explicit test.
- Live watch, interval applies and explicit UI applies use one retained
  background DNS worker. It owns immutable candidate/address/adapter inputs;
  it never holds a UI lock across probes/tools or writes UI/config state.
  Publication and saves happen on the UI only after checked completion.
  A queued test cannot overlap that worker; explicit rank-only requests win
  over later timer requests. Worker-start failures remain retryable.
- Changing Auto/interval cancels uncommitted automatic work. It does **not**
  roll back or forcibly terminate an already-dispatched DNS command; that real
  outcome is still published. No new operation overlaps a pending worker.
  Quit cancels probing without waiting on a network/tool join on the UI.
- If the fastest endpoint is a catalogue backup, the other address becomes
  secondary, rather than re-adding the chosen primary. This applies both to
  background apply and the existing explicit elevation argument path.
- Live watch retains **20% AND 20ms**, three winning rounds, 60s cooldown and a
  two-minute health revert. After a successful switch the new primary is
  rebuilt correctly. Interval values remain **Auto/live (0),15,30,60,120,300
  minutes**, default30, with existing settings/Hub compatibility. IPv6-only
  complete ranks can also drive interval selection. Interval mode uses a
  different ranked winner; it does not claim the live-watch gain margin.

## Preserved safeguards and delivery

Allowlisted absolute System32 tools, checked ten-second waits/exits, numeric
address validation and primary-before-secondary validation remain. No shell or
PATH loader is introduced. Failed/partial/timed-out DNS changes do not save or
announce a completed action, and Auto remains visibly PAUSED for that session.
Only a successful explicit manual apply clears the pause. A timed-out tool
can still finish late; there is no transactional DNS rollback.

Protected opening, UAC/manifest behavior, setup/removal, single instance,
show-only reveal/freshness, settings and startup choices are retained. No
protected-worker/PrintScreen, sensor, Lighting or security-blocked Guard work
is included. Hub embeds the exact new Pilot payload, hence the accompanying
Hub version bump. Normal branch release delivery and prove-stopped replacement
remain mandatory; do not start/stop an installed app just to collect evidence.

## Repeatable software checks

```sh
python3 tools/build_windows.py && python3 tools/check_all.py
/home/user/.venv/bin/python -m unittest tests.test_dns_pilot_runtime -v
/home/user/.venv/bin/python -m unittest tests.test_windows_apps.AppOpenFocusTests tests.test_protected_pilot -v
/home/user/.venv/bin/python tools/mutate.py
```

`tests/native/dns_probe_harness.c` and `dns_runtime_harness.c` execute the real C
probe/test/watch/UI functions with deterministic schedules and mocked OS I/O.
They cover thread-start failure, partial pools, handle ownership/WAIT_FAILED,
partial publication, deadlines, TCP fallback/short transfers/drip feeds, fresh
reruns, Auto changes during work, queued intent, watch margins/streaks/cooldown/
revert, staged action failures/late outcomes, both families and timer fallback.
The existing actual-System32-tool fixture also exercises the new staged callers;
its OS process/task/network calls remain mocked. Startup now has16 scenarios.

The Windows CI fixture runs ten **real Winsock loopback-only** scenarios on
fresh ephemeral ports. Only its connect adapter redirects production's port53
to the already-bound fixture port; actual probe code remains unchanged. It
covers UDP/TCP over IPv4/IPv6, split TCP, silent/dripping/truncated/oversized
responses and cooperative quit. It never changes system DNS, tasks, registry,
preferences or elevation and never queries a public DNS server.

```sh
# On Windows with the pinned fixture compiler:
python tools/test_dns_pilot_windows.py --output <fresh-external-directory>
# Cross-build only elsewhere; NOT a native pass:
/home/user/.venv/bin/python tools/test_dns_pilot_windows.py --compile-only --output <fresh-external-directory>
```

Compiler failure, execution failure, missing exact pass line and timeout retain
failed metadata; compile-only reports zero executed scenarios. The workflow
retains the JSON plus compiler/fixture/error logs. Mocked runner-unit results
are not native execution. Cross-build/CI/loopback are not owner-network or
installed-desktop acceptance. Exact post-push CI/delivery evidence is recorded
in the Drive Guide/Master handoff; the branch marker remains authoritative.

## Completed local verification - 2.8.82

32 new runtime/runner methods pass, together with existing startup, protected-
opening, System32-tool and app-open regressions.75 actual-C ASan/UBSan/leak
process replays pass with GCC12.2:31 probe +42 controller scenarios, plus the
existing16-scenario startup fixture and the DNS-system-tools fixture. OS I/O is
mocked. The real-SDK loopback fixture compiles only here, zero native scenarios;
Windows CI invokes its ten real loopback scenarios separately. Eight app build
gates pass; only Pilot/Hub EXEs change and the other six/manifests stay identical.

Scoped96/96 faults detected in185.446s; full2440/2440 in2451.461s. Zero survivors/stale/mutation or gate errors;782 clean tests before/after each campaign, no skips/infrastructure failures. All529 frozen files independently restored before these final evidence-doc edits. All2350 prior IDs/order are retained:2344 definitions unchanged, exactly6 migrated to the same repaired boundaries;90 appended (23 probe,21 benchmark,27 watch/apply,10 UI,9 native-runner/CI). Each new fault is detected by one executed targeted assertion, not compiler/class-setup/test errors or full-suite fallback. The retained legacy registry includes60 unittest-error detections; no new Pilot fault is counted that way.

The initial raw scoped93 result contained three compiler/setup detections and
is not a clean pass. The same fault semantics were kept with explicit unused-
value casts, then replayed. Late-UI-poll and backup-secondary coverage was added
before the final96/full2440 campaigns. No survivor/fault was dropped or weakened.
Broad repository checks run both optional-dependency states. Final release uses
the separate marker commit; post-push CI/public delivery is checked independently,
not inferred from local compile-only output or a successful push.

## Safe normal-use acceptance (still open)

Use the normal released Pilot update on the selected active Hub branch. During
ordinary use, a test should finish or honestly report its time budget/partial
results; Auto and interval should react during the run. Auto OFF must prevent
future automatic decisions; an already-dispatched change may finish. Saved
settings and the accepted protected opening route should remain unchanged.
Do not change firewall/UAC/DNS policy or weaken a managed network to make a
resolver answer. A network that blocks external DNS should produce completed
unreachable results, not require such a workaround.

Current priorities supersede this release's old queue: worker/capture and
LED/Bar/face follow-up is mostly owner-handled/nonblocking; Balance/Steady/
manual backups and independent Tray are deferred. Automatic preview is selected
but capability-blocked; genuine direction needs support/separate consent.
Neural and explicit Hub consolidation remain retained, not implemented.
APP-05 acceptance stays separate; all20 IDs/history, PAUSED/PARKED/DEFERRED work
and missing-request reconciliation OPEN remain. See the current report.
