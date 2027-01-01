# Separate processed G-code viewer

This is a **partial delivery** of the requested processed preview: a local,
read-only viewer of an explicitly chosen final `.gcode` export. It does not
obtain Orca's current plate automatically, run plugins or prove that their
callbacks ran. Native/current-slice preview without exporting remains OPEN.
The confirmed Orca 2.5.2/custom modified-Ender-3 profile is not changed or
spoofed. Orca research remains PARKED.

Automatic preview is now the selected target, without the former worker/lighting
prerequisites. The refreshed26-file host review found no supported final
processed-slice handoff/native reload for this custom profile, so integration is
**BLOCKED**, not completed by this viewer. `GCodeExportFinished` is before the
post-processing chain; a folder watcher or last export is not current-slice
identity. No plugin behavior, callback, capability, profile or permission changes.
[Source-level handoff review](ROADMAP.md#current-slice-handoff-review).

## Use

1. In the repository download, open
   [`tools/processed-gcode-preview.html`](../tools/processed-gcode-preview.html)
   in a current browser. It is one self-contained file: no installation,
   Python, Node, web service, account or printer connection is needed to use it.
2. Export the final plate after all intended post-processors have finished.
   Choose that plain-text `.gcode` in the viewer. The original is never modified.
   A 3MF, ZIP or binary G-code file is not a plain-text export.
3. Select isometric, top, front or side view; drag to orbit or wheel to zoom.
   Fit resets the view. Select a layer, cumulative or single; travel moves are
   optional. Gold follows positive-E spatial moves; grey includes travel and
   retraction moves. Real Z changes are retained, not flattened to nominal layers.
4. Clear discards the model. Reloading/closing the page also discards it.

The file chooser reads only the selected file into memory. There are no external
scripts/fonts/assets, uploads, analytics, network calls, persistent browser
storage, printing or machine control. Content Security Policy blocks connections.
Filenames/status use text, not HTML. A replacement/cleared selection invalidates
an older asynchronous load; errors leave no old or partial path displayed.

## Honest limits

- Cartesian, single-tool G0/G1 and XY-plane G2/G3 with I/J or R are supported.
  Arcs are bounded samples including helical Z, not exact solids. G20/G21,
  G90/G91, M82/M83, known-origin G92 and absolute/relative XY arc centres are
  handled. G90/G91 use Marlin's E-mode-reset convention, not every firmware's.
- Unknown initial/homed positions break the path instead of guessing the home
  coordinates or drawing an invented connector. The first unknown absolute-E
  delta is not presented as proved extrusion. Counts make these omissions visible.
- Explicit slicer layer comments determine groups, not every non-planar Z
  sample. Start G-code can have its own group. No layer comments means one
  unlabelled path group, not invented layers.
- Unsupported commands affecting motion, work coordinates, planes, tool changes,
  numbered/checksummed streams, invalid arcs, malformed UTF-8/binary files and
  exceeded limits reject the **entire** preview. A rejection is not a corrupt
  original file or a printability verdict.
- Limits:16 MiB,500,000 lines,65,536 characters/line,200,000 plotted segments,
  4,096 samples/arc and bounded coordinates. Larger jobs may be refused.
- Recognized plugin comments are reported only as comments. Neither a filename,
  stamp nor a visible path proves current-slice identity, final pipeline order,
  effective settings, callback execution, correct extrusion, strength or safety.
- There is no bed levelling, firmware-macro, nozzle/width, material, timing,
  kinematics or collision simulation. Positive E is a classification, not a
  volumetric deposition prediction. Machine temperature/fan/speed commands are
  never executed. Never use this as clearance or print-safety approval.

## Verification boundary

`tests/processed_preview_replay.js` executes the exact two inline scripts from
the shipped HTML under Node, with synthetic G-code and an isolated DOM/canvas
adapter. `ProcessedGcodePreviewTests` routes seven regression methods through
it, including three existing exported fixtures with byte/hash/mtime preservation.
It covers modes/units/offsets, extrusion, CW/CCW/radius/full-circle/helical arcs,
unknown origins, layers, limits, fail-closed errors, drawing/filter/view controls,
stale-load cancellation, clearing, filename injection and the network boundary.
This is parser/UI-adapter evidence, not Orca host or printer/hardware acceptance.
A separate check of the exact shipped file also passed real headless Chromium
on Linux at1280px/480px: actual canvas rendering, views/layers/travel/fit,
clearing/late loads, filename injection and zero page network requests/errors.
That does not certify installed Windows/browser behavior or Orca integration.
Node is a development-test dependency only.

Run: `python3 -m unittest tests.test_review_tools.ProcessedGcodePreviewTests -v`.
Do not overwrite a host-mapped original, inject/reload G-code through an
unestablished native API, add another plugin capability, spoof printer brands,
or fork the host to claim automatic integration. The existing metadata inspector
`tools/inspect_orca_export.py` remains separate and is not this viewer.
