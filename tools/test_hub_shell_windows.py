#!/usr/bin/env python3
"""Isolated real Win32 single-window shell, keyboard, child-page and file fixture.

No feed/network worker, suite launch, elevation, receiver, device or owner files.
--compile-only is SDK compatibility, never native execution/visual acceptance.
"""
from __future__ import annotations
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
SENTINEL = "PASS Hub single-window shell: 20 isolated native scenarios; no installed apps, network or device changes"
LIBS = ["-luser32", "-lgdi32", "-lshell32", "-lole32", "-luuid", "-lcomctl32", "-lwinhttp",
        "-lshlwapi", "-lbcrypt", "-lcrypt32", "-ladvapi32", "-loleaut32"]


def native_platform():
    return os.name == "nt"


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--compile-only", action="store_true")
    args = parser.parse_args(argv)
    if not native_platform() and not args.compile_only:
        parser.error("Native Windows required; --compile-only never executes the fixture")
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=False)
    result = {"schema": "tests.hub-single-window.v1", "compiled": False, "native_windows": False,
              "scenarios": 0, "network_requests": 0, "installed_app_operations": 0,
              "device_changes": 0, "elevation_requests": 0, "installed_acceptance": False}
    status = 1
    try:
        paths = [ROOT / "project-hub/src/project_hub.c", ROOT / "tests/native/hub_shell_windows.c"]
        paths += sorted((ROOT / "project-hub/src/parts").glob("*.c"))
        result["source_sha256"] = {str(path.relative_to(ROOT)): hashlib.sha256(path.read_bytes()).hexdigest() for path in paths}
        resource = output / "hub.res"
        executable = output / "HubShellFixture.exe"
        commands = [
            ([sys.executable, "-m", "ziglang", "rc", "/fo", str(resource), "hub.rc"], ROOT / "project-hub/src"),
            ([sys.executable, "-m", "ziglang", "cc", "-target", "x86_64-windows-gnu", "-Os", "-Wall", "-Wextra", "-Werror", "-municode",
              str(ROOT / "tests/native/hub_shell_windows.c"), str(resource), *LIBS, "-o", str(executable)], ROOT),
        ]
        logs = []
        for command, cwd in commands:
            built = subprocess.run(command, cwd=cwd, capture_output=True, text=True, timeout=180)
            logs.append(built.stdout + built.stderr)
            status = built.returncode
            if status:
                break
        (output / "compile.log").write_text("\n".join(logs), encoding="utf-8")
        if status:
            return 1
        result["compiled"] = True
        if args.compile_only:
            print("Hub single-window shell: compiled only; NOT executed")
            return 0
        run = subprocess.run([str(executable)], cwd=output, capture_output=True, text=True, timeout=45)
        (output / "fixture.log").write_text(run.stdout + run.stderr, encoding="utf-8")
        if run.returncode == 0 and run.stdout.strip() == SENTINEL and not run.stderr:
            result["native_windows"] = True
            result["scenarios"] = 20
            status = 0
            print("Hub single-window shell: 20 isolated native scenarios passed")
            return 0
        status = 1
        print("Hub single-window shell: FAILED")
        return status
    except (OSError, subprocess.SubprocessError) as exc:
        result["error"] = type(exc).__name__
        (output / "runner-error.log").write_text(str(exc), encoding="utf-8")
        status = 1
        return status
    finally:
        result["exit_code"] = status
        (output / "hub-shell-windows.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    raise SystemExit(main())
