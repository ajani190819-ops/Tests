"""Execute Pilot's actual C controllers/probes with deterministic OS I/O.

No network, DNS changes, task registration, elevation or installed acceptance.
The shipped Windows build separately checks the real SDK/API boundary.
"""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from tests.test_protected_pilot import production_function  # noqa: E402


class DnsPilotRuntimeTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.storage = tempfile.TemporaryDirectory(prefix="dns-pilot-runtime-")
        cls.addClassCleanup(cls.storage.cleanup)
        folder = Path(cls.storage.name)
        compiler = shutil.which("cc") or shutil.which("gcc")
        if not compiler:
            raise RuntimeError("a native C compiler is required; not a skipped pass")
        ui = (ROOT / "dns-pilot/src/parts/ui.c").read_text()
        names = ("SetPilotAuto", "SetPilotInterval", "CyclePilotInterval", "UpdateStatusAfterTest",
                 "DoApplyFastest", "PollPilotWork", "ApplyHubAutoToggle")
        (folder / "dns_runtime_ui.h").write_text("\n".join(production_function(ui, name) for name in names))
        probe = (ROOT / "dns-pilot/src/parts/dns_probe.c").read_text()
        (folder / "dns_runtime_median.h").write_text(production_function(probe, "Median3"))
        timer = ui[ui.index("    case WM_TIMER:") + len("    case WM_TIMER:"):ui.index("    case WM_COMMAND:")]
        (folder / "dns_runtime_timer.h").write_text(
            "static int PilotTimer(uintptr_t wp) { void *hwnd = g_hwnd;\n" + timer + "\n}\n")
        cls.executables = {}
        for kind, source in (("probe", "dns_probe_harness.c"), ("controller", "dns_runtime_harness.c")):
            exe = folder / kind
            built = subprocess.run([compiler, "-std=c11", "-Wall", "-Wextra", "-Werror",
                                    "-Wno-unused-function", "-I", str(folder),
                                    str(ROOT / "tests/native" / source), "-o", str(exe)],
                                   capture_output=True, text=True, timeout=30)
            if built.returncode:
                raise RuntimeError("DNS fixture failed to compile (not a mutation detection):\n" + built.stderr)
            cls.executables[kind] = exe

    def run_scenarios(self, kind, *scenarios):
        for scenario in scenarios:
            with self.subTest(scenario=scenario):
                result = subprocess.run([str(self.executables[kind]), scenario], capture_output=True,
                                        text=True, timeout=5)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn(f"PASS DNS {kind} {scenario}", result.stdout)

    def test_real_probes_cover_both_transports_and_families(self):
        self.run_scenarios("probe", "udp4", "udp6", "tcp4", "tcp6")

    def test_tcp_partial_reads_writes_and_transient_would_block(self):
        self.run_scenarios("probe", "partial", "would-block", "udp-would-block")

    def test_total_deadline_covers_drip_feed_and_connect_plus_reply(self):
        self.run_scenarios("probe", "drip", "shared-deadline", "udp-timeout", "tcp-timeout", "udp-late")

    def test_nonblocking_setup_and_connection_errors_fail_closed(self):
        self.run_scenarios("probe", "socket-failure", "mode-failure", "connect-failure",
                           "get-error-failure", "short-error", "socket-error")

    def test_probe_quit_and_readiness_errors_do_not_enter_io(self):
        self.run_scenarios("probe", "quit", "select-error", "exception")

    def test_probe_rejects_failed_or_short_datagram_send_and_eof(self):
        self.run_scenarios("probe", "send-failure", "datagram-short-send", "eof")

    def test_probe_reply_bounds_transaction_and_response_bit(self):
        self.run_scenarios("probe", "bad-id", "not-response", "short-udp", "short-tcp",
                           "short-length", "long-length", "invalid-inputs")

    def test_no_started_workers_is_retryable_not_a_permanent_busy_flag(self):
        self.run_scenarios("controller", "zero-workers", "partial-workers", "empty-rows")

    def test_workers_are_owned_until_exit_and_wait_failure_is_not_completion(self):
        self.run_scenarios("controller", "ownership", "deadline-ownership", "late-poll")

    def test_only_complete_worker_rows_are_published_on_ui_thread(self):
        self.run_scenarios("controller", "publication")

    def test_whole_run_deadline_keeps_partial_results_but_cancels_auto_apply(self):
        self.run_scenarios("controller", "deadline")

    def test_fresh_rerun_clears_old_tcp_success_latency_and_ranks(self):
        self.run_scenarios("controller", "rank-reset", "no-answers", "v6-skip")

    def test_auto_disabled_before_completion_cannot_apply(self):
        self.run_scenarios("controller", "auto-off-test", "auto-off-completion")

    def test_enabling_auto_during_testing_uses_the_completed_current_run(self):
        self.run_scenarios("controller", "auto-on-test")

    def test_completion_retains_elevation_and_failure_pause_guards(self):
        self.run_scenarios("controller", "completion-admission")

    def test_interval_changes_during_test_and_watch_use_latest_intent(self):
        self.run_scenarios("controller", "interval-test", "watch-interval", "interval-values")

    def test_queued_test_never_overlaps_a_dns_worker_and_manual_request_wins(self):
        self.run_scenarios("controller", "queued-test", "cancel-queued-auto")

    def test_watch_creation_failure_releases_busy_and_can_retry(self):
        self.run_scenarios("controller", "watch-start-failure")

    def test_disabling_auto_during_a_probe_cancels_uncommitted_switches(self):
        self.run_scenarios("controller", "watch-cancel")

    def test_live_watch_preserves_streak_margins_and_cooldown(self):
        self.run_scenarios("controller", "watch-streak", "watch-margin", "watch-ratio", "watch-cooldown")

    def test_health_revert_and_failures_keep_honest_state(self):
        self.run_scenarios("controller", "watch-revert", "watch-revert-failure", "watch-failure")

    def test_apply_runs_off_ui_and_explicit_success_alone_clears_pause(self):
        self.run_scenarios("controller", "manual-async", "manual-privilege", "backup-primary", "backup-consent")

    def test_action_owns_captured_arguments_and_late_dispatched_outcomes(self):
        self.run_scenarios("controller", "action-inputs", "auto-inflight", "action-admission")

    def test_hub_toggle_and_slow_timer_share_the_runtime_controller(self):
        self.run_scenarios("controller", "hub-toggle", "timer-fallback", "quit")

    def test_ipv6_only_completed_ranks_can_drive_auto_selection(self):
        self.run_scenarios("controller", "v6-only")

    def test_watch_handles_are_owned_until_actual_exit_and_admission_is_current(self):
        self.run_scenarios("controller", "watch-ownership", "watch-admission")

    def test_ui_and_tray_routes_do_not_wait_for_network_work(self):
        ui = (ROOT / "dns-pilot/src/parts/ui.c").read_text()
        proc = production_function(ui, "WndProc")
        self.assertIn("case WM_TIMER:\n        PollPilotWork();", proc)
        self.assertNotIn("WM_APP_DONE", proc)
        for marker, call in (("b == BTN_AUTO", "SetPilotAuto(!g_auto);"),
                             ("b == BTN_INTERVAL", "CyclePilotInterval();"),
                             ("case IDM_TRAY_AUTO:", "SetPilotAuto(!g_auto);")):
            self.assertIn(call, proc[proc.index(marker):proc.index(marker) + 100])
        for name in ("SetPilotAuto", "CyclePilotInterval", "PollPilotWork"):
            body = production_function(ui, name)
            for forbidden in ("WaitForSingleObject", "EnterCriticalSection", "Sleep(", "RunDnsSystemTool"):
                self.assertNotIn(forbidden, body)
        watch = (ROOT / "dns-pilot/src/parts/auto_watch.c").read_text()
        for name in ("WatchThread", "WatchTickBody", "RunWatchChange", "WatchSwitch"):
            body = production_function(watch, name)
            for forbidden in ("EnterCriticalSection", "SaveConfig", "g_rows[", "g_status"):
                self.assertNotIn(forbidden, body)
        shutdown = proc[proc.index("case WM_DESTROY:"):]
        self.assertIn("InterlockedExchange(&g_test.stop, 1);", shutdown)
        self.assertNotIn("Sleep(", shutdown)
        self.assertNotIn("TerminateThread", watch)


class DnsPilotWindowsRunnerTests(unittest.TestCase):
    def setUp(self):
        import importlib.util
        spec = importlib.util.spec_from_file_location("dns_windows_fixture", ROOT / "tools/test_dns_pilot_windows.py")
        self.tool = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(self.tool)

    def fixture(self, *, compile_only=False, compile_code=0, run_code=0, text=None, fail_at=None):
        import contextlib
        import io
        import json
        from types import SimpleNamespace
        from unittest.mock import patch
        calls = []
        def run(command, **kwargs):
            calls.append((command, kwargs))
            if fail_at == len(calls):
                raise subprocess.TimeoutExpired(command, kwargs["timeout"])
            if len(calls) == 1:
                return subprocess.CompletedProcess(command, compile_code, "compile", "")
            return subprocess.CompletedProcess(command, run_code, self.tool.SENTINEL + "\n" if text is None else text, "")
        with tempfile.TemporaryDirectory(prefix="dns-runner-test-") as directory:
            output = Path(directory) / "result"
            with patch.object(self.tool, "os", SimpleNamespace(name="nt")), \
                    patch.object(self.tool.subprocess, "run", side_effect=run), contextlib.redirect_stdout(io.StringIO()):
                arguments = ["--output", str(output)] + (["--compile-only"] if compile_only else [])
                status = self.tool.main(arguments)
            report = json.loads((output / "dns-pilot-windows.json").read_text())
            self.assertFalse(report["installed_acceptance"])
            self.assertEqual(report["public_dns_queries"], 0)
            self.assertEqual(report["system_dns_changes"], 0)
            self.assertEqual(report["task_changes"], 0)
            return status, report, calls

    def test_compile_only_cannot_claim_native_or_scenarios(self):
        status, report, calls = self.fixture(compile_only=True)
        self.assertEqual(status, 0)
        self.assertTrue(report["compiled"])
        self.assertFalse(report["native_windows"])
        self.assertEqual(report["scenarios"], 0)
        self.assertEqual(len(calls), 1)
        self.assertIn("x86_64-windows-gnu", calls[0][0])

    def test_native_success_requires_both_exit_status_and_exact_sentinel(self):
        status, report, calls = self.fixture()
        self.assertEqual(status, 0)
        self.assertTrue(report["native_windows"])
        self.assertEqual(report["scenarios"], 10)
        self.assertEqual(len(calls), 2)
        for options in ({"run_code": 1}, {"text": ""}, {"text": "not " + self.tool.SENTINEL}):
            with self.subTest(options=options):
                status, report, _ = self.fixture(**options)
                self.assertNotEqual(status, 0)
                self.assertFalse(report["native_windows"])
                self.assertEqual(report["scenarios"], 0)

    def test_compiler_failure_and_timeouts_preserve_failed_metadata(self):
        for options in ({"compile_code": 2}, {"fail_at": 1}, {"fail_at": 2}):
            with self.subTest(options=options):
                status, report, calls = self.fixture(**options)
                self.assertNotEqual(status, 0)
                self.assertEqual(report["compiled"], options.get("fail_at") == 2)
                self.assertFalse(report["native_windows"])
                self.assertEqual(report["scenarios"], 0)
                self.assertEqual(len(calls), 2 if options.get("fail_at") == 2 else 1)

    def test_native_mode_is_windows_only_and_output_is_not_overwritten(self):
        import contextlib
        import io
        from types import SimpleNamespace
        from unittest.mock import patch
        with tempfile.TemporaryDirectory(prefix="dns-runner-guard-") as directory:
            output = Path(directory) / "result"
            with patch.object(self.tool, "os", SimpleNamespace(name="posix")), \
                    patch.object(self.tool.subprocess, "run", side_effect=AssertionError("guard must reject before compilation")), \
                    contextlib.redirect_stderr(io.StringIO()):
                with self.assertRaises(SystemExit):
                    self.tool.main(["--output", str(output)])
            self.assertFalse(output.exists())
            output.mkdir()
            (output / "retained").write_text("keep")
            with patch.object(self.tool, "os", SimpleNamespace(name="nt")), \
                    patch.object(self.tool.subprocess, "run", side_effect=AssertionError("existing output must not compile")):
                with self.assertRaises(FileExistsError):
                    self.tool.main(["--output", str(output), "--compile-only"])
            self.assertEqual((output / "retained").read_text(), "keep")

    def test_ci_executes_loopback_fixture_and_retains_honest_metadata(self):
        workflow = (ROOT / ".github/workflows/ci.yml").read_text()
        invocation = "python tools/test_dns_pilot_windows.py --output $dnsRuntimeOutput"
        self.assertIn(invocation + "\n", workflow)
        self.assertIn('Report-IsolatedFixtureFailure "DNS Pilot loopback" $dnsRuntimeOutput', workflow)
        self.assertIn("/dns-pilot-windows.json", workflow)
        native = (ROOT / "tests/native/dns_probe_windows.c").read_text()
        self.assertIn('IN6_IS_ADDR_LOOPBACK(&a->sin6_addr)', native)
        self.assertIn('a->sin_addr.s_addr==htonl(INADDR_LOOPBACK)', native)
        self.assertIn('a->sin_port=fixturePort;', native)
        self.assertIn('a->sin6_port=fixturePort;', native)
        for forbidden in ("ApplyDns", "CreateProcess", "ShellExecute", "RegSet", "netsh", "schtasks"):
            self.assertNotIn(forbidden, native)


if __name__ == "__main__":
    unittest.main()
