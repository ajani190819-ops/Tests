# Audio Switcher

Per-app volume/mute and default-output selection for the current Windows user,
with remembered levels in `%LOCALAPPDATA%\AudioSwitcher\levels.txt`.

## Ordinary launch and setup

The UAC follow-up accompanying Hub 2.8.77 changes `AudioSwitcher.exe` to
`asInvoker`, `uiAccess=false`. Ordinary Open no longer requests administrator
consent from its manifest. The Core Audio behavior, session/error reporting,
remembered levels, one-instance show event and tray fallback are unchanged.
This does not force a lower token if the caller was explicitly elevated.

For standalone setup, keep `Setup.bat`, the matching `Setup.ps1` and the EXE in
one folder. The local batch wrapper does not elevate or fetch another setup
script. PowerShell setup creates the existing per-user Start Menu shortcut and,
unless `-NoAutostart` is selected, a limited interactive startup task. `-NoLaunch`
remains supported. An existing administrator-owned task may refuse ordinary
migration; that is reported rather than silently prompting or deleting it.
Opening the app does not change an existing startup choice or task.

Installed Windows Core Audio/UAC acceptance is separate from cross-builds and
mock/source regressions. The suite's genuine privileged hardware/DNS launch
repair remains open; see [scope and safe acceptance](../.agent/runbooks/test-suite-uac.md).
