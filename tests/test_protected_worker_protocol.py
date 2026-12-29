#!/usr/bin/env python3
"""Control-only worker foundation; NOT installed protection or capture evidence."""
from contextlib import redirect_stdout
from io import StringIO
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from tools import test_protected_worker_protocol_windows as fixture


class ProtectedWorkerProtocolTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        compiler = shutil.which("cc") or shutil.which("gcc") or shutil.which("clang")
        if not compiler:
            raise RuntimeError("A C compiler is required for worker protocol checks")
        cls.temp = tempfile.TemporaryDirectory(prefix="worker-protocol-")
        cls.addClassCleanup(cls.temp.cleanup)
        cls.exe = Path(cls.temp.name) / "worker-protocol"
        compiled = subprocess.run(
            [compiler, "-std=c11", "-Os", "-Wall", "-Wextra", "-Werror",
             str(ROOT / "tests/native/protected_worker_protocol_harness.c"), "-o", str(cls.exe)],
            capture_output=True, text=True, timeout=30)
        if compiled.returncode:
            raise AssertionError(compiled.stdout + compiled.stderr)

    def _run(self, scenario):
        completed = subprocess.run([str(self.exe), scenario], capture_output=True, text=True, timeout=30)
        self.assertEqual(completed.returncode, 0, completed.stdout + completed.stderr)
        self.assertEqual(completed.stdout.strip(), "PASS protected worker protocol " + scenario)
        self.assertFalse(completed.stderr)

    def test_literal_wire_layout_endianness_unaligned_reads_and_source_preservation(self):
        self._run("wire-golden")

    def test_null_short_extra_huge_and_missing_output_frames_fail_without_partial_result(self):
        self._run("wire-length")

    def test_every_version_header_byte_and_declared_length_is_checked(self):
        self._run("wire-header")

    def test_all_16_bit_features_and_opcodes_only_allow_the_two_control_only_features(self):
        self._run("wire-allowlist")

    def test_synthetic_evidence_completeness_requires_identity_and_protected_server_postconditions(self):
        self._run("peer-evidence")

    def test_two_features_complete_ten_thousand_status_exchanges_then_close_only_the_channel(self):
        self._run("channel-lifecycle")

    def test_invalid_identity_state_cross_feature_duplicates_and_malformed_frames_close_the_channel(self):
        self._run("channel-reject")

    def test_original_connection_order_rejects_replay_gaps_zero_and_sequence_wrap(self):
        self._run("channel-sequence")

    def test_reserved_device_verbs_are_rejected_and_control_success_never_means_hardware_ready(self):
        self._run("inert-backend")

    def test_foundation_is_not_wired_into_released_apps_or_misrepresented_as_capture_acceptance(self):
        for app in ("bluetooth-guard", "keyboard-lighting", "project-hub"):
            for source in (ROOT / app / "src").rglob("*"):
                if source.is_file() and source.suffix in (".c", ".h", ".rc"):
                    self.assertNotIn("protected_worker_protocol.h", source.read_text(encoding="utf-8"), str(source))
        design = (ROOT / "docs/PROTECTED-DEVICE-WORKERS.md").read_text(encoding="utf-8")
        for boundary in ("NOT integrated", "normal Windows consent", "not a PrintScreen fix",
                         "OS identity", "Pilot UAC", "No silent startup", "Integration remains OPEN"):
            self.assertIn(boundary, design)
        gate = (ROOT / "tools/check_all.py").read_text(encoding="utf-8")
        mutations = (ROOT / "tools/mutate.py").read_text(encoding="utf-8")
        self.assertIn('"test_protected_worker_protocol.py"', gate)
        self.assertIn('"tests.test_protected_worker_protocol"', mutations)
        ci = (ROOT / ".github/workflows/ci.yml").read_text(encoding="utf-8")
        self.assertEqual(ci, (ROOT / "docs/ci/ci.yml").read_text(encoding="utf-8"))
        self.assertIn("python tools/test_protected_worker_protocol_windows.py --output $workerProtocolOutput", ci)
        self.assertIn('if ($LASTEXITCODE -ne 0) { Report-IsolatedFixtureFailure "Worker protocol"', ci)
        self.assertIn("protected-worker-protocol-windows.json", ci)

    def _runner(self, *, compile_only=False, compile_status=0, create_exe=True,
                run_status=0, run_text=None, run_stderr="", execute_error=None):
        with tempfile.TemporaryDirectory(prefix="worker-protocol-runner-") as folder:
            output = Path(folder) / "output"
            argv = ["worker-protocol", "--output", str(output)]
            if compile_only:
                argv.append("--compile-only")
            calls = []

            def execute(command, **_):
                calls.append(command)
                if len(calls) == 1:
                    if compile_status == 0 and create_exe:
                        Path(command[-1]).write_bytes(b"mock compiler artifact; never executed")
                    return subprocess.CompletedProcess(command, compile_status, "", "")
                if execute_error is not None:
                    raise execute_error
                text = "PASS protected worker protocol " + command[-1] + "\n" if run_text is None else run_text
                return subprocess.CompletedProcess(command, run_status, text, run_stderr)

            # Explicitly mocked platform/process branch. It is never Windows
            # execution, protected peer identity or installed acceptance proof.
            with patch.object(fixture, "os", SimpleNamespace(name="nt")), \
                    patch.object(fixture.sys, "argv", argv), \
                    patch.object(fixture.subprocess, "run", side_effect=execute), \
                    redirect_stdout(StringIO()):
                status = fixture.main()
            result = json.loads((output / "protected-worker-protocol-windows.json").read_text(encoding="utf-8"))
            return status, result, calls

    def test_compile_only_never_executes_or_claims_native_or_installed_acceptance(self):
        status, result, calls = self._runner(compile_only=True)
        self.assertEqual((status, len(calls), result["scenarios_passed"]), (0, 1, 0))
        self.assertTrue(result["compiled"])
        self.assertFalse(result["native_windows"])
        self.assertFalse(result["installed_acceptance"])

    def test_runner_stops_on_compile_error_and_does_not_invent_native_success(self):
        status, result, calls = self._runner(compile_status=7)
        self.assertEqual((status, len(calls)), (7, 1))
        self.assertFalse(result["compiled"])
        self.assertFalse(result["native_windows"])

    def test_zero_exit_compiler_without_an_artifact_is_not_a_pass(self):
        status, result, calls = self._runner(create_exe=False)
        self.assertEqual((status, len(calls)), (1, 1))
        self.assertFalse(result["compiled"])
        self.assertFalse(result["native_windows"])

    def test_zero_exit_without_exact_scenario_marker_is_not_a_pass(self):
        for text in ("PASS unrelated fixture\n", "PASS protected worker protocol wire-golden\nextra\n", ""):
            with self.subTest(text=text):
                status, result, calls = self._runner(run_text=text)
                self.assertEqual((status, len(calls), result["scenarios_passed"]), (1, 2, 0))
                self.assertFalse(result["native_windows"])

    def test_nonzero_exit_with_pass_text_is_still_failure(self):
        status, result, calls = self._runner(run_status=3)
        self.assertEqual((status, len(calls), result["scenarios_passed"]), (3, 2, 0))
        self.assertFalse(result["native_windows"])

    def test_unexpected_stderr_with_pass_text_is_not_native_success(self):
        for stderr in ("FAIL unexpected diagnostic\n", " \n"):
            with self.subTest(stderr=stderr):
                status, result, calls = self._runner(run_stderr=stderr)
                self.assertEqual((status, len(calls), result["scenarios_passed"]), (1, 2, 0))
                self.assertFalse(result["native_windows"])

    def test_process_timeout_is_failure_with_no_completed_native_claim(self):
        status, result, calls = self._runner(execute_error=subprocess.TimeoutExpired("fixture", 60))
        self.assertEqual((status, len(calls), result["scenarios_passed"]), (1, 2, 0))
        self.assertEqual(result["error"], "TimeoutExpired")
        self.assertFalse(result["native_windows"])

    def test_mock_success_requires_every_scenario_and_keeps_all_operational_boundaries_false(self):
        status, result, calls = self._runner()
        self.assertEqual((status, len(calls), result["scenarios_passed"]), (0, 10, 9))
        self.assertEqual([command[-1] for command in calls[1:]], list(fixture.SCENARIOS))
        self.assertTrue(result["native_windows"])  # mocked branch only
        self.assertTrue(result["protocol_only"])
        self.assertFalse(result["production_integration"])
        self.assertFalse(result["installed_acceptance"])
        for field in ("peer_identity_queries", "pipe_connections", "worker_launches", "task_changes", "hardware_calls", "capture_tests"):
            self.assertEqual(result[field], 0)


if __name__ == "__main__":
    unittest.main()
