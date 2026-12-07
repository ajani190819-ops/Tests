# Remaining-work implementation report

Software fixes and a separate exported-toolpath viewer are implemented. This is
**not** a claim that every reported Windows or physical-device problem is fixed.
The exact released implementation is identified by [`.agent/RELEASED`](../.agent/RELEASED)
on the active Arena branch; no merge to `main` is needed or authorized.

## Published release

- Branch: **`arena/51a092d5-tests`**; Hub remains **2.8.75**.
- Implementation: `771538814033e4644297aee63753fa1a42a69984`.
- Separate release-marker commit: `d84ce2577782158fd71590224a82aa0b22363311`.
- [Exact release Windows/Linux CI47720729424](https://github.com/ajani190819-ops/Tests/actions/runs/47720729424)
  passed **both jobs/all22 steps**, including actual stock Windows PowerShell5.1
  startup, master-channel and saved-state adapters. This is not desktop/hardware
  acceptance. A later documentation-only commit does not change this marker.
- Anonymous public download matched all462 implementation files, including8
  EXEs, and the branch marker. Only Lighting's EXE changes; the hosted Notes
  discovery link and other7 EXEs stay unchanged. No `main` merge.

## Completed versus still open

| Agreed work order | Completed in this follow-up | Still needs verification or implementation |
|---|---|---|
| **1. Physical PrintScreen / ordinary Snipping Tool — NEXT** | Retained the existing reserved-key prevention and audited the permitted source boundaries; no substitute capture/remap/launcher shipped. | **Not fixed or diagnosed.** The physical button must open ordinary Snipping Tool over suite main/modal windows; screenshot/full-screen/recording use needs a real Windows desktop. New slider capture cleanup is not proof of this. |
| **2. Genuine microphone direction** | Preserved the existing non-capturing capability report and separate consent boundaries. | **Conditional, not enabled.** Array metadata/shared stereo does not establish independent synchronized channels or genuine driver bearing. No recording, guessed direction, camera fallback or new microphone consent. |
| **3. Prism physical white/front/order/flicker/Bar mapping** | Fixed native slider centre/hit agreement across DPI and hover, and drag cancellation/capture loss. Intended palette preview remains independent of output gains; the Aura output engine is unchanged. | **Physical acceptance remains OPEN:** pure-white blue cast, calibration, real lamp IDs/order/front, flicker and face-follow feel cannot be certified here. No guessed correction or brightness/rate workaround. |
| **4. Balance / Steady restoration** | Native panel: reproduced and fixed preference-only failed saves that had no retry. The existing UI clock now retries them without needing a brightness change, preserving malformed external files and local edits. Also fixed an omitted three-way merge of the external face-tracking preference without enabling camera/mic. | Actual installed Windows save/reopen and physical output acceptance remain separate from deterministic tests. No preference reset or forced checkbox values. |
| **5. Independent legacy Tray audit** | Repaired `Tray.ps1` exact `MasterLevel` handling on load, merge/save, live output, full themes and startup. Unrelated apply no longer reads the rounded percentage slider back as the master. Only an explicit master action chooses a whole percent; quiet refresh does not. Old percentage-only files remain supported; stale live output is not startup authority. | Actual stock Windows PowerShell adapter tests passed in CI47720729424; source checks/native-panel tests alone are not that execution. Owner-installed refresh/resume/interaction and hardware remain unobserved. |
| **6. Processed Orca preview** | Added a self-contained, read-only browser viewer of a chosen final `.gcode`: real non-planar Z, explicit layers, travel toggle, isometric/orthographic views, bounded XY/helical arcs, no uploads/file changes. Synthetic JS and real headless-browser checks exercise it. | **Partial delivery only.** Automatic/native preview of Orca's current slice **without exporting is still OPEN**. No established export/reload API, host/profile spoofing, mapped-file overwrite, host fork or new plugin capability. A processing comment is not freshness/execution proof. |

## Use the delivered software

- Update Prism Lighting through Project Hub with this session's existing Arena
  branch selected. Keep the normal close/prove-stopped replacement procedure;
  no reinstall, reset, security/UAC change or new startup action is needed.
- For the separate viewer, open **`tools/processed-gcode-preview.html`** from the
  repository download in a current browser, then choose the final processed
  plain-text export. It is not a new Hub app and does not require Node, Python,
  a service or an account to use. [Usage, supported commands and limits](PROCESSED-GCODE-PREVIEW.md).
- No further Supabase setup, note resend or queue cleanup is part of this batch.
  Prior Notes owner-delivery acceptance is retained; Notes and its queue/drafts/
  original retry keys/Saved-versus-Read semantics were not changed.

## Verification

- **Windows build:** all eight targets forced through the Windows cross-compiler/linker; all passed. Only `KeyboardLighting.exe` changes among the eight EXEs (664,576 bytes). Its exact unchanged360,532-byte Aura engine remains embedded; the manifest and stock DLL set are unchanged.
- **Repository checks:** full uncached `tools/check_all.py --no-cache` passed with and without optional NumPy/Shapely dependencies; map, version/config sync and context checks passed.
- **Focused checks:**21 native-state/wiring methods plus7 actual JavaScript parser/UI methods passed. All17 native state scenarios also passed ASan+UBSan/leak checks. The original native persistence regressions failed before their fixes; the extrusion-origin edge case likewise failed before correction.
- **Mutation audit:** all **1821/1821** deliberate breaks detected, zero survivors/stale/mutation or gate errors;626 clean tests before and after;463 snapshotted files byte-identical afterward. All1784 prior registry entries were retained verbatim, with37 additions. One worker, no verdict/compiler-artifact cache;1823.628 seconds. The earlier interrupted audit is not counted as a pass.
- **Real browser:** the exact shipped viewer passed Linux headless Chromium checks at1280px and480px, including canvas rendering, views/layers/travel, fit, clearing/late-load cancellation and filename injection; zero page network requests, dialogs or page errors. Three existing export fixtures retain original bytes/hashes/mtime. This is not Windows/Orca integration or print acceptance.


Native/adapted tests and a Linux browser cannot certify the owner's Windows
session, Snipping Tool, LEDs, microphone/camera accuracy, print safety, or Orca's
native callbacks. The actual PowerShell execution result stays visible in the
branch's [Windows CI](https://github.com/ajani190819-ops/Tests/actions/workflows/ci.yml).

## Additional Supabase question — proposals only

The later Notes question was received, actually read and acknowledged. Useful
possible extensions are opt-in Hub settings backup/restore with version history,
a portable preset library, and user-approved/redacted bug reports. Optional Hub
backup is the recommended first candidate; apps must still work offline.
No new cloud syncing, data migration, capture, device-control endpoint or
replacement for GitHub app delivery is enabled or approved by this report.
This question remains OPEN for a later product decision, without adding or
renumbering the20 stable task IDs.

## Retained plan and approvals

All20 stable task IDs remain in the [Master To-Do List](https://docs.google.com/document/d/12TFZmyXuCWWt_-M-SjiW3AaHeoTtnq33Qw7jwfIw1cM/edit)
and [offline state](../.agent/STATE.md); missing-request reconciliation stays OPEN.
Save/M4/Open/startup/UAC current-use approvals stand. Fresh owner logs remain
permanently optional, not a condition for more work. **Icons/renumbering are
PAUSED, Orca research PARKED, optimization DEFERRED.** No queued/parked request
has been silently marked complete, and this report requests no new diagnosis.
