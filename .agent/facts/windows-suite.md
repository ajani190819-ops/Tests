# Windows Suite Architecture & Invariants

- Status: confirmed
- Last verified: 2026-11-16
- Read when: touching `project-hub/`, `bluetooth-guard/`, `keyboard-lighting/`, `dns-pilot/`, or `docs/brand/`

## Fast One-Shot Commands

- **Cross-build seven apps + standalone App Review:** `python3 tools/build_windows.py` (cached
  Zig; `/home/user/.venv`, caches under `/home/user/.cache`).
- **Run all verification suites:** `python3 tools/check_all.py` (~4s warm, ~45s cold)
- **Regenerate icons + spin:** `/home/user/.venv/bin/python3 tools/generate_suite_icons.py` (~80–130s; only when brand assets change)
- **Git sync (start of every turn):** `bash tools/sync_branch.sh`
- **External caches only:** Python packages in `/home/user/.venv`, Zig caches in `/home/user/.cache/zig` — never inside `/home/user/Tests`.

## Hot File Landmarks (stop grepping; these are the anchors)

Line numbers drift — search for the symbol names.

| File | Symbols / what lives where |
|---|---|
| `keyboard-lighting/src/keyboard_lighting.c` | `wWinMain` (CLI: `-Silent`, `-Stop`, `-BrightUp/-BrightDown` ms-token writes), `InitKblPaths` (all `%LOCALAPPDATA%\KeyboardLighting\` paths), `brightness_controller.h`/`brightness_master.c`/`panel_config.c` (exact master, input arbitration, scoped three-way preference saves); `RegisterBrightnessHotkeys`/`WM_HOTKEY` (Ctrl+Alt+Up/Down, `[Keys]` in presets.ini), `ParseLayoutTxt`/`PollLayoutTxt` (ring preview zone order from layout.txt) |
| `keyboard-lighting/Aura-Background.ps1` | `Set-Live` (smooth master 0..1000), native-owned engine mirrors exact live.txt (no token/rounded echo); standalone legacy token path retained, stop.flag, repair scheduler, `PinGate(3)` every tick, WMI `AuraAtk` handler (Fn events 0xC4/0xC5/0xC7 + fnstamp.txt 200ms dedupe), `PublishLayout` (layout.txt ground truth) |
| `project-hub/src/project_hub.c` | `HUB_VERSION`/`HUB_VERSION_W` (bump both when shipping), `BranchCfgPath`/`LoadBranchCfg`/`SaveBranchCfg`/`EnsureActiveBranch` (branch-picker updater, `config.ini`), `ShowBranchMenu`/`PromptBranchName`/`SetActiveBranch`, `HandleActionCommand` (all button IDs), `g_topBtns[5]` (Refresh / Update Hub / Update All / Branch / Settings) |
| `project-hub/src/parts/project_model.h` / `project_feed.c` / `project_window.c` | Bounded inert public feed, branch/revision/cache/freshness and dedicated owned worker; request strip + suite Updates + categorized plan. Local ordering/pins/drafts only; Copy request, never remote Arena start. `docs/HUB-PROJECT-VISIBILITY.md`. |
| `project-hub/src/parts/shell_pages.c` | Hub3.0.1 root navigation, own child pages, outer viewport/focus/DPI, root-modal ownership. Shell != full app integration; actual Notes/app workflows NEXT. `test-hub-shell.md`. |
| `project-hub/src/parts/settings_page.c` | Retained in-place Soft Slate Settings page, hold mode, keyboard Balance/Steady Colours, DNS interval, branch-follow preference; Keyboard Lighting updates persisted `panel.json` and live `theme.json` atomically and rolls back the saved file if live apply fails |
| `project-hub/src/parts/app_activation.c` | `HubOpenApp` is the Hub UI-thread card/tray show-or-launch route. Native classes/mutexes and catalogue image-PID lookup avoid duplicate starts; async restore/show preserves maximized placement and targets active modal popups. Timer 3 retries for <=10s after shell return; newer user activity/request cancels focus. No synthetic input, topmost, input-queue attachment, or elevation change. Windows checks: `.agent/runbooks/test-hub-open-to-front.md`. |
| `keyboard-lighting/Tray.ps1` | `Load-Cfg`/`Save-Cfg` preserve false values with recursive baseline merging and atomic writes; adopted external preferences refresh existing controls before later UI saves |
| `shared/win32/suite_emblem.c` | Sole native Tri-Spoke engine: pixel-centred 16-tap footprint filtering from a 4x straight-alpha cache; premultiplied sums/one composite, 30s turn, dark/light palettes, cache release. Hub/Notes/Audio/Weather/Lighting/Guard/DNS spin; App Review is static. Adapters only place/color. Raw DIB backgrounds use `SuiteEmblemDibPixel`; all consumers belong in `TARGET_SHARED_SOURCES`. `test-suite-emblem.md` separates pixel checks from Windows acceptance. |
| `bluetooth-guard/src/bluetooth_guard.c` | `DeviceEntry` trusted/review/denied/forgotten state; `device_policy.c` holds testable approval/drop rules. `LoadRules`/`SaveRules` use K/D/F records. Paired candidates stay reviewable without automatic trust; UI actions use stable device addresses |
| `tools/generate_suite_icons.py` | `trispoke_sdf_alpha` (the emblem math), `build_icon_*` (per-size analytic ICO frames), `export_spin_loops` (1024² spin: `.webp` full alpha + `.gif` narrow-band dither + `spin.html`) |

## Critical Technical Facts (Never Break These)

1. **`BluetoothGuard.exe`:**
   - **Never call `BluetoothSetServiceState(..., BLUETOOTH_SERVICE_DISABLE)`** — always `EnsureProfilesEnabled()` + CoreAudio `KSPROPERTY_ONESHOT_RECONNECT/DISCONNECT` + `IOCTL_BTH_DISCONNECT_DEVICE` (`0x0041000C`).
   - Zero-delay boot: `HIGH_PRIORITY_CLASS`, EcoQoS off, sync device sweep before window creation, `WM_DEVICECHANGE` listening, `Tests_BluetoothGuard_FastBoot` ONLOGON task (`PT0S`, `Priority=4`).
   - Native paired discovery creates visible **Needs approval** rows, even when disconnected; it never grants trust. Undecided pairs are not dropped before a decision. **Accept** allows one session; **Auto-Connect** explicitly approves future links. **Deny** persists D, blocks connections, and keeps Windows pairing; **Forget** persists F and unpairs. Existing K and F records remain valid. Unknown unpaired links stay blocked; queued policy drops recheck approval by stable address. The legacy PowerShell setup path is unchanged.
2. **`ProjectHub.exe`:**
   - Keep the **`Update Hub`** self-update; bump `HUB_VERSION` **and** `HUB_VERSION_W` with every shipped binary.
   - Updater follows the user-selected branch (`Branch` button); `tests/test_windows_apps.py` asserts project names, `SmoothRoundRect`, `RES_ICON_EMBLEM`, multi-size `.ico` headers.
   - Longevity: owned catalogue icons swap/discard through `ReplaceCardIcon` under the draw lock; failed loads retain the last good handle. The two-second tray poll probes the shell, restores missing icons, and releases the host marker on unconfirmed registration. Quit/removal cannot re-register. Mocked lifetime tests are not a native soak or proof of the owner's original expiry symptom; see `.agent/runbooks/test-hub-longevity.md`.
   - Grouped cards keep stable slots: 0 BTG, 1 KBL, 2 HUD, 3 Undahang (`orca`), 4 DNS, 5 Notes, 6 Audio, 7 Infill; extras start at `BUILTIN_CARD_COUNT`. `orca_plugins.c` owns independent routes/opt-out migration. Icon cache slots differ: 3 Infill, 7 Weather, 8 Undahang; `HubCardIcon` selects resource identity before positional fallback. Native checklist: `.agent/runbooks/test-hub-grouped-entries.md`.
   - Load `dwmapi.dll` dynamically so static PE imports stay clean. PE whitelist: no hid.dll/setupapi.dll/WIC imports.
3. **Keyboard Lighting:**
   - **Strict 7-bit ASCII** in all `keyboard-lighting/` text files (enforced by tests). The app is C11 (`src/keyboard_lighting.c`) + PowerShell engine (`Aura-Background.ps1`); `project-hub/` + `bluetooth-guard/` I/O is latin-1 safe.
   - M4/M5: owner confirms the released M4 fix is working; reported M4 failure is resolved, not independent M5, saved-state or flicker acceptance. `Custom` runs `KeyboardLighting.exe -BrightDown/-BrightUp` (0 down, 1 up) once, with no key-up. Raw input must separately supply release/repeats; a launch cannot invent a held state. Owner-approved receiver release preserves full-byte ASUS 0x5A action IDs (high bit is not release), pairs zero by device, trusts `M4HidRelease/M5HidRelease=2` for verified zero frames, and preserves but does not trust old ambiguous value1. Active keyboard/HID sources stay separate. Keep 5% tap, 1% down/1.5% up per30ms, 120ms freshness, 10s ceiling and distinct bindings. Native engines mirror master; real Fn/standalone actions can publish. Preserve `PinGate(3)`.
   - Saved Balance (`Equalise`) is per-zone; Steady (`Smooth`) is global and restored before first render. Preserve all eight combinations, legacy files/unknown fields and three-way external edits. `MasterLevel` retains exact half-percent steps with compatible legacy `Brightness` projection. Native EXE RCDATA3 bundles its matching Aura script; never fetch an arbitrary branch-tip engine. PowerShell 5.1 `File.Replace` needs explicit `NullString.Value` for its null backup path, not plain `$null`. Automated/mock tests are not physical acceptance; `.agent/runbooks/test-lighting-input.md`.
   - `Push` honors `UseDither` at all levels; held/off/black round and clear carry. Keep selected moving dither, neutral RGB, all-batch promotion/retry and pacing. One monitor covers whole frames, gate/repair writes and handle lifetimes. Only 120 consecutive costly late frames qualify backoff; clear skipped-write cost. `Now` uses wall time, not speed. Logs optional, never a gate. Portable and C#5/PS5.1 replay use synthetic I/O, not physical acceptance.
   - Alive appended after22 indices; `alive_settings.h` owns defaults and
     `alive_controls.c` consent/status. Tracking/Playing/Resting/Listening;
     one enabled selector links all enabled/lit outputs, Keys palette wins both.
     Saved effects/palettes/speed/phase/Reverse/Mirror/Loop remain untouched,
     resume afterward; own manual Master/Brightness/Off always win. One normal-
     speed120Hz wall controller,20Hz hearing/inference; bounded1.5s catch-up.
     KeyboardAcross/perimeterLoop views, smooth0.65s front focus for Tracking,
     full ring Playing; actual preview layout follows the rendered canonical map.
     Bar front0..999/default500 is an unmeasured anchor, not lamp reordering.
     Computer on; camera/mic/Alive Playback/room gain/head consent off.
     Physical demand requires consent+lit use+allowed session, non-overlap;
     hidden saved Music/screen capture is suppressed while Alive overrides it,
     normal demand restores on exit. Room gain is inverse/output-only<=1/manual0.
     Noise keeps it awake: meaningful sustained sound can delay/interrupt rest;
     20Hz adaptive background/~300ms evidence gate filters small hum/brief spikes.
     Regular pulse timing drives gentle/rhythmic Listening; very-loud>=100ms
     edge-latched recoil has6s holdoff, never held-level retrigger/gain flash.
     No semantic music/melody/emotion or sound direction claims; Music FFT unchanged.
     Energy/Interest card; boredom internal, meaningful changes renew interest,
     repetitive activity releases focus. Energy/rest remain separate, no free floor.
     Fresh built-in CPU/GPU max slowly warms palette/body/pace/dim-only shimmer;
     unknown heat stays unknown, no drivers/admin. CPU is never spatial Tracking.
     Frozen10-12-7/223 model/trainer; no recording/upload/history/runtime learning.
     Day naps/night preference23..07. A4=136words/553bytes retains prior129 words,
     appends owner/hearing/style/boredom/engagement; atomic bounds/consent/owner/
     Clock/front/freshness gates, async20Hz writer/45ms visible poll/500ms age.
     Default-off separate HeadTracking uses existing permitted camera and local
     Windows FaceDetector, latest-only Gray8/two hits/750ms; no identity/gaze.
     Camera Off clears head consent; pause/Stopping/no-overlap and11-field status
     remain. First colour follows head except authored rhythmic colour movement.
     Cheap idle polls50ms only for Alive/Computer; lifecycle/CPU/power stay slow.
     `ALIVE.md`: synthetic C/C++/C#5/PS5.1 checks are not driver/LED acceptance.
   - Physical-input Off cancels opening and releases only Prism's ownership.
     Camera shutdown includes IMFActivate's cached object and callback-buffer
     drain before final MF/COM teardown; mic remains WASAPI shared. Unchecked
     inputs still report Stopping until worker exit. Bounded first joins do not
     prove device release; repeat polls do not rejoin, closing owners are retained
     and never overlapped. Other apps/settings are untouched; real On sharing
     and Zoom coexistence remain driver/owner-use checks, not synthetic evidence.
   - Playback uses one async WASAPI shared-loopback worker per active render
     endpoint, deduplicated/pinned by ID. Fresh per-feature maxima combine outputs
     without raw cross-clock mixing; no app/game filter, hooks or microphone
     fallback. Discovery failure retains healthy workers; closing managers/workers
     are retained until actual exit. Music demand stays separate from Alive's
     Playback opt-in. Formats/limits and evidence: `keyboard-lighting/PLAYBACK.md`.
   - Native colour library:32 named UTF16 entries/1..8 stops + exact widths;
     `colour_library_store.h` is actual bounded parser/checksum/CRUD/capture/apply.
     Separate profile `colour-library.txt`; no preset/picker migration. New only
     uses free slots, explicit confirmed Update/Delete, separate Rename. Failed
     I/O does not publish success; reload retains unrelated sequential edits,
     selected-entry snapshot conflict refusal is not an interprocess lock.
     `colour_library.c` is modal Soft Slate; Use/Link copies colours/widths only.
   - `GroupCfg.white[3]`/OutputBalance: independent0..100 RGB attenuation per
     output, neutral100 defaults. Native scoped JSON merge/theme/CLI startup;
     legacy PS startup retains saved six gains, explicit CLI wins. One immutable
     live snapshot/render-boundary read; shared Alive retains destination gains.
     SetZoneG applies after unchanged curve/clamp, before channel max/dither;
     Solid/leave-white also calibrate, raw zone/chase diagnostics do not.
     Link/whole-look/library do not copy gains. No palette/master rewrite, gain
     boost, measured profile or physical white/brightness-recovery claim.
   - Palette preview: intended RGB after effect/brightness, before white balance/
     channel maxima/dither; staging + accepted snapshot, including zero gains.
     Complete-success/unchanged Push promotes, failed/partial does not. HID cache
     unchanged. Native Bar X mirrored only, no lamp/input reversal; Current/blue,
     Destination/gold-ring lane uses width/canonical path, not measured front.
     Off/stale/owner/flags reject; no fabricated count. Face input expands detected
     centre travel by rectangle width, CameraMirror once, no extra aim/deadband
     inset; front-half projection retained. Fixed120Hz P4/D4/I0, accel<=0.45,
     existing pace cap, arrival guard and smooth edge revoke; other motion intact.
     Separate Keyboard/Light Bar colour panels, one shared activity card below:
     Doing/State/Energy/Interest/Why and both Current/Destination lanes, independent
     of settings tab. Resting holds entry pose/Bar projection; existing Breathing
     curve in a fixed local pool, five-second cycle, wall-time entry/wake blend.
     Saved Breathing/energy/sleep/wake/Off policy intact; A4 unchanged. Windows
     appearance, camera feel and physical white/front/order/flicker OPEN.
   - Face Tracking `facetrack` appended23; independent pose-only `faceFollow`,
     existing damped Steer/no Advance, own palettes/gains/brightness/maps/fades.
     Camera+HeadTracking/lit/session; loss holds, revocation resets; Alive wins
     coexistence. Native face-only card/no Energy/Interest, optional checked
     F1=29bytes after unchanged A4; bad/stale/mismatch cannot be current.
     ASUS G615JPR-family spec says array, not usable driver direction; no radar.
     Options/Front microphone capability: explicit one-off native worker, GET-
     only endpoint/topology/IAudioClient mix-format/IKsControl geometry. No
     Initialize/Start, capture, files/upload/config/consent/default-device changes.
     Driver count/coordinates != exposed raw channels/bearing; unknown != single.
     Max32 endpoints/64 elements, checked786-byte geometry, memory-only report;
     10s cooperative budget/late-result discard/no query overlap until thread exit.
     `test-microphone-capability.md`; physical capability still unverified.
   - Crash-isolation discipline: one app-C change per commit; `0edce0a` is the pure baseline.
4. **UI & Branding (`docs/UI_STYLE_GUIDE.md`):** Soft Slate (`#181B24`), Tri-Spoke Core (never the old compass). Native header emblems float on transparency. Per-app icons retain approved slate-medallion family art with transparent outer margins. Undahang's approved `icon-undahang-wave-v1.png` master is read-only during regeneration; Infill art stays unchanged.

## Git / Sandbox Gotchas

- Run `bash tools/sync_branch.sh` each turn; sandbox Git metadata may reset.
- Commit/push only the active Arena branch; never main or force-push.
- Download links need cache-busting `?v=<commit>`; when pixels change, prefer NEW FILENAMES (stale GitHub/Windows caches otherwise serve old art).
