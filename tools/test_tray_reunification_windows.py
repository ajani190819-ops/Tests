#!/usr/bin/env python3
"""Run isolated production-C Hub/companion tray reconciliation on Windows.

All Explorer/event/config I/O is simulated in process: no notification icons,
installed apps, windows, tasks, startup preferences or hardware are touched.
--compile-only cross-builds the fixture; it does not establish Windows execution
or installed Explorer/sign-in/soak acceptance.
"""
from __future__ import annotations
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
COMPANIONS = (
    ("bluetooth-guard/src/parts/window_entry.c", "BluetoothTraySync", False),
    ("keyboard-lighting/src/parts/picker_window_entry.c", "KeyboardTraySync", False),
    ("dns-pilot/src/parts/ui.c", "DnsTraySync", False),
    ("agent-notes/src/parts/wait_alerts.c", "AgentNotesTraySync", True),
    ("audio-switcher/src/parts/ui_reconcile.c", "AudioTraySync", False),
    ("weather-radar/src/parts/alerts.c", "WeatherTraySync", True),
)
SCENARIOS = (
    "delete-retry", "delete-ambiguous", "silent-loss", "duplicate-broadcast",
    "host-start-order", "marker-retry", "explorer-recovery", "host-exit",
    "fallback-registration", "notification-state", "inert-lifetime",
    "discovery", "churn",
)


def production_function(source: str, name: str) -> str:
    start = source.index("static void " + name + "(void)")
    end = source.index("\n}\n", start) + 3
    return source[start:end]


def write_production_header(folder: Path) -> Path:
    """Extract current production bodies verbatim, never a fixture reimplementation."""
    tray = (ROOT / "project-hub/src/parts/tray_unified.c").read_text(encoding="utf-8")
    names = ("HubTrayPublishHostMarker", "HubTrayReleaseOwnership", "HubTrayRestore",
             "HubTrayEnsureLive", "HubTrayInit", "HubTrayRemove")
    bodies = [production_function(tray, name) for name in names]
    for relative, name, _ in COMPANIONS:
        bodies.append(production_function((ROOT / relative).read_text(encoding="utf-8"), name))
    header = folder / "tray_reunification_production.h"
    header.write_text("\n".join(bodies), encoding="utf-8")
    return header


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--compile-only", action="store_true")
    args = parser.parse_args()
    if os.name != "nt" and not args.compile_only:
        parser.error("Native Windows required; --compile-only does not execute the fixture")
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=False)
    write_production_header(output)
    exe = output / "TrayReunificationFixture.exe"
    compiled = subprocess.run(
        [sys.executable, "-m", "ziglang", "cc", "-target", "x86_64-windows-gnu", "-std=c11",
         "-Os", "-Wall", "-Wextra", "-Werror", "-I", str(output),
         str(ROOT / "tests/native/tray_reunification_harness.c"), "-o", str(exe)],
        capture_output=True, text=True, timeout=180)
    (output / "compile.log").write_text(compiled.stdout + compiled.stderr, encoding="utf-8")
    status = compiled.returncode
    result = {"schema": "tests.tray-reunification-windows.v1", "compiled": not status,
              "native_windows": False, "scenarios_passed": 0, "companion_count": 6,
              "real_shell_calls": 0, "installed_app_launches": 0, "startup_changes": 0,
              "hardware_calls": 0, "installed_acceptance": False}
    if not status and not args.compile_only:
        logs = []
        for scenario in SCENARIOS:
            for app in range(1 if scenario in ("discovery", "churn") else 6):
                executed = subprocess.run([str(exe), scenario, str(app)], capture_output=True, text=True, timeout=60)
                logs.append(executed.stdout + executed.stderr)
                status = executed.returncode or (0 if "PASS tray reunification " in executed.stdout else 1)
                if status:
                    break
                result["scenarios_passed"] += 1
            if status:
                break
        (output / "fixture.log").write_text("".join(logs), encoding="utf-8")
        result["native_windows"] = not status
    (output / "tray-windows.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print("Tray reunification:", "FAILED" if status else "compiled only; NOT executed" if args.compile_only
          else "native isolated adapters passed")
    if status:
        print((compiled.stdout + compiled.stderr)[-6000:])
        if (output / "fixture.log").exists():
            print((output / "fixture.log").read_text(encoding="utf-8")[-6000:])
    return status


if __name__ == "__main__":
    raise SystemExit(main())
