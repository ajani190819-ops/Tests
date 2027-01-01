# Optional protected Pilot opening (Hub 2.8.79; desktop acceptance OPEN)

## Latest owner acceptance

**Pilot UAC owner-reported good.** Do not reopen that accepted current-use issue.
The report does not identify every installed route/task/token or certify all
setup/update/removal, DNS and foreground cases. These unobserved cases are not
a request to repeat tests or collect logs. Guard/Prism screenshot failure is
separate and still current; no suite-wide UAC or capture pass is inferred.

## Approved scope, not a suite-wide UAC fix

The owner confirmed real Windows administrator consent and approved restricted
protected setup for genuinely administrative apps if needed. DNS changes need
administrator rights; Notes/Audio/Weather's earlier per-user repair is retained.
Hub 2.8.79 adds **optional, explicit Pilot-only setup/update/removal**, not a
policy change, automatic installation or a guarantee that every app now opens.
The prior installed Pilot Open report is retained without certifying every
route; latest Pilot UAC acceptance above supersedes the old UAC-open status.
No new owner logs or diagnosis prerequisite.

From **Hub Settings > DNS Pilot > Protected Pilot opening...**, the menu offers
**Approve / update** and **Remove**. Confirmation defaults to No, then ordinary
Windows UAC asks for setup consent. Only the same Windows account may approve;
over-the-shoulder consent as a different administrator is refused. Setup itself
never runs Pilot or changes DNS, existing startup preferences or security policy.
The branch release marker governs which verified source is delivered.

Guard and Lighting are **not included**. Guard's Windows225 security history
must not be retried/bypassed for evidence. Lighting's writable script, adjacent
DLL and discovered G-Helper chain are not approved protected dependencies.
Existing legacy Highest startup tasks are not trusted/adopted by this feature,
not a protected solution, and not silently migrated or certified safe. They
remain separate OPS-01 work; this optional route does not secure an old task.

## Fixed capability and storage boundary

- Hub embeds the exact Pilot EXE as RCDATA90. The build completes Pilot before
  hashing/compiling Hub, including cold/parallel/forced builds. A changed Pilot
  invalidates Hub's build cache. No branch-tip download occurs in elevated setup.
- Setup uses a hash-versioned directory beneath the real local fixed-drive
  Program Files, then the current SID. All ancestors and the final file are
  opened without delete sharing and rejected for reparses/unsafe ownership or
  write/delete/permission grants. Normal ancestor permission to create a new
  subdirectory is not authority to replace a protected child. TrustedInstaller
  ownership is accepted only for OS ancestors, not the protected payload/task.
- Newly created storage has a protected Administrators-owned DACL: SYSTEM and
  Administrators manage it; ordinary Users only read/execute. Existing files
  are never overwritten, repaired or adopted on a hash alone. Their actual
  owner/DACL/type and exact embedded bytes must pass while handles are pinned.
  Short/failed writes or flushes do not become approved payloads. Extra version
  directories are retained; setup/removal does not recursively delete files.
- Task Scheduler uses one protected folder and fixed `Pilot-<current SID>` task.
  The action is exactly the pinned protected EXE, protected working directory,
  and `-ProtectedLaunch -Silent`. Principal is that interactive user's SID,
  Highest, with no group/password/SYSTEM/service account, no triggers, one Exec
  action, demand start and IgnoreNew. There is no caller argument channel.
- The task/folder descriptors are validated before creation/registration and
  checked again from the service. Actual action/arguments/working directory,
  principal, triggers and settings are checked before approval and every Open.
  ACE/SID lengths are bounded before asking the OS to inspect the SID. Unknown
  ACE forms or missing/null objects are failures, not permissions to continue.
- Readback/cookie failure after successful registration requests deletion of
  the just-registered task, including a successful-null COM return; cleanup
  needs no allocation and cannot turn setup failure into success. This is **not
  transactional rollback**: deletion can also fail, and protected files or a
  task may remain. Do not use an unvalidated residual task; administrative
  cleanup can be needed. A prior route cookie is not silently cleared into a
  fallback route. Failed/ambiguous registration is never claimed successful.
- Explicit Remove validates the current protected folder/task and deletes only
  that task, then removes this user's route cookie. Already absent is allowed.
  Unsafe existing tasks are refused, not repaired/adopted; their administrative
  removal needs separate review. Files, running Pilot, DNS and startup choices
  are retained. Removal is not an all-files uninstall or rollback of DNS.

The dependency review is intentionally scoped: the shipped Pilot PE imports are
Windows/CRT allowlisted; its only dynamic library load is System32-only DWM,
and its only process-creation site uses an explicit System32 application and
working directory. No scripts/private DLL/search-path loader is introduced.
This is source/import evidence, not installed-machine dependency certification.
The owner must still trust the initial setup EXE before consenting to elevation.

## Open, failure and update behavior

Hub first reveals an existing Pilot window/dialog or waits for its mutex/process;
it never uses setup to restart a resident or launch a duplicate. Only a cold
explicit Open with the route cookie selected requests the protected task.
The cookie alone is not approval: a worker revalidates all protected components,
actual task and exact embedded/local Pilot bytes on every request. A newer local
Pilot cannot silently run an older protected payload; update approval is needed.
Direct Explorer launch is not rerouted and may still ask for ordinary UAC.
An already-running protected Pilot is revealed, not upgraded or restarted.
Protected update approval affects the next cold start; the current instance
may remain on the older image until the normal explicit Quit.

COM/file checks run off Hub's UI thread. One owned worker is retained until exit,
including cancelled/closed/timed-out UI requests. Repeated Open retargets that
job, not its process count. Newer input/request or expiry cancels focus; the
worker has no show/foreground authority and passes no caller arguments to Run.
Cancellation is cooperative, not termination or a hard Scheduler RPC timeout:
an already-dispatched OS call may finish late. A late hidden Pilot must not
steal focus. No automatic ordinary/elevated fallback or second launch follows
a rejected/pending protected request. Existing fresh show-only modal/maximized/
connected/offscreen behavior and Notes queues/drafts/receipts remain intact.

Protected demand-start skips Pilot's legacy startup registration. Existing
startup preferences/tasks are left alone; setup does not bless them. The normal
legacy registration path now retains its Run fallback if task registration
fails, but is still separate from protected opening.

## DNS action outcomes

Pilot invokes only allowlisted absolute System32 `netsh.exe`, `ipconfig.exe` or
`schtasks.exe`, with System32 as working directory; no command shell/PATH lookup.
Numeric addresses/adapter index and primary-before-secondary are checked before
any DNS action. Each command has a bounded ten-second wait and checked exit code.
A failed/partial/timed-out DNS apply, watch switch or health revert does not save
or announce a completed change; ApplyNow returns failure. Automatic actions pause
for that process and the UI says **PAUSED** when Auto is selected. The warning
retains possible partial/late effects: timed-out tools are not forcibly killed
and may finish later. This is not DNS rollback. Preferences are unchanged;
a successful explicitly requested manual apply clears the session pause.

## Repeatable software checks (not installed acceptance)

```sh
python3 tools/build_windows.py && python3 tools/check_all.py
python3 tests/test_protected_pilot.py
python3 tests/test_windows_apps.py AppOpenFocusTests -v
/home/user/.venv/bin/python tools/mutate.py
```

Portable policy/lifecycle/storage/startup/activation harnesses execute unchanged
production function bodies with OS/COM/thread/file/DNS I/O substituted. Coverage
includes success, malformed owner/DACL/task/path/bytes, generated descriptors,
missing/null objects, every acquisition/allocation failure, short writes,
post-registration cleanup failure, absent removal, cancellation/repeated input,
and resource ownership. Sanitizers exercise those substitutes, not Windows.
Mutation fixtures deliberately break actual production policies; generated
reports and full file-hash restoration evidence stay outside Git.

`tools/test_protected_pilot_windows.py --output <fresh directory>` runs only
isolated native ACL/file/in-memory Task Scheduler definition adapters. It never
registers/runs a task, writes Program Files or changes UAC/DNS/startup. The Linux
`--compile-only` option is **not native execution**. CI execution of this fixture
also cannot prove actual task registration/ACL normalization, installed highest
token, approved-task launch, legacy migration or the owner's desktop behavior.

## Completed software verification - 2.8.79

All eight forced Windows cross-builds and full uncached repository checks in
both optional-dependency states pass. The23 focused protected-policy/Open
methods and all six production-C policy/lifecycle/storage/DNS/startup/activation
harnesses pass ASan/UBSan with leak checks, using substituted OS/COM/device I/O.
The real startup entry point covers15 mocked scenarios. This is not installed
Windows/task execution, foreground, capture or hardware acceptance.

The scoped campaign detects **94/94**; the complete registry detects
**2027/2027**, with zero survivors, stale entries, mutation errors or gate
errors. All **655** clean tests pass before and after with no skipped or
infrastructure verdicts. Independent readback restores all **490** candidate
file hashes exactly; protected pending patches and eight retained untracked
files are unchanged. One worker, no verdict/compiler-artifact cache,
**1987.927 seconds**. All1934 previous IDs/order remain:1933 definitions stay
unchanged, `hub-open-15` migrates only to retain its ordinary pending-consent
branch after adding the protected branch. There are75 protected-Pilot and18
DNS additions. Registry SHA-256:
`1288f3a3b6dab047ddab22aa1f819e529ea194e8642bcce1edf599f78e297d2d`.

The coherent DNS-only prerequisite separately detects18/18 mutations with644
clean pre/post tests and the other seven EXEs unchanged. The combined candidate
changes only Hub/Pilot EXEs; the other six, source manifests and shared reveal
protocol remain unchanged. Hub's actual PE manifest remains asInvoker even
though its separate embedded resource is an administrative Pilot image.
Earlier interrupted/equivalent-mutant attempts are not counted as green runs.

The isolated Windows policy adapter fixture cross-compiles successfully but
was **not executed locally**. The accompanying CI wiring executes only the
read-only/temporary-file/in-memory adapters described above: never setup, task
registration/run, Program Files writes or DNS. Its isolated result cannot certify
actual protected installation, normalized task ACLs or the owner's machine.
The separate branch release marker, not an unmarked tip, governs delivery.

| Artifact | Bytes | SHA-256 |
| --- | ---: | --- |
| project-hub/ProjectHub.exe | 1155072 | `01440f82d463a28b8cc7f28445f8ff9b9c4ed4ad408b20885d00017511fe415c` |
| dns-pilot/DnsPilot.exe | 206336 | `c25a62fac32f03acc2b89f0437b835785bfa84b1b0111c6220172e38856492aa` |

## Remaining acceptance and retained work order

No owner-PC setup/elevation/task execution or Windows foreground acceptance was
performed here. Native validation of the approved installation/update/removal
and cold/resident/direct-duplicate/Hub Open routes remains OPEN, without a new
log collection or full retest request. Safely approved real use must preserve
one instance, preferences, active dialogs and closing/newer-input safeguards;
a refused or security-blocked operation is not permission to retry/bypass it.

The former mandatory queue is superseded: worker/capture and LED/Bar/face are
mostly owner-handled/nonblocking; Balance/Steady/backups/independent Tray deferred.
Automatic preview is selected but needs a supported host handoff; mic direction
needs genuine capability/separate consent. Neural work and explicit Hub
consolidation remain retained, not started. All20 IDs/history/reconciliation
OPEN, icons/renumbering PAUSED, research PARKED and optimization DEFERRED remain.
[Current plan](../../docs/REMAINING-WORK-REPORT.md#current-priority-reconciliation).

### First native-CI follow-up (fixture-only correction)

The exact original marker run `48686472036` and diagnostic run `48687799255`
failed the new protected-policy fixture. Diagnostic check annotations identify
its positive ancestor SDDL using `AD`, which is not a Windows SDDL access-right
shorthand. The fixture now formats `FILE_ADD_SUBDIRECTORY` / `FILE_ADD_FILE` as
numeric rights and explicitly fails any descriptor parse error, including in
negative cases. No production policy relaxation, EXE rebuild change, installed
task registration/run, or owner-PC result is implied. The original complete
2027-mutation production audit remains distinct from this CI follow-up.
The corrected fixture executed successfully in actual isolated Windows CI:
[run48688478630](https://github.com/ajani190819-ops/Tests/actions/runs/48688478630)
on exact head `4baa4e1ec05a4c821bb2b3069c9dc9aebe3519a9`, both jobs/all22 steps.
This includes stock C#/PowerShell checks, Lighting adapters, native Notes
transport, vault file/INI/DPAPI, and the protected Pilot descriptor/read-only
ancestor/in-memory COM/file/digest adapters. It is **not** protected task
registration/run, highest-token, installed Pilot or physical PrintScreen proof.
The original failed runs above are not counted as passes.

After the fixture correction, an additional94/94 scoped mutation recheck passes
with655 clean pre/post tests, zero survivors/stale/errors, all490 tracked hashes
restored and both pending patches/eight unrelated untracked files unchanged.
One worker, no verdict/compiler-artifact cache;154.278 seconds. All production
source, manifests and eight EXEs remain identical to the original complete
2027-mutation candidate; only tests, CI diagnostics and verification prose changed.

Anonymous immutable archives of original implementation
`6ed4dd3cfaa2940d5b975bfd821657335493c034` and original marker
`ec816a81f0cb209930bc8265d8f3c7623951537c` matched all490 Git blobs/eight EXEs
(65,485,401 total uncompressed file bytes at each SHA). Archive SHA-256s are
`0ce8baecb23c7c64bc7d16e0e9d837880aba06a4b4cc8e6fee14a7b7ecb7d587` and
`65ad2de60f063bb01f03b3bcab74a3143ef6986d4e586fba400a05f6d458a117` respectively.
The branch marker may now bless a later verification/test-only snapshot; its
exact immutable SHA remains authoritative. Download readback is not PC acceptance.
