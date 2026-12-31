# APP-05 — retryable Hub tray reunification (2.8.81)

## Current report and scope

The owner reports that companion tray icons **sometimes do not reunify under
Hub** and asks for repair alongside the retained plan. This reopens APP-05;
the earlier owner-reported-good / MONITOR startup observation is history, not
a permanent fix or proof that Hub was present in every earlier occurrence.
This is unified Hub ownership, not icon artwork or the independent Lighting
`Tray.ps1` task. No fresh owner logs or diagnosis are required.

Expected while an already-running Hub has a usable tray: one Hub icon, with
apps and safe controls reachable from it. Without a readable Hub host marker,
running companions retain their accessible individual fallbacks. Do not start
Hub, add a Run key/task/service, alter startup choices, suppress security/UAC,
reset preferences or hide fallbacks to make the tray look consolidated.

## Reproduced production defects

An isolated C replay executes the actual Hub marker/liveness producer and all
six actual companion sync functions. Before repair, all six fail three runtime
scenarios (18 failures, not compilation failures):

1. Explorer rejects `NIM_DELETE` and keeps the companion icon. Each old sync
   clears `g_trayVisible` anyway; future healthy-host ticks never retry removal.
   The icon can therefore remain beside Hub indefinitely.
2. Explorer silently loses a standalone icon without `TaskbarCreated`. The old
   true flag prevents re-registration indefinitely.
3. A delayed/duplicate `TaskbarCreated` clears the flag while the same HWND/uID
   still exists. Duplicate `NIM_ADD` fails, leaving the local registration state
   false. A broadcast can likewise erase an outstanding deletion retry.

These establish real source failure paths, **not the exact owner-PC trigger or
a completed Windows sign-in/Explorer/soak acceptance result**.

## Repair and invariants

`shared/win32/hub_tray_host.h` now owns `SuiteReconcileTrayIcon`, used by Guard,
Prism, Pilot, Notes, Audio and Weather on their existing UI timers and Explorer
broadcast paths:

- While Hub owns the tray, retry idempotent deletion **on every reconciliation**,
  independent of the local flag. A failed delete may mean the icon remains or
  Explorer already lost it; neither result becomes a permanent state guess.
- Without readable ownership, callback-only `NIM_MODIFY` verifies a flagged
  fallback without replaying a notification. Re-add a silently missing icon.
  If the identity already exists after an ambiguous delete or delayed broadcast,
  recover via callback-only modify after duplicate add, using the same HWND/uID.
- Only Notes/Weather retain version-4 negotiation. All callback identities,
  tips, icons, Notes sound refresh and Hub alert relay behavior are retained.
  A removed/uninitialized NID is inert. No app/window launch, activation,
  hardware action or extra timer is added.
- Hub still publishes only after confirmed shell registration, verifies its
  icon every two seconds, retries failed marker creation, releases unconfirmed
  ownership, and never re-registers after Quit/removal. Consumers promptly close
  their discovery handles, allowing fallback after Hub exit/crash. Marker
  access failure keeps fallbacks; no ACL/security broadening is added.
- The build key now includes the shared header for Hub and all six consumers,
  not AppReview. An isolated header-only edit test exercises the actual keys;
  ordinary incremental builds cannot silently keep stale tray consumers.

## Deterministic and Windows-CI verification

`tests/test_tray_reunification.py` and
`tests/native/tray_reunification_harness.c` replay startup order, transient and
ambiguous deletion, silent shell loss, duplicate broadcasts, missing/denied
marker and marker retry, delayed Explorer, Hub Quit/crash/manual reopen,
failed/duplicate fallback registration, notification/identity/version retention,
inert lifetimes, promptly closed handles and 10,000 all-six churn cycles.

`tools/test_tray_reunification_windows.py` uses the same extracted production
bodies and real Windows type layouts, but simulated shell/event/INI I/O. It is
wired into Windows CI with fail-closed verdicts and metadata/log artifacts.
`--compile-only` means cross-compilation, **not native execution**. Neither path
touches installed apps, Explorer, startup, user settings or hardware. Required
full builds/checks/mutation results are recorded after the candidate audit;
isolated CI is not installed acceptance.

## Completed local software verification - 2.8.81

- All eight forced Windows cross-builds pass. Seven EXEs (Hub plus six tray
  companions) change from the exact carried2.8.80 baseline; AppReview stays
  byte-identical. All manifests, the guarded reveal protocol, protected-Pilot
  policy, Notes hosted discovery and lighting engine/legacy Tray are among462
  carried payload files unchanged before the intentional marker update.
- Full uncached repository checks pass in both optional-dependency states.
  Forty-eight focused tray/longevity/Open/owner-handoff methods pass. All68
  production-C scenario/app replays also pass ASan+UBSan with leak checking,
  including10,000 all-six churn cycles. The real-Win32-layout fixture cross-build
  passes; compile-only is not Windows execution.
- Scoped58/58 and full **2116/2116** deliberate breaks are detected, zero
  survivors/stale/mutation or gate errors/skips. All **679** clean gate tests
  pass before and after each campaign. One worker, no verdict or compiler-
  artifact cache; full campaign1947.714s, scoped142.757s.
  All2058 previous definitions/IDs/order stay unchanged;58 are appended.
- Independent byte checks confirm all **494** frozen candidate files restored
  exactly, including all eight EXEs; all462 protected carried files stay
  unchanged before the separate marker update. This verification prose is a later documentation
  update, not a restoration exception. Build/check gates run again before
  implementation and the separate release-marker commit.
- A preliminary clean gate caught a direct-test import and two older source-
  location assertions after delegation moved into the shared header. Those
  tests were corrected without another production/EXE change. That failed gate
  is retained and not counted as a pass. The old production retry replay's18
  runtime failures remain separate evidence of the actual source defects.
- Windows CI additionally executes the same isolated tray fixture (68 cases)
  with Windows types, plus existing stock C#/PowerShell and Notes/vault/Pilot
  adapters. The published head's Actions result is a separate delivery check,
  **not** installed Explorer, sign-in, physical PrintScreen or hardware evidence.

## Native acceptance boundary — no new owner test request

The retained maintainer boundary covers startup-order and delayed/missing
Explorer, marker failure/recovery, Explorer restart and missed/duplicate
broadcasts, sleep/resume, prolonged use, Hub exit/crash/manual reopen and
single-instance Open. Keep menu/control accessibility, saved preferences,
accepted foreground/modal/maximized/offscreen behavior and update stop gates.
Do not retry a security-blocked Guard or elevate/change protection for evidence.
A real installed-session result remains OPEN; no blanket native pass is inferred
from the deterministic scenarios or the earlier one-icon approval.

## Prior history retained

Earlier source inspection identified failed-delete retry as a lead only. It did
not reproduce the issue, change tray code or add startup registration. Earlier
Lighting Open/offscreen/receiver repairs and the 2.8.80 Guard/Prism focus handoff
are separate deliveries, not proof of APP-05 or physical PrintScreen acceptance.
Pilot UAC remains owner-reported good. The owner has since made worker/capture
and LED/Bar/face follow-up mostly handled/nonblocking, and backups/Balance/Steady/
independent Tray deferred. Automatic preview is selected but host-handoff-blocked;
genuine direction stays support/separate-consent gated. Neural work and explicit
Hub consolidation remain listed, not implemented. Icons/renumbering PAUSED;
research PARKED; optimization DEFERRED. All20 IDs/history and reconciliation
OPEN remain. [Current plan](../../docs/REMAINING-WORK-REPORT.md#current-priority-reconciliation).
