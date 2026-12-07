#!/usr/bin/env python3
"""Run actual Hub vault file/INI/DPAPI adapters in a disposable Windows root.

No installed apps, real LocalAppData, GUI interaction, network or hardware.
The native subject is generated from production sources, not a reimplementation.
--compile-only cross-builds the fixture; it NEVER counts as native execution.
"""
from __future__ import annotations
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def subject_text() -> str:
    settings = (ROOT / "project-hub/src/parts/settings_page.c").read_text()
    identity = (ROOT / "project-hub/src/parts/content_identity.c").read_text()
    part = settings[settings.index("static BOOL JsonSpace"):settings.index("static int KeyboardSettingCurrent")]
    part += settings[settings.index("static BOOL AddJsonEntry"):settings.index("static int SmoothCurrent")]
    start = identity.index("static void EnsureDirTree")
    end = identity.index("\n}", start) + 2
    return identity[start:end] + "\n" + part


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--compile-only", action="store_true")
    args = parser.parse_args()
    if os.name != "nt" and not args.compile_only:
        parser.error("Native Windows required; use --compile-only without claiming execution")
    output = args.output.resolve(); output.mkdir(parents=True, exist_ok=False)
    (output / "vault_windows_subject.h").write_text(subject_text(), encoding="utf-8")
    executable = output / "HubVaultFixture.exe"
    command = [sys.executable, "-m", "ziglang", "cc", "-target", "x86_64-windows-gnu", "-Os", "-Wall", "-Wextra", "-Werror",
               "-Wno-unused-function", "-municode", "-I", str(output), "-I", str(ROOT / "project-hub/src/parts"),
               str(ROOT / "tests/native/hub_vault_windows.c"), "-luser32", "-lgdi32", "-lshell32", "-lcomctl32", "-lwinhttp", "-lbcrypt", "-lcrypt32", "-o", str(executable)]
    compiled = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, timeout=180)
    (output / "compile.log").write_text(compiled.stdout + compiled.stderr, encoding="utf-8")
    result = {"schema": "tests.hub-vault-windows.v1", "compiled": compiled.returncode == 0,
              "native_windows": False, "owner_acceptance": False, "network_requests": 0}
    status = compiled.returncode
    if not status and not args.compile_only:
        with tempfile.TemporaryDirectory(prefix="HubVault-synthetic-") as temporary:
            executed = subprocess.run([str(executable), temporary], capture_output=True, text=True, timeout=60)
            (output / "fixture.log").write_text(executed.stdout + executed.stderr, encoding="utf-8")
            status = executed.returncode
            result["native_windows"] = not status and "PASS native vault files/restore/DPAPI" in executed.stdout
            if not result["native_windows"]:
                status = status or 1
    (output / "vault-windows.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print("Hub vault fixture:", "FAILED" if status else "compiled only; NOT executed" if args.compile_only else "native isolated adapters passed")
    return status


if __name__ == "__main__":
    raise SystemExit(main())
