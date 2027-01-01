# Hub project visibility

Owner choices (2026-11-16): public sanitized checkpoints, a suite-wide Updates
timeline with app filters, and simple local plan editing/reordering. This
increment follows `UI_STYLE_GUIDE.md` and retains all 20 established task IDs.
The full historical Master To-Do List remains linked from `.agent/DRIVE_GUIDE.md`;
this is a compact mirror, not a replacement or a claim of reconciled completeness.

## Visible contract

- A rounded checkpoint strip above **General apps** shows the current request,
  stage, approximate checkpoint percentage and publication time. **Updates** and
  **Project plan** open one resizable, single-instance owned window. Clicking the
  strip opens the request's completed steps, last action and next action.
- **Updates** follows the reference's date/version list and separate scrollable
  Added / Changed / Fixed groups, with mint / sky / amber accents. Filter by app;
  every release labels its delivery state. History is curated from verified
  records; old unknown dates, versions or native outcomes are not invented.
- **Project plan** supports search, category/status filters, stable IDs, and
  expandable details. Software delivery is distinct from owner/native/hardware
  acceptance. Paused, parked, deferred and reconciliation-open work stays visible.
- Local ordering, pins and draft requests belong only to this Windows user and
  selected branch. They never change the public queue, approval, completion,
  device consent, startup, credentials or app configuration. Drafts are explicitly
  not sent/approved/started. **Copy request** puts reviewed plain text on the
  clipboard; the owner pastes it into Arena. No supported remote Arena turn-start
  interface is available here. No new backend, write token, hosted Notes retry,
  deployment or automatic prompt submission is introduced.

## Priority ordering and project-view cleanup (2.8.84)

Owner confirmed one manual priority order across categories. Categories are
labels/filters, not movement barriers. Pinned items form a separate top section;
only the explicit Pin/Unpin action changes pin state. Existing local files keep
their pins, ranks and drafts; equal ranks use stable IDs until a real move
normalizes that section. Reset local priority and pins (under More) preserves
drafts and returns to the published default order. Nothing edits shared priority.

Arrows, Ctrl+Up/Down, the row context menu and drag grips use one **insertion**
rule, not a pairwise rank swap. Up inserts before the preceding visible item;
Down inserts after the next visible item in the same pin section. A drop uses
the upper/lower half of its target row. With any search/category/status filter,
the item is inserted beside that visible anchor in the full local order; every
other item, including hidden items, retains its relative order. This is not a
hidden-row swap or an independent order per filter. Priority numbers refer to
the full order and can therefore have gaps in a filtered view.

The sky insertion mark, drag threshold and edge auto-scroll are previews only.
Release inside the list to save; no-op/cross-pin/outside drops do not write.
Esc cancels an armed drag before a second Esc closes the view. Capture/focus
loss, page/filter/size/DPI changes, a changed branch/revision or a read-only
local file cancels safely. Ordinary clicks and native keyboard selection remain
native. Stable selected/top-row IDs and detail scroll survive reorder/refresh
where the item remains present. Disk-first checked saves keep the old view on
failure; unsupported files are preserved, not reset or overwritten. A full
retained preference table refuses unavailable moves without partial edits.

Cleanup is confined to **Project plan, Updates and Current request**: contextual
headings, quieter metadata, a wider plan list, one compact primary toolbar,
secondary Rename/Remove/Reset actions in **More**, and a distinct Copy request
action. Right-click/Shift+F10 and the existing buttons/shortcuts remain keyboard
alternatives to dragging. No main-catalogue, settings, startup, branding or
Tri-Spoke engine change is included. Installed accessibility/visual acceptance
remains separate from the software and isolated native fixtures.

## Data and trust boundary

`project-hub/data/project-feed.json` is the reviewed public authoring source.
`tools/hub_project_feed.py` validates it and produces the bounded UTF-8 TSV
transport. Both are public. No raw chat, private reasoning, owner evidence,
credentials, personal paths, logs or automatic workspace/Drive export belongs in
these files. Only deliberate user-facing titles, checkpoint summaries and
last/next actions are published. Automated format validation is not a privacy
review. Git and the release marker remain authoritative for software delivery;
Drive remains the extensive readable planning history.

Hub fetches only this small data feed from the selected branch, independently
of binary update checks. The strict schema has no executable commands, URLs to
follow, arbitrary paths or update authority. No feed entry launches software,
marks a message read, grants permission, changes `.agent/RELEASED`, starts work
or proves acceptance. Newer public metadata does not make branch-tip binaries
installable. The released fallback is embedded for offline first launch; cached
snapshots retain their publication time and selected-branch identity.

Checkpoint percentages represent completed work stages, never elapsed time or
continuous telemetry. A request can be waiting or blocked at any checkpoint.
After a long silence the display says the checkpoint is old; successful polling
alone does not make an old checkpoint current. Offline, invalid, unsupported,
wrong-branch and out-of-order feeds preserve the last valid snapshot with a clear
source/freshness label. A branch switch cannot display the previous branch's
request as current. A failed or truncated response never partially replaces data.

## Shared presentation shell (3.0.1)

Current request, Updates and Project plan now occupy the same retained child
page under **Projects / reports** in the main Hub. Home strip actions, F6,
Ctrl+U and Ctrl+P select that page/view; native More/context menus and manual
Copy request are unchanged. Switching top pages does not clear filters/details,
local priority/pins/drafts or move hidden items. Escape cancels a drag/dropdown
first, otherwise returns Home instead of destroying a separate project window.
The shell viewport handles narrow/high-DPI reachability; prompts use the root
owner. Feed parsing/cache/publication, one global order and disk-first saves
are unchanged. This is a presentation chunk, not complete app integration.
[Shell checks](../.agent/runbooks/test-hub-shell.md).

## Publication workflow

1. Maintain only the reviewed public JSON source. Use the checkpoint command for
   explicit public last/next summaries; stages are coarse and documented by the
   tool. New owner requests get a new request ID; never replay an old completion
   as progress on a different message.
2. Validate/regenerate/check the transport with `python3 tools/hub_project_feed.py`
   and `python3 tools/hub_project_feed.py --check`. Do not edit the TSV by hand.
3. A **metadata-only checkpoint** may commit/push only these two data files on
   the current Arena branch after the focused feed tests. This owner-approved
   exception does not change source/EXEs, version or the release marker, and
   must not include unfinished implementation commits. The tool does not commit,
   push or publish automatically. Do not use the exception for code or releases.
4. Application changes still require the full build, checks and mutation gates,
   then the normal separate release-marker commit. The first release installs
   this capability; older Hub versions cannot show its new progress UI.
   Metadata-only publication uses `python3 -m unittest -q tests.test_hub_project`
   and the transport `--check`, not an EXE rebuild. Do not restage an application
   merely to embed a later checkpoint: the released fallback intentionally keeps
   its release-time snapshot until a normal future app release. Online/cache data
   can finish publication/CI/documentation milestones independently of that older
   fallback without changing the version or offering another application update.
5. Keep Guide/Master and the compact Git status aligned at completed milestones;
   never silently drop stable IDs, history, approvals or unreconciled requests.

## Verification boundary

Production-C parser/state/order/overlay runtime tests, extracted transport and
worker replay with fake OS boundaries, UI integration contracts, Windows
cross-compilation and full mutation execution cover software behavior. The
40-scenario real-control/local-file Windows fixture is invoked by CI; local
compile-only results are never execution. [Procedures and current evidence](../.agent/runbooks/test-hub-project-visibility.md). They do
not establish installed Windows layout, screen-reader behavior, online refresh,
physical PrintScreen, driver/LED/mic results or owner acceptance. Native visual,
keyboard, DPI, resize, offline/reconnect and upgrade acceptance remain explicit.
