#!/usr/bin/env python3
"""Isolated real Win32 project views/paint/local-file fixture.

No feed worker/network, installed app, Notes receiver, device, registry, task or
clipboard operations. --compile-only is not native execution or visual proof.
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
SENTINEL = "PASS Hub project views: 20 isolated native scenarios; no network or installed-app operations"
LIBS = ["-luser32", "-lgdi32", "-lshell32", "-lole32", "-luuid", "-lcomctl32", "-lwinhttp",
        "-lshlwapi", "-lbcrypt", "-lcrypt32", "-ladvapi32", "-loleaut32"]


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--compile-only", action="store_true")
    args = parser.parse_args(argv)
    if os.name != "nt" and not args.compile_only:
        parser.error("Native Windows required; --compile-only never executes the fixture")
    output = args.output.resolve(); output.mkdir(parents=True, exist_ok=False)
    result = {"schema": "tests.hub-project-views.v1", "compiled": False, "native_windows": False,
              "scenarios": 0, "network_requests": 0, "installed_app_operations": 0,
              "clipboard_operations": 0, "installed_visual_acceptance": False}
    status = 1
    try:
        resource = output / "project.res"
        commands = [
            ([sys.executable, "-m", "ziglang", "rc", "/fo", str(resource), "hub.rc"], ROOT / "project-hub/src"),
            ([sys.executable, "-m", "ziglang", "cc", "-target", "x86_64-windows-gnu", "-Os", "-Wall", "-Wextra", "-Werror", "-municode",
              str(ROOT / "tests/native/hub_project_windows.c"), str(resource), *LIBS, "-o", str(output / "HubProjectFixture.exe")], ROOT),
        ]
        logs = []
        for command, cwd in commands:
            compiled = subprocess.run(command, cwd=cwd, capture_output=True, text=True, timeout=180)
            logs.append(compiled.stdout + compiled.stderr); status = compiled.returncode
            if status: break
        (output / "compile.log").write_text("\n".join(logs), encoding="utf-8")
        result["compiled"] = status == 0
        if not status and not args.compile_only:
            executed = subprocess.run([str(output / "HubProjectFixture.exe")], capture_output=True, text=True, timeout=45)
            (output / "fixture.log").write_text(executed.stdout + executed.stderr, encoding="utf-8")
            passed = executed.returncode == 0 and SENTINEL in executed.stdout.splitlines()
            result["native_windows"] = passed; result["scenarios"] = 20 if passed else 0
            status = executed.returncode or (0 if passed else 1)
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        (output / "runner-error.log").write_text(f"{type(error).__name__}: {error}\n", encoding="utf-8"); status = 1
    for name in ("project_model.h", "project_feed.c", "project_strip.c", "project_window.c"):
        result.setdefault("source_sha256", {})[name] = hashlib.sha256((ROOT / "project-hub/src/parts" / name).read_bytes()).hexdigest()
    (output / "hub-project-windows.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print("Hub project views:", "FAILED" if status else "compiled only; NOT executed" if args.compile_only else "20 isolated native scenarios passed")
    return status


if __name__ == "__main__":
    raise SystemExit(main())
