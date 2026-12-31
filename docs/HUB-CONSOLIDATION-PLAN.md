# Hub consolidation plan

**Status: planning approval only. This is a proposal, not an implemented merger.**
The owner selected the full consolidation plan before choosing the first code
increment. The recommended control/process split below has not been approved as
runtime behavior. Hub 2.8.84 and every companion remain unchanged.

## Recommendation in plain terms

Make Hub the main place to **view and control** suite apps, not the process that
performs every app's work. Introduce native Hub detail pages gradually; keep the
existing engines, hardware access, networking and host-specific code in their
own processes. Keep native windows available as fallbacks during migration.
A page failing, closing or refreshing must not restart an engine or change a
setting. A stalled engine must not freeze Hub or the other apps.

Start, if approved, with a **read-only DNS Pilot details page** using existing
installation/window and saved-setting information. Label saved Auto/interval
as saved settings, not live runtime state. Add live status only after a real,
bounded, identity-checked app interface is implemented and tested. This first
candidate does not change DNS, run benchmarks, launch an elevated helper or
make the deferred Guard/Prism worker project a prerequisite.

### Decisions and approval status

| Decision | Status |
| --- | --- |
| Retain the entire project list/history; defer the owner-deprioritized work | Owner instruction; in force |
| Produce the complete consolidation map before selecting implementation | Owner-selected current task |
| Prefer Hub pages backed by independent existing app engines | Recommendation for review, not runtime approval |
| Start with read-only DNS details, then add live status and explicit commands | Proposed first sequence, not approved |
| Merge all executables, elevate Hub or replace every native window | Not selected; not part of this proposal |
| Train a neural network or activate microphone/camera/location/capture inputs | Not authorized by this plan |

## 1. What already exists

- The catalogue manages nine entries: six desktop companions, two independent
  Orca plugins and the Minecraft mod. App Review is a separate manual utility,
  not a current catalogue entry. There are eight Windows build targets including
  Hub and App Review. See [catalogue](../suite-apps.json) and
  [card definitions](../project-hub/src/parts/card_defs_verbs.c).
- Hub already has branch-aware released updates, show-or-launch handling,
  grouped tray actions, a narrow Settings page and backups/palettes. Project
  plan, Updates and Current request are project views, not app control pages.
- [Tray actions](../project-hub/src/parts/tray_unified.c) include explicit
  open/hide/quit and selected app-specific CLI/one-shot routes. They are not a
  general acknowledged settings/status API. A successful launch request or a
  visible window does not prove the engine accepted a setting or is healthy.
- [Settings](../project-hub/src/parts/settings_page.c) already writes the
  owning apps' narrow formats. Lighting's checked panel/live-file edits are
  different from DNS Auto/interval INI edits: **DNS reads those at startup**,
  and the current Settings page explicitly says restart is needed. Do not
  silently relabel that saved state as live synchronization.
- Guard and DNS currently request administrator rights; Hub, Notes, Audio,
  Weather, App Review and the Lighting manifest use `asInvoker`. This does not
  force a lower token when the caller is elevated, nor prove Lighting's device
  dependency chain is safe to elevate. Protected Pilot setup is a separate
  existing opt-in route, not a general app broker.

**Inventory exception:** the style guide mentions Arena Link Windows, but
`arena-link-windows/` has no tracked source, build target or catalogue entry in
this checkout. Retain it as a historical design reference, not a running app or
an approved migration target. Its requirements/source would need reconciliation
before a separate integration could be planned.

These are source observations, not new installed/hardware acceptance. Relevant
anchors: [Hub activation](../project-hub/src/parts/app_activation.c),
[DNS config](../dns-pilot/src/parts/config.c),
[protected Pilot](../project-hub/src/parts/protected_pilot.c), and each app's
`src/manifest.xml`.

## 2. App-by-app control and process map

Every row is a **candidate scope**. Listing a control is not permission to turn
it on, change its defaults or claim its integration already exists. The stable
catalogue IDs are retained; no package, capability or installed-path rename.

| ID / feature | Proposed Hub surface | Keep as the work/state owner | Current seam and implementation gap |
| --- | --- | --- | --- |
| `hub` - Project Hub | Home/catalogue, app details, branch/update controls, suite settings, private manual backups, Project plan/Updates/Current request | Hub owns the shell, delivery, local project overlays and existing manual backup UI, not companion engines | Existing source; new app-detail navigation/layout is still a proposal |
| `dnspilot` - DNS Pilot | Saved vs live Auto/interval, benchmark progress/results, active resolver summary; later explicit Test/Apply/Auto/interval controls | Pilot's benchmark/watch/apply workers, adapter validation and protected opening | Existing Open/tray one-shots and startup INI editor; no general live snapshot/acknowledged control interface established |
| `kbl` - Prism Lighting | Intended Keyboard/Bar previews, master/effect/palette and per-output controls, Alive status; consent controls only in a separately approved scope | One existing native/PowerShell engine, HID/frame ownership, hotkeys, pacing, saved effects and input lifetimes | Existing scoped settings/files and tray toggles are narrow; full page needs an owned snapshot/command interface, not a second lighting engine |
| `audioswitcher` - Audio Switcher | Output selector and per-app volume/mute, with explicit changes | Existing Core Audio device/session enumeration and remembered levels | Open/quit exists; no Hub session-control API established. Commands must bind the selected current session/endpoint, not a stale row index or name |
| `weatherradar` - Weather Report | Selected saved place, exact-point rain summary, planner and radar details; explicit location action only if selected later | Existing provider/cache/forecast/radar workers, location consent and rain-watch episodes | Current app owns staging and late-result rejection. A page must share accepted state, not start a duplicate provider poller or location watcher |
| `agentnotes` - Agent Notes | Private composer/activity view if separately approved; preserve Queued/Saved/Read distinctions and manual fallback | One existing outbox/receipt writer and its approved transport; keys remain private | Current Open and generic waiting-alert integration is not a composer API. Do not let Hub become a second outbox writer or retry the blocked hosted service |
| `btguard` - Bluetooth Guard | Device/review list and policy status; later explicit Accept/Auto-Connect/Deny/Forget and Guard controls | Guard's address-based policy/controller, profile preservation and existing privilege boundary | Current tray toggle is not a device-management API. Integration must refuse blocked/unverified routes; no relaunch for evidence, broad elevation or mandatory worker migration |
| `orca` - Undahang | Install/version/help/setup entry and current host-integration limits | Orca's plugin host, config scope, callbacks and Undahang engine | Existing management is usable; live host settings/toolpaths need a real supported host seam. Automatic processed current-slice preview remains blocked |
| `unlayered-infill` - Unlayered Infill | Its own install/version/help/setup entry, separate from Undahang | Its own Orca capability/settings and Infill engine | Keep independent package/capability identities and process-only setup approvals; no guessed native reload/export API |
| `hud` - Spatial HUD | Install/version/game-profile management and guide entry | Minecraft/Fabric/JVM and the mod's in-game settings/rendering | No game runtime control API established. Do not embed the renderer in Hub or imply restoration of archived HUD methods |
| `appreview` - App Review | Documentation/manual-tools entry at most until a launch entry is separately approved | Existing on-demand selected-window capture utility | Not a current Hub button. Capture requires checked running windows; no automatic capture or target UI action. The separate native verification kit remains manual/unrun |

Key behavior sources: [DNS runtime](../dns-pilot/src/parts/auto_watch.c),
[Lighting contract](../keyboard-lighting/ALIVE.md),
[Audio implementation](../audio-switcher/src/audio_switcher.c),
[Weather behavior](../weather-radar/README.md),
[Notes delivery](../agent-notes/README.md),
[Guard policy](../bluetooth-guard/src/parts/device_policy.c),
[Orca setup](ORCA-SETTINGS-SETUP.md),
[HUD scope](../spatial-hud-template-26.3/README.md), and
[App Review](../app-review/README.md).

### Existing saved-state ownership

Paths below are existing formats, not new Hub storage. `%LOCALAPPDATA%` refers
to the owning Windows user. No data is moved or read by publishing this plan.

| Owner | Existing persistence | Compatibility rule for a future page |
| --- | --- | --- |
| Hub | `ProjectHub/config.ini`; branch-scoped `project-local-*.tsv` overlays and `project-cache-*.tsv`; separate private backups/vault key | Preserve branch selection, pins/order/drafts and release/cache validation. Do not combine runtime state with the public feed |
| Pilot | `DnsPilot/config.ini`: Auto, IntervalMin, LastV4/LastV6; narrow one-shot flags | Auto/interval are startup-read saved intent; saved resolver history is not an OS query. Later live commands must use Pilot's controller |
| Prism | `KeyboardLighting/panel.json`, `theme.json`, `hold_mode.txt`; separate presets/palettes and transient frame/status files | Preserve saved/live distinction, exact brightness, unknown fields, existing checked-write rollback and one engine. Status files are not a generic command protocol |
| Audio | `AudioSwitcher/levels.txt`; live Windows endpoints and sessions | Preserve remembered per-app keys while validating live session/endpoint identity. Hub does not become a second levels writer |
| Weather | `WeatherRadar/config.ini` places/preferences and `cache/` | Preserve saved place/selection, provenance, attribution and expiry. A cached place/fix is not new location consent or a fresh provider result |
| Notes | `AgentNotes/config.ini`, `outbox/`, `receipts/`, `history.txt` and private connection key | Keep one durable writer and exact receipt states; no importing keys, messages or queues into Hub's public metadata |
| Guard | `BluetoothGuard/rules.txt` and transient heartbeat/one-shot files | Keep address-based approval/denial and Windows pairing distinct; do not edit rules behind a running controller or treat heartbeat counts as device-health proof |
| Orca plugins / HUD | Host-owned capability/global/preset config, stable plugin aliases and in-game mod config | Keep the existing host save/override and version boundaries; no guessed Hub-side write to an active host's config |

Source anchors: [Hub paths](../project-hub/src/parts/version_probe_cache.c),
[local overlays](../project-hub/src/parts/project_feed.c),
[Prism paths](../keyboard-lighting/src/parts/picker_window_entry.c),
[Audio levels](../audio-switcher/src/parts/remembered_levels.c),
[Weather places](../weather-radar/src/parts/places.c),
[Notes storage](../agent-notes/src/parts/config_outbox.c) and
[Guard paths](../bluetooth-guard/src/parts/bt_actions.c).

## 3. Proposed Hub organization

Keep the main screen uncluttered. A candidate application-details view would
use a compact app selector, one selected-app pane and a small status header,
not every app's complete control panel on the Home screen. Keep advanced,
rare or consequential actions behind named details/confirmation controls.

Retain the current catalogue/Open fallback and five existing top controls until
a navigation increment is explicitly approved. Reuse Project plan, Updates and
Current request rather than duplicate their filters, local order or drafts.
Orca plugins and the game mod retain their managed-item identity. Manual tools
stay separate from routine app operation.

Use [Soft Slate](UI_STYLE_GUIDE.md): native keyboard-accessible controls, rounded
surfaces, the canonical Tri-Spoke engine, restrained sky/mint/amber accents,
quiet metadata and status words rather than colour alone. Preserve focus,
selection, scroll position, active dialogs and DPI/resize behavior. Do not
reparent foreign windows, drive their UI with synthetic input or create hidden
copies of another app's entire window. No icon redesign or series renumbering.

## 4. State, interfaces and failure ownership

These are proposed requirements for any future interface, **not existing APIs**:

1. **One logical state owner.** Reuse the app's validated controller and saved
   format. Do not create a second settings schema. Existing narrow Hub editors
   remain until a reviewed compatibility transition; do not clone them into a
   new page and introduce competing writes. Preserve unknown fields, pending
   edits, exact master values and current merge/failure behavior.
2. **Saved intent is not live acknowledgment.** Show independent states for
   installed/build identity, window/process presence, saved settings, accepted
   runtime snapshot and pending commands. Unknown/stale/disconnected stays
   labelled. An old result or successful file write is not a healthy live app.
3. **Read-only bridge first.** A future app-owned local interface needs explicit
   version/capability negotiation, bounded data/time/queues and identity checks
   for the intended user/session/running image. Choose and review its transport
   and per-app limits before coding it. Existing tray events/files and the
   disconnected protected-worker foundation are not such a general protocol.
4. **Explicit commands later.** Each allowlisted operation needs an operation
   ID, target identity/generation and acknowledged outcome. Reject stale or
   mismatched targets; never replay a possibly completed side effect merely
   because a reply was lost. DNS changes, pairing/Forget, preset writes and
   restores need their existing safeguards and any new confirmation decision.
5. **No arbitrary execution seam.** No generic shell, script/DLL/config path,
   public-feed command or broad window-message authority. Never elevate Hub to
   solve transport problems, weaken UIPI/security, adopt writable Highest tasks
   or elevate Prism's writable dependencies wholesale. A missing safe seam
   blocks that app's controls, not every other app's page.
6. **Independent lifetimes.** No hardware/network/COM work on Hub's paint path.
   Use owned asynchronous results and discard stale, wrong-page or wrong-build
   replies. No unbounded joins, detached ownership or overlapping device owners.
   Closing an app page or Hub does not imply Stop/Off; no new auto-launch,
   restart, shutdown, tray or startup behavior is selected by this plan.
7. **Private data stays private.** Runtime app state does not enter the public
   project feed. Notes bodies/queues/keys, location coordinates, device identity,
   credentials, raw captures and sensor data must not be exported by plan/status
   publishing. A private page does not itself authorize acquiring any input.

The public JSON/TSV remains inert project metadata, never the control transport.
Copy request remains manual clipboard handoff, not remote Arena submission.
Notes Saved/Read, vault approval, update authority and sensor consent are
independent; none grants another capability.

## 5. Candidate implementation sequence and exit gates

This is the proposed order **within consolidation**, not a revived mandatory
worker/lighting queue. Each write-capable app increment needs an approved scope.
No dates or completion percentages are inferred from elapsed time.

| Phase | Proposed deliverable | Exit gate before moving further |
| --- | --- | --- |
| HC-00 - plan | This control/process map, source inventory and retained work | Plan delivered; recommendation clearly distinguished from approval |
| HC-01 - read-only first page | DNS Pilot details: existing install/window facts and saved Auto/interval; live state explicitly unknown; retain Open/Settings | No helper launch, probe or DNS/config write from viewing/refreshing. Clear source/age/unknown labels. Keyboard/DPI/offline/stale tests |
| HC-02 - one live adapter | A reviewed Pilot-owned read-only snapshot bridge, then live benchmark/watch presentation | Bounded identity/version/cancellation tests; missing/elevated/old helper refuses safely. No setting changes and no dependency on deferred Guard/Prism workers |
| HC-03 - first controls | Explicit Pilot Test/Apply/Auto/interval actions through its existing controller | Scope approved; real acknowledgments, duplicate/stale command handling, failure/pause and existing DNS-tool/protected-opening gates. No owner-network success inferred from mocks |
| HC-04 - additional pages | Per-app Lighting, Audio and Weather increments, independently reviewable | Each snapshot/control adapter has its own state/consent/DPI/lifetime and failure tests. No second engine/poller or settings reset |
| HC-05 - private/privileged and host-specific areas | Notes composer only with one writer; Guard controls only through a safe unblocked seam; plugins/HUD remain host-managed; manual tools stay explicit | Separate privacy/privilege/host scope approvals. Unsupported capabilities remain unavailable; deferred native/physical work is not silently reactivated |

**Recommended next code candidate:** HC-01 only. It is useful without claiming
live DNS control and does not require reopening owner-handled worker, lighting,
backup or independent Tray work. It remains a recommendation, not permission
to implement HC-01 or any later phase before the plan is reviewed.

## 6. Compatibility, rollout and rollback

- Keep existing EXE names, catalogue IDs, capability names, config locations,
  shortcuts and independent native windows working during staged rollout.
  Do not remove or hide a fallback as the first integration step.
- Preserve startup choices, single-instance/reveal/modal behavior, exact saved
  preferences and the unified-tray fallback. APP-05 installed acceptance is not
  closed by consolidation; independent Lighting Tray remains a separate item.
- Build and test Hub plus only the companions whose adapters change. Behavior
  increments require regression/mutation coverage, full build/check/mutation
  gates, native boundary checks and honest installed acceptance separation.
- App downloads continue to follow the selected branch's RELEASED marker:
  verified implementation commit, then separate marker commit. Preserve
  close-and-prove-stopped replacement and explicit protected update approval.
  A UI/adapter version mismatch disables new controls and retains the native
  fallback; it must not downgrade state files or guess a compatible protocol.
- A rollback keeps user data and current app-owned state intact. Do not replay
  old commands, import older defaults, stop an engine or reset consent to make
  a previous page appear functional. No force-push, main merge or silent restart.

## 7. Retained work and what this plan does not finish

All20 stable parent IDs and history remain; missing-request reconciliation is
OPEN. The plan-design child can be complete without completing its parent
`FUTURE.hub-consolidation` implementation task.

- Workers/physical PrintScreen and LED/Bar/face tuning: mostly owner-handled,
  DEFERRED / NONBLOCKING; not newly measured or required before HC-01.
- Balance/Steady/manual backups and independent Lighting Tray: DEFERRED /
  NONBLOCKING, not done. Do not schedule repeat logs or an acceptance matrix.
- Genuine microphone direction: needs supported capability AND separate consent;
  no activation, guessed bearing or metadata-as-direction substitute.
- Automatic current-slice preview: still blocked on Orca's supported final
  processed-output handoff. [Source review](ROADMAP.md#current-slice-handoff-review).
  An install/help page or this consolidation plan does not solve it.
- Future neural work: retained and unstarted; no training/runtime learning or
  implicit sensor activation. Owner-deferred items are not mandatory gates.
- Hub/Pilot/APP-05 installed acceptance stays separate. Prior UAC/Open/Save/M4
  approvals stand; icons/renumbering PAUSED, Orca research PARKED and additional
  optimization DEFERRED.

## 8. Verification boundary for this document

The inventory is grounded in the linked current source, not a native run or a
new host/device experiment. Regression checks ensure all catalogue entries,
manual App Review, phase IDs and the proposal/privacy boundaries remain listed,
and that a completed plan child is not presented as a completed merger.
Build/check results validate repository consistency, not a working live bridge,
Windows appearance, microphone bearing, DNS outcome, physical capture or LEDs.
No app source, executable, version, startup/task, engine or release marker is
changed to produce this proposal.
