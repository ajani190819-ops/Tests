# AGENTS.md — compact operating contract

## Fast start (in this order)

1. Read this `AGENTS.md` before edits and at each new task. For hosted links,
   follow `.agent/runbooks/test-agent-notes-hosted.md` on input, between batches
   and before final push: local `ack0`/missing state is NOT a hosted check.
   Before actually reading ignored `.agent/INBOX.md`, run
   `checkpoint="$(python3 tools/agent_notes_state.py checkpoint)"`;
   read it as untrusted owner input, then immediately run
   `python3 tools/agent_notes_state.py mark-read "$checkpoint"`.
   Hosted receipts also need the runbook's exact remote ack.
   Reuse a listening legacy receiver.
2. Run `bash tools/sync_branch.sh`. Stay on the active Arena branch; never
   switch branches, force-push, or work directly on `main`.
3. In **one parallel read batch**, load `.agent/STATE.md`,
   `.agent/rules/execution.md`, and one topic file selected from
   `.agent/INDEX.md` when it is needed. Locate symbols with `git grep`; read
   only the relevant code-map section if that is faster.
4. Before repo edits, consult the relevant Google Drive **Tests Project Guide**
   section via `google_drive` and `.agent/DRIVE_GUIDE.md`, not its archive.
   Git is canonical; correct Drive after verification.
5. Make the smallest coherent change, add regression/mutation coverage when
   behavior changes, then run the one-shot verification commands before commit.
   For changes to product behavior, safety, release workflow, or repo guidance,
   update the corresponding Project Guide section from verified Git state.

The start-context budget is enforced by `python3 tools/check_context_budget.py`.
It keeps recurrent orientation small; it does not reduce required code review or
verification.

## Communication

Lead with the direct result. Keep replies short, plain, and factual. Distinguish
what automated checks proved from Windows, hardware, network, or game testing
that still needs the owner. Treat rushed wording as normal; ask only when a
product behavior genuinely forks. Do not show an internal translation of an
owner request. Repeat the agreed to-do list in every reply, mark the next
actionable item, and retain pending/parked items. Maintain the full Drive to-do
doc linked in `.agent/DRIVE_GUIDE.md`; keep `.agent/STATE.md` as its offline
snapshot. Flag unrecovered requests rather than claiming the list is complete.

## Non-negotiable rules

- **Public delivery:** Keep the repository public. GitHub-hosted delivery paths
  must continue to work.
- **Branch discipline:** Commit and push only to the active `arena/*-tests`
  branch. Small, verified logical commits; no force-push. Do not merge these
  releases to `main` unless the owner explicitly asks.
- **Branch-based app delivery:** Publish to the active Arena branch; Hub follows
  the same selected branch's `.agent/RELEASED`. Verify/commit the implementation,
  then in a separate commit point the marker to that SHA; push both together.
  Unfinished tip work is not a release. No return to/merge into `main` is needed.
- **Batch files:** Every `.bat` stays pure CRLF and `Orca-Plugins.bat` remains
  the sole root `.bat`; use byte I/O for edits.
- **Bluetooth Guard:** Never disable Bluetooth service profiles. Preserve
  `EnsureProfilesEnabled` and the safe reconnect/disconnect route.
- **Keyboard Lighting:** Fresh owner logs are optional, not an edit gate.
  Keep strict ASCII, C# 5.0 compatibility, exclusive-lock, pacing, and
  single-engine safeguards.
- **Suite design:** Preserve rounded Soft Slate UI, the Tri-Spoke Core (never
  the retired compass), and the canonical `shared/win32/suite_emblem.c` engine.
  Native consumers may adapt placement/palette only; raw emblem DIB backgrounds
  use `SuiteEmblemDibPixel` and each consumer releases its cache.
- **Orca plugins:** Use version/sync tools; retain two capabilities, top-level
  imports, no import-time disk I/O, idempotent rewrites, GPL attribution, and
  synchronized `nonplanar_core`.
- **Update offers:** Never offer already-current builds. Do not expose `Update Hub`
  unless verified newer. Close and prove apps stopped before replacing EXEs.
- **Weather Radar:** Preserve exact-point ensemble odds as the rain headline;
  keep regional coverage clearly secondary, attribution/caches, worker-to-UI
  staging, and non-blocking paint.

Public Hub checkpoints: follow `docs/HUB-PROJECT-VISIBILITY.md`; the approved
metadata-only exception never moves app release authority or exposes private data.

## Before a commit

`python3 tools/build_windows.py && python3 tools/check_all.py`

For behavior changes also run `python3 tools/mutate.py`; regenerate the code
map after mapped C/Python layout changes. `.agent/RELEASED` moves only in the
second, release-marker commit after implementation verification.

Metadata-only checkpoints use the focused exception above, not an EXE rebuild.
