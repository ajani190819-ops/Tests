# Suite UAC: per-user repair, optional protected Pilot, remaining privileged work

## Latest owner acceptance - Pilot UAC good

**Pilot UAC owner-reported good.** Close that reported issue for current use;
no repeat test, log request or future Pilot UAC repair is implied. This is not
a suite-wide UAC pass, an exact installed-token/task/route determination or
blanket acceptance of setup/update/removal and every Open route. The remaining
Guard/Lighting/legacy writable-code task scope stays OPEN. The latest failure is
screenshotting over Bluetooth Guard and Prism Lighting, a separate requirement:
[test-windows-snipping.md](test-windows-snipping.md). It is not evidence that
Pilot UAC regressed, nor proof elevation is the capture cause.

## Original consent scope (history retained)

The owner confirmed the actual Windows **Allow this app to make changes?**
consent prompt and approved a protected setup launcher **if needed**. No exact
prompting executable, installed build or launch route was supplied. Do not
require new logs or infer an installed-PC diagnosis from manifests alone.

## Hub 2.8.79: optional protected Pilot; unobserved installed cases OPEN

The explicit same-user **Settings > DNS Pilot > Protected Pilot opening...**
setup/update/removal route embeds and pins one exact administrative Pilot build
and uses a protected, fixed-action, no-trigger interactive-user task. Setup
requires ordinary consent; later protected updates may ask again. It neither
runs Pilot nor changes startup preferences. Cold Hub Open validates the actual
protected task/payload asynchronously, with no fallback or caller arguments;
resident reveal stays first. Rejected readback requests task cleanup, not a
transactional rollback claim. DNS-tool failure now pauses automatic changes
and cannot save/announce success. [Full boundary and checks](test-protected-pilot.md).

**OPS-01 stays current for remaining privileged work:** Pilot UAC is now
owner-reported good, without identifying the installed route/task/token.
Guard/Lighting and legacy writable-code Highest tasks remain unresolved,
not trusted/adopted or silently migrated. No blanket prompt-free
claim, policy change, blocked-launch retry or elevation for test evidence.
Physical PrintScreen/ordinary Snipping is a separate unverified requirement.

## Prior first slice (2.8.77)

Hub 2.8.77 accompanied a first, limited repair:

- Notes, Audio Switcher and Weather Report use `asInvoker`, `uiAccess=false`.
  Notes uses per-user files/HTTPS, Weather uses per-user caches/HTTPS and the
  Windows location-consent API, and Audio uses the current user's Core Audio
  endpoints/sessions and local remembered levels. None needs blanket elevation
  just to open. There is no runtime `runas` fallback in these three apps.
- Hub reads the actual running Notes token before its explicit update-stop
  companion: ordinary token -> `open`; a verified elevated legacy/explicitly
  elevated token -> `runas`. Inaccessible/short/failed token queries stop the
  update without launching, elevating, retrying or writing replacement files.
  The existing all-copy stopped-image gate remains authoritative.
- New Audio setup uses a limited interactive task, retains `-NoAutostart` /
  `-NoLaunch`, and does not first unregister an existing task. Its local CRLF
  batch wrapper no longer elevates or replaces itself with a branch-tip script.
  An admin-owned legacy task can refuse this ordinary migration; the setup
  reports the failure. Opening Audio never silently rewrites startup settings.
- Existing show-only Notes admission, freshness/modal/offscreen guards, mutexes,
  drafts, queue filenames/retry keys, receipts, history, sound and hosted link
  are unchanged. A manually elevated caller can still pass its token through
  `asInvoker`; this is not a forced token-demotion mechanism.

**OPS-01 remains OPEN.** Guard/DNS manifests and Lighting's conditional runtime
consent, startup preferences and privileged functionality are retained. That
first slice installed no new persistence; 2.8.79's optional Pilot-only source
above does not establish any owner-PC installation or suite-wide completion.
Lighting's engine can load adjacent `Engine.dll`, materialize its script in a
writable profile and restart G-Helper from a discovered path. A new highest-task
shortcut to these writable executable dependencies is not a protected launcher.
A follow-up must isolate genuinely privileged operations or protect and verify
all executable dependencies and task actions/ACLs. Do not silently bless an
existing writable task merely because it was previously registered.

## Automated evidence

The Python suite checks all eight source manifests and shipped PE manifests,
per-user app runtime boundaries and Audio's ordinary setup contract. A portable
C harness executes the **production** Hub Notes-stop helper with mocked token /
shell I/O: normal and legacy elevated tokens, invalid window/PID/path, denied
process/image/token/information queries, a short result, cancelled/failed shell
launch and missing child handle. The regression fails the prior unconditional
`runas` implementation at the normal-token assertion. These mocks do not
observe Windows consent, installed processes or security-product behavior.

Three existing mutation definitions migrate to the explicitly approved new
privilege contract; their IDs/order and all other existing definitions remain.
New mutations cover Audio/Weather elevation, privileged Audio setup and false /
unknown Notes-token decisions. Run normal build/check and the complete mutation
campaign before publication. Keep its generated reports outside Git.

## Completed local verification

All eight forced Windows cross-builds passed. Full uncached repository checks
passed in both optional-dependency states, as did 159 focused tests and the
production helper's 13 scenarios under ASan/UBSan with leak checks. The scoped
campaign detected 14/14 mutations. The complete campaign detected **1895/1895**,
with zero survivors, stale entries, mutation errors or gate errors; **641** clean
tests passed before and after, with no skips/infrastructure failures. It used
one worker, no verdict/compiler-artifact cache and 1995.791 seconds.

An independent readback matched all **479** snapshotted candidate files after
restoration. The 1885 earlier registry IDs/order remain; exactly three existing
definitions migrate to the approved privilege policy, the other 1882 stay
unchanged, and ten are added. Both protected pending patches are unchanged.
Only Hub, Notes, Audio and Weather EXEs differ; the other four remain identical.
The three per-user app code sections are unchanged, and their embedded manifests
match the new source. These are local/mocked/cross-build results, not installed
Windows consent, functionality, foreground or physical PrintScreen acceptance.
The branch release marker, not this verification paragraph, governs publication.

## Safe Windows acceptance (not available in the Linux workspace)

1. Use the normal selected-branch Hub update for Hub, Notes, Audio and Weather.
   Preserve the existing close-and-prove-stopped process, profile files and keys.
   Updating a still-running old elevated Notes may legitimately ask for consent
   once to stop that old image. A refused stop must leave the update unapplied.
2. From an ordinary, non-elevated Hub/Explorer session, cold-open each updated
   per-user app. Expect no administrator-consent box. Check the actual installed
   path and token if a maintainer can do so safely; do not disable UAC, change
   compatibility/security policy or run as administrator just to get evidence.
3. Hide/reopen, rapid-click Open, reopen with a harmless modal and reopen after
   disconnecting a display. Keep one process/writer and current placement,
   drafts/history/queues. Check ordinary Audio output/volume controls and
   Weather refresh/saved places. Location privacy consent is still Windows'
   responsibility and is not an administrator prompt.
4. Update/stop ordinary Notes and verify no unnecessary admin prompt; separately
   retain the permitted migration path for an old already-elevated Notes. Denied
   token/process access must not cause a forced launch, second writer or write.
5. Check Audio setup only in a disposable user-owned test install first. Preserve
   explicit startup-Off. A legacy admin-owned task may need a separately
   approved maintenance migration; an old task remaining is not a new limited
   task pass. Do not delete/recreate live owner tasks for test coverage.

Native acceptance of this slice, the remaining protected hardware/DNS launch
path and physical PrintScreen/ordinary Snipping are distinct OPEN items. This
repair does not claim to fix PrintScreen or SmartScreen/security-product blocks;
never retry a Windows225-blocked Guard, exclude it or weaken protection.
