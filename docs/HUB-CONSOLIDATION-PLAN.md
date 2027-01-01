# Hub consolidation plan

## Current correction: one presentation window, not a controls popup

**Owner-authorized; implementation OPEN.** The intended product is one Hub
window with top navigation between the existing Home/catalogue, the project
plan/report views, actual app interfaces (including Notes) and Settings. The
separate App controls (F7) window in3.0.0 does **not** satisfy this. Four bounded
adapters, boundary explanations or native launch buttons must not be labelled
full app integration. One presentation window does not require one executable:
retain independent engines/state and explicit native fallbacks where hardware,
privilege, privacy or the host requires them.

Two hosted messages were recovered, actually read and remotely acknowledged.
Their private bodies/identifiers remain outside public records. Retain the
repeated-UAC issue as a separate OPEN report; its source and cause are not yet
established. Earlier Pilot-specific approval remains historical, not proof that
this newer prompt-burst report is fixed. No additional log request.

### Small delivery chunks and acceptance

1. **Scope checkpoint (227e99f):** corrected the acceptance and opened draft
   PR18; no merge. That documentation-only checkpoint changed no app payload.
2. **Shared shell - implemented in3.0.1:** native top navigation now
   selects Home, the existing three project/report views, the explicitly partial
   app-controls page and Settings in the same Hub frame. The pages are owned
   children, not foreign reparenting or replacement launcher windows. Leaving
   a page retains its controls, project filters/details and local edits. Native
   dialogs use the root owner; scrolling/focus, keyboard and DPI have one shell
   position owner. Home ordering/pins/hidden-item stability/disk-first saves,
   existing instance/tray/reveal/update routes and independent engines remain.
   This completes the first code chunk, **not actual app/workflow integration**.
   [Shell contract, checks and unclaimed acceptance](../.agent/runbooks/test-hub-shell.md).
3. **NEXT - Notes app page:** provide the actual composer, durable queue and
   honest pairing/Saved/Read behavior inside the shell, not just receipt controls
   or an Open button. Retain one private outbox/receipt writer and the existing
   retry/privacy contract; navigation alone must not send or acknowledge notes.
4. **Other app pages:** migrate normal useful workflows in bounded chunks using
   existing owners. State every still-native/host-only function explicitly;
   do not equate the previous limited controls with complete app interfaces.
5. **Repeated UAC - OPEN:** inspect actual elevation entry points and duplicate
   launch paths before selecting a repair. Root-modal ownership is a shell fix,
   **not** a diagnosis or repair of repeated prompts. No UAC disabling, elevated
   Hub/writable Prism chain, generic broker or deferred-worker revival.

Batch independent reads and use targeted development checks, not repeated broad
campaigns for documentation edits. Behavior changes retain regression/mutation,
Windows build/check and full delivery gates, then verified implementation and
separate release-marker commits. Draft work is not a release. All20 stable
parent IDs,32 known plan items, the completed design child, approvals/history
and deferred work remain; missing-request reconciliation stays **OPEN**. These
two recovered notes do not prove every previously missing request was recovered.

## Previous bounded release (history; not the corrected acceptance)

**Owner-authorized Hub v3 implementation: bounded controls software-delivered.** The planning-first task was
completed at `d721f98`; the owner then explicitly authorized combining real
controls in Hub. That design history is retained, not a request for another
app choice or another approval of the settled scope. That bounded release selected3.0.0; the shell source is3.0.1;
[RELEASED](../.agent/RELEASED) remains the exact app-release authority.

The native **App controls (F7)** workspace is wired to four app-owned adapters: DNS,
Lighting, Audio and Weather. These are real explicit mutations, not read-only
installation details relabelled as integration. Existing independent app
engines, formats and native fallbacks remain. Notes/Guard and Orca/Minecraft
pages explain the safe ownership boundary instead of inventing an unsupported
composer, device-policy or host API.

[Implemented control/protocol contract](HUB-CONTROLS.md) and
[verification/remaining acceptance](../.agent/runbooks/test-hub-controls.md).
All20 parent IDs/approvals/history remain; reconciliation stays OPEN. The HC-00
plan is done; private, privileged, advanced and host-specific work is not
silently completed by the first shared-control release.

## Recommendation in plain terms

Make Hub the main place to **view and control** suite apps, not the process that
performs every app's work. Introduce native Hub detail pages gradually; keep the
existing engines, hardware access, networking and host-specific code in their
own processes. Keep native windows available as fallbacks during migration.
A page failing, closing or refreshing must not restart an engine or change a
setting. A stalled engine must not freeze Hub or the other apps.

The original recommendation began with a **read-only DNS Pilot details page**.
That design baseline is preserved in Git history. The subsequent v3 approval
covers the useful live snapshots and explicit owner-controller controls now
implemented; it does not authorize sensitive inputs, a new protected-worker
migration or a broad execution broker. Viewing/refreshing remains read-only.

### Decisions and approval status

| Decision | Status |
| --- | --- |
| Retain the entire project list/history; defer the owner-deprioritized work | Owner instruction; in force |
| Produce the complete consolidation map before implementation | Completed design at d721f98 |
| Hub pages backed by independent existing app engines | Owner authorized; implemented for four safe app surfaces |
| DNS details, live snapshots and explicit owner-controller commands | Implemented with fixed-purpose explicit UAC; network/installed acceptance separate |
| Merge all executables, elevate Hub or replace every native window | Not selected; not part of this proposal |
| Train a neural network or activate microphone/camera/location/capture inputs | Not authorized by this plan |

## 1. Existing inventory and compatibility baseline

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

The bullets above retain the planning inventory. The new adapters and third
project-strip action are documented below; existing tray/Settings routes remain.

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

Every row retains the full design scope, not a claim that every advanced
control is delivered. Implemented shared controls are distinguished from native-
only/blocked surfaces in [the current contract](HUB-CONTROLS.md). Listing an input
is not consent to turn it on or change its defaults. Stable catalogue IDs and
package/capability/installed-path identities are retained.

| ID / feature | Proposed Hub surface | Keep as the work/state owner | Current seam and implementation gap |
| --- | --- | --- | --- |
| `hub` - Project Hub | Home/catalogue, app details, branch/update controls, suite settings, private manual backups, Project plan/Updates/Current request | Hub owns the shell, delivery, local project overlays and existing manual backup UI, not companion engines | App controls is a third project-strip action; the five top controls and three project views remain |
| `dnspilot` - DNS Pilot | Saved vs live Auto/interval, benchmark progress/results, active resolver summary; later explicit Test/Apply/Auto/interval controls | Pilot's benchmark/watch/apply workers, adapter validation and protected opening | Pilot-owned snapshot/controller adapter and fixed-purpose same-image UAC helper implemented; startup INI editing remains saved intent |
| `kbl` - Prism Lighting | Intended Keyboard/Bar previews, master/effect/palette and per-output controls, Alive status; consent controls only in a separately approved scope | One existing native/PowerShell engine, HID/frame ownership, hotkeys, pacing, saved effects and input lifetimes | Native adapter implements exact master, scoped on/brightness/speed/procedural effects; input-reactive/sensor-enabled setups and advanced controls remain native-only |
| `audioswitcher` - Audio Switcher | Output selector and per-app volume/mute, with explicit changes | Existing Core Audio device/session enumeration and remembered levels | Native COM/UI-thread adapter implemented; exact ordered endpoint/session-instance IDs and generations bind controls, not names/PIDs |
| `weatherradar` - Weather Report | Selected saved place, exact-point rain summary, planner and radar details; explicit location action only if selected later | Existing provider/cache/forecast/radar workers, location consent and rain-watch episodes | Adapter shares accepted forecasts, saved-place selection and explicit refresh; planner/map/radar detail remains native; no duplicate poller or location watcher |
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
to the owning Windows user. No data is moved into Hub. Publishing plan/status
metadata reads no private runtime data; the local controls receive only their
bounded current app snapshot.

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

## 3. Hub organization

Keep the main screen uncluttered. App controls uses a compact app selector,
one selected-app pane and a small status header,
not every app's complete control panel on the Home screen. Keep advanced,
rare or consequential actions behind named details/confirmation controls.

Retain the current catalogue/Open fallback and five existing top controls. The
authorized navigation adds App controls beside Updates/Project plan. Reuse Project plan, Updates and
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

These are the implementation requirements. Planning-only tray/file routes were
**not existing APIs** for live control; the bounded v1 adapters are now real
local APIs, not generic command or state-file brokers:

1. **One logical state owner.** Reuse the app's validated controller and saved
   format. Do not create a second settings schema. Existing narrow Hub editors
   remain until a reviewed compatibility transition; do not clone them into a
   new page and introduce competing writes. Preserve unknown fields, pending
   edits, exact master values and current merge/failure behavior.
2. **Saved intent is not live acknowledgment.** Show independent states for
   installed/build identity, window/process presence, saved settings, accepted
   runtime snapshot and pending commands. Unknown/stale/disconnected stays
   labelled. An old result or successful file write is not a healthy live app.
3. **Read-only bridge first.** The app-owned local interface requires explicit
   version/capability negotiation, bounded data/time/queues and identity checks
   for the intended user/session/running image. Protocol v1 fixes its transport
   and per-app operation limits; exact definitions are linked in the control
   contract. Existing tray events/files and the
   disconnected protected-worker foundation are not such a general protocol.
4. **Explicit commands.** Each allowlisted operation needs an operation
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

## 5. HC implementation sequence and retained exit gates

This retains the design sequence **within consolidation**, not a revived
mandatory worker/lighting queue. The owner authorized the four safe app-control
increments; private/privileged/host-specific expansion keeps its own boundary.
No dates or completion percentages are inferred from elapsed time.

| Phase | Current deliverable / standing | Retained verification / expansion gate |
| --- | --- | --- |
| HC-00 - plan | Completed source-grounded map and retained history | Completed design is not erased or confused with acceptance |
| HC-01 - read-only first page | App controls shell, safe discovery and native fallback implemented | Opening/refreshing launches no helper or engine and writes no settings; keyboard/DPI/unknown labels remain required |
| HC-02 - one live adapter | Pilot-owned bounded live snapshot implemented | Real image/token/session/version/deadline checks; unavailable/old process refuses safely; no deferred worker prerequisite |
| HC-03 - first controls | Explicit Pilot Auto/interval/Test/Apply through existing owner, with same-image UAC helper | Fixed numeric operation set; stale/replay/unknown outcomes; admission is not completed DNS/network acceptance |
| HC-04 - additional pages | Lighting, Audio and Weather adapters and useful explicit controls implemented | Per-app identity/state/failure tests; no sensor activation or second engine/poller/writer; advanced surfaces stay native |
| HC-05 - private/privileged and host-specific areas | Boundary pages delivered, not private composer/Guard policy/host runtime integration | One Notes writer; safe unblocked privilege seam; real supported Orca/Minecraft API required; unsupported controls stay unavailable |

**Current next:** use the verified first v3 control set through the normal
selected-branch update, retaining native/installed/hardware acceptance and the
advanced/private/privileged/host ownership limits separately. The old
"HC-01 only, before the plan is reviewed" recommendation is completed planning
history, not a new approval gate. Owner-handled worker, lighting, backup and
independent Tray follow-ups are not reinstated as prerequisites.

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

## 8. Design history and verification boundary

The original d721f98 plan was documentation/inert metadata only: no app source,
executable, version or release marker changed to produce that proposal. It was
not a working live bridge and carried no implicit implementation approval.
The owner subsequently authorized v3; current source implements the adapters
and controls described above. Regression checks preserve the catalogue/manual
App Review map, all phase IDs, ownership/safety boundaries and completed design
child while leaving the broader consolidation parent awaiting acceptance.

Build/check/mutation and isolated native evidence is maintained in the linked
runbook, not inferred from this inventory. Windows appearance/accessibility,
real DNS outcome, Core Audio hotplug, provider behavior, physical capture/LEDs,
microphone bearing and owner acceptance remain separate. No additional log request.
