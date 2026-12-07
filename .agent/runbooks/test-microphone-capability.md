# Microphone capability: read-only metadata, not radar

## Product boundary

Open Prism's **Face Tracking / Alive / room inputs -> Options / Front ->
Microphone direction capability...**. The explicit one-off native worker reads
active capture endpoints separately. It identifies the eCapture/eConsole
input used by Alive, queries the shared-engine format, then follows the
endpoint connector/input jack/IPart/topology IMMDevice/IKsControl route for
KSPROPERTY_AUDIO_MIC_ARRAY_GEOMETRY (GET51, masked pin ID).

Physical count/type/coordinates are driver-reported geometry only, not a
measured physical count or raw capture-channel mapping. A shared-format count,
endpoint name, default status, missing geometry or generic microphone form
factor never proves array/raw-channel independence/bearing. Unknown remains
unknown. No Sound Tracking is enabled; both direction and synchronized raw
capture explicitly remain NOT VERIFIED. Vendor array design is the prior
ASUS finding, not acceptance of the installed Windows capture path.

No audio Initialize/Start/GetBuffer, sample recording, upload, file output,
input/default-device/property change, consent grant, lighting apply or
privileged driver operation is introduced. Existing opted-in Alive input
continues separately. Aura, the frozen model/trainer, other apps, manifests,
HID/single-engine/brightness/face behavior and saved preferences stay unchanged.

## Ownership and bounds

- At most32 active capture endpoints and64 validated geometry entries; at most
  eight coordinate rows displayed per endpoint. The little-endian18+12*n byte
  geometry is validated before publication, capped at786 bytes. Version, type,
  lengths, counts, angles, frequency order and independent sizing/data replies
  are checked. A malformed/failed query cannot publish partial geometry.
- Report is bounded/memory-only and treated as a snapshot. No IDs/recordings
  are persisted or uploaded. Names are bounded/control-sanitized. Check again
  refreshes; Close requests cancellation/discards results.
- Worker-only COM apartment; all owned interfaces, variants, strings and mix
  formats release on failures/cancellation. A10-second cooperative budget is
  not a hard driver-call timeout. UI never waits on a device call or posts a
  worker-owned pointer to a window. A closing worker remains owned until its
  thread handle signals; no overlap or thread termination. The slow UI tick
  reaps a finished closed-window job; quit requests cancellation.
- Report/Close/Check again use the existing Soft Slate dialog/button renderer.
  Automated acquisition/lifetime tests do not establish native Windows pixels,
  assistive navigation, driver responsiveness or actual microphone capability.

## Repeatable software checks

```sh
python3 tools/build_windows.py && python3 tools/check_all.py
python3 -m unittest tests.test_windows_apps.LightingMicrophoneCapabilityTests
python3 tools/mutate.py
```

`tests/native/lighting_microphone_probe_harness.c` executes the actual production
parser/report/acquisition/worker/job functions with synthetic COM/thread
factories, not a laptop microphone. Cases cover signed/count/version/layout
boundaries; every truncation; invalid sizes and two-call failures; honest names/
mono/geometry/default reporting; read-only capture/default-role/pin requests;
failure/cancellation at every acquisition; reference/allocation cleanup;
no-endpoint/limit/mix-format failures; cooperative expiry; close/reopen/retry
without overlap/use-after-free; and failed allocations/thread creation. The
actual menu dispatcher also proves the diagnostic never flushes preferences
or changes microphone/camera consent. All seven portable scenarios additionally
pass with AddressSanitizer and UndefinedBehaviorSanitizer.

The47 appended `kbl-mic-cap-00` through `kbl-mic-cap-46` deliberately break the
new contracts; all previous1585 registry entries remain byte-for-byte intact.
The final audit and publication references belong in the verified release
record, not an assumed physical-support result.

## Retained queue

Real directional capability is conditional/open, with no owner-log requirement.
Physical white/front/order/flicker/mapping -> Balance/Steady -> independent Tray
audits -> processed preview remain. Icons/renumbering PAUSED; Orca research
PARKED; optimization DEFERRED; missing-request reconciliation OPEN. Prior
Save/M4/Open/startup/UAC approvals remain. Notes checkpoint/Drive fallback and
Saved versus Read rules remain active.

## Full software audit record

The local metadata-only implementation and matching664064-byte Lighting EXE
pass all eight Windows cross-build targets and the repository gates in both
optional-dependency states;391 Windows-app methods. Its RCDATA3 is the exact
unchanged360532-byte Aura. The other seven EXEs, Hub2.8.75, frozen model/trainer,
shared emblem/icons and protected review patches match baseline
`45c64f89709c8d6914f76d1b06ab8586ce44fa1c`.

- Lighting SHA-256: `d5282f19bf538113859c0f11e9f0e182694fde2c2ba6ec8f55946d770f2f1f83`.
- Aura SHA-256: `c65df76179db1835098d8ddcf56257ead9f153926dd4ce412c6ccfc8a30ff0ae`.
- Supplemental223 lighting methods /15 native UBSan builds pass without
  failures/errors/skips. The seven probe acquisition/parser/report/job scenarios
  additionally pass ASan+UBSan;400000 deterministic structured/random bounded
  geometry/query cases retain fail-closed output and have no sanitizer finding.
- A hash-verified immutable438-file copy of the exact pre-audit bytes permits
  independent supplemental checks during the single-checkout mutation sweep.
  Unmodified237265-character production C#5 compiles with165 references and
  all seven existing synthetic CoreCLR engine replays pass. These do not replace
  stock Windows/PowerShell adapters, native dialog or actual-device acceptance.
- Full1632/1632 mutation detections,0 survivors/stale/mutation or gate errors,
  no skipped/infrastructure verdicts. Clean534-test pre/post gates pass;
  all1585 prior entries retained unchanged,47 appended, no needle ports.
- Independent438-file byte restoration and100-registered-source restoration
  pass; protected patches unchanged. One worker/no verdict cache; report
  1658.123s / wall1658.318s. No source/test/repository-document edits during
  the full sweep. Later changes in this task only add this verified record.
- Raw registry SHA-256: `713700841eb01365fed7dc3c6b920a3f6e901192a8db8b82cf00cd37861b7a76`.
- Canonical registry SHA-256: `6d38b9df5f9cac525dd012eecd4b359285c12f9cb961800ca9a4aac536e73a25`.
- Mutated-source fingerprint: `d7d30b2c3f3d6c968b738f3bb23794eef239e8056e8dc831c393760737b6ab0a`.

The separate release marker identifies the finished implementation; Drive's
current KBL-01 record holds exact publication/CI references. No automated result
above proves an element count or usable sound direction on the owner's laptop.
