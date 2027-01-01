# Orca plugin roadmap

Current releases: plugins: Undahang **0.0.58** and Unlayered Infill **0.4.13**, with the package names kept version-free.
Capability names, module/storage paths and G-code stamp prefixes stay stable.

| Plugin | Current state |
| --- | --- |
| Unlayered Infill | 0.4.13. Unchanged. Owner now confirms the reported Save issue fixed; no new cause or all-scope matrix claimed. Config changelogs and engine/defaults retained. |
| Undahang | 0.0.58. Owner-confirmed Save resolution. Fan default/fallbacks explicitly 0.5 and independent S127 code cap retained. Wall safeguards retained; no new physical/curl acceptance. |
| Wave Overhangs Geometry | Archived, not a new development target. |

## Current priority reconciliation

Automatic current-slice preview without manual export remains selected, with
native Preview preferred and a separate viewer acceptable, but the supported
final-output handoff is BLOCKED. Planning-first is complete; the owner authorized
[Hub v3 shared controls](HUB-CONTROLS.md), backed by existing independent engines.
Worker/capture and physical LED/Bar/face work
is mostly owner-handled/nonblocking. Balance/Steady/manual backups and independent
Lighting Tray follow-up is deferred, not done. None is a mandatory preview or
neural prerequisite. Genuine microphone direction remains capability- and
separately-consent-gated. Neural work remains unstarted. Four app-control adapters are delivered in Hub3.0.0. The corrected one-window
shell is implemented in3.0.1; NEXT actual Notes composer/queue and
further normal app interfaces. Shell plus partial adapters is not completed
integration. Repeated UAC remains OPEN; private/privileged and host-specific
work still respects the existing owners and safe APIs. No training, sensitive input activation or process
merger is introduced. Existing engines and native fallbacks stay intact.
All20 stable parent IDs/history remain; missing-request reconciliation OPEN,
icons/renumbering PAUSED, ORCA-04/05 PARKED and PLAN-02 optimization DEFERRED.
[Full current plan](REMAINING-WORK-REPORT.md#current-priority-reconciliation).

## Approved first pass — settings and setup only

The owner explicitly selected settings/setup for both plugins, **all controls
visible** in labelled groups, and exact approved **process** diffs with no
preset autosave. A separate decision keeps **printer/filament read-only**;
relative E stays advisory because it belongs to the printer profile. No
Simple/Advanced hiding, inspector or toolpath experiments in this pass.
Implementation and compatibility details: [settings/setup](ORCA-SETTINGS-SETUP.md).
Both plugins now show their installed version and three recent changelog entries
in **Plugins → Config → Changelog — recent changes**, generated from their own
Markdown logs. Native Orca Changelog remains cloud-backed for local `.py`
installs; this supported Config route does not claim to fill that separate tab.

The owner previously approved the menus, then reported **Save does not save**.
Orca's scripts-only iframe blocks form submission before the old handler.
Save now uses a plain button/click; corrected actual-click regressions and
headless-Chromium checks with unmodified pinned host JavaScript pass for all
four pages in both scopes. Browser backing storage is simulated, not native
Orca persistence or export/print acceptance. The earlier synthetic-submit
checks did not expose this bug. The owner subsequently reported **Save still
fails**, so browser doubles were not treated as installed acceptance.
At the owner's request, Undahang 0.0.58 makes fan default/fallbacks explicitly
**0.5**. The existing code-level S127 ceiling needs no successful settings
save; actual temporary-file exports with refused/raising config saves pass.
The owner then reopened the inert **File → Plugins → Config (global)** Save
issue. Full pinned-parent Chromium replay passed with simulated native storage,
not a reproduced owner cause. The latest owner confirmation is **“the saving
issue is fixed.”** Save is resolved for the reported issue; cancel Config
screenshot/version collection. No new technical cause or all-scope matrix is
claimed; see [owner confirmation](ORCA-SETTINGS-SETUP.md#owner-confirmed-save-resolution).
Preset overrides still need a manual preset save, separate from that global
report. The owner now requests a ground-up Prism **brightness rebuild** because
prior attempts had no observable effect, and reopens **Balance/Steady Colours
restoration** (one or both revert on restart). Earlier broad preferences
approval is superseded, not the Orca Save resolution. The owner has since
confirmed the released M4 fix working and removed the fresh Lighting-log
prerequisite; logs are optional diagnostics, not an edit/release gate. At that stage Prism
colour flicker and saved-state/independent-Tray acceptance were current, separate
from automated checks. The earlier
Prism-first queue is superseded by the current priorities above. Renumbering
remains paused.
The owner confirms **Orca 2.5.2**, a custom modified-Ender-3 profile, **PLA at
205°C**, Auto fan and a **12 V fan**. New print feedback is an unsupported outer
strand before waves and upward-curling edges. The explicit ≤50% duty request
is implemented separately from the wall-order correction; curl's cause remains
unproven. The owner's supplied 0.0.53 output confirms a missed speed-segmented
wall before waves and S255 commands, not a trial of 0.0.54. Version 0.0.55 keeps
that wall intact across speed-only moves and preserves retract state at replay
handoffs. Its exact 14-move helper diagnostic and synthetic fresh-export
regressions pass; no fresh owner export/native trial or physical fix is claimed.
[Print safeguards and boundaries](../plugins/wave-overhangs/README.md#print-safeguards).
No printer/filament profile or nozzle-temperature change is included.
Existing ORCA-01/02/03 current-use approvals remain.
ORCA-04 wake/seam and ORCA-05 curved-boundary research stay **PARKED** until
explicitly selected. Further PLAN-02 optimization stays **DEFERRED**. PLAN-01
tracks this increment; further additions require owner questions/approval.

### Processed G-code preview — feasibility review

The owner asks to avoid manually exporting and reopening G-code just to see
the plugin changes. Native Preview is preferred without another menu; a
separate viewer is acceptable if necessary, but no integration is delivered.
This is not approval for a fork, brand spoofing or adaptive toolpath changes.
Series renumbering is paused (0.0.x retained; Infill remains independent).

- In refreshed **v2.5.2** source (owner-confirmed host version),
  [background slicing](https://github.com/OrcaSlicer/OrcaSlicer/blob/v2.5.2/src/slic3r/GUI/BackgroundSlicingProcess.cpp#L282-L304)
  already runs post-processing and reloads the processed moves into its preview
  for **Bambu-vendor printer profiles**. This conditional source path is not
  proof of execution on the owner's custom modified-Ender-3 profile.
- The non-Bambu
  [export path](https://github.com/OrcaSlicer/OrcaSlicer/blob/v2.5.2/src/slic3r/GUI/BackgroundSlicingProcess.cpp#L858-L871)
  post-processes a separate copy while preview keeps the original memory-mapped
  file and its line offsets. Never overwrite that mapped original as a shortcut.
- Reviewed [Python application bindings](https://github.com/OrcaSlicer/OrcaSlicer/blob/v2.5.2/src/slic3r/plugin/host/PluginHostApp.cpp#L154-L189)
  expose project/model inspection and **3MF** copy export, not G-code export,
  native preview reload or toolpath-result injection.
  [Docked HTML panels](https://github.com/OrcaSlicer/OrcaSlicer/blob/v2.5.2/src/slic3r/plugin/host/PluginHostUi.cpp#L730-L753)
  can host a separate viewer; that alone does not obtain current processed
  G-code or replace the built-in 3D preview. These three binding files and the
  background-slicing source match the earlier v2.5.1/date-bounded-main review
  (`5841f9652d2fb2ab437797850829c19f3191efaf`). The fresh comparison covers these
  four files, not every 2.5.2 API.
- Both shipped plugins use `psGCodePostProcess`. The reviewed
  [post-processor](https://github.com/OrcaSlicer/OrcaSlicer/blob/v2.5.2/src/slic3r/GUI/PostProcessor.cpp#L266-L340)
  dispatches that seam for the selected slicing-pipeline capabilities.
  [`GCodeExportFinished`](https://github.com/OrcaSlicer/OrcaSlicer/blob/v2.5.2/src/libslic3r/GCode.cpp#L3116-L3127)
  fires before this post-processing call; it is not a final processed-output
  notification. A separate inspector still needs a reliable processed snapshot.
- **Next:** select a supported processed-output handoff for the confirmed
  custom-profile host. The reviewed bindings provide no native reload/export
  action; a separate viewer still needs real, current processed output.
  A one-click export/reload action is not promised through an absent API.
  No UI work in synchronous slicing/lifecycle callbacks, live-reference
  retention, printer-brand spoofing or audit/permission bypass is approved.

### Current-slice handoff review

**Selected target; implementation BLOCKED, not a delivered automatic preview.**
The current review fetched26 files from the owner-confirmed **Orca v2.5.2**:
all host-binding and slicing-pipeline binding files, Python interface/bridge,
background slicing, post-processing, G-code export and the two relevant demos.
The pinned release resolves to
`f92a7c065c5718b8ef1baac1cd704df2911238f4`. This is source-level API evidence,
not a run in the owner's Orca, and not a claim about every future host version.
No plugin or host source is changed by the review.

- The [background slicing branch](https://github.com/OrcaSlicer/OrcaSlicer/blob/v2.5.2/src/slic3r/GUI/BackgroundSlicingProcess.cpp#L282-L304)
  runs post-processing before preview reload only for `is_BBL_printer()`.
  The custom modified-Ender-3 profile must not be spoofed to enter that branch.
- The [non-Bambu finalizer](https://github.com/OrcaSlicer/OrcaSlicer/blob/v2.5.2/src/slic3r/GUI/BackgroundSlicingProcess.cpp#L853-L873)
  uses a separate `.pp` working copy on export, explicitly to avoid modifying
  the original mapped file and invalidating its move/line references.
- [The exposed Plater API](https://github.com/OrcaSlicer/OrcaSlicer/blob/v2.5.2/src/slic3r/plugin/host/PluginHostApp.cpp#L154-L189)
  has project inspection and `export_3mf_copy`, not current-G-code export,
  final-result access or native preview reload. Full slicing bindings expose
  geometry/configuration, not a read-only final processed toolpath result.
- [`GCodeExportFinished`](https://github.com/OrcaSlicer/OrcaSlicer/blob/v2.5.2/src/libslic3r/GCode.cpp#L3116-L3127)
  reports the base G-code export before the background caller runs the
  post-processors. Its path is therefore not a final-chain output handoff.
  [`SlicingPipelineContext.gcode_path`](https://github.com/OrcaSlicer/OrcaSlicer/blob/v2.5.2/src/slic3r/plugin/pluginTypes/slicingPipeline/SlicingPipelinePluginCapability.hpp#L19-L43)
  exists only at `psGCodePostProcess`; this still does not make that seam run
  on every ordinary custom-profile slice or prove later processors finished.
- A dock panel supplies presentation, not that missing result. Slicing-context
  references cannot outlive `execute(ctx)`; UI work on the synchronous slicing
  thread can deadlock. A filename, plugin stamp, last export or directory watch
  cannot establish current plate/revision identity and final chain order.

The implementation prerequisite is a **supported final processed-slice snapshot
handoff**, with reliable identity, completion/cancellation/invalidation and safe
UI dispatch, or an explicitly scoped upstream host change. No fork is approved.
Do not fill the gap with guessed method names, overwriting a host-mapped file,
manual-export automation, printer-profile changes, audit bypass, another plugin
capability or a simulator presented as the actual final current slice.
The existing [chosen-export viewer](PROCESSED-GCODE-PREVIEW.md) stays available
and partial; its parser/rendering checks do not close this host-integration item.

### Sequence and retained later proposals

| Priority | Proposed change | Value and boundary |
| --- | --- | --- |
| 1 — implemented | Settings forms for both plugins | All controls visible in labelled groups, with units, typed selects, numeric/auto inputs, schematics, clear global/preset scope, explicit save/restore, JSON fallback and user-value preservation. Custom HTML config UI was already supported; it is not a new host API. |
| 2 — implemented | Review-and-apply setup assistant | Explicit Script action reads prerequisites. Infill can offer only a confirmed process `enable_arc_fitting` on → off diff for its existing linear parser. Relative E is manual printer advice; Undahang needs no universal process fix. Leave edits unsaved, honor cancel/dirty state, reject stale approval, never rewire selection. Printer/filament remain read-only. |
| 3 | Analyze-only / before-after layer inspector | Reuse the existing Check setup Script capability for a docked or ordinary HTML report. Show actual changed/unchanged regions, skip reasons, resolved values, max lift and existing clearance estimates on a chosen exported file. A dry run must not rewrite the print file. A separate 2D layer view is feasible work to build, not a promise of native 3D preview integration or a collision-free print. |
| 4 | Opt-in adaptive experiments after visibility improves | Infill: reduce local wave amplitude where the existing clearance estimate warns, rather than only warning/refusing or requiring a global clamp. Undahang: investigate cooling/revisit-aware ordering, distinct from the existing smart/monotonic/zigzag policies. These change toolpaths and need regressions, mutations and print validation; no strength, cooling or collision-safety guarantee. |

Only **1 + 2** are approved/implemented in this pass. **3 + 4 are proposals
only**, not selected for implementation. Inspector statistics, clearance
checking, multiple Infill patterns/shapes and Undahang ordering already exist
in some form; do not rebrand those controls as new engines. A later calibration
coupon/export comparison would not imply an unexposed model-insertion API.

### Upstream evidence and compatibility gates

Reviewed Orca **v2.5.1** (release commit
`eef7710cb102fdb51a9bcdbd9efd61047f44774a`) and date-bounded main
`5841f9652d2fb2ab437797850829c19f3191efaf` (through 2026-11-16).
The six referenced API/demo files were byte-identical in those snapshots.

- [Preset API #16518](https://github.com/OrcaSlicer/OrcaSlicer/pull/16518), merged
  2026-10-23: staged process/printer/filament edits and Script background/async
  execution. [Preset contract](https://github.com/OrcaSlicer/OrcaSlicer/blob/v2.5.1/docs/HLSD/preset-plugin-api.md)
  preserves unsaved-edit decisions; it is not a general preset create/fork API.
- [Custom config UI](https://github.com/OrcaSlicer/OrcaSlicer/blob/v2.5.1/src/slic3r/plugin/PythonPluginInterface.hpp)
  exposes `has_config_ui()` / `get_config_ui()` with JSON fallback.
  [Dock panel demo](https://github.com/OrcaSlicer/OrcaSlicer/blob/v2.5.1/sandboxes/orca_dock_panel_plugin_any.py)
  and [host UI](https://github.com/OrcaSlicer/OrcaSlicer/blob/v2.5.1/src/slic3r/plugin/host/PluginHostUi.cpp)
  show Script-owned panels; this is not direct toolpath injection.
- [Async boundary](https://github.com/OrcaSlicer/OrcaSlicer/blob/v2.5.1/docs/HLSD/python-plugin-async-bridge.md):
  only Script capabilities gain background/async execution. SlicingPipeline hooks
  remain synchronous; UI calls from them can deadlock. Never move UI/preset
  prompts into `psGCodePostProcess`, or retain live slicing references in a panel.
- [Native infill proposal #16941](https://github.com/OrcaSlicer/OrcaSlicer/pull/16941)
  is **unmerged**, not a released compatibility promise. It advertises 2D XY
  paths for sparse/solid/top/bottom infill. That does not directly replace
  Infill's non-planar Z changes or Undahang's bridge-replacement transaction.
  Reassess if it lands; do not migrate production plugins to its proposed API.

Any selected implementation must feature-detect the installed host, retain the
**two capabilities per plugin**, stable preset identities, top-level imports,
no import-time disk I/O, local approved storage, idempotent export rewrites,
fail-closed file handling, GPL attribution and synchronized `nonplanar_core`.
Keep the two plugins independent. Do not promise changed native preview or
Print/Send behavior from an API/source review; verify the chosen host first.

The longer roadmap/history remains in the [Tests Repository Documentation Archive](https://docs.google.com/document/d/1XTRAFNzKzrKLyo5BrGinvtbg-RQoNAymHIWEg6Ba7io/edit?usp=drivesdk).
