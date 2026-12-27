# Agent Notes

Write a note while the agent is processing, without waiting for network work to
finish. The composer opens and receives focus before discovery/delivery starts;
you can keep editing or send the next note while one background job runs.
**Plain Enter adds a line; Ctrl+Enter sends from the editor.** The Send button
first saves the complete note on this PC. It clears the editor only after that
local save succeeds. A local write error leaves the text in place.

## Queued, Saved and Read are different

- **Queued:** the immutable local outbox still owns the note. Network failure,
  an unavailable session, a short reply, or an invalid receipt does not delete
  it. Retry is automatic while the owner-launched app is running. An unapproved
  hosted connection also keeps every note queued locally.
- **Saved:** the paired hosted receiver committed the complete note to its
  private database, or the legacy bridge flushed its live `.agent/INBOX.md`,
  and returned a validated opaque receipt. The client flushes
  an independent per-note receipt before removing the outbox source. Saved is
  **not** proof that the agent has read it.
- **Read:** the agent took a receipt snapshot before a required inbox checkpoint,
  actually read that inbox, and explicitly acknowledged that earlier snapshot.
  HTTP success, elapsed time, a running process, or a Docs save never means Read.

Recent activity is a short view, not the delivery queue: older queued notes can
still deliver after the view rolls over or its own save fails. Receipt proof
survives restart and interrupted cleanup without reposting an already-saved note
to another receiver. Corrupt/unreadable sources and proofs are preserved rather
than truncated or silently discarded; an older row with no receipt is Unverified.
Append a correction as a new note rather than changing one already delivered.

Storage stays in `%LOCALAPPDATA%\AgentNotes\`: `config.ini`, `history.txt`,
`outbox\` and `receipts\`. Queue, history and receipt publication use complete
UTF-8 writes, a flush and same-filesystem atomic replacement. New queue keys
cannot replace an existing note or its interrupted staging file. Do not clear
these folders to resolve a delivery problem. A second starting/hung/windowless
instance is not allowed to open another writer. The composer accepts 4,000
UTF-16 code units; older queue files up to the receiver's 64,000-byte limit are
sent whole, never shortened to fit. `connection.key` is a random per-install
capability saved completely before use under the user's LocalAppData permissions.
It is not a database/service key. An unreadable/corrupt existing key is preserved,
not silently replaced. Never post that file or reset local storage as a fix.

## Session discovery, retries and fallback

The hosted service needs one-time device approval: the app shows a 12-character
pairing code in its status line. Send that code in the Arena conversation; the
agent approves that specific pending connection through the enabled Supabase
connector. No URL, password, database key or Supabase software installation is
needed on the PC. Codes expire after 20 minutes; the running app can obtain a
new code without changing queued notes. Pairing survives app restarts unless
revoked; it does not prove any note was Saved or Read. Device capabilities are
sent only to the exact pinned HTTPS service/status/note/receipt paths, never
GitHub discovery, old session hosts or redirects. The service has no public
inbox listing, approval or Read-ack endpoint.

The app automatically discovers `.agent/AGENT_LINK.txt` on the Hub-selected
branch about once a minute, validates a replacement receiver's health, and
retains a last-known address for recovery. There is no URL setup field. One
snapshot worker owns network work; UI/history/preferences remain on the UI
thread. Each job has a small delivery/read-query batch, finite WinHTTP timeouts
and a cooperative budget. A down receiver stops the delivery batch after its
first transport failure; HTTP 429 pauses posts for at least a minute. The
30-second cooperative budget is **not** a hard per-job or shutdown deadline.

WinHTTP uses Windows' automatic per-user/system proxy selection and failover,
not just the older machine-only WinHTTP proxy setting. The app does not change
proxy settings, retry through a forced direct connection, or relax certificate
checks. The delivery header identifies the failed stage (Hub branch, session
discovery, receiver health/status, or note delivery) and preserves its HTTP or
Windows error code. Discovery errors survive the one-minute throttle; HTTP 429
remains visible during its backoff. A new successful check clears stale errors.
Previously Saved activity is not displayed as proof the receiver is online now.
These transport corrections do not establish the cause of the owner's reported
connection failure or prove delivery from that PC.

**Open shared Notes fallback** is a separate, keyboard-accessible browser action
below recent activity. It opens the authorized [Agent Notes - Tests repo](https://docs.google.com/document/d/1XRzQ4yhq2slvH1E2r2t9c7uK-vGcI1EBAxQOmSZArN8/edit)
document; it does not send, copy, upload or clear your draft or outbox. Copy the
text yourself if needed and append a new entry **at the bottom**:

```text
[NEW]
Your request or correction
[END]
```

Use `[URGENT]` for changed priority. Leave previous entries intact; append a
correction rather than editing an entry already acknowledged. The agent checks
this document at task start, between work batches, during long background
verification, and before publishing. Only an explicit `[READ]` acknowledgement
identifying the entry actually read means Read; it does not mean implemented.
Docs Saved is not Read. A blocking tool cannot be interrupted instantly. There
is no promise of continuous polling while the agent is idle or after the
session ends; use the Arena conversation to wake a new turn.

## Waiting alerts and receiver recovery

Closing the window keeps the owner-launched notification-area watcher running;
tray **Exit** stops it. A new generic waiting-for-owner-input event requests a
standard Windows visual alert once. Sound is a persistent, opt-in tray option,
default **off**. No custom audio engine, Run key, sign-in task or service is
created. Windows notification policy/Focus Assist may suppress an alert.

The published hosted receiver is separate from Arena's session preview.
Its private database, explicit agent checkpoint import/ack, generic four-hour
waiting-state lease and test/deployment procedure are documented in
[the hosted receiver runbook](../.agent/runbooks/test-agent-notes-hosted.md).
An agent must import an unread snapshot, take/read/ack the local checkpoint,
then acknowledge only those earlier remote receipts. Receiving a database row
or returning HTTP 200 is never an automatic Read. The agent is not woken by this
service; active-work checks and Arena chat are still necessary. Supabase Free
plan pausing, quotas or outages can delay delivery; no always-on guarantee or
paid upgrade is implied. Original client queues and durable proofs remain the
recovery source. Old Saved proofs are never reposted just because receivers change.

For the legacy session bridge only, the agent reuses a healthy port 8765 receiver, or starts
`python3 -u tools/notes_server.py 8765` with the background process tool. It
checks `/health`, refreshes `.agent/AGENT_LINK.txt` from the actual
`E2B_SANDBOX_ID` only for a legacy link (never overwrite a hosted link), and publishes that file under the normal verified-commit
rules. The receiver stages and flushes a complete inbox replacement under a
cross-process lock before returning Saved. Its persistent lock file is not an
"already running" flag: OS ownership releases after a receiver dies. Do not
unlink it while receiver/checkpoint processes are using it. When upgrading from
the older PID-sentinel implementation, stop the old receiver before starting
the new one so the two locking schemes never run together.

A localhost HTTP 200 is only local readiness. Independently check the published
GitHub discovery file and public `/health` and `/status` before claiming public
reachability. If those checks are unavailable/fail, or the Windows client still
reports Queued/unverified, leave delivery acceptance OPEN; do not clear its
queue, invent Read receipts, or replace the active receiver with duplicates.

The maintainer's isolated native WinHTTP/INI kit is
`tools/test_agent_notes_windows.py` (preinstalled Windows Python +
`ziglang==0.17.1`). It uses a disposable profile and memory-only loopback server,
not the installed app or real notes. Its optional explicit `--probe-branch`
performs only public discovery/health/status GETs, never note POSTs. The Notes
CI gate/probe follows the same boundary. A passing remote native fixture or
public probe is still not delivery acceptance on the owner's PC.

The hosted service passed a synthetic live HTTPS Saved/Read round trip,
including unapproved refusal, stable-key retry, conflict rejection and revoked
receipt refusal. The agent actually read and acknowledged the earlier test
checkpoint. Temporary operator-only test resources were removed. This does
**not** prove delivery from the owner's PC or native Windows acceptance. Sleeping or
disconnected devices, a closed app, network/server outages and an ended Arena
session can delay delivery and reading. No unattended-service guarantee is made.
Maintainer checks and the remaining Windows acceptance plan are in
[the Notes runbook](../.agent/runbooks/test-agent-notes.md). The [documentation
archive](https://docs.google.com/document/d/1XTRAFNzKzrKLyo5BrGinvtbg-RQoNAymHIWEg6Ba7io/edit?usp=drivesdk)
preserves the earlier narrative; Git is canonical.

## Ordinary launch without blanket administrator rights

The explicit UAC repair accompanying Hub 2.8.77 makes Notes `asInvoker` with
`uiAccess=false`: per-user storage and HTTPS do not require administrator
consent merely to open the composer. Hub uses the actual running Notes token
for update stop, elevating only to stop a verified old/explicitly elevated
instance. Unknown tokens fail closed; stopped-image gates remain unchanged.
The show-only admission below is retained for elevated compatibility, not
widened or used to issue commands. No queue/draft/history/receipt/key migration,
startup, sound, hosted deployment or new pairing. Installed acceptance remains
open; [suite scope and checks](../.agent/runbooks/test-suite-uac.md).

## Hub Open follow-up

The update accompanying Hub 2.8.76 adds an app-owned, show-only Hub reopen
handler. It reveals the existing Notes window or active dialog on its own UI
and recovers wholly offscreen normal placement, without moving connected,
partly visible or maximized windows. Requests expire and yield to newer input.
The older async reveal remains a compatibility fallback. Hub 2.8.76 or newer
provides this request; the admission correction below changes only Notes' EXE.
If that Hub is installed, update only Notes normally through the current branch;
no queue reset, resend or new pairing is needed.
That subsequent reveal-admission correction retained Notes' then-existing
`requireAdministrator` manifest and Hub's `asInvoker` manifest. Notes now allows
only `Tests.Suite.RevealWindow.v1` on its own main window with
`ChangeWindowMessageFilterEx`; otherwise Windows UIPI can block Hub's request.
This is a per-window, show-only exception, not a process-wide permission or a
command/data channel. Registration/admission failure retains the bounded older
route; no elevation retry, restart or second instance is added. Freshness is a
focus guard, not sender authentication. No capture shortcut/settings change.

The earlier release description incorrectly called both apps `asInvoker` and
its harness pre-enabled Notes delivery without executing Notes' `WM_CREATE`.
The corrected harness executes all three real child creation bodies, including
failed registration/admission and blocked foreign show. Delivery, drafts,
history, credentials, startup and notification preferences are unchanged.
Production-code Win32 I/O replays are not owner-desktop or Snipping acceptance.
