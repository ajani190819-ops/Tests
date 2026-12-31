# Normal Windows Snipping Tool compatibility (OPEN)

## Current priority reconciliation

The owner has since said worker/capture follow-up is mostly handled and need
not remain an active blocker. This item is DEFERRED / NONBLOCKING, not newly
proved by a physical key test. No repeat matrix, worker integration or blocked
Guard launch is scheduled. The reference procedures/history below remain for
any explicitly reopened work; they do not override the revised plan.
[Current plan](../../docs/REMAINING-WORK-REPORT.md#current-priority-reconciliation).

## Latest owner acceptance and focused failure

**Pilot UAC owner-reported good.** This accepted issue is not reopened by the
screenshot report. The owner reports partial screenshot improvement but names
**Bluetooth Guard and Prism Lighting still failing**. Other working apps and the
failing stage/modes remain unconfirmed; do not invent toolbar, black-image,
clipboard, elevation or modal findings. This is not a suite-wide screenshot pass.
Physical **PrintScreen itself** opening ordinary Windows Snipping Tool over a
suite main window or harmless modal remains the acceptance requirement, with
normal screenshot/full-screen/recording use, not a different shortcut or capturer.
No new logs, preference changes or owner diagnosis are prerequisites.

The focused source review rechecked Guard's main message loop, explicit show
requests/auto-reset event and activation helper; Prism's main/modal dispatch,
raw input/hotkeys, non-activating OSD, compatibility flag/event and reveal paths;
and their current privilege contracts. Guard still requests administrator and
Prism can elevate for HID. That common privilege boundary is a **hypothesis,
not a proven capture cause or observation of the installed tokens**. Neither
app has a production capture-exclusion/input-hook/blocking call in the reviewed
native sources; unhandled main messages go to DefWindowProcW. This does not
certify dependencies, installed processes, the exact failed stage or Windows.
That earlier status-only follow-up changed no app code or EXE. The 2.8.80
focus-handoff repair below changes limited Open routing, not privilege contracts.

**Next:** Guard/Prism foreground capture investigation, not another Pilot UAC
repair. No global/per-window capture message allowance, Snipping launcher,
input injection/hook, alternate chord/remap, security weakening or elevated
capture helper is substituted. Guard security refusals still stop testing.
Existing proof below is historical software evidence, not this failure's fix.

## Guard/Prism focus-handoff repair - Hub 2.8.80

This is a **focus-handoff repair, not physical PrintScreen acceptance**. A
production-C regression fails the previous implementation: after newer input,
Hub can keep an old Guard/Prism Open alive while Hub or the target process still
owns foreground, then post again using the newer input. This is a demonstrated
source flaw, not a reproduction or diagnosis of the owner's screenshot failure.

- Pending Guard/Prism Open now retains its original last-input snapshot. Any
  newer input cancels it even before foreground changes; an unavailable snapshot
  fails closed. A new explicit Open renews intent. Other apps' launch/consent
  policy, including the accepted Pilot path, is unchanged.
- Guard/Prism advertise a per-window routing property only after admitting the
  existing show-only message. This is capability discovery, **not sender
  authentication**. Admission remains one registered message, never commands or
  a process-wide filter. The existing one-second/current-input receiver check
  still runs before show, movement or focus; the property is removed on destroy.
- For an advertised receiver, Hub posts with the original Open input and uses
  only the owning-UI route. It does not also queue foreign asynchronous show/
  position/focus operations. A failed post is not permission to use that
  unguarded fallback; retries remain bounded and stop on newer input.
- A direct native duplicate Open sends one fresh owning-UI request to an
  advertised receiver, without also leaving a compatibility event or `show.flag`
  for a later timer. Failed/expired/rejected current posts never echo through
  those paths. Older receivers retain the existing event/file/async routes;
  legacy callers and pre-existing flags are not retroactively freshness-proven.
- No PrintScreen handler, alternate chord, remap, capture launcher, hook/input
  injection, Windows policy/preference change or elevated capturer is added.
  Manifests, UAC/startup choices, Bluetooth profiles/actions and Prism's HID,
  engine/input/pacing/exclusive-lock paths are unchanged. Pilot UAC remains good.

The native regression executes the production Hub/child helpers plus exact
WM_CREATE, duplicate-launch branches and legacy poll bodies with Win32 I/O
substituted. It covers both apps, main/modal/Hub foreground, newer/unreadable
input, send-time races, stale/wrapped packets, rejected posts, no delayed signal,
property/admission failure and older-build compatibility. These are deterministic
software checks, not Windows focus policy or an actual physical key/capture test.

### Completed software verification - 2.8.80

- All eight forced Windows cross-builds pass. Only Hub, Guard and Prism EXEs
  change; the other five EXEs, all manifests, Pilot/Notes/Audio/Weather/AppReview
  trees, batch files and dedicated Guard/Prism hardware/engine files stay identical.
- Full uncached repository checks pass in both optional-dependency states;
  49 focused Windows-app methods and nine owner-handoff methods pass. The
  production activation/creation/duplicate/poll replay also passes ASan+UBSan
  with leak checks. All native window/input/device I/O there is substituted.
- The scoped campaign detects **36/36**; the full campaign detects
  **2058/2058**, zero survivors, stale entries, mutation/gate errors or skips.
  All **657** clean gate tests pass before and after. One worker, no verdict or
  compiler-artifact cache; 2083.149 seconds for the full campaign.
- All 2027 prior IDs/order remain: 2022 definitions are unchanged, five migrate
  their admission/dependency needles while preserving their original fault,
  and 31 guarded-handoff regressions are added. All **491** frozen candidate
  payload hashes restore exactly, and ten unrelated/protected file hashes stay.
  Required build/check gates pass again after restoration. Later documentation
  records these results; the release marker remains the delivery authority.
- The before-repair production replay fails at runtime when newer input arrives
  before Hub/child foreground changes. This establishes that source flaw only,
  not installed focus policy, current integrity, capture modes or the owner's
  exact failure. No physical PrintScreen or ordinary-tool pass is claimed.

| Changed artifact | Bytes | SHA-256 |
| --- | ---: | --- |
| project-hub/ProjectHub.exe | 1155584 | `a38f4c7a6f872f586a47599fef82c1113ff9031575a9853fd94fc3b8083c4ac0` |
| bluetooth-guard/BluetoothGuard.exe | 197632 | `4aab1cbd35fde2379b299c82a08285938dd16ee24740feb7488971cf13044cce` |
| keyboard-lighting/KeyboardLighting.exe | 664576 | `68f5e87fb8c18f06fee09b3ab55bfa3789087318e4f7f0583db1121831717695` |

**Physical PrintScreen remains OPEN.** Ordinary Snipping Tool invocation and
normal screenshot/full-screen/recording over main and harmless modal windows
still need real Windows evidence. No new logs, owner diagnosis or repeat Pilot
UAC test is requested. The maintainer plan below remains the acceptance plan.

## Owner scope and current result

The owner means the ordinary Windows Snipping Tool, including its screenshot,
recording and full-screen choices, not an AppReview report or a new in-app
Screenshot button. Print Screen reportedly does not open capture with suite
apps foreground; starting elsewhere and switching back works. Main windows and
modal dialogs (including microphone capability) are in scope. The physical
PrintScreen button itself must open the ordinary tool; another chord is not a
substitute. Failing stage and independently affected modes remain unestablished.
Do not narrow the report to a hotkey, black-image or overlay diagnosis.

The earlier product change was **reserved-shortcut hardening in Lighting**;
2.8.80 separately repairs the focus handoff above.
Its configurable `presets.ini` `[Keys]` Up/Down bindings cannot claim any Print
Screen combination or Win+Shift+S / Win+Shift+R, including extra modifiers and
MOD_NOREPEAT. A requested reserved binding short-circuits before RegisterHotKey
and tries the existing Ctrl+Alt+F5 / Ctrl+Alt+F6 fallback once. Defaults remain
Ctrl+Alt+Up / Ctrl+Alt+Down; unrelated custom bindings and failure behavior stay.
No INI rewrite, Windows preference/policy change, capture, clipboard read,
permission change, new command, injected keys or capture-launch fallback.

This is preventive, not a confirmed cause or a foreground/modal capture fix.
The owner's saved bindings were not inspected. A global registration conflict
alone would not explain a foreground-only symptom. Keep compatibility OPEN
until native ordinary-tool evidence exists; a successful build/test is not it.

## Source review boundary

- Native app `src/` and `shared/win32/` C/header sources have no production
  SetWindowsHookEx, BlockInput, capture-exclusion call, or other RegisterHotKey
  caller. Raw input does not use NOLEGACY/CAPTUREMOUSE. Lighting registers with
  INPUTSINK and forwards WM_INPUT to DefWindowProcW. These are scoped source
  facts, not an audit of every dependency or the owner's running processes.
- Hub's deferred Open-to-front path is bounded to ten seconds, uses HWND_TOP
  (not TOPMOST), and targets the active modal popup. The 2.8.80 repair makes
  Guard/Prism cancellation honor newer input even before foreground changes,
  retaining the other apps' accepted launch/consent policy.
  Lighting's OSD is TOPMOST but NOACTIVATE; microphone polling does not repeatedly
  foreground its dialog. This is not a universal runtime focus proof.
- Current source since the 2.8.77 per-user repair: Guard/DNS manifests still
  request administrator; Hub/Notes/Audio/Weather/AppReview are asInvoker with
  UIAccess false. Lighting remains asInvoker with conditional runtime `runas`
  for HID. Pilot's 2.8.78 startup/reveal repair changes none of these contracts.
  No actual installed token was observed; manifests do not prove current
  integrity or the capture cause. UAC remains enabled. Hub 2.8.79 adds optional
  protected Pilot source, not installed acceptance or token demotion; Guard,
  Lighting and legacy tasks remain open. This is not a Snipping fix.
- Community reports about Print Screen over elevated windows are a hypothesis,
  not Microsoft confirmation or an owner reproduction. Official S=image and
  R=video shortcut guidance is not proof those routes work on this machine.
- No thread/global hook, automatic SnippingTool.exe /clip launcher, protocol
  handler, registry setting workaround or elevated capture helper is shipped.
  Such a fallback can change Windows-owned behavior or launch privilege and
  does not establish compatibility with every image/recording mode.

## Subsequent focused investigation (no capture fix)

The main Lighting procedure forwards `WM_INPUT` to `DefWindowProcW`; its three
UI timers have no PrintScreen launch/consume route. Legacy show-event/flag
branches are reopen-request paths, not paint/raw-input handlers; this does not
rule out stale flags or blocked I/O in an installed profile. Microphone metadata
and colour-library dialogs return unhandled messages to the normal dialog loop;
the microphone timer updates status without foregrounding. The legacy Tray
key handler handles Escape, not PrintScreen. Guard's legacy KeyPreview
has no key-suppression handler. These are source findings, not real delivery or
permanent-focus guarantees; no new cause is established by absence of a call.

All eight shipped executable import tables were also inspected for static
input-hook/blocking/exclusion/injection APIs: none of those reviewed imports
appeared. Only Lighting imports RegisterHotKey/RegisterRawInputDevices, plus
ordinary slider SetCapture. This does not audit dynamically loaded dependencies,
third-party software or the installed running processes/tokens.

The review independently exposed a **Notes Open** gap: its elevated manifest
was inconsistent with the preceding repair's same-integrity assumption. The
separate show-only admission correction does not handle PrintScreen or change
capture/elevation settings and must not be represented as a Snipping fix.
That finding predates 2.8.77's separately scoped per-user manifest repair;
neither that change nor Pilot's 2.8.78 reveal is physical PrintScreen evidence.
Linux has no real Windows desktop here; the native plan below is still unrun.

## Automated checks and their limits

`LightingCaptureShortcutTests` compiles the actual production predicate and
registration function, substituting only INI reads/RegisterHotKey. It covers
plain/modified Print Screen, image/video chords plus extras/no-repeat, either
or both bindings, defaults, arbitrary byte virtual-key candidates, untouched
custom pairs and registration/fallback failures. The independent fixed modifier
table covers 16,384 key/modifier/no-repeat cases and 49,152 paired-binding replays.
It never presses a key or accesses the desktop/clipboard/Windows registry.
Source contracts include shared native code and unchanged raw-input forwarding.
The 16 existing saved-state/controller tests remain separate regression checks.
Deliberate-break cases `kbl-capture-key-00..25` exercise both reserved routes,
modifier boundaries, short-circuit ordering, action IDs and exact safe fallbacks.

Run before a release:

```sh
python3 tests/test_windows_apps.py LightingCaptureShortcutTests LightingStateTests -v
python3 tools/agent_map.py
python3 tools/build_windows.py
python3 tools/check_all.py --no-cache
python3 tools/mutate.py
```

These checks do not exercise stock Windows Snipping Tool, clipboard transfer,
recording, an elevated desktop, real hotkey delivery or native modal focus.
The separate AppReview native fixture remains manual/unrun and is not substituted
for ordinary-tool acceptance. No workflow permissions or CI capture routes change.

## Maintainer native acceptance plan (not an owner diagnosis/log gate)

On an available real Windows desktop, use non-private test content. Do not reset
preferences, change the Print Screen setting, request new logs, elevate Snipping
Tool, bypass policy, or retry a security-blocked Guard. Record only voluntarily
observed results; no automatic capture or upload is part of this task.

1. Establish the actual app/tool versions and read-only foreground process token
   if available. Do not infer elevation from a manifest, title or parent alone.
   Observe the existing Windows Print Screen preference without editing it.
2. Independently test Print Screen and the ordinary tool's own New action; then
   documented Win+Shift+S and Win+Shift+R where the installed version supports
   them. For each, distinguish invocation -> toolbar/overlay -> selection ->
   completed result. Unsupported recording modes are not fabricated failures.
3. Cover each safely runnable suite main window and its harmless modal, not just
   a background app. For Lighting include Options/Front, a colour/library dialog,
   and microphone capability idle/query-complete. Opening that metadata dialog
   does not authorize microphone recording or sound-direction experiments.
4. Check supported rectangle/window/full-screen/freeform image modes and ordinary
   region recording separately, including cancel/return to the active modal.
   Verify readable target content and no late focus steal; do not equate toolbar
   appearance with successful capture/recording or silent clipboard success.
5. Compare default brightness keys, a non-capture custom pair, each reserved INI
   request and failed fallback in a disposable test profile only. Preserve the
   owner's files/settings. Do not ask the owner to edit them to diagnose this.
6. If elevated and ordinary windows differ, record that observation rather than
   changing UAC/manifests/startup or running the capturer as administrator.
   Pause on security refusal. A privilege-split design needs a separate decision.

Acceptance stays OPEN while this native plan is unrun. Fresh owner logs remain
permanently optional, and existing Save/M4/Open/startup/UAC approvals stand.

## Guard verification record (software only)

- All eight Windows targets forced through the real cross-compiler/linker.
  Only Lighting's binary changes:664064 bytes, SHA-256
  `5c10156499f49549c9b4a5ef6d39619ef0862824d4aa4a54061dfc28e8aaa01b`.
  Its import table and embedded manifest are byte-identical/equivalent to the
  prior release; the exact unchanged360532-byte Aura resource is embedded,
  SHA-256`c65df76179db1835098d8ddcf56257ead9f153926dd4ce412c6ccfc8a30ff0ae`.
  Other seven EXEs, all app manifests, frozen engine/model/trainer, shared emblem,
  icons and protected pending native-CI patches match817d960. Hub stays2.8.75.
- 24 focused methods (8 capture-shortcut +16 existing saved-state/controller)
  pass. Six actual-registration C scenarios pass ASan+UBSan; the matrix includes
  16,384 key/modifier/no-repeat cases and49,152 paired-binding replays. No actual
  Windows keyboard, registry, clipboard, capture tool or lighting hardware used.
- All26 targeted deliberate breaks are detected by runtime assertion failures,
  not compile/import errors. Clean pre/post gates each run542 tests;95.937s.
- Full1658/1658 registered mutations detected;0 survivors/stale/mutation or gate
  errors/skips. Clean542-test pre/post gates;440-file independent byte audit and
  all100 registered source files restored. All1632 previous entries/order/labels/
  routes retained exactly;26 new kbl-capture-key cases, no needle ports. One
  worker/no verdict cache;1673.228s report time. Raw registry SHA-256
  `0f81d66e50e59a503a9f1bacd31714cb4ac5ca2215bfff8e01f7e2beb25a098a`;
  canonical registry SHA-256
  `122c1e62e310cd6c152fae1d6753cd6132145f3ff94da899ace4d2f743f744b9`.

The native ordinary Snipping Tool plan above remains unrun. Neither this guard
nor its build/regression evidence diagnoses or resolves the foreground/modal
failure; screenshot/recording/full-screen acceptance remains OPEN. No capture
button, automatic launcher, input hook, permission or Windows-setting change.
