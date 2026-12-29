#!/usr/bin/env python3
"""Real Winsock ephemeral-loopback fixtures, never system/public DNS changes.

--compile-only checks the Windows SDK boundary; it is NOT native execution.
No task, registry, preferences, elevation or installed-app operations.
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
sys.path.insert(0, str(ROOT))
from tests.test_protected_pilot import production_function  # noqa: E402

PROBES = ("BuildQuery", "DnsProbeActive", "DnsWaitSocket", "DnsTransfer",
          "DnsProbeSocket", "DnsProbe", "DnsProbeTcp")
SENTINEL = "PASS DNS Pilot loopback: 10 scenarios; no system DNS changes"


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--compile-only", action="store_true")
    args = parser.parse_args(argv)
    if os.name != "nt" and not args.compile_only:
        parser.error("Native Windows required; --compile-only does not execute the fixture")
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=False)
    result = {"schema": "tests.dns-pilot-loopback.v1", "compiled": False, "native_windows": False,
              "scenarios": 0, "public_dns_queries": 0, "system_dns_changes": 0,
              "task_changes": 0, "installed_acceptance": False}
    status = 1
    try:
        source = (ROOT / "dns-pilot/src/parts/dns_probe.c").read_text()
        subject = "\n".join(production_function(source, name) for name in PROBES)
        (output / "dns_probe_subject.h").write_text(subject, encoding="utf-8")
        result["subject_sha256"] = hashlib.sha256(subject.encode()).hexdigest()
        executable = output / "DnsPilotLoopback.exe"
        command = [sys.executable, "-m", "ziglang", "cc", "-target", "x86_64-windows-gnu",
                   "-Os", "-Wall", "-Wextra", "-Werror", "-Wno-unused-function", "-I", str(output),
                   str(ROOT / "tests/native/dns_probe_windows.c"), "-lws2_32", "-o", str(executable)]
        compiled = subprocess.run(command, capture_output=True, text=True, timeout=180)
        (output / "compile.log").write_text(compiled.stdout + compiled.stderr, encoding="utf-8")
        status = compiled.returncode
        result["compiled"] = status == 0
        if not status and not args.compile_only:
            executed = subprocess.run([str(executable)], capture_output=True, text=True, timeout=45)
            (output / "fixture.log").write_text(executed.stdout + executed.stderr, encoding="utf-8")
            native = executed.returncode == 0 and SENTINEL in executed.stdout.splitlines()
            result["native_windows"] = native
            result["scenarios"] = 10 if native else 0
            status = executed.returncode or (0 if native else 1)
    except (OSError, ValueError, subprocess.SubprocessError) as exc:
        (output / "runner-error.log").write_text(f"{type(exc).__name__}: {exc}\n", encoding="utf-8")
        status = 1
    (output / "dns-pilot-windows.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print("DNS Pilot:", "FAILED" if status else "compiled only; NOT executed" if args.compile_only else "10 native loopback scenarios passed")
    return status


if __name__ == "__main__":
    raise SystemExit(main())
