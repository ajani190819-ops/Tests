# Agent Notes reliability and desktop acceptance

## Scope and invariants

The owner needs an editable composer while processing, with a clear Drive
fallback. Keep durable local **Queued**, receiver-persisted **Saved**, and an
actual-checkpoint **Read** separate. No log/owner-diagnosis prerequisite, new
sign-in behavior, stronger notification promise, elevation-policy change or
unattended-service guarantee. Startup/update stop gates, opt-in sound and the
owner-launched watcher remain in place. The explicit UAC repair accompanying
Hub 2.8.77 makes Notes asInvoker; per-user storage/HTTPS do not need blanket
admin. The prior admission correction below is historical and its show-only
compatibility guard remains. [Current UAC scope](test-suite-uac.md).

## Prior Hub reopen admission correction (2.8.76)

The release accompanying Hub 2.8.76 added the correct app-owned show receiver,
but incorrectly assumed Notes was `asInvoker`. Its then-shipped manifest requested
`requireAdministrator`; Hub requests `asInvoker`. Windows UIPI can therefore
refuse the registered `PostMessageW` without the destination's opt-in. This is
a demonstrated source/configuration mismatch, not an observed installed token
or a diagnosis of the owner's precise desktop failure. The old portable harness
hid it by pre-enabling Notes delivery instead of running its creation body.

- `WM_CREATE` now calls `EnableHubNotesReveal`. Only the suite's registered,
  scalar-tick show message is allowed on that main window with
  `ChangeWindowMessageFilterEx`. Nothing is admitted process-wide, and no
  command, pointer, close, file, capture, queue or network action is exposed.
  This show request is not authenticated; recency/input checks only bound focus.
- Both manifests and UIAccess stay unchanged. Registration/admission failure
  keeps the existing asynchronous compatibility route and deadline, not a wider
  exception, elevation retry, restart or second writer. Active modal, minimized,
  maximized, offscreen, stale/newer-input and closing guards are retained.
- The real Notes `WM_CREATE` body joins Guard/Lighting in the portable replay.
  The corrected test fails the published Notes initialization, then passes the
  narrow admission. It also checks denied admission plus blocked foreign show
  timing out without a restart. Win32/UIPI I/O is still modeled, not observed.
- Eight additional `notes-open-11..18` mutations cover creation wiring, omitted/
  wrong-window/wrong-message/reset admission, failed registration, and unchanged
  elevation/UIAccess. Existing mutations are preserved.

For maintainers with a safe real Windows desktop, observe the actual Hub/Notes
tokens and same-PID main/modal reopen using existing security settings. A build,
manifest or mock cannot certify foreground policy or owner acceptance. Do not
request new owner logs, elevate Hub, change UAC or reset Notes to obtain a pass.
Physical PrintScreen/ordinary Snipping remains a separate OPEN task.

### Verified software record for the admission correction

- The corrected production-initialization replay fails the preceding Notes
  implementation at its missing filter admission, not at compilation. All 80
  focused Notes/Open/capture-shortcut tests then pass. The production activation
  harness passes ASan/UBSan/leak checking with exact creation bodies for Notes,
  Guard and Lighting. API/desktop I/O remains mocked.
- All eight targets pass forced cross-compilation. Only Notes' 158720-byte EXE
  changes, SHA-256 `e79d6235b2a859b4fde2de54bb1f066b01ef3e6ad9ab839f142a15fcf836dd01`.
  The complete embedded manifest is byte-identical. Hub stays 2.8.76; the other
  seven EXEs, protected patches, discovery link and hosted backends are unchanged.
- Full uncached checks pass with/without optional geometry dependencies. Scoped
  19/19 and full 1885/1885 mutations are detected, zero survivors/stale/mutation
  or gate errors. Both full clean gates run 638 tests; independent hashing proves
  all 476 candidate files restored exactly. All 1877 prior entries are retained;
  eight new admissions/manifest cases. One worker/no verdict/compiler-artifact
  cache; full 1969.406s, scoped 123.230s. Only documentation
  records are filled afterward; no product/test behavior changes after the audit.

Microsoft's [PostMessageW UIPI contract](https://github.com/MicrosoftDocs/sdk-api/blob/docs/sdk-api-src/content/winuser/nf-winuser-postmessagew.md)
explains the supported boundary; it does not establish installed process tokens
or prove the owner's specific failure. Native foreground/modal and physical
PrintScreen acceptance remain OPEN, not replaced by these software checks.

## Architecture and failure boundaries

- The UI owns composer/history/preferences/config and the worker handle. Startup
  shows/focuses the editor before network work. Queue publication must succeed
  before clearing it; a history-save failure cannot veto an owned queue item.
  Plain Enter is multiline (`ES_WANTRETURN`); editor-only Ctrl+Enter sends.
  The explicit browser fallback never sends/clears text or starts automatically.
- Exactly one snapshot/result job crosses the worker boundary. A completion
  message is only a wake-up, not an owning pointer. Collection waits for actual
  thread exit; a UI timer recovers early/lost messages. A send after an old scan
  schedules a follow-up without mutating the running job or the next draft.
- `%LOCALAPPDATA%\AgentNotes` is mandatory; missing/long/unwritable paths do not
  fall back to relative writes. Immutable UTF-8 queue files own complete notes.
  Independent `receipts\<original-filename>` proofs authorize source deletion,
  including offline cleanup after restart. Recent history is not that proof and
  cannot strand older/orphaned queue files. Existing corrupt proof is preserved.
- Windows staging requires a complete write, FlushFileBuffers, successful close
  and MoveFileEx with write-through. New note/stage collisions refuse overwrite.
  Local short/failed reads, NUL/invalid UTF-8, empty or >64,000-byte sources stay
  local. The new composer remains capped at 4,000 UTF-16 code units.
- Delivery batches are at most eight posts; at most four rotating Read queries
  follow delivery. A transport failure stops that batch; HTTP 429 backs off for
  at least 60 seconds. WinHTTP timeouts are 4/4/6/6 seconds. Cancellation and the
  30-second work budget are cooperative around synchronous calls, not hard wall
  time limits. Exit signals stop without freeing a live job/releasing its writer
  mutex early; process teardown ends remaining work.
- Protocol validation covers the whole bounded flat JSON object, exact Saved/
  Read state, matching opaque tokens, a real wait boolean and exact `ok` health.
  POST redirects are disabled. A health/status poll alone is no delivery proof.
- Receiver inbox publication stages prior bytes plus a whole UTF-8 entry,
  flushes/fsyncs, then atomically replaces the live inbox under the state lock.
  Failed stages leave the live inbox unchanged and remove private staging data.
  Receiver OS locks serialize threads/processes/checkpoints and release on abrupt
  process death; the lock inode stays in place. Stop the old receiver before
  migrating from PID-sentinel locking. POSIX subprocess evidence does not prove
  the unexecuted Windows `msvcrt` lock implementation.

The receiver currently copies the session inbox for each new note (linear memory
and disk work); no inbox rotation, performance or arbitrary-scale guarantee is
claimed. At the existing 20-post/minute receiver limit this prioritizes complete
publication over an in-place partial-marker hazard. Directory sync is best
effort in state persistence; OS flush/atomic rename plus injected-failure tests
are not a power-cut/filesystem guarantee. No automatic deletion of old owner
content or opportunistic optimization is part of this change.

## Automated verification

```sh
/home/user/.venv/bin/python -m unittest -v tests.test_agent_notes
python3 tools/agent_map.py
python3 tools/build_windows.py --force
python3 tools/check_all.py --no-cache
/home/user/.venv/bin/python tools/mutate.py --check
/home/user/.venv/bin/python tools/mutate.py
```

Use the dependency-equipped interpreter for the full mutation baseline (Shapely
is required). Do not edit sources, rebuild outputs or commit during a mutation
campaign. Full JSON/logs/native scratch builds belong outside Git.

The focused module contains 60 methods: seven local API, three real-process lock,
six architecture, five actual-C protocol, 33 actual-C reliability and six native-
kit validator/fixture-contract tests.
The harness compiles unmodified production function/header bodies with strict
C11 warnings; only Windows/filesystem/HTTP/thread/UI dependencies are synthetic.
It includes 25,000 deterministic parser-fuzz inputs/canaries, 64-note history-free
queues, restart boundaries, disk/write/flush/rename/delete faults, invalid/short
responses and local files, backoff, late submission, actual-exit collection,
read-save rollback, optional notifications, discovery and single-writer cases.

All 38 protocol/reliability scenarios pass AddressSanitizer and UBSan, with leak
detection and all 12 production-source hashes recorded for this follow-up.
Three actual old-code replays from the prior refactor exposed failed queue/history
ownership and a permanently queued orphan;
a fourth reproduces an abruptly terminated receiver's permanent PID-sentinel
lock. These are regression demonstrations, not owner-device observations.
A first 67-case mutation pass found an unprotected generic-outage loop; adding
an independent 503 replay (separate from 429 backoff) caught it on rerun. No
survivor was deleted or relabeled as a success.

Build and normal checks exercise both dependency states. The full registry,
public download and CI results must be recorded from the final verified commit,
not borrowed from the earlier 1658-case capture-key release. The Notes refactor
does not change Lighting/Hub/Guard/Weather behavior or certify their hardware.

## Prior refactor software record (b44b9be; historical)

- All eight Windows targets forced through the cross-compiler/linker; full
  uncached repository checks pass in both dependency states. Only Notes' EXE
  changes: 153,088 bytes, SHA-256
  `a8634c84bcfc1e5220f2f1837087fcb864f470164d7f7db82476305361607ae3`.
  Other seven EXEs, all embedded app manifests, Notes icon resources, Lighting's
  embedded Aura, shared art and protected pending patches are unchanged.
- All 49 focused methods and 33 ASan+UBSan/leak-detection scenarios pass.
  The restarted local receiver passes HTTP200/ok and a synthetic same-key
  retry -> one Saved entry -> actual-checkpoint Read round trip. No real owner
  request was acknowledged by that synthetic check; the wait state was cleared.
- Full **1726/1726** mutations detected: zero survivors, stale entries, mutation/
  gate errors, skips or infrastructure failures. Clean **588-test** pre/post
  gates; independent **447-file / 106-source** restoration audit. All 1658
  previous IDs/order/labels/routes retained; only two equivalent needle ports
  (`notes-discovery-00`, `notes-api-03`) and 68 appended reliability protections.
  One worker/no verdict cache; 1770.157 seconds. Canonical registry SHA-256:
  `8693a88756fc8a3a9fdfadaa1aaa2b43822f6318717b204fe4256aa3c965e955`.
  Restoring the existing one-space JSON indentation after the sweep changes
  no parsed entry, source/test byte or verdict; final normal gates recheck it.

These are software/synthetic results, not the Windows acceptance below. Public
release/CI readback belongs to the exact published marker, recorded separately
in the Project Guide/Master task list after it succeeds.

## Transport follow-up: visible cause, normal Windows proxy selection

The old machine-only proxy mode is replaced by Windows automatic per-user/
system proxy discovery and failover. There is no NO_PROXY retry, proxy-setting
write, certificate-ignore flag, authentication-token publication or security
workaround. Timeout setup must succeed before a request proceeds. Capture the
original Windows error before closing handles; preserve HTTP refusals and
malformed/incomplete replies separately. Only fixed stage/kind enums and numeric
codes enter the UI snapshot, never response text, note bodies, keys or URLs.

Discovery failures survive their minute throttle; branch changes retry at once.
A failed POST cause survives subsequent receipt queries and active HTTP429
backoff. Recovery clears stale errors. Historical Saved no longer makes the
header look currently connected. Existing queue/draft/receipt/wait/single-writer
rules are unchanged. The reported owner-device connection incident remains OPEN;
this is not a measured diagnosis of that PC's proxy or the public ingress.

The synthetic boundaries now assert the actual Hub INI section/path and the
same automatic-proxy choice for GET and POST. Five new actual-source scenarios
exercise each WinHTTP construction/request/read failure, error retention before
cleanup, 14 retained queue items across branch/HTTP/TLS failures, staged recovery,
historical-Saved masking, malformed body privacy, receipt polling, backoff and
bounded text. The full mutation record must be taken from this follow-up, not
borrowed from the historical 1726-case result above.

### Verified transport software record

- All 60 focused methods and 38 ASan+UBSan/leak-detection scenarios pass, with
  all 12 production-source hashes recorded. All eight Windows targets were
  forced through the cross-compiler/linker; uncached repository checks pass in
  both dependency states. The native fixture also strictly cross-links, which
  alone is not Windows runtime evidence.
- Full **1753/1753** mutations detected, with zero survivors, stale entries,
  mutation/gate errors, skips or infrastructure failures. Clean **599-test**
  pre/post gates; independently audited **449 files / 107 mutation sources**
  restored exactly. All 1726 previous IDs/order/labels/routes remain; one
  equivalent `notes-rel-http-read-error` needle port and 27 appended transport/
  native-kit protections. One worker, no verdict cache; 1823.224 seconds.
  Canonical registry SHA-256:
  `dfa1c883ebc34b773c6791992c81a14c6b3f4256d8f54788d6755ab005180161`.
- Only Notes' EXE changes: 155,648 bytes, SHA-256
  `1e5ff71d9540c3d3127e87f8479ef79911c7cfdd9eff829b281d4db258c3c0fd`.
  All eight manifests, Notes icons/imports, other seven EXEs, Lighting's embedded
  Aura/model/trainer, shared art and protected pending patches are unchanged.

Hosted Windows fixture/public-probe results are additional, separately scoped
proof tied to the exact release CI run in the Project Guide/Master. They cannot
close owner-device delivery or desktop/NTFS/power-loss acceptance, nor establish
the cause of the reported connection failure.

### Native WinHTTP/INI kit and explicit public probe

On a controlled Windows test host with Python and `ziglang==0.17.1` already
installed (not the owner's live profile), run PowerShell:

```powershell
$output = Join-Path $env:TEMP ("AgentNotes-native-" + [guid]::NewGuid())
python tools/test_agent_notes_windows.py --output $output
# Explicit, read-only public reachability check, not a note send:
$probe = Join-Path $env:TEMP ("AgentNotes-probe-" + [guid]::NewGuid())
$branch = git branch --show-current
python tools/test_agent_notes_windows.py --output $probe --probe-branch $branch
```

The kit compiles the actual Notes translation unit but never calls its UI entry
point or starts an installed suite app. The fixture EXE refuses non-loopback
POST targets and requires the isolated profile marker. A memory-only local server
independently checks exact query text, UTF-8 body/headers and stable-key retries;
real WinHTTP checks status, invalid/overlong replies, disabled POST redirects and
HTTP429. Hashes prove the disposable Hub config/outbox sentinel is unchanged.
The runner refuses non-Windows execution, existing/in-repo/reparse output paths
and arbitrary public probe URLs; it installs nothing or uploads nothing itself.
Reports include source/fixture hashes and explicit owner_acceptance=false.

The Notes-only Windows CI gate runs that synthetic native fixture. A manually
requested Repository Checks run with notes_public_probe=true additionally GETs
the branch discovery file, candidate health and generic status through the actual
client transport. It never POSTs notes or exposes a body, URL, key or wait ID in
its public result. A failed requested probe exits nonzero and remains a failure,
not a passing fixture or owner-device verdict. Fixed fixture/compiler diagnostics
and metadata only are retained, not owner app files. If workflow permission is
refused, do not reroute these steps through unrelated scripts or deferred App
Review/Radar CI; retain the manual kit and report that limitation honestly.

A local `/health` pass is readiness only. Verify the published discovery content
and independent public health/status before claiming public reachability. Probe
restrictions, ingress/auth/routing and owner-device networking are not the same
failure, and an unavailable probe identifies none of them on its own.

## Remaining native acceptance (maintainer, not a new owner log request)

On an available real Windows desktop, use a disposable profile/non-private notes
and a controlled receiver. Preserve the owner's real queue/config and security
settings; do not launch an unavailable/blocked app to bypass policy.

1. Open with an unreachable/stale receiver, including a slow request. Confirm the
   first composer is visible/focused, multiline Enter works, Ctrl+Enter queues
   once, and typing/selection/tray commands stay responsive throughout a job.
   Send another note after an earlier scan; retain the newest unsent draft.
2. Switch the Hub-selected branch/session, restore the network and restart the
   receiver/app. Observe real Queued -> Saved -> later-checkpoint Read, retry
   idempotence, older queue drainage and no promotion from a health/HTML reply.
3. Use disposable filesystem fault injection for permissions/disk-full/sharing
   conflicts and interrupted receipt cleanup. Failed queue saves must retain
   composer text; accepted queue files must survive history failure/restart.
   Verify real NTFS atomic replacement/sharing behavior, not just the harness.
4. Try second launches while the first instance is starting, hidden, busy and
   deliberately unresponsive in the fixture. Reveal the first when possible;
   never open a second writer. Exit/update must prove the running image stopped
   before replacement; retain existing Hub/UAC behavior.
5. Tab to **Open shared Notes fallback**, activate it, and cancel/fail browser
   launch. Verify it opens only the fixed shared document and never transfers,
   sends or clears text/queue. Verify screen-reader/focus/scale and status text
   at common DPI/work-area sizes; synthetic source checks are not accessibility
   or appearance acceptance.
6. Close/reopen the watcher with Hub present/absent. New generic wait should
   request one native visual notification; sound remains default-off/opt-in.
   Check Explorer restart/Focus Assist honestly. No sign-in task/service or
   continued delivery/notification after explicit Exit is promised.

Native Windows UI/thread/WinHTTP/NTFS behavior, the Windows receiver lock path,
owner-device/public-network delivery and real power-loss recovery remain OPEN.
Physical Print Screen/Snipping, genuine microphone direction, LEDs/mapping,
Balance/Steady, Tray audits and processed preview remain separate queued work.
