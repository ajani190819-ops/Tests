#!/usr/bin/env python3
"""Isolated real Windows controls/pipe fixture; never installed apps/devices.

--compile-only is Windows SDK compatibility, not native execution or acceptance.
No internet, DNS/hardware/registry changes, elevation, or owner configuration.
"""
from __future__ import annotations
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
SENTINEL = "PASS Hub v3 controls: 20 isolated native scenarios; no installed apps, network or device changes"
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
        parser.error("Native Windows required; --compile-only does not execute the fixture")
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=False)
    result = {"schema": "tests.hub-v3-controls.v1", "compiled": False, "native_windows": False,
              "scenarios": 0, "installed_app_operations": 0, "network_requests": 0,
              "device_changes": 0, "elevation_requests": 0, "installed_acceptance": False}
    status = 1
    try:
        inputs = [ROOT / "shared/suite_control_model.h", ROOT / "shared/win32/suite_control.h",
                  ROOT / "project-hub/src/parts/control_workspace.c", ROOT / "tests/native/hub_controls_windows.c"]
        result["source_sha256"] = {str(path.relative_to(ROOT)): hashlib.sha256(path.read_bytes()).hexdigest() for path in inputs}
        executable = output / "ProjectHub.exe"
        resource = output / "hub.res"
        commands = [
            ([sys.executable, "-m", "ziglang", "rc", "/fo", str(resource), "hub.rc"], ROOT / "project-hub/src"),
            ([sys.executable, "-m", "ziglang", "cc", "-target", "x86_64-windows-gnu", "-Os", "-Wall", "-Wextra", "-Werror", "-municode",
              str(ROOT / "tests/native/hub_controls_windows.c"), str(resource), *LIBS, "-o", str(executable)], ROOT),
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
            print("Hub v3 controls: compiled only; NOT executed")
            status = 0
            return status
        shutil.copy2(executable, output / "OtherClient.exe")
        run = subprocess.run([str(executable)], cwd=output, capture_output=True, text=True, timeout=30)
        (output / "fixture.log").write_text(run.stdout + run.stderr, encoding="utf-8")
        status = run.returncode
        if status == 0 and run.stdout.strip() == SENTINEL and not run.stderr:
            result["native_windows"] = True
            result["scenarios"] = 20
            print("Hub v3 controls: 20 isolated native scenarios passed")
            return 0
        status = 1
        print("Hub v3 controls: FAILED")
        return status
    except (OSError, subprocess.SubprocessError) as exc:
        result["error"] = type(exc).__name__
        (output / "runner-error.log").write_text(str(exc), encoding="utf-8")
        status = 1
        return status
    finally:
        result["exit_code"] = status
        (output / "hub-controls-windows.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    raise SystemExit(main())
