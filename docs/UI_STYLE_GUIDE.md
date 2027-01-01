# Suite UI & Icon Style Guide — Soft Slate Language

Every desktop application in this repository shares one calm, approachable, unified design language and a cohesive app icon family (like Microsoft Fluent or Google Workspace):

- **Project Hub** (`project-hub/ProjectHub.exe`, icon: `project-hub/hub.ico`)
- **Bluetooth Guard** (`bluetooth-guard/BluetoothGuard.exe`, icon: `bluetooth-guard/btguard.ico`)
- **Prism Lighting** (`keyboard-lighting/Tray.ps1` + `keyboard-lighting/ui_controls.cs.txt`, icon: `keyboard-lighting/app.ico`) — public Hub label; own-app branding unchanged. The owner removed the fresh-log edit prerequisite; this does not expand the current flicker-repair scope.
- **Spatial HUD** (`docs/brand/spatial-hud.ico`)
- **Undahang** (`docs/brand/undahang-wave-v1.ico`)
- **Unlayered Infill** (`docs/brand/orca-plugins.ico`, unchanged legacy asset path)
- **Arena Link Windows** - historical design reference (`arena-link-windows/`, icon: `arena-link-windows/assets/icon.ico`); that directory is absent from this checkout and the current catalogue/build targets. Do not invent an integration or install it as part of Hub consolidation.

 Suite icon family preview: [`docs/brand/suite-icons-preview.png`](brand/suite-icons-preview.png) · Master suite emblem: [`docs/brand/suite-emblem.png`](brand/suite-emblem.png)

---

## 1. Core Principles

1. **Soft, Rounded Geometry — Never Harsh or Sharp:**
   - Windows use native **Windows 11 full rounded corners** (`DWMWCP_ROUND = 2`).
   - Content cards use **`14px` smooth anti-aliased rounded corners** (`border-radius: 14px`).
   - Action buttons, dropdown pickers, and color swatches use **`9px–10px` rounded corners**.
   - Status badges and toggle switches use **full smooth capsule pills** (`999px` radius).
   - Never use sharp `0px` box corners, harsh white borders, or busy background crosshairs.
2. **Suite Tri-Spoke Core Emblem Everywhere (No Compass Icon):**
   - Every app header and icon watermark uses the **Tri-Spoke Core Emblem** (`docs/brand/suite-emblem.png` / `docs/brand/emblem.ico`: outer thin ring, three 120-degree curved arcs separated at 12, 4, and 8 o'clock, three double-parallel radial spokes, and a center disc with an upward triangle cutout). Never use the old 8-point compass emblem.
3. **Native Header Emblem Engine (One Source, No Forks):**
   - Native Win32 headers use [`shared/win32/suite_emblem.c`](../shared/win32/suite_emblem.c), included once by the app's unity-build root and called through a tiny app-local placement adapter.
   - The engine owns the analytic geometry, supersampled cache, thirty-second time helper, palette choice, alpha compositing, and cache release. Dark slate headers use the canonical Platinum-Ice/Soft-Sky gradient; light themes use the app's accessible accent-to-text gradient.
   - Rotate at the destination's actual DPI-scaled size, map source/destination pixel centres consistently, and filter the pixel footprint: four quarter-pixel bilinear samples (16 source taps) from the 4x analytic cache. Merely increasing a point-sampled source does not antialias thin rotating strokes. The cache stays straight-alpha; filtering accumulates premultiplied colour and composites/rounds once, without a new per-frame allocation.
   - Header paint code must initialize a 32-bit DIB with `SuiteEmblemDibPixel(COL_BG)`, never a raw `COLORREF`. This preserves transparent compositing and prevents the opaque brown/gold square regression.
   - A future native app adds an adapter and the source include; it must not copy SDF, cache, rotation, or pixel-blending math. Add the engine to that target's `TARGET_SHARED_SOURCES` build-cache entry too. All seven animated headers and App Review's static header use this path; no native app retains a legacy raster/rotation copy. Pixel/Windows verification boundaries: [shared emblem checks](../.agent/runbooks/test-suite-emblem.md).
4. **Cohesive App Icon Suite (`tools/generate_suite_icons.py`):**
   - Every app icon is built on the **exact same brushed dark slate Windows 11 superellipse squircle** with a subtle recessed Tri-Spoke Core motif, soft top-left studio lighting, and a distinct per-app Fluent accent color:
     - **Project Hub:** Platinum-Ice & Soft Sky (`#93C5FD` / `#F8FAFC`) — full Tri-Spoke Core Medallion
     - **Bluetooth Guard:** Soft Cobalt-Sky (`#60A5FA` -> `#2563EB`) — rounded Bluetooth shield badge
     - **Prism Lighting:** Soft Violet-Sky Aura (`#A78BFA` -> `#38BDF8` + warm amber underglow) — rounded keycap & lightbar glyph
     - **Spatial HUD:** Warm Amber-Gold (`#FDE68A` -> `#D97706`) — soft isometric 3D cube
     - **Undahang:** Mint–Ice Cyan — abstract rising wave-overhang stroke with a shorter underside echo; owner-approved artwork, not a literal print sample
     - **Unlayered Infill:** Soft Mint-Emerald (`#6EE7B7` -> `#10B981`) — existing three non-planar wave ribbons, unchanged
     - **Arena Link:** Soft Teal-Mint (`#5EEAD4` -> `#14B8A6`) — rounded interlocking link glyph
5. **Calm, Natural Typography:**
   - Use natural **Title Case** (`Project Hub`, `Bluetooth Guard`, `Prism Lighting`) and plain human sentences rather than shouty wide-spaced all-caps strings or raw `C:\Users\...` file paths.

---

## 2. Shared Color Palette Tokens

| Token | Role | Hex | Win32 `RGB(r, g, b)` | CSS Variable |
| :--- | :--- | :--- | :--- | :--- |
| **Canvas Slate** | Soft low-glare window background | `#181B24` | `RGB(24, 27, 36)` | `--bg-canvas: #181b24;` |
| **Card Surface** | Rounded card background | `#222734` | `RGB(34, 39, 52)` | `--panel: #222734;` |
| **Control Surface** | Secondary button / input fill | `#2B3142` | `RGB(43, 49, 66)` | `--panel-raised: #2b3142;` |
| **Control Hover** | Soft hover state fill | `#343C50` | `RGB(52, 60, 80)` | `--panel-hover: #343c50;` |
| **Soft Hairline** | Subtle card & button border | `#3A4256` | `RGB(58, 66, 86)` | `--border: #3a4256;` |
| **Hover Border** | Gentle hover border highlight | `#525E7A` | `RGB(82, 94, 122)` | `--border-hot: #525e7a;` |
| **Primary Text** | Titles & button labels | `#ECEFF6` | `RGB(236, 239, 246)` | `--text-primary: #eceff6;` |
| **Secondary Text** | Subtitles & calm status copy | `#9AA3B8` | `RGB(154, 163, 184)` | `--text-muted: #9aa3b8;` |
| **Primary Sky** | Primary action buttons & active toggles | `#38BDF8` | `RGB(56, 189, 248)` | `--accent: #38bdf8;` |
| **Accent Indigo** | Secondary gradient partner (sliders/tabs) | `#818CF8` | `RGB(129, 140, 248)` | `--accent-indigo: #818cf8;` |
| **Active Mint** | Running / Connected / Up to Date | `#34D399` | `RGB(52, 211, 153)` | `--status-ok: #34d399;` |
| **Warm Amber** | `Update Hub` & `Update Ready` | `#FBBF24` | `RGB(251, 191, 36)` | `--status-warn: #fbbf24;` |
| **Soft Coral** | Disconnect / Frozen alert | `#F87171` | `RGB(248, 113, 113)` | `--status-err: #f87171;` |

---

## 3. Regenerating All Suite Icons

Whenever branding or icon geometry changes, run:

```bash
python3 tools/generate_suite_icons.py
```

This regenerates all multi-resolution `.ico` files (`256, 64, 48, 32, 24, 16` in 32-bit RGBA), PNG previews, `docs/brand/emblem.ico`, and `docs/brand/suite-icons-preview.png`. Recompile `ProjectHub.exe` and `BluetoothGuard.exe` afterward so their embedded `.rc` icon resources update inside the standalone `.exe` binaries too.

Undahang's approved lossless source is `docs/brand/icon-undahang-wave-v1.png`.
`build_icon_undahang` samples this RGBA master for each ICO frame; the generator
never overwrites the approved source with an enlarged derivative. Other icons
retain their existing analytic builders. Keep Undahang's two-stroke silhouette
distinct from Unlayered Infill's three ribbons, preserve the transparent outer
margin, and keep the shared native header emblem engine unchanged. The family
preview grows with the icon list so new entries are not clipped off the sheet.

---

## 4. Hub project visibility

The **Current request** strip sits full-width above General apps and stays fixed
while cards scroll. Retain the original five top controls and canonical
Tri-Spoke engine. Rounded 14px slate surfaces, 9px buttons, readable Title Case,
quiet secondary timestamps and restrained sky progress match the suite. The
strip shows only request/stage/approximate checkpoint/time; last/next actions
belong inside the detail view, not on the main screen. No timer-driven progress.

**Updates** uses a date/version list on the left and an independently scrollable
right pane: mint **Added**, sky **Changed**, amber **Fixed**, with corresponding
counts in the selected row. Selected rows are smoothly rounded; planned and
source-only entries must never look like verified released/installed software.
App filtering changes both counts and visible change groups. Curated partial
history is labelled honestly, not represented as every historical release.

**Project plan** uses one global local priority order across categories, with
an explicitly labelled pinned top section and a quiet section divider. Categories
remain labels/filters. A six-dot grip and full-order number precede each title;
stable IDs stay in native accessible item strings and the detail pane. Search,
status/category filters and native list/edit/combo controls retain keyboard
navigation. Status is always expressed in words, not only colour. Each selected
item exposes stage, last action and next action in a separate scrollable pane.
Accepted use, software done, awaiting verification and parked work stay distinct.

Within the three owned project views, use contextual headings, quiet timestamp/
source labels and a compact toolbar. Project plan keeps Move up/down, Pin/Unpin,
Add draft and More; Rename/Remove/Reset belong in the native More/context menu.
Copy request has a distinct sky action surface. The request view has no irrelevant
search or list. Keep the Home catalogue, five top controls and branding; Settings belongs
to the shared frame, not a second presentation window. Local edits always have a local-only label and checked-save feedback.

Project pages retain an820x560 logical content minimum; the shared viewport
scrolls it on a smaller monitor instead of forcing a second frame. Wrap detail paragraphs; keep
search, controls, footer, selected-row focus and independent scroll ownership
inside client bounds without overlapping Copy request and status feedback.
Main Hub access: Updates / Project plan strip buttons, F6 for Current request,
Ctrl+U / Ctrl+P, and the existing utility menu. Inside Project plan, Tab/arrows
navigate native controls; Ctrl+Up/Down inserts before/after the adjacent visible
item within the same pin section, across categories. Ctrl+C copies; right-click/
Shift+F10 exposes actions. Drag only from the grip, show one sky insertion line,
and auto-scroll near list edges. Esc cancels drag first, otherwise returns Home without destroying the page. No automatic popup, foreground theft on refresh or remote send.

Freshness and offline/invalid/old-feed labels are independent of progress. Poll
success is not a new work checkpoint. No ETA, internal reasoning, automatic
Arena telemetry or remote prompt-start claim. Full data/workflow contract:
[`HUB-PROJECT-VISIBILITY.md`](HUB-PROJECT-VISIBILITY.md).

## 5. Hub v3 app controls

The authorized [shared controls](HUB-CONTROLS.md) use one selected app at a time,
not every control panel crowded onto Home. App controls is the third project-
strip action; original five top controls, catalogue and project views remain.
Native controls expose real accessible item text, explicit unknown/stale/pending
states and named actions. The canonical Tri-Spoke header and Soft Slate rounded
buttons/canvas are reused, not foreign-window reparenting or synthetic UI input.

Within the shared frame, the controls page retains its minimum784x560 logical
content canvas and its own horizontal/vertical scrolling. Do not wrap a second
scroller around it. Tab focus is brought into view. Summary,
rows and explicit controls have separate space; edit focus pauses polling.
Advanced/native-only controls are labelled honestly. No icon redesign, series
renumbering, automatic popup, private data publication or sensor activation.

## 6. One-window Hub navigation (3.0.1 shell)

Use one native root/title bar and the existing canonical Tri-Spoke header, five
utility controls and footer. Reserve44 logical pixels below the header for
native accessible tabs: **Home**, **Projects / reports**, **App controls (partial)**,
**Settings**. A slate canvas, rounded9-10px tab surfaces, restrained sky selected
border/fill and a native focus rectangle match the suite. Keep real tab item text
for accessibility; narrow widths may ellipsize visually, not remove the name.
Tab widths adapt to the available client area; no new icons/renumbering.

Home retains its Current request strip and scrollable catalogue. Hide both its
paint and hit-testing off Home. Project/report views and Settings are our own
WS_CHILD pages; no extra title bars, foreign reparenting or synthetic UI input.
Leaving a page retains controls, local edits/filter/details and focus/scroll.
Close native combo popups and cancel preview-only drags before hiding a page.
Status polling must not synthesize unchanged resizes that cancel a drag.

The root minimum720x460 logical outer size is clamped to the monitor work area.
Projects retain820x560 logical content, Settings640x772; an outer two-axis
viewport reveals focused controls on small/high-DPI screens. Only that shell
owns page placement; child DPI handlers must not apply top-level screen bounds.
Settings relayout changes geometry/fonts, never preference values or consent.
Native dialogs disable the root, not only a child. No shortcut may navigate
behind a disabled/modal owner. Tab/Shift+Tab traverse the shared strip/pages;
native arrows select tabs, Ctrl+Tab / Ctrl+Shift+Tab cycle pages, Alt+Home returns
Home and F6/Ctrl+U/Ctrl+P/F7 retain their actions. Esc cancels a drag/dropdown
first, then navigates Home. No automatic foreground theft or popup on refresh.

The third tab must remain explicitly **partial** until actual normal app
interfaces are implemented. The shell is the first chunk, not completion of
Notes, other app workflows, repeated UAC or installed visual/accessibility
acceptance. [Verification and limits](../.agent/runbooks/test-hub-shell.md).
