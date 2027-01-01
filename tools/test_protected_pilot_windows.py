#!/usr/bin/env python3
"""Isolated native protected-Pilot policy adapters; never install/run a task.

Exercises the actual production ACL/COM-definition/file functions. Does not
alter Program Files, HKCU, UAC, startup, DNS or any installed suite process.
--compile-only on Linux is not native execution or installed acceptance.
"""
from __future__ import annotations
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--compile-only", action="store_true")
    args = parser.parse_args()
    if os.name != "nt" and not args.compile_only:
        parser.error("Native Windows required; --compile-only does not execute the fixture")
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=False)
    rc = output / "protected.rc"
    rc.write_text('90 RCDATA "' + (ROOT / "dns-pilot/DnsPilot.exe").as_posix() + '"\n', encoding="ascii")
    resource = output / "protected.res"
    command = [sys.executable, "-m", "ziglang"]
    compiled = subprocess.run(command + ["rc", "/fo", str(resource), str(rc)], capture_output=True, text=True, timeout=180)
    log = compiled.stdout + compiled.stderr
    if not compiled.returncode:
        compiled = subprocess.run(command + ["cc", "-target", "x86_64-windows-gnu", "-Os", "-Wall", "-Wextra", "-Werror",
            "-Wno-unused-function", "-municode", str(ROOT / "tests/native/protected_pilot_windows.c"), str(resource),
            "-lshell32", "-ladvapi32", "-lbcrypt", "-lole32", "-loleaut32", "-luuid", "-luser32",
            "-o", str(output / "ProtectedPilotFixture.exe")], capture_output=True, text=True, timeout=180)
        log += compiled.stdout + compiled.stderr
    (output / "compile.log").write_text(log, encoding="utf-8")
    status = compiled.returncode
    result = {"schema": "tests.protected-pilot-windows.v1", "compiled": not status, "native_windows": False,
              "task_registrations": 0, "task_runs": 0, "program_files_writes": 0, "policy_changes": 0,
              "installed_acceptance": False}
    if not status and not args.compile_only:
        executed = subprocess.run([str(output / "ProtectedPilotFixture.exe")], capture_output=True, text=True, timeout=60)
        (output / "fixture.log").write_text(executed.stdout + executed.stderr, encoding="utf-8")
        result["native_windows"] = not executed.returncode and "PASS protected Pilot isolated Windows adapters" in executed.stdout
        status = executed.returncode or (0 if result["native_windows"] else 1)
    (output / "protected-pilot-windows.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print("Protected Pilot:", "FAILED" if status else "compiled only; NOT executed" if args.compile_only else "native isolated adapters passed")
    if status:
        print(log[-6000:])
    return status


if __name__ == "__main__":
    raise SystemExit(main())
