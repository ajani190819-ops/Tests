# Agent Notes

Agent Notes is the direct, durable companion channel for the active Arena
session. It automatically discovers `.agent/AGENT_LINK.txt`, preserves unsent
notes in `%LOCALAPPDATA%\AgentNotes\outbox`, and reports two distinct states:
**Saved** only after the API bridge persisted the live `.agent/INBOX.md` write,
then **Read** only after the agent's required inbox checkpoint. The receiver is
an API bridge, not a second browser-based notes page; the native app remains
the owner-facing delivery UI.

While the app is running, closing its window keeps a notification-area watcher
alive. It shows a native visual Windows alert when the agent publishes a generic
waiting-for-owner-input state. Sound is a persistent, opt-in tray-menu setting
defaulting **off**; no custom audio engine, task, service, or run-at-sign-in
registration is created. Use the tray **Exit** command to stop the watcher.

## Live-session recovery and Drive fallback

At task start the agent reuses an existing port 8765 receiver, or starts
`python3 -u tools/notes_server.py 8765` with the background process tool. It
checks `/health`, refreshes `.agent/AGENT_LINK.txt` from the actual
`E2B_SANDBOX_ID`, and publishes that file on the active branch under the normal
verified-commit rules. A local health/receipt test is not owner-device delivery
proof. Discovery polls the Hub-selected branch about once a minute; the last
session's URL cannot be assumed live after a sandbox change. Never clear the
owner's outbox, treat HTTP success as Read, or launch Notes at sign-in.

The owner also authorizes [Agent Notes - Tests repo](https://docs.google.com/document/d/1XRzQ4yhq2slvH1E2r2t9c7uK-vGcI1EBAxQOmSZArN8/edit)
as a Drive fallback. Append a new entry **at the bottom**:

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
A Docs save, an API receiver, or a running test is not a read acknowledgement.
A blocking tool cannot be interrupted instantly. There is no promise of
continuous polling while the agent is idle or after the session ends. Use the
Arena conversation for anything that must wake a new turn. This fallback
supersedes the old guide/archive-only Notes restriction; it does not replace
the direct app's separate Queued / Saved / Read receipts.

The full pre-migration narrative and history are preserved in the [Tests
Repository Documentation Archive](https://docs.google.com/document/d/1XTRAFNzKzrKLyo5BrGinvtbg-RQoNAymHIWEg6Ba7io/edit?usp=drivesdk). Git retains
only material required to build, run, test, release, or recover the project
offline.
