#!/usr/bin/env python3
"""Isolated actual Windows descriptor/provider APIs; NOT an installation.

Read-only uninstalled-payload refusal; no Program Files writes, ACL mutation,
UAC, tasks, process launch, devices, sensors or capture acceptance.
"""
from __future__ import annotations
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
SCENARIOS = ('descriptor-policy', 'provider-digest', 'uninstalled-refusal')


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--compile-only", action="store_true")
    args = parser.parse_args()
    if os.name != "nt" and not args.compile_only:
        parser.error("Native Windows required; --compile-only is not execution")
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=False)
    exe = output / "ProtectedWorkerStorageFixture.exe"
    result = {"schema": "tests.protected-worker-storage-windows.v1", "compiled": False,
              "native_windows": False, "scenarios_passed": 0,
              "storage_adapter_only": True, "positive_protected_installation": False,
              "production_integration": False, "running_image_attestations": 0,
              "worker_launches": 0, "task_changes": 0, "hardware_calls": 0,
              "capture_tests": 0, "installed_acceptance": False}
    status = 1
    try:
        compiled = subprocess.run(
            [sys.executable, "-m", "ziglang", "cc", "-target", "x86_64-windows-gnu", "-std=c11",
             "-Os", "-Wall", "-Wextra", "-Werror",
             str(ROOT / "tests/native/protected_worker_storage_windows.c"),
             str(ROOT / "shared/win32/protected_worker_identity.c"),
             str(ROOT / "shared/win32/protected_worker_storage.c"), '-ladvapi32', '-lshell32', '-lbcrypt', "-o", str(exe)],
            capture_output=True, text=True, timeout=180)
        (output / "compile.log").write_text(compiled.stdout + compiled.stderr, encoding="utf-8")
        status = compiled.returncode
        result["compiled"] = status == 0 and exe.is_file()
        if not result["compiled"]:
            status = status or 1
        if status == 0 and not args.compile_only:
            with (output / "fixture.log").open("x", encoding="utf-8") as log:
                for scenario in SCENARIOS:
                    executed = subprocess.run([str(exe), scenario], capture_output=True, text=True, timeout=60)
                    log.write(executed.stdout + executed.stderr)
                    marker = "PASS native worker storage " + scenario
                    status = executed.returncode or (0 if executed.stdout.strip() == marker and not executed.stderr else 1)
                    if status:
                        break
                    result["scenarios_passed"] += 1
            result["native_windows"] = status == 0 and result["scenarios_passed"] == len(SCENARIOS)
            if not result["native_windows"]:
                status = status or 1
    except (OSError, subprocess.SubprocessError) as exc:
        status = 1
        result["error"] = type(exc).__name__
        (output / "runner-error.log").write_text(str(exc), encoding="utf-8")
    (output / "protected-worker-storage-windows.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print("Protected worker storage:", "FAILED" if status else "compiled only; NOT executed" if args.compile_only
          else "descriptor/provider/refusal checks passed; NO positive protected-installation acceptance")
    if status:
        for name in ("compile.log", "fixture.log", "runner-error.log"):
            if (output / name).exists():
                print((output / name).read_text(encoding="utf-8")[-6000:])
    return status


if __name__ == "__main__":
    raise SystemExit(main())
