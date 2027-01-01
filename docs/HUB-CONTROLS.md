# Hub v3 app controls

Hub is the shared presentation surface, **not one elevated mega-process**.
Candidate3.0.1 selects **App controls (partial)** inside the one-window shell;
the Home strip action and F7 select the same child page, not a separate popup.
Home, all three Projects / reports views and Settings share that frame. This
shell plus four adapters is **not complete app/workflow integration**; the real
Notes composer/queue is next. [Shell contract and verification](../.agent/runbooks/test-hub-shell.md).
The original five top buttons, catalogue, branch-based updates, project
ordering/pins/drafts, startup choices and necessary native fallbacks remain. Nothing starts merely by opening,
changing or refreshing a page. Explicit **Native window** keeps the existing
show-or-launch route. Guard is deliberately not relaunched from this page.

## Implemented controls and owners

| Page | Shared controls | Existing owner / limits |
| --- | --- | --- |
| DNS Pilot | Live Auto / interval and benchmark rows; explicit Auto, interval preset, Test and Apply fastest | Pilot's existing UI/controller and benchmark/watch/apply workers. Each mutation uses an explicit same-image fixed-purpose UAC helper. Admission is not completed DNS work or owner-network success. Last-known Pilot DNS is labelled **not an OS query**. Existing custom intervals are preserved until an explicit preset change. |
| Prism Lighting | Exact 0..1000 master; Keyboard / Bar on, brightness, speed and procedural effects | Existing native brightness/controller, linked-zone merge/save/publish and single engine. Hardware is never reported acknowledged. Input-reactive effects or sensor-enabled setups are **native-only**, even for brightness changes: resuming saved demand could activate an input. Hub changes no consent. |
| Audio Switcher | Outputs and app sessions; explicit default output, absolute level, mute and enumeration refresh | Existing UI/COM thread and remembered-level writer. Exact ordered endpoint and session-instance identities bind rows, including the endpoint/session boundary. Missing/truncated identity disables shared mutation; names and PIDs are not identities. Partial default-role failure still refreshes state. |
| Weather Report | Saved-place selection, explicit existing-provider refresh, accepted daily forecast and exact-point odds | Existing place/controller/provider/cache workers. Point ensemble probability stays primary; regional/provider percent stays clearly secondary and unavailable point data stays unknown. No new location consent or duplicate provider poller. Radar/map and advanced planner remain native. |
| Agent Notes | Privacy/ownership explanation and explicit native composer fallback | No private composer API in this build. No queue/key read, second outbox writer, hosted retry or Saved/Read invention. Queued != Saved != Read. |
| Bluetooth Guard | Security/ownership boundary only | No device/policy adapter or blocked-launch retry. Existing ordinary/safe native routes remain separate; no policy bypass or broad elevation. |
| Undahang / Unlayered Infill | Separate host-ownership pages | Existing catalogue install/version/setup stays available. Live settings/toolpaths remain in Orca; no guessed export/reload callback, watcher or mapped-original overwrite. |
| Spatial HUD | Host-ownership page | Existing catalogue management stays available; rendering/settings remain in Minecraft/Fabric. |

App Review remains a separate explicit selected-window utility. Arena Link has
no source/catalogue/build entry here; no integration is invented. This is a
real bounded first set of shared controls, not every advanced app setting or a
claim that private, privileged and host-specific integrations are finished.

## State, failure and UI behavior

- Only a current validated reply enables mutations. A window class is discovery,
  not identity. Old companion builds or unavailable/unverified processes retain
  the native fallback; no guessed compatibility or silent engine start.
- Requests are absolute, explicit and never automatically retried. Target PID,
  creation time, generation and operation sequence travel together. A restarted
  app, changed place/session or external Lighting edit refuses stale intent.
- App acceptance, saved/pending preferences, engine presence and physical/live
  effect are distinct. Lost/delayed acknowledgment is **Outcome unknown**; refresh
  before deciding to repeat. A timeout cannot prove that no side effect occurred.
- DNS UAC cancellation sends no control request. UAC may pump window messages;
  its result belongs only to the originating page generation. Closing a page
  does not terminate a helper or admitted work. Hub shutdown closes its handle,
  not the other process or app engine.
- The local reply age is visible even while numeric/combo editing pauses
  refresh. Selection is retained by row ID only for the same PID/creation
  time/generation. Lists have real native
  item text for accessibility; buttons expose status in words, not only colour.
- Soft Slate / canonical Tri-Spoke styling uses native Tab/arrows/Esc and
  DPI-scaled controls. A small/high-DPI work area scrolls the bounded content
  canvas instead of clipping controls. Keyboard focus is brought into view.
- Runtime data stays in local process memory; **never in the public project
  feed**, diagnostics publication or Drive. Existing Settings saved-state editors
  remain narrow legacy paths, not a second live synchronization system.

## Local protocol v1

Production definitions: [portable model](../shared/suite_control_model.h),
[Windows transport](../shared/win32/suite_control.h),
[Hub workspace](../project-hub/src/parts/control_workspace.c).

Fixed ABI: request 4168 bytes; snapshot 77384 bytes; at most 160 rows of 476
bytes; bounded UTF-8; no nonempty command text, arbitrary command/path or Notes
mutation. Exact message sizes, magic/version, reserved bits, unique row IDs and
reply identity are validated. The deadline is at most 2000 ms from local
monotonic time. Version mismatch fails closed, retaining native controls.

Each app owns a single local per-process named pipe with a per-user DACL,
medium mandatory label, remote-client refusal and first-instance creation.
Both peers inspect actual process handles, real image paths, user SID,
interactive session, integrity and AppContainer state. Creation time prevents
PID-reuse confusion. DNS reads are ordinary Hub operations; writes require an
elevated same-image helper. Elevated **non-DNS** companions refuse this adapter
rather than becoming privileged Hub brokers. No UIPI/filter change or generic
protected-worker integration is introduced.

This is a same-user local control boundary, **not** publisher-signature,
protected-installation or hostile-same-user code-integrity certification.
User-writable suite/repository paths are not a new trusted protected install.
The existing explicit DNS/UAC boundary is retained, not silently migrated.

The app polls nonblocking message I/O on its own UI thread. No server buffer is
referenced by pending OS I/O. A complete reply stays connected until consumed
or timed out. Mutating sequence is consumed **before** controller dispatch;
a lost reply cannot replay that sequence. Owner generations protect targets,
not claims about real hardware or a transaction rollback.

Hub owns OVERLAPPED request/reply/event/process storage until completion.
Cancellation is a state, not permission to reuse/free buffers. All polls are
zero-wait; no detached worker, borrowed window pointer or unbounded join.
A new app session resets its sequence gate but carries a different creation
identity. Multiple independent engines, provider pollers or private state
writers are not created by the interface.

## Compatibility and release

Update Hub **and the four changed companions** through the selected branch's
existing catalogue workflow. Preserve close-and-prove-stopped replacement,
protected-update consent, startup/tray/show choices and app-owned formats and
unknown fields. Guard, Notes, App Review, Orca and Minecraft payloads are not
changed by this feature. No force-push, main merge or automatic process move.

The shell source version is Hub **3.0.1**; the bounded adapters were
released in3.0.0. Only [RELEASED](../.agent/RELEASED) identifies
a published app implementation: verified implementation commit, then separate
marker commit, pushed together. An unfinished branch tip or inert public
checkpoint is not a release. Rollback retains app-owned state and native
fallbacks; it must not replay commands, restore old defaults or reset consent.

Verification and unclaimed boundaries: [test runbook](../.agent/runbooks/test-hub-controls.md).
The completed [consolidation plan](HUB-CONSOLIDATION-PLAN.md) remains the inventory
and HC-00..HC-05 compatibility map. Installed Windows, hardware, network, visual,
accessibility, upgrade/soak and owner acceptance remain separate from automation.
No additional log request.
