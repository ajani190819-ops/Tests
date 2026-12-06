# Agent Notes reliability and desktop acceptance

## Scope and invariants

The owner needs an editable composer while processing, with a clear Drive
fallback. Keep durable local **Queued**, receiver-persisted **Saved**, and an
actual-checkpoint **Read** separate. No log/owner-diagnosis prerequisite, new
sign-in behavior, stronger notification promise, elevation-policy change or
unattended-service guarantee. Existing manifests, startup/update stop gates,
opt-in sound and the owner-launched watcher remain in place.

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

The focused module contains 49 methods: seven local API, three real-process lock,
six architecture, five actual-C protocol and 28 actual-C reliability tests.
The harness compiles unmodified production function/header bodies with strict
C11 warnings; only Windows/filesystem/HTTP/thread/UI dependencies are synthetic.
It includes 25,000 deterministic parser-fuzz inputs/canaries, 64-note history-free
queues, restart boundaries, disk/write/flush/rename/delete faults, invalid/short
responses and local files, backoff, late submission, actual-exit collection,
read-save rollback, optional notifications, discovery and single-writer cases.

33 protocol/reliability scenarios also run under AddressSanitizer and UBSan,
with leak detection and recorded production-source hashes. Three actual old-code
replays expose failed queue/history ownership and a permanently queued orphan;
a fourth reproduces an abruptly terminated receiver's permanent PID-sentinel
lock. These are regression demonstrations, not owner-device observations.
A first 67-case mutation pass found an unprotected generic-outage loop; adding
an independent 503 replay (separate from 429 backoff) caught it on rerun. No
survivor was deleted or relabeled as a success.

Build and normal checks exercise both dependency states. The full registry,
public download and CI results must be recorded from the final verified commit,
not borrowed from the earlier 1658-case capture-key release. The Notes refactor
does not change Lighting/Hub/Guard/Weather behavior or certify their hardware.

## Verified software record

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
