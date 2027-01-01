#!/usr/bin/env python3
"""Production tray state machines with deterministic Explorer/event I/O.

These are software regressions, not installed Windows sign-in or tray-soak
acceptance. The same fixture also runs in Windows CI with real Win32 layouts.
"""
import importlib.util
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from tools import test_tray_reunification_windows as fixture


class TrayReunificationTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        compiler = shutil.which("cc") or shutil.which("gcc") or shutil.which("clang")
        if not compiler:
            raise RuntimeError("A portable C compiler is required for tray regressions")
        cls.temp = tempfile.TemporaryDirectory(prefix="tray-reunification-")
        cls.addClassCleanup(cls.temp.cleanup)
        folder = Path(cls.temp.name)
        fixture.write_production_header(folder)
        cls.exe = folder / "tray-reunification"
        built = subprocess.run(
            [compiler, "-std=c11", "-Os", "-Wall", "-Wextra", "-Werror", "-I", str(folder),
             str(ROOT / "tests/native/tray_reunification_harness.c"), "-o", str(cls.exe)],
            capture_output=True, text=True, timeout=30)
        if built.returncode:
            raise AssertionError(built.stdout + built.stderr)

    def _run(self, scenario, all_apps=True):
        for app in range(6 if all_apps else 1):
            with self.subTest(scenario=scenario, app=fixture.COMPANIONS[app][1]):
                ran = subprocess.run([str(self.exe), scenario, str(app)], capture_output=True, text=True, timeout=30)
                self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
                self.assertIn("PASS tray reunification " + scenario, ran.stdout)

    def test_failed_delete_retries_until_all_six_companions_reunify(self):
        self._run("delete-retry")

    def test_failed_delete_does_not_strand_fallback_after_hub_exits(self):
        self._run("delete-ambiguous")

    def test_silent_explorer_icon_loss_restores_each_standalone_fallback(self):
        self._run("silent-loss")

    def test_duplicate_taskbar_broadcast_cannot_erase_delete_retry_or_live_icon(self):
        self._run("duplicate-broadcast")

    def test_hub_first_and_companion_first_both_converge_without_launching(self):
        self._run("host-start-order")

    def test_marker_failure_and_access_denial_keep_accessible_fallbacks(self):
        self._run("marker-retry")

    def test_delayed_explorer_recovery_consolidates_existing_fallbacks(self):
        self._run("explorer-recovery")

    def test_hub_quit_crash_and_manual_reopen_preserve_fallback_access(self):
        self._run("host-exit")

    def test_fallback_retries_add_and_recovers_a_duplicate_identity(self):
        self._run("fallback-registration")

    def test_probe_preserves_notifications_preferences_identity_and_callback_version(self):
        self._run("notification-state")

    def test_uninitialized_removed_and_quitting_lifetimes_are_inert(self):
        self._run("inert-lifetime")

    def test_discovery_handles_are_promptly_closed_and_registration_is_cached(self):
        self._run("discovery", all_apps=False)

    def test_ten_thousand_churn_cycles_converge_for_all_six_apps(self):
        self._run("churn", all_apps=False)

    def test_every_timer_and_taskbar_receiver_reaches_the_actual_companion_sync(self):
        receivers = (
            ("bluetooth-guard/src/parts/window_entry.c", "BluetoothTraySync"),
            ("keyboard-lighting/src/parts/picker_window_entry.c", "KeyboardTraySync"),
            ("dns-pilot/src/parts/ui.c", "DnsTraySync"),
            ("agent-notes/src/parts/ui.c", "AgentNotesTraySync"),
            ("audio-switcher/src/parts/ui_reconcile.c", "AudioTraySync"),
            ("weather-radar/src/parts/ui.c", "WeatherTraySync"),
        )
        for relative, name in receivers:
            with self.subTest(app=name):
                source = (ROOT / relative).read_text(encoding="utf-8")
                broadcast = source.index("if (msg == SuiteTaskbarCreatedMessage())")
                end = source.index("return 0;", broadcast)
                self.assertIn(name + "();", source[broadcast:end])
                timer = source.index("case WM_TIMER:")
                end = source.index("case WM_", timer + len("case WM_TIMER:"))
                self.assertIn(name + "();", source[timer:end])

    def test_actual_shared_header_edits_invalidate_all_seven_consumers_only(self):
        spec = importlib.util.spec_from_file_location("tray_cache_builder", ROOT / "tools/build_windows.py")
        builder = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(builder)
        targets = {"hub": "project-hub", "agentnotes": "agent-notes", "btguard": "bluetooth-guard",
                   "kbl": "keyboard-lighting", "dnspilot": "dns-pilot", "audioswitcher": "audio-switcher",
                   "weatherradar": "weather-radar", "appreview": "app-review"}
        header = ROOT / "shared/win32/hub_tray_host.h"

        def keys():
            return {name: builder.target_key(name, ROOT / folder / "src", [], "test")
                    for name, folder in targets.items()}

        before = keys()
        read_bytes = Path.read_bytes

        def edited(path):
            return read_bytes(path) + (b"\n/* tray reconciliation edit */\n" if path == header else b"")

        with patch.object(Path, "read_bytes", edited):
            after = keys()
        self.assertEqual({name for name in targets if before[name] != after[name]}, set(targets) - {"appreview"})

    def test_windows_fixture_is_isolated_fail_closed_and_wired_into_ci(self):
        ci = (ROOT / ".github/workflows/ci.yml").read_text(encoding="utf-8")
        mirror = (ROOT / "docs/ci/ci.yml").read_text(encoding="utf-8")
        self.assertEqual(ci, mirror)
        self.assertIn("python tools/test_tray_reunification_windows.py --output $trayOutput", ci)
        self.assertIn('if ($LASTEXITCODE -ne 0) { Report-IsolatedFixtureFailure "Tray reunification"', ci)
        self.assertIn("tray-windows.json", ci)
        self.assertEqual(len(fixture.COMPANIONS), 6)
        self.assertEqual(len(fixture.SCENARIOS), 13)
        source = (ROOT / "tools/test_tray_reunification_windows.py").read_text(encoding="utf-8")
        self.assertIn('os.name != "nt" and not args.compile_only', source)
        self.assertIn('"installed_acceptance": False', source)
        self.assertIn('"real_shell_calls": 0', source)
        self.assertIn('"PASS tray reunification " in executed.stdout', source)
        gates = (ROOT / "tools/check_all.py").read_text(encoding="utf-8")
        mutations = (ROOT / "tools/mutate.py").read_text(encoding="utf-8")
        self.assertIn('"test_tray_reunification.py"', gates)
        self.assertIn('"tests.test_tray_reunification"', mutations)

    def _windows_runner(self, *, compile_only=False, compile_status=0, run_status=0, run_text="PASS tray reunification simulated\n"):
        from contextlib import redirect_stdout
        from io import StringIO
        from types import SimpleNamespace
        import json
        with tempfile.TemporaryDirectory(prefix="tray-runner-") as name:
            output = Path(name) / "result"
            argv = ["test_tray_reunification_windows.py", "--output", str(output)]
            if compile_only:
                argv.append("--compile-only")
            calls = []

            def execute(command, **_):
                calls.append(command)
                status = compile_status if len(calls) == 1 else run_status
                text = "" if len(calls) == 1 else run_text
                return subprocess.CompletedProcess(command, status, text, "")

            # Simulate platform selection only: this does not execute Windows.
            with patch.object(fixture, "os", SimpleNamespace(name="nt")), \
                    patch.object(fixture.sys, "argv", argv), \
                    patch.object(fixture.subprocess, "run", side_effect=execute), \
                    redirect_stdout(StringIO()):
                status = fixture.main()
            result = json.loads((output / "tray-windows.json").read_text(encoding="utf-8"))
            return status, result, len(calls)

    def test_compile_only_never_executes_or_claims_native_acceptance(self):
        status, result, calls = self._windows_runner(compile_only=True)
        self.assertEqual((status, calls, result["scenarios_passed"]), (0, 1, 0))
        self.assertTrue(result["compiled"])
        self.assertFalse(result["native_windows"])
        self.assertFalse(result["installed_acceptance"])

    def test_windows_runner_rejects_zero_exit_without_explicit_pass(self):
        status, result, calls = self._windows_runner(run_text="ordinary output\n")
        self.assertEqual((status, calls, result["scenarios_passed"]), (1, 2, 0))
        self.assertFalse(result["native_windows"])

    def test_windows_runner_stops_on_compile_error(self):
        status, result, calls = self._windows_runner(compile_status=7)
        self.assertEqual((status, calls), (7, 1))
        self.assertFalse(result["compiled"])
        self.assertFalse(result["native_windows"])

    def test_windows_runner_rejects_nonzero_exit_even_with_pass_text(self):
        status, result, calls = self._windows_runner(run_status=3)
        self.assertEqual((status, calls, result["scenarios_passed"]), (3, 2, 0))
        self.assertFalse(result["native_windows"])

    def test_windows_runner_requires_every_scenario_in_simulated_success_branch(self):
        status, result, calls = self._windows_runner()
        self.assertEqual((status, calls, result["scenarios_passed"]), (0, 69, 68))
        self.assertTrue(result["native_windows"])  # mocked branch, NOT native evidence
        self.assertFalse(result["installed_acceptance"])
        for key in ("real_shell_calls", "installed_app_launches", "startup_changes", "hardware_calls"):
            self.assertEqual(result[key], 0)


if __name__ == "__main__":
    unittest.main()
