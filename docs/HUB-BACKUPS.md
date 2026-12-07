# Hub backups and named palettes

Introduced in **Project Hub 2.8.76**, after the owner's approval to start Hub
backup/restore and then a portable preset library. This is a deliberately narrow
first version, not whole-profile syncing. The existing apps remain usable
offline; GitHub remains the app-delivery/update source.

## Use it

1. Update **Project Hub** on your selected Arena branch, then open
   **Settings > Backups & palettes**.
2. Choose **Save preferences locally** or **Save named palettes locally**.
   This creates a new local version, selects it, and **does not upload it**.
   Named palettes must first exist in Prism's colour library.
3. Select a local version and **Preview restore** to review the intended changes.
   **No** is the default; cancelling changes nothing.
4. Optional: **Enable cloud**. This creates/opens a separate vault identity,
   never your Notes identity. It sends only a connection/approval request, not
   a settings snapshot. Give the agent the displayed **12-character approval
   code only**; never send the recovery key in chat. Then **Check connection**.
5. Save the recovery key privately with **Copy recovery key**. Its explicit
   warning explains clipboard history/sync risks. To store a cloud version,
   select a local snapshot, click **Upload selected**, and confirm. Choose
   **Cloud history**, **Refresh**, then **Preview restore** for a cloud version.

On another PC, enable cloud by pasting the saved key into the masked recovery
field and choosing **Use recovery key**, then check the connection. An already
approved recovery key opens the same vault without granting any Notes access.
A newly generated key identifies a different vault, not your old backups.

**Disable cloud** stops local cloud access; it does not delete the encrypted
key, local versions or cloud versions. Nothing runs automatically at startup,
when opening the window, changing the history view, or waiting between actions.
Closing a window discards its in-flight result, even if reopened before the
worker exits. An already-requested upload/deletion might still complete remotely;
refresh/check rather than assuming it was cancelled. No restore runs unattended.

## Exactly what is portable

| Snapshot | Included | Restore behavior |
| --- | --- | --- |
| Preferences (`HUBSET1`, `.settings`) | Prism Hold mode, **keyboard-only** Balance Colours (`Kbd.Equalise`), global Steady Colours (`Smooth`) | Shows each current -> intended value; patches only these fields in saved/live files after confirmation. |
| Named colours/palettes (`PCL1`, `.colours`) | Existing library names, one to eight RGB stops, exact widths | Adds new names to free slots. Identical same-name entries are left alone. Different same-name content or insufficient space refuses the **entire** import. Reopen Prism's library to refresh its visible list. |

Not included: device IDs, LED/lamp order or maps, white balance/calibration,
brightness, hotkeys, Alive/face behavior, camera/microphone/playback consent,
recordings, security settings, DNS settings, update branches/sources, locations,
Notes history/drafts/receipts/capabilities, secrets, or whole directories.
Palette import does **not** select an effect or immediately change the LEDs.
The existing library remains limited to 32 named entries. **Named whole-effect
presets are not included** or substituted for the approved clearer
colour/palette library. Task panels, Orca history and diagnostics are not added.

## Local files and recovery

- Versions: `%LOCALAPPDATA%\ProjectHub\Backups\<random-id>.settings` or
  `.colours`. The application never replaces an existing version. The newest
  64 appear in Local history; older files remain in the folder, never auto-pruned.
  **Open backup folder** exposes them. For offline transfer, copy only these
  snapshot files into the same backup folder on the other PC, then Refresh.
- Cloud opt-in: `[CloudVault] Enabled` in the Hub's existing `config.ini`,
  default off. It is not part of a portable snapshot.
- The independent recovery capability is encrypted using **Windows DPAPI for
  the current account** in `ProjectHub\vault-key.dpapi`. It is not in config,
  URLs, diagnostics or snapshots. Switching keys explicitly retains the old
  encrypted key in `Backups\Keys`. A corrupt/unreadable key is preserved, not
  reset or silently rotated. DPAPI alone is **not** cross-PC/account recovery;
  losing both the original Windows account and the saved recovery key can mean
  losing access to that vault. Do not copy Keys as if they were portable presets.
- Before changing preferences/library files, the Hub writes flushed originals
  under `Backups\Undo\<random-id>`. `README.txt` identifies each numbered file:
  preference 0=hold_mode.txt, 1=panel.json, 2=theme.json; palette 0=colour-library.txt,
  all under `KeyboardLighting` in LocalAppData. A `.missing` marker means that
  destination did not previously exist. These **private local rollback files
  can contain other local settings**, so they are never listed for upload.

Writes use exclusively created/flushed temporary files and atomic replacement
per file. The coordinator rechecks the preview snapshot, rolls back completed
writes after failure, and refuses to roll back over an intervening external
edit. It reports incomplete recovery rather than claiming success. This is an
**optimistic conflict guard, not an interprocess lock or crash-atomic multi-file
transaction**. Local originals remain for manual recovery if Windows/power stops
mid-restore; there is no automatic restore at next startup. Do not replace live
files blindly during manual recovery: quit Prism first and inspect the indicated
originals/missing markers. No owner's logs are required to use this feature.

## Service boundaries and limits

The optional `hub-vault` Edge service uses the existing Free Supabase project's
compute/database, but **separate** `hub_vault_private` tables, independent
`v_` capabilities and `hub_vault_*` RPCs. Notes pairing/keys grant no vault
access, and vault approval grants no Notes access. Notes tables, functions,
receiver and stored queues are unchanged. This is logical isolation within one
project, not separate infrastructure or an outage-isolation guarantee.

Private tables use RLS, with no public/anonymous/authenticated table grants;
RPC execute grants are restricted to the backend service role. The HTTPS
boundary hashes the capability and exposes only status and scoped version
operations, never operator approval or service credentials. Operator approval
is explicit via `hub_vault_approve(code)`. Database migration/deployment is an
operator action, never an app startup action; no paid upgrade is required.
Do not rerun `project-hub/hosted/schema.sql` after successful deployment.

The first deployment has been applied once as `hub_vault_private_v1` and
`hub-vault` v1 is ACTIVE. Public `/health` returned `ok`; a hosted audit verified
all three RLS tables/restricted RPCs and matched their normalized function
bodies to the tested source. At that checkpoint there were **zero vaults and
zero uploaded versions**. No owner PC has been opted in or paired by deployment;
Notes remains ACTIVE at its unchanged v1. End-to-end owner pairing/use still
requires the explicit steps above.

Payloads are at most 32 KiB. Each approved vault retains at most 64 versions,
with no silent replacement/pruning, ten new versions/minute, 16 MiB total
service snapshot capacity, and bounded pairing registrations (32/day, at most
32 pending/approved vaults). Pairing codes expire after 20 minutes. **Delete
cloud version** explicitly confirms permanent deletion of just the selected
cloud version; local backups stay. Storage/Free quota limits, pausing and
outages can still prevent requests.

Uploads use the selected immutable local snapshot's ID as the retry key. If a
reply is lost, retry **that same local version**: the server returns the original
version rather than duplicating it. Changed content with the same ID is a
conflict, not an overwrite. There is no background retry/resend queue. Local
snapshots remain available during network failures. A recovery key authorizes
reading/writing/deleting its cloud versions: keep it private. Disabling local
access does not revoke a leaked capability; operator revocation is separate.

## Verification and acceptance boundary

- Ten regression methods exercise actual production C formats, all twelve
  preference combinations, settings-file patch adapters, non-destructive
  palette merge, stale-preview checks, write-failure rollback/incomplete
  recovery, actual Edge HTTP handlers and the actual SQL in disposable PostgreSQL.
- Four production-core scenarios pass ASan/UBSan/leak checks. All eight Windows
  apps cross-build. Hub 2.8.76 adds the vault; the accompanying Agent Notes
  update adds its own show-only Hub reopen handler after new owner feedback.
  The other six EXEs, including Lighting, remain byte-identical. Lighting's
  shared format guard changes no Lighting behavior.
- `tools/test_hub_vault_windows.py` generates a native fixture from production
  adapters and runs it in a disposable Windows root in CI. It covers real file
  sharing/rollback, version discovery, INI opt-in and DPAPI storage without
  opening a GUI, accessing the real LocalAppData, or using network/hardware. A Linux
  `--compile-only` result explicitly is **not** native execution.
- All eight forced Windows cross-builds and the full uncached repository
  checks passed in both dependency states. The complete mutation audit detected
  **1877/1877** deliberate breaks, with zero survivors, stale entries, mutation
  errors or gate errors; **637** clean tests passed before and after, and all
  **476** snapshotted files were byte-identical afterward. All 1821 prior
  entries remain unchanged, with 45 vault and 11 Notes additions. One worker,
  no verdict/compiler-artifact caches; 2008.061 seconds. Earlier interrupted
  audits are not counted as passes. The staged Hub/Notes activation replay
  also passed ASan/UBSan/leak checks with Win32 I/O mocked.
- No installed owner UI, clipboard sync/recovery, live Windows-to-cloud pairing,
  physical PrintScreen, microphone direction, LEDs or Orca handoff acceptance
  is inferred from these tests. Their prior open/paused/parked states remain.
