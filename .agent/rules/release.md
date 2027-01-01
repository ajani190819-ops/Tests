# Verification & release playbook

> Split from `AGENTS.md`. Read this before committing and when bumping an
> Orca plugin version.

## Active Arena branch delivery

- Do implementation and release-marker work only on the current `arena/*-tests`
  branch. Push explicitly to that branch; never switch branches, force-push, or
  merge/publish the work to `main` unless the owner explicitly asks. The owner
  selects the active branch in Project Hub for branch-specific updates, so
  delivery does not require merging to `main`.
- After a verified release, update the relevant release context in the Google
  Drive Project Guide as required by `.agent/DRIVE_GUIDE.md`. Git's release
  markers remain authoritative for the exact SHA and version.

## Verification & Release Playbook

Run before every commit:
```bash
python3 tools/build_windows.py
python3 tools/check_all.py
```

When bumping an Orca plugin version:
1. Prepend `## <version> — YYYY-MM-DD` (starting with `*` bullets) to `plugins/<id>/CHANGELOG.md` and root `CHANGELOG.md`.
2. Run:
   ```bash
   python3 tools/bump_version.py <plugin-id> <version>
   python3 tools/sync_engine.py
   python3 tools/sync_changelog.py
   python3 tools/dump_default_config.py
   python3 tools/check_all.py
   ```

## Released marker (update-nag protocol)

`.agent/RELEASED` is the release record. Two lines: `commit=<sha>` naming the
commit that holds FINISHED work, and `hub=<version>` matching the HUB_VERSION
that ships with it. The hub and the lighting tray read ONLY this file from the
branch tip; app-version probes and all app downloads resolve the commit it
blesses, so half-finished work is invisible and the owner is nudged once per
task, not once per save.

Agent obligations, every turn:
1. Commit the work first. Read its full sha.
2. In a SECOND commit, set `.agent/RELEASED` to `commit=<that sha>` and
   `hub=<current HUB_VERSION>`. Never point the marker at a commit that is not
   on the branch and fully verified.
3. Push app changes once, after the marker commit. A mid-turn app push is
   allowed only as crash recovery and counts as one accepted nag. The separately
   approved inert project metadata exception below never publishes app work.
4. Never push app changes immediately before an ask_user pause: the pause is
   not task completion, and the marker must not move. The metadata-only exception
   may publish a generic waiting checkpoint without revealing private questions.
5. Bump HUB_VERSION and HUB_VERSION_W together when the hub itself changes,
   and put the new version in the marker's `hub=` line in the same turn.

The test `test_hub_and_tray_only_consume_released_work` compares `hub=` to the
immutable source named by the marker (or a non-leading candidate in a shallow
checkout). Candidate source may be newer while the old release stays current.

## Public project checkpoints (owner-approved exception)

The reviewed `project-hub/data/project-feed.json` and generated `.tsv` may be
committed/pushed alone on the active branch at real work checkpoints, after
`tools/hub_project_feed.py --check` and `tests.test_hub_project` pass. No source,
EXE, version, marker or unfinished implementation commit may accompany such a
push. Hub reads only this inert feed outside RELEASED; no status entry has
install, permission, completion-approval or remote prompt-start authority.
The publisher never commits/pushes or imports chat/Drive automatically. Keep
publication times explicit and user-facing summaries sanitized; no private
reasoning, owner evidence or credentials. See `docs/HUB-PROJECT-VISIBILITY.md`.
