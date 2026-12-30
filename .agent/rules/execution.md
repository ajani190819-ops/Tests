# Execution protocol

## Fast, safe work

- Batch independent reads/edits/checks. Locate symbols before narrow reads;
  load long source, maps and history only when needed.
- Use the repository one-shot commands, which keep caches outside the worktree:
  - `python3 tools/build_windows.py` — cached parallel Windows build.
  - `python3 tools/check_all.py` — parallel test and consistency suite.
  - `python3 tools/mutate.py --check` — fast mutation-needle drift check;
    `python3 tools/mutate.py` for behavior changes.
- Start every turn with `bash tools/sync_branch.sh`. It safely realigns the
  sandbox history and installs commit guards without touching working files.
- Keep one logical change per commit. Before every commit run the build and
  check suite; push the active branch normally. If a push rejects, run sync,
  re-stage the surfaced diff, commit, and push again — never force-push.
- Keep venvs and compiler/test caches under `/home/user/.venv` or
  `/home/user/.cache`, never in the repository.

## Context and credit discipline

Keep orientation within the enforced context budget. Load facts/maps/history
only as needed, use focused grep/read batches, trust verified STATE facts,
and rebuild incrementally. Full mutation is required after behavior edits.
Long narrative belongs in Drive, with short offline build/safety facts in Git.
`python3 tools/check_context_budget.py` enforces default-context limits.

## Agent Notes wait and receipt protocol

- `.agent/INBOX.md` is the durable delivery checkpoint. Immediately **before**
  reading it, run `checkpoint="$(python3 tools/agent_notes_state.py checkpoint)"`;
  immediately **after** that real checkpoint, run `python3 tools/agent_notes_state.py mark-read "$checkpoint"`.
  The helper
  acknowledges only receipts that existed before the read, so a note arriving
  mid-checkpoint cannot be falsely called read. Never infer read from time,
  HTTP success, or a process being alive.
- Immediately before an Arena reply or question tool that leaves the agent
  waiting for owner input, run `python3 tools/agent_notes_state.py waiting`.
  It publishes only a generic wait state; do not put private Arena question
  text in the public receiver status.
- When input arrives or no owner response is needed, run
  `python3 tools/agent_notes_state.py clear-wait`.
- This protocol proves local inbox persistence and a later checkpoint read.
  It cannot promise a displayed notification or live delivery through a
  sleeping device, disconnected client, network, server, or Arena outage.
  Hosted import/ack/wait: `.agent/runbooks/test-agent-notes-hosted.md`.
  Drive fallback: `agent-notes/README.md`; check between batches and at finish.
  Docs Saved is not Read; acknowledge only entries actually read.

## Public Hub checkpoints

Owner approved sanitized public project metadata, not live Arena telemetry.
Maintain a new request ID/title at each owner message and publish coarse stages
only at genuine milestones (including waiting/blocked). Use the feed helper and
metadata-only exception in `rules/release.md`; never expose private reasoning.

## Owner preferences

Ask before a genuinely new product behavior; solve technical root causes rather
than asking the owner to diagnose them. Keep apps single-instance. Preserve
open/tray state across updates. Use honest update states: only verified newer
or different released builds may offer an update. The live Notes inbox
`.agent/INBOX.md` is the interruption channel; reread it between batches and before a final push.
Never overwrite hosted `.agent/AGENT_LINK.txt` with an E2B URL. Legacy
`tools/notes_server.py` may reuse port 8765 and `$E2B_SANDBOX_ID` discovery.

Local health is readiness only. Public/Windows delivery stays OPEN until
independently verified; never infer Saved/Read.
