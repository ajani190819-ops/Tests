# Guard / Prism protected workers: approved design, staged foundation

## Status and acceptance boundary

The owner explicitly approved **Proceed with protected workers** after being
asked about ordinary Guard/Prism windows and separate protected Bluetooth/HID
workers. This is a new launch/setup design, **not a PrintScreen fix** or proof
that elevation caused the reported foreground capture failure.

**NOT integrated:** the staged implementation contains control-only wire/state
checks, a Win32 token reader, connected-endpoint token sampling and a separate
read-only pinned-disk verifier. Neither app includes them. No protected worker,
installer, task, production transport, device adapter or ordinary-UI switch is
active. A new isolated Windows fixture uses its own child process and local
pipe; that is not a deployed helper. Existing released app bytes and the
Hub2.8.81 release marker stay unchanged. Branch-tip source work is not an app
release. **Integration remains OPEN.**

The evidence masks in the codec are synthetic postcondition requirements, NOT
OS identity verification, authentication, authorization granted by a packet,
or proof of protected storage. Native adapters must independently establish
all facts before setting those bits. Do not wire a hardcoded complete mask into
an application. Sequence numbers establish connection order, not sender identity
or cryptographic replay protection. This module implements no cryptography.

## Approved end state and things that must not change

- Ordinary main windows and harmless dialogs remain unelevated; only fixed-
  purpose device operations run in the protected workers. Keep single instances,
  modal/maximized/offscreen behavior, accessible standalone/tray Open and updates.
- Setup/update/removal require explicit approval and **normal Windows consent**.
  No silent startup/task migration: preserve each existing startup choice and
  fast-boot/stop behavior until an explicitly approved, verified replacement is
  ready. Do not silently adopt an old writable-code Highest task.
- Bluetooth profiles must remain enabled. Keep address-based decisions,
  K/D/F persistence, session acceptance versus future Auto-Connect approval,
  Deny versus Forget, reconnect/disconnect routes, retry bounds and honest state.
- Prism retains actual device identification/layout, exclusive ownership,
  one-engine/whole-frame monitor, pacing/retry/all-batch promotion, PinGate and
  unchanged RGB/master/brightness/Off behavior. No guessed device, calibration,
  gain boost, lamp order or arbitrary feature report is a valid broker command.
- Rendering, preferences and permitted camera/microphone/playback processing
  remain ordinary-user work. Protected setup grants no sensor consent. An
  unavailable or refused helper must be visibly unavailable, never fake active.
- Pilot UAC stays owner-reported good. This feature does not modify Pilot,
  other apps, UAC/security policy, PrintScreen preferences, input routes or the
  ordinary Windows Snipping Tool. No capturer/remap/hook/input injection.

## Released-operation inventory (reviewed, not moved)

The inventory below is from the unchanged Hub2.8.81 app sources, not evidence
of installed tokens, driver privilege requirements or the capture failure.

| Existing source boundary | What the split must preserve or exclude |
|---|---|
| Guard `device_classify.c` / `EnsureProfilesEnabled` | Existing HID/audio service-enable allowlists only; never profile disable. Foreground/manual-intent observation is ordinary desktop work. |
| Guard `bt_actions.c` | Address-bound one-shot reconnect/disconnect, radio disconnect IOCTL and explicit Forget/unpair. Preserve the current approval/Auto/pause/retry rechecks before acting. No friendly-name routing. |
| Guard `audio_endpoints.c` | Native address-to-audio-adapter matching; distinguish observed state from a successful request. Isolate only the reviewed one-shot commands, not arbitrary KS properties. |
| Guard `autostart_rules.c` / `SetAutostart` | Actual XML uses `HighestAvailable`, despite the old least-privilege comment. It also maintains Run fallback and Explorer delay settings. A manifest edit alone cannot establish an unelevated startup UI. No automatic rewrite/adoption. |
| Prism `picker_window_entry.c` | Conditional whole-UI `runas`, explicit admin relaunch and automatic Highest logon-task refresh are existing paths. They need an approved, read-back-verified replacement, not silent deletion or continued high-UI fallback. |
| Prism `engine_bootstrap.c` | Matching script resource materialization is not protected installation. Keep the rendering engine ordinary; PID files/OwnerPid are liveness/compatibility data, not privileged-worker authentication or permission to terminate a supplied PID. |
| Prism `Aura-Background.ps1` discovery | Actual Lighting-page descriptor/report selection and lamp layout, not the first VID/PID match or a client-supplied device path. The protected adapter must own discovery/handles and constrain its reports. |
| Prism whole-frame HID writer / `PinGate` | Retain the shared monitor, all-batch promotion/retry, report pacing, exclusive-owner/repair lifetime and exact hardware backlight gate. No raw arbitrary report verb. |
| Prism ASUS ATK backlight / G-Helper paths | The current fixed backlight WMI write is an additional device dependency to classify, not permission for arbitrary WMI. Profile JSON editing, discovered-process restart and adjacent timestamp-selected `Engine.dll` loading must not become elevated worker commands. |

This is a dependency inventory, not a claim that those integration changes are
implemented. The existing apps, PowerShell, C#, manifests, tasks and preferences
are unchanged by the staged foundation.

## Native protection boundary required before integration

### Installation and launch

Use a same-user, explicit installer containing exact embedded worker bytes, not
an arbitrary download or a caller-supplied program. Verify the elevated setup
principal still matches the requesting owner; different-account credentials
must not redirect installation to another user's profile or task.

The immutable, hash-versioned installation lives under a canonical system
Program Files root, with system/Administrators ownership and no ordinary-user
write/delete/WRITE_DAC/WRITE_OWNER on the executable **or parent path**. Reject
reparse points, unexpected final paths, multiple hard links, unknown ACL forms,
wrong bytes, short reads and missing metadata. Verify opened handles, not an
unchecked path string. Hold the necessary handles to avoid a validation/use gap.
Use established Windows hashing and ACL APIs; no home-grown authentication.

Task actions, principal, session, run level, arguments, working directory and
ACLs must read back exactly. No SYSTEM account, arbitrary arguments, shell
command, user-writable script/DLL load or automatically added trigger. A failed
check prevents launch; no runas/direct/legacy fallback after a rejected protected
request. Cancellation and cleanup failures are visible, not atomic rollback.
An old resident image is not an updated image just because setup succeeded.

Prism cannot simply move its current whole engine into an elevated task:
`Aura-Background.ps1` can load adjacent `Engine.dll`, use profile-writable code
and restart G-Helper from a discovered path. Such code/process discovery must
remain ordinary-user work or be replaced by independently verified protected
components. Only the constrained device adapter belongs behind this boundary.
Copying a writable engine wholesale is explicitly NOT this approved design.

### Connected peers and bounded transport

The planned local, per-feature/per-owner/per-logon/per-session named pipe must
reject remote clients and use first-instance creation. Its DACL admits only the
intended logon plus trusted administration; a specific medium-integrity pipe
label is not a process-wide message allowance or weakened UAC policy.

The worker must establish the **actual connected** client's token user, logon,
session and minimum integrity. A client must establish the server's matching
identity, elevated token and exact protected/pinned image/parents. Pipe names,
packet claims, a PID alone, a marker file or UI capability property are not
authentication. Use identification-only client security quality-of-service;
any server impersonation must always revert before a privileged operation.
Failed reversion must terminate the worker, not continue under a wrong token.

Bound frame size, read/write deadlines, queues, clients and handles. A short
read must be explicitly assembled within the bound, never treated as a whole
request. A disconnected, malformed, timed-out or unverified channel cannot
carry queued work into a replacement connection. Device verbs need their own
reviewed validation and protocol revision before any capability is enabled.

## Staged native token adapter: identity evidence only

`shared/win32/protected_worker_identity.c` uses the actual Windows token APIs.
Bounded queries copy user/logon SIDs into owned storage, preserving the full
logon AuthenticationId, token ID, session, integrity, token/elevation types,
restricted SID status, AppContainer and UIAccess flags. Pointer/length/SID/group
validation happens before SID APIs read a returned variable buffer. Query,
malformation, failed copy or owned-handle close failure clears the whole result.
The adapter does not impersonate, elevate or change a token.

A reference anchor is obtained only from this process's primary token. Split
UAC tokens are paired only by the actual `TokenLinkedToken` query, with the same
user/session, different token IDs and complementary full/high versus limited/
medium elevation types. Either OS-established logon can then match; a different
logon is never inferred equivalent merely from user/session equality. This
avoids assuming the two UAC tokens must share an AuthenticationId or logon SID.
The adapter never accepts an anchor or any token identity from the wire.

Matching requires an interactive non-service, at-least-medium identity, the
same user/session and an exact logon SID plus AuthenticationId from that anchor.
Low, anonymous, AppContainer, UIAccess and unknown token states fail closed.
Server matching additionally requires a primary, elevated, unrestricted,
exactly-high token. Restricted medium clients do not acquire an elevation from
this check. Successful matching supplies **identity evidence only**: `0x1e`
(client) or `0x3e` (server). It NEVER supplies LOCAL_PIPE or any image/storage
bit, and thus cannot complete either peer-evidence requirement on its own.

Portable tests compile the actual C file against a test-only Windows API shim:
owned copies, every open/query/copy failure, close failures,29 malformed query
results, both UAC directions, wrong linked principals, unrelated logons,
service/session/integrity/role checks and cleared partial evidence. The native
fixture compiles against the real Windows SDK and queries only its own process
tokens, including OS-linked tokens if present. Synthetic mismatches remain
synthetic. Neither fixture authenticates an actual connected peer. Linux
cross-compilation and mocked runner branches are NOT Windows execution.

## Staged connected-endpoint token sampling (not authorization)

`protected_worker_peer.c` inspects a message pipe's type and end, gets the
endpoint PID/session from that pipe, holds a query/synchronize process handle,
and rechecks endpoint IDs/session and process liveness before returning. It
never accepts a PID or identity from the wire and never treats a numeric PID as
permission to act on or terminate a process. The caller still owns the pipe.

For an actual client, it samples the pipe's effective sender with
`ImpersonateNamedPipeClient` after the caller's bounded message read. An
already-impersonating thread is refused without discarding its identity.
Identification-level client SQOS is required; anonymous or more-powerful
impersonation levels are refused. Every attempted pipe impersonation reverts
before cleanup or return, including failed attempts and failed token queries.
A failed `RevertToSelf` terminates this process; it cannot return to a worker
loop with an unknown token. No protected operation is performed while sampled.
The API must be called freshly after EACH message; a previous sender token may
not be reused if a client changes its effective context.

For a server, it reads the pipe creator process's primary token without
impersonation. PID/session/liveness checks and holding that process object are
necessary but NOT sufficient to authenticate a protected running image or rule
out every stale/duplicated endpoint scenario. No LOCAL_PIPE, EXPECTED_IMAGE,
pin or storage evidence is produced by this module. Actual local creation,
DACL/integrity labeling, SQOS opening, bounded transport/deadlines and running-
image/held-file binding are still required. Never authorize from this snapshot
or combine it with a synthetic complete evidence mask.

The portable fixture executes this actual C under eight endpoint/context/
cleanup faults scenarios, with a stubbed token reader. That reader's actual C
has separate coverage. The native fixture links BOTH real adapters against the
Windows SDK, creates only an isolated test pipe/child, exchanges a fixed test
message and checks both endpoint tokens, wrong ends, preserved pre-existing
thread identity, reversion and a departed child. It performs no worker launch,
privileged operation, protected setup or installed acceptance. Portable faults
are not real impersonation or termination; a close-failure stub proves attempts
and refusal, not OS handle release. Compile-only is not Windows execution.

## Staged read-only protected disk verifier (not a running-image attestation)

`protected_worker_storage.c` derives a fixed feature EXE under the OS Program
Files root / TestsSuiteDeviceWorkers / actual local token user SID / embedded-
payload SHA256 version. No caller-selected root, account, path or filename is
accepted. The bytes/length MUST come from the eventual trusted embedded build,
never a packet, download or writable preferences. There is no worker resource
or installer wired to it yet. The Windows SHA-256 provider names the immutable
version; exact size and byte comparison on a held file independently checks
its contents. This adds no home-grown hash/authentication algorithm.

The verifier checks fixed-volume persistent ACL support; bounded canonical
DOS paths and SID text; every path component's opened final path/type; no
reparse points; standard allow ACEs with bounded SID bytes; trusted ownership;
protected payload/root DACLs and no ordinary-user replacement/ACL/owner/write
rights. System/Administrators are trusted; normal Windows servicing ownership
is allowed only on ancestors. Ancestors may permit creating new subdirectories,
not deleting/replacing the held protected child. Unknown ACL/ACE forms fail
closed rather than guessing effective access.

All parents stay open without share-delete. The single-link file also denies
shared writes. The 4 MiB payload, 20 handles and 260-character path are bounded;
reads compare every byte in at most16 KiB chunks and reject short reads. Failed
open, metadata, final-path, ACL, provider, seek, read or cleanup clears the
result/evidence and attempts all owned cleanup. A reported close failure does
not prove that Windows actually released that handle.

Success supplies ONLY disk evidence `0x0f80`, NEVER LOCAL_PIPE, EXPECTED_IMAGE,
identity or elevation. Even adding the earlier server token evidence cannot
complete server authorization. A matching file on disk does not prove that a
running process loaded it; immutable installation/update and actual process-
image/held-file binding remain separate gates. No write, ACL change, install,
launch, task registration, sensor or device operation is implemented here.

The portable fixture executes this actual C with simulated token, filesystem,
ACL and Windows hash calls; its positive pins are NOT protected-installation
observations. The new native fixture tests real in-memory descriptors, a
standard provider correctness vector and negative read-only uninstalled-payload
refusal. It does NOT create a protected installation or establish its positive
acceptance. Both new runners fail closed on compile/artifact/exit/marker/stderr
errors and do not reuse existing evidence output directories.

## Implemented wire v1: controls only

All integers are unsigned little-endian bytes. Never serialize a C struct or
pointer. Requests are **exactly24 bytes**, with no trailing bytes or payload:

| Offset | Bytes | Value |
|---|---:|---|
|0|4|ASCII `TSDW`|
|4|2|Version1|
|6|2|Header length24|
|8|4|Total length24|
|12|2|Feature1 Guard or2 Prism; must equal the authenticated endpoint's feature|
|14|2|Control1 HELLO,2 STATUS,3 CLOSE_CONNECTION|
|16|8|Nonzero connection-local sequence, beginning1 and increasing exactly1|

- A zero-initialized channel is closed. Begin is only for a new independently
  authenticated connection, not a resume after a bad packet.
- Only HELLO1 can bind a new channel. STATUS follows; another HELLO, sequence
  replay/gap/wrap, cross-feature message or malformed packet closes the channel.
- CLOSE_CONNECTION closes that connection only. It does not stop a daemon,
  change guard policy, blank LEDs, kill an engine, migrate a task or Quit an app.
- Successful controls always return **zero device capabilities / not ready**.
  Unknown/device opcodes are rejected. No path, PID, raw report, code, shell,
  settings blob or foreign pointer can be carried in this v1 format.
- All rejected outputs are cleared; no previously valid request is replayed.

## Verification and remaining integration gates

The portable fixture compiles the actual header, not a reimplementation. It
checks an independent literal wire vector, unaligned reads and64-bit byte order,
null/short/extra/huge frames, all65,536 versions/features/opcodes, synthetic
peer-evidence masks, both features'10,000 ordered STATUS exchanges, stale output,
replay/gaps/wrap, cross-feature/closed channels and permanently unavailable
hardware. These are protocol regressions, not OS or hardware evidence.

`tools/test_protected_worker_protocol_windows.py` cross-builds or runs the same
protocol-only fixture, with fail-closed compiler/artifact/exit/exact-marker
checks. Compile-only and mocked runner tests are not Windows execution. Even a
successful Windows run has zero peer-identity queries, pipe connections,
worker launches, task changes, hardware calls or capture tests.

### Completed initial control/token foundation verification (historical, UNRELEASED)

- **33 focused Python methods** pass, including nine protocol and seven actual-
  C token-adapter scenarios plus mocked runner failure/claim boundaries.
- All **16 C scenarios** pass ASan/UBSan with leak checks. Identity OS calls are
  simulated in that portable replay; synthetic masks are not authentication.
- Both isolated fixtures cross-build for x86_64 Windows with Zig0.17.1 and
  warnings-as-errors. These local Windows builds are **compile-only**.
- All eight existing app cross-builds and uncached repository checks in both
  optional-dependency states pass. All released app/source/EXE bytes and the
  Hub2.8.81 marker are unchanged against the494-file released baseline.
- The final scoped audit detects **102/102** deliberate breaks in170.862s;
  the complete registered audit detects **2218/2218** in2048.874s. These are
  routed/fail-fast campaigns with full clean pre/post mutation-gate suites:
  **712 tests pass before and after each**, no survivors, stale entries,
  mutation/gate errors, infrastructure failures or skips. All506 frozen input
  files restore byte-for-byte at completion, before these evidence-doc edits.
- All2116 prior mutation definitions/IDs/order remain unchanged;102 appended:
  32 protocol,50 token identity and20 runner failures. No retargets. Each new
  fault is detected by an executed method, not a compile/setup failure. The
  initial scoped audit exposed a missing equal-session-zero case; the added
  regression detects it without deleting or weakening that mutation.

The raw audit reports and compiler artifacts stay outside Git. Native Windows
execution is a separate CI result, never inferred from these Linux checks or
mocked runner branches. Even a passing native token fixture examines only its
own process, not a connected worker. No installed worker, protected storage,
Bluetooth/HID, physical key/capture or hardware acceptance is claimed here.
This is source groundwork, **not a new app release**.

### Completed peer/disk continuation verification (UNRELEASED)

- **71 worker-focused Python methods** pass (18 protocol,15 identity,19 peer,
  19 storage); **81** including the ten owner-handoff contracts. Mocked runner
  branches are not Windows execution.
- All **32 actual-C scenarios** pass ASan/UBSan with leak checks:9 protocol,
  7 token,8 peer and8 disk. The frozen inputs match this continuation, including
  the earlier foundation against the expanded test-only Windows shim. Stubbed
  OS calls remain simulations, not protected-installation or hardware evidence.
- Both new isolated fixtures cross-build against the real Windows SDK with
  warnings-as-errors. These Linux builds are **compile-only**, with zero
  executed Windows scenarios and no positive protected-installation result.
- All8 unchanged-app build gates and uncached repository checks in both optional-
  dependency states pass. All app/source/EXE bytes, manifests and the Hub2.8.81
  marker remain unchanged against the committed control/token checkpoint.
- The final scoped audit detects **132/132** faults in186.571s; the full
  registered audit detects **2350/2350** in2006.930s. Both are routed/fail-fast
  campaigns with **750 clean tests before and after each**, zero survivors,
  stale entries, mutation/gate errors, infrastructure failures or skips. All
  **522 frozen inputs restore byte-for-byte**, before final evidence-doc edits.
- All2218 prior mutation definitions/IDs/order remain unchanged;132 appended:
  38 peer,68 storage and13 per new runner. Each final new fault is detected by
  its one executed targeted method, not a compiler/class-setup or test error.
  Initial scoped attempts are preserved, not counted as passes: the first had
  fixture/compiler and runner-test errors; the second exposed a surviving
  SYSTEM-bypass mutant and a non-discriminating targeted admin case. Compile-safe
  bypass fixtures, assertion-based forbidden-compiler mocks and independent
  missing-admin/SYSTEM cases corrected the evidence without deleting or
  weakening the fault requirements.

The full reports and compiler/sanitizer artifacts remain outside Git. Native
Windows fixture results are a separate exact-commit CI observation, never
inferred from a cross-build, portable replay or mocked runner. Even successful
isolated peer/descriptor/provider fixtures are NOT deployed-worker authorization,
positive protected installation, lifecycle/device or physical PrintScreen
acceptance. This continuation is **not a new app release**.

### Still required before app integration

Before switching app behavior, finish and test:

1. Bind the sampled peer to an actually owned, bounded local transport and
   the running server image to the held protected file; then protected setup/
   update/removal and native positive/refusal/lifetime tests. New token/disk
   adapters are partial boundaries, not authorization or installation proof.
2. Guard controller/worker split with address/policy persistence, session/retry,
   power/startup/stop and all-copy update gates preserved.
3. Prism HID-only adapter and ordinary engine/UI integration, protected report
   allowlists, actual descriptor binding, exclusive/whole-frame lifetime and
   unchanged pacing/RGB/PinGate/G-Helper behavior without elevated writable code.
4. Integrated Windows launch, consent/cancel/refusal, standby/resume, single-
   instance/tray/modal Open, task tampering and safe stopped-image replacement.
5. Real physical PrintScreen with ordinary Snipping Tool over main/harmless
   modal windows, screenshot/full-screen/recording. Do not infer it from the
   architecture or ask for fresh owner logs/diagnosis. Never retry blocked Guard.

All app integration and physical proof remain unverified. The owner now treats
this worker/capture follow-up as mostly handled and NONBLOCKING/DEFERRED, not a
prerequisite for other work. LED/Bar/face is likewise mostly owner-handled;
Balance/Steady/backups/independent Tray deferred. Automatic preview is selected
but lacks the supported host handoff; direction still needs genuine support and
separate consent. Neural and explicit Hub consolidation remain retained, not
implemented. All20 IDs/history/approvals, reconciliation OPEN, icons/renumbering
PAUSED, research PARKED and optimization DEFERRED stay.
[Current plan](REMAINING-WORK-REPORT.md#current-priority-reconciliation).
