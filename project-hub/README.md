# Project Hub

This concise Git entry point preserves the active artifact and its offline role.

The full pre-migration narrative and history are preserved in the [Tests Repository Documentation Archive](https://docs.google.com/document/d/1XTRAFNzKzrKLyo5BrGinvtbg-RQoNAymHIWEg6Ba7io/edit?usp=drivesdk). Git retains only material required to build, run, test, release, or recover the project offline.

## One-window shell (3.0.1; app integration still open)

Top navigation keeps **Home**, **Projects / reports**, **App controls (partial)**
and **Settings** in the same main Hub frame. The existing Current request,
Updates and Project plan are real retained pages, as is Settings; leaving a page
no longer destroys/reopens a second workspace. F6/Ctrl+U/Ctrl+P/F7 select those
same pages. Ctrl+Tab / Ctrl+Shift+Tab cycle pages; Alt+Home returns to Home. Esc
first cancels a project drag or native dropdown, otherwise returns Home.

Small/high-DPI screens scroll the existing project/Settings canvas with focused
controls brought into view. Native prompts belong to the main frame. Catalogue,
priority/pins/drafts, app state/owners, instance/tray/reveal/startup choices and
update safeguards remain. Only Hub's payload changes in this chunk.

**Not yet full integration:** the app-controls page still contains only the
four bounded adapters below. The actual Notes composer and durable queue are
next, then further normal app workflows. Repeated UAC is a separate unresolved
report; modal-owner cleanup is not a UAC fix. `.agent/RELEASED` alone names the
published implementation, not a source heading or a branch tip.
[Shell contract and verification](../.agent/runbooks/test-hub-shell.md) ·
[Full corrected scope](../docs/HUB-CONSOLIDATION-PLAN.md).

## Previous bounded Hub v3 release - shared app controls

**App controls (F7)** beside Updates/Project plan opens real DNS, Lighting, Audio and
Weather controls backed by the existing app-owned engines/state. Nothing starts
on opening/refreshing; native windows remain available. Input-reactive Lighting
setups, private Notes/Guard and Orca/Minecraft boundaries remain explicit, not
fake completed integrations. Original catalogue/top controls and project order/
pins/drafts are retained. Hub3.0.0 is software-delivered; `.agent/RELEASED` alone names the
published implementation.

[Controls and protocol](../docs/HUB-CONTROLS.md), [completed plan/current map](../docs/HUB-CONSOLIDATION-PLAN.md),
and [verification/acceptance](../.agent/runbooks/test-hub-controls.md). Update Hub
plus the four changed companions normally; retain startup/tray/consent choices.
No additional log request.

## Reliable local priority and drag ordering (2.8.84)

Project plan has one priority order across categories, with explicitly pinned
items kept at the top. Drag the six-dot grips or use Move up/down / Ctrl+Up/Down.
The sky line shows the insertion position; list edges auto-scroll and Esc cancels.
Filters do not create independent orders: a move inserts beside its visible
anchor while every other item, including hidden rows, keeps its relative order.
Pin/Unpin remains explicit; crossing a pinned boundary does not change it.

The three project views have clearer headings and spacing, a wider plan list,
and a compact toolbar. **More** contains Rename draft, Remove draft and Reset
local priority/pins; the latter preserves drafts. Right-click/Shift+F10 remains
an alternative. Saves are disk-first with checked feedback; selection is kept
by stable ID, and invalid local files remain untouched. Main catalogue, settings,
startup and branding are unchanged. Installed appearance/accessibility/upgrade
acceptance remains open; see the contract and verification links below.

## Updates, current request and project plan (2.8.83)

The fixed strip above **General apps** shows the current published request,
coarse milestone percentage and checkpoint age. Click it/F6 for steps and
last/next actions. **Updates**/Ctrl+U opens the suite-wide date/version timeline
with app filters and Added / Changed / Fixed groups. **Project plan**/Ctrl+P
opens categorized search/status filters and click-through details, preserving
accepted history and all 20 retained IDs plus their pending subitems.

Local order, pins and editable drafts are saved only for this Windows user and
selected branch. They do not change published priority, approval or completion.
**Copy request** is a manual clipboard handoff to paste into Arena: no remote
prompt, automatic submission or backend is introduced. The inert public feed
has its own bounded worker and last-good fallback/cache, independent of binary
update authority; `.agent/RELEASED` still controls all app installs/updates.
Fresh polling is not fresh work. Old/offline/invalid/wrong-branch states are
labelled without inventing progress. No startup/settings/security/input changes.

Only Hub changes for this feature; matching Pilot/other companion payloads are
unchanged. Installed visual/keyboard/DPI/online/upgrade acceptance remains open,
separate from portable regressions or isolated Windows CI. [Contract and privacy
workflow](../docs/HUB-PROJECT-VISIBILITY.md) · [Checks and acceptance
boundaries](../.agent/runbooks/test-hub-project-visibility.md).

## Retryable companion tray reunification (2.8.81)

Update the matching six companion apps as well as Hub through the normal
selected-branch update flow. A rejected icon deletion no longer strands a
companion beside Hub: its existing timer keeps reconciling, even after a delayed
Explorer broadcast clears local state. When Hub is absent/unreadable, missing
fallback icons recover; a duplicate identity is repaired instead of being
mistaken for a missing registration. Same icons, callbacks, preferences and
safe controls; no startup registration, app/window launch, hardware action,
ACL/manifest/security change or extra timer. The earlier 2.8.80 focus repair is
included, not rolled back. **Installed Explorer/sign-in/soak acceptance stays
OPEN**, distinct from the production replay and isolated Windows CI.
[Reproduction, repair and boundaries](../.agent/runbooks/test-hub-startup-tray.md).

## Guard/Prism fresh-input focus handoff (2.8.80)

With the matching Guard and Prism updates, a pending Open retains its original
input and yields to newer input even before Windows changes foreground. Known
current receivers use only their guarded owning-UI request: no parallel foreign
async show/position/focus and no direct duplicate's later event/`show.flag` echo.
A rejected current post never authorizes those unguarded fallbacks. Older apps
retain compatibility. No restart/second process or capture launcher/remap/hook/
policy workaround is introduced; hardware, startup, manifests and other apps'
accepted launch/consent behavior are unchanged. **Pilot UAC remains good;
physical PrintScreen remains OPEN**, not certified by the source regression.
[Repair and evidence boundary](../.agent/runbooks/test-windows-snipping.md).

## Optional protected Pilot opening (2.8.79)

**Settings > DNS Pilot > Protected Pilot opening...** offers explicit approval,
protected update and removal. Setup asks for normal Windows administrator
consent, copies only this Hub's embedded Pilot to a hash-versioned protected
Program Files directory and registers one fixed same-user interactive on-demand
task. It does not run Pilot, alter DNS/startup preferences or disable UAC.
Guard and Lighting are not included; legacy writable-code Highest tasks are
not adopted, protected or certified safe. Direct opening may still prompt.

Hub Open reveals a resident first. Cold protected Open asynchronously checks
actual task permissions/definition, pinned protected paths and exact payload;
newer local Pilot builds require protected update approval. Rejection/pending
work never triggers a fallback or second launch. Failed registration readback
requests task cleanup but does not claim atomic rollback. DNS-tool failures
now propagate honestly and pause automatic actions visibly for this process;
partial/late changes remain possible. No reset or new log request.

**Pilot UAC is now owner-reported good.** This does not certify every setup,
update/removal, task/token or Open route, nor other apps' UAC. Guard/Prism
physical PrintScreen/screenshots still fail; no capture fix is claimed.
Other administrative paths/legacy tasks remain open.
[Boundary, setup and checks](../.agent/runbooks/test-protected-pilot.md).

## Prior Pilot Open/startup repair (2.8.78)

Hub now sends resident DNS Pilot the same fresh, show-only request used by the
other cooperating panels. Pilot reveals its existing window or active dialog,
preserves maximized/connected placement and recovers wholly offscreen normal
placement. Open does not restart Pilot, run a DNS action or alter settings.
Direct duplicate Open also delegates foreground permission to the existing PID.

Pilot initializes its paint/watch locks before window creation and reports
failed window startup locally instead of continuing without a usable window.
These are controlled source corrections, not a confirmed diagnosis of the
owner's installed failure. Pilot retains its administrator requirement; the
optional protected route above and physical PrintScreen have separate acceptance.
[Scope and verification](../.agent/runbooks/test-hub-open-to-front.md).

## Per-user UAC repair (2.8.77; privileged work still open)

Notes, Audio and Weather Report no longer request administrator rights merely
through their manifests when opened by an ordinary caller. Hub also stops an
ordinary Notes instance for update without unconditional `runas`; only the
actual verified elevated legacy/explicit token keeps that migration route.
Unknown tokens fail closed and the existing stopped-image gates still apply.
No UAC/security setting, startup preference, Notes delivery state or protected
hardware behavior is changed. New Audio setup uses limited per-user startup.

This is a **partial OPS-01 repair**, not a no-prompt guarantee for Guard, DNS or
Lighting. The owner approved a protected setup path if needed, but no new
privileged persistence is installed by this release. A highest task pointing
at writable scripts/DLLs is not a protected solution. Installed Windows
acceptance and that follow-up remain open. [Scope and checks](../.agent/runbooks/test-suite-uac.md).

## Optional backups and named palettes (2.8.76)

**Settings > Backups & palettes** saves local versions of the supported Prism
preferences (Hold, keyboard Balance Colours and Steady Colours), or its existing
named colour/palette library. Restore shows intended changes and requires
confirmation. New palette names merge into free slots; conflicting names refuse
the entire import. Whole-effect presets are not included in this first step.

Cloud backup is **off by default and manual**, with a separate approved vault
key, encrypted local key storage, immutable retry keys and version history.
Nothing syncs automatically; Notes keys/queues and GitHub updates are unchanged.
[Exact scope, cloud pairing, recovery and limits](../docs/HUB-BACKUPS.md).

## Grouped app catalogue

Hub 2.8.65 organizes the nine current entries under **General apps**, **Orca
plugins**, and **Minecraft mods**. Spatial HUD belongs to Minecraft mods;
**Undahang** and **Unlayered Infill** have separate Orca cards. Headings scroll
with their cards. Narrow windows put header controls on a second row; mouse
wheel, Page Up/Down, Home/End and arrow keys scroll the list.

Each plugin has its own Install/Update, Folder, Remove and Disable/Enable
routes. Disable pauses **Hub installs/updates only**; it does not change Orca's
saved enable state. The previous combined `OrcaDisabled` preference supplies
both initial defaults; per-plugin preferences then persist independently.
Status checks include current and legacy files in every `OrcaSlicer*` profile.
Updates preserve existing `.install_state.json` and user settings; removal is
nonrecursive and touches only the selected plugin's managed files. Failed
copies/removals are reported rather than claimed successful.

The old `orca` catalogue id now identifies the Undahang Hub card; the new
`unlayered-infill` Hub card retains its existing package id. Python filenames,
capabilities, presets, data paths and the shared `Orca-Plugins.bat` route are
unchanged. Hub 2.8.70 applies the approved public names **Weather Report** and
**Prism Lighting**, including offline startup, old/partial catalogues, the
unified tray, Settings and update notices. Weather Report also updates its
native title, tray and guidance. Lighting's own branding still says Keyboard
Lighting; the fresh-log receiver/Open follow-ups do not rename its files/UI.

Undahang 0.0.52 brands its description, setup report and logs. Its Orca package
and capability names remain **Wave Overhangs** / **Wave Overhangs - Settings
guide & check** because Orca stores them in presets/config references. Installer
headings explain the public brand without changing plan/sidecar identities.
There is no executable, module, saved-data, mutex, window-class or G-code-stamp
rename. Unlayered Infill and Bluetooth Guard keep their names.

Existing Desktop shortcuts under Weather Radar / Keyboard Lighting remain
compatibility paths; updates repoint either public or legacy name **only if
already present**. They do not create, rename or delete pins. Both lighting
shortcut names are recognized for existing-copy discovery. Native Windows and
real-Orca acceptance are in [the naming runbook](../.agent/runbooks/test-public-names.md).

Required entries exist before a network check. Partial/old catalogues cannot
recombine the plugin cards; remembered extra definitions are merged by id and
retain priority/slots for the current Hub session. Duplicate ids cannot create
extra cards. Activation, EXE close-and-prove gates and icon/tray ownership are
unchanged. Automated C mocks are not native fitting/interaction acceptance;
see `.agent/runbooks/test-hub-grouped-entries.md`.

## Independent plugin icons

Hub 2.8.66 gives Undahang its approved abstract wave-overhang icon in the
existing suite style. Unlayered Infill keeps its original three-ribbon icon.
`docs/brand/undahang-wave-v1.ico` has six 32-bit RGBA frames, a new cache-safe
filename and its own embedded resource. Both identities remain pinned after
old/incomplete catalogue responses, including offline startup. The approved
PNG master and generator preserve the selected art; no plugin algorithm,
capability, saved state or broader public-name rollout changes here.

## Alive neural controller delivery

Hub 2.8.75 accompanies the matching Prism build with a tiny frozen local neural
controller: rest/explore/attend/listen states steer broad roaming, gathering and
splitting pools using existing enabled inputs. No owner-data recording or
background learning. Other effects, consent, brightness choices and the shared
spinning-header artwork are unchanged. See [Alive](../keyboard-lighting/ALIVE.md)
for controls and the four-zone hardware/automated-test boundary.

The follow-up Prism branch release adds a live **Alive decision inspector**:
actual sampled inputs -> signed hidden activations -> state/action outputs,
selected versus candidate state, destination and heading for Keys or Bar. Fast
meters use the existing async preview instead of the slow status poll; perception
is wall-time based and palette colour follows the neural pose. No new sensor
permissions or recordings. Hub itself remains 2.8.75 and is byte-unchanged;
its normal selected-branch update route delivers the matching Lighting payload.

The behaviour follow-up keeps the same frozen policy but adds longer engagement,
habituation/interest, animation energy, daytime naps and clock-biased protected
sleep. Native **Options / Front** configures local night hours and the Alive-only
Bar front anchor (laptop perimeter, front nearest the user); the first palette
colour stays on its head. The inspector reports actual hold/interruption and
sleep reasons. No face tracking or new sensor is enabled. Physical Bar alignment
and installed appearance remain open; these are synthetic software checks, not
a mapping or LED-appearance certification. Hub stays byte-unchanged at 2.8.75.

## Spinning header sharpness

Hub 2.8.73 corrects the shared Tri-Spoke renderer's off-centre sampling and
point-downsampling. A pixel-footprint filter now preserves the thin rotating
strokes at the actual DPI-scaled header size, with alpha-correct transparent
edges. Notes, Audio, Weather Report, Prism, Guard and DNS receive matching builds;
App Review's static header also uses the corrected engine. The three remaining
legacy copies are removed; native adapters only delegate placement/palette. Geometry, palettes,
layout, 30-second rotation and small-square repaint paths stay unchanged.
Taskbar/app artwork is not regenerated. Portable pixel regressions and builds
are separate from [installed Windows visual acceptance](../.agent/runbooks/test-suite-emblem.md).

## Notification-area ownership

When Project Hub is running and its notification-area icon is available, it is
the suite's single tray host. Its menu opens, hides, or explicitly quits active
suite apps and exposes only verified safe toggles. Closing Hub hides its window;
choose **Exit Project Hub** to stop the host. If Hub exits, crashes, or Explorer
rebuilds its notification area, each already-running app restores its own tray
fallback automatically. See the Drive guide for the owner-facing workflow and
troubleshooting narrative.

The two-second local housekeeping poll verifies that Explorer still accepts the
Hub icon, rather than trusting a stale registration flag. It restores a silently
lost icon, retries temporary shell failures while Hub runs, and releases shared
ownership when registration cannot be confirmed. It never starts another Hub,
adds sign-in persistence, or revives the icon after Quit.

Catalogue refreshes release replaced file-loaded icons under the same short
lock used to draw them. Failed loads keep the last good icon. This prevents
unbounded USER-handle growth during long sessions. These are reproduced source
fixes, not proof that the owner's original "expires" report is resolved; Windows
soak/restart/resume checks remain in `.agent/runbooks/test-hub-longevity.md`.

## Open an app

Card and unified-tray **Open** actions share one show-or-launch route. An
already-running app is revealed/restored and brought forward, including a
tray-hidden window or its active modal dialog, without starting another copy.
Maximized placement is preserved. Native startup mutexes and catalogue image
process checks distinguish a starting app from an absent one; rapid repeated
clicks reuse the pending request.

The Hub retries a slow window on a short, bounded UI timer, not a blocking
wait. Switching to another app cancels deferred focus so a late startup does
not pull you back. Failed/inaccessible launches are reported, not silently
retried as extra instances. Those original reveal releases did not change
child elevation contracts. The later 2.8.77 per-user UAC repair is scoped above;
update close-and-prove gates and Keyboard Lighting's engine remain unchanged. Native Windows validation
remains separate from the automated checks; see
`.agent/runbooks/test-hub-open-to-front.md`.

The 2.8.71 follow-up extends Guard's app-owned show-only reveal to Keyboard
Lighting, including its existing elevated panel. Both need their matching app
updates; older builds retain the async fallback. Guard also releases its
UI-shared model lock during driver enumeration so a slow query does not hold
paint/heartbeat behind it. Open never substitutes Lighting's **Unfreeze** restart.
These source gaps failed controlled regressions before correction; the owner's
exact intermittent cause and native foreground behavior remain unconfirmed.
No additional logs, startup registration or elevation/security change is needed.

The owner previously reported that Lighting Open did **nothing visible**; the
latest report now says Lighting is fine and UAC/startup seem fixed. This is
current-use approval, not proof of the exact cause or an independent matrix.
The 2.8.72 follow-up covers a further source case: Hub must not accept
WS_VISIBLE/foreground as success when the active window is outside every
connected monitor. Lighting's owning UI can recover a fully offscreen normal
panel/dialog into the nearest work area, retaining its size. Connected/partial
and maximized placement, fresh intent and no-restart behavior are preserved.
This is not proof that the owner's window was offscreen. APP-01 is now
owner-reported good for Lighting current use; no new Guard result or additional
log/test request is inferred.

## Suite Settings

The Soft Slate Settings window centralizes Prism Lighting hold behavior,
keyboard Balance/Steady Colours, DNS Pilot scheduling, and Hub branch following.
Prism Lighting preferences update both `panel.json` (saved state) and
`theme.json` (the live engine input); its tray reloads an external panel change
before it can write stale in-memory values back. DNS Pilot still applies its
saved INI changes after restart.

Project Hub itself runs as the current user, so opening the Hub does not need an
administrator prompt. Apps that declare elevated access continue to request it
when explicitly opened, and update actions retain their stop-and-verify gates;
cancelled elevation or inaccessible targets do not bypass those checks.
