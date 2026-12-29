#!/usr/bin/env python3
"""Actual token adapter under deterministic OS faults; not installed evidence."""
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
from tools import test_protected_worker_identity_windows as fixture


class ProtectedWorkerIdentityTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        compiler = shutil.which("cc") or shutil.which("gcc") or shutil.which("clang")
        if not compiler:
            raise RuntimeError("C compiler required for actual token-adapter replay")
        cls.temp = tempfile.TemporaryDirectory(prefix="worker-identity-")
        cls.addClassCleanup(cls.temp.cleanup)
        cls.exe = Path(cls.temp.name) / "worker-identity"
        compiled = subprocess.run(
            [compiler, "-std=c11", "-O1", "-Wall", "-Wextra", "-Werror", "-I",
             str(ROOT / "tests/native/protected_worker_shim"),
             str(ROOT / "tests/native/protected_worker_identity_harness.c"),
             str(ROOT / "shared/win32/protected_worker_identity.c"), "-o", str(cls.exe)],
            capture_output=True, text=True, timeout=30)
        if compiled.returncode:
            raise AssertionError(compiled.stdout + compiled.stderr)

    def _run(self, scenario):
        completed = subprocess.run([str(self.exe), scenario], capture_output=True, text=True, timeout=30)
        self.assertEqual(completed.returncode, 0, completed.stdout + completed.stderr)
        self.assertEqual(completed.stdout.strip(), "PASS protected worker identity " + scenario)
        self.assertFalse(completed.stderr)

    def test_reader_copies_owned_sids_and_full_luids_without_mutating_or_closing_input_token(self):
        self._run("token-copy")

    def test_query_copy_open_failures_clean_up_and_reported_close_errors_clear_the_result(self):
        self._run("query-failures")

    def test_os_buffer_bounds_sid_headers_groups_flags_and_token_scalars_fail_closed(self):
        self._run("malformed-token")

    def test_uac_logon_pair_comes_only_from_actual_linked_token_query_and_never_completes_pipe_evidence(self):
        self._run("linked-anchor")

    def test_wrong_user_session_type_integrity_restrictions_or_unusable_link_is_rejected(self):
        self._run("linked-reject")

    def test_matching_user_alone_never_accepts_a_different_logon_or_session(self):
        self._run("principal-match")

    def test_integrity_interactive_service_anonymous_appcontainer_uiaccess_and_server_role_gates(self):
        self._run("integrity-roles")

    def test_adapter_is_unintegrated_and_native_build_never_uses_test_sdk_or_claims_attestation(self):
        for app in ("bluetooth-guard", "keyboard-lighting", "project-hub"):
            for source in (ROOT / app / "src").rglob("*"):
                if source.is_file() and source.suffix in (".c", ".h", ".rc"):
                    self.assertNotIn("protected_worker_identity", source.read_text(encoding="utf-8"), str(source))
        code = (ROOT / "shared/win32/protected_worker_identity.c").read_text()
        for operation in ("CreateProcess", "ShellExecute", "Impersonate", "SetTokenInformation", "CreateNamedPipe", "Bluetooth", "DeviceIoControl"):
            self.assertNotIn(operation, code)
        native = (ROOT / "tools/test_protected_worker_identity_windows.py").read_text()
        self.assertNotIn("protected_worker_shim", native)
        self.assertIn('"shared/win32/protected_worker_identity.c"', native)
        self.assertIn('"test_protected_worker_identity.py"', (ROOT / "tools/check_all.py").read_text())
        self.assertIn('"tests.test_protected_worker_identity"', (ROOT / "tools/mutate.py").read_text())
        ci = (ROOT / ".github/workflows/ci.yml").read_text()
        self.assertEqual(ci, (ROOT / "docs/ci/ci.yml").read_text())
        self.assertIn("python tools/test_protected_worker_identity_windows.py --output $workerIdentityOutput", ci)
        self.assertIn('if ($LASTEXITCODE -ne 0) { Report-IsolatedFixtureFailure "Worker identity"', ci)
        self.assertIn("protected-worker-identity-windows.json", ci)
        design = (ROOT / "docs/PROTECTED-DEVICE-WORKERS.md").read_text()
        for boundary in ("TokenLinkedToken", "identity evidence only", "NOT integrated", "Integration remains OPEN"):
            self.assertIn(boundary, design)

    def _runner(self, *, compile_only=False, compile_status=0, create_exe=True,
                run_status=0, run_text=None, run_stderr="", execute_error=None):
        with tempfile.TemporaryDirectory(prefix="worker-identity-runner-") as folder:
            output = Path(folder) / "output"
            argv = ["worker-identity", "--output", str(output)]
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
                text = "PASS native worker token adapter " + command[-1] + "\n" if run_text is None else run_text
                return subprocess.CompletedProcess(command, run_status, text, run_stderr)

            # These branches are explicitly mocked, not native Windows evidence.
            with patch.object(fixture, "os", SimpleNamespace(name="nt")), \
                    patch.object(fixture.sys, "argv", argv), \
                    patch.object(fixture.subprocess, "run", side_effect=execute), \
                    redirect_stdout(StringIO()):
                status = fixture.main()
            result = json.loads((output / "protected-worker-identity-windows.json").read_text())
            return status, result, calls

    def test_compile_only_records_no_windows_execution_or_connected_peer_attestation(self):
        status, result, calls = self._runner(compile_only=True)
        self.assertEqual((status, len(calls), result["scenarios_passed"]), (0, 1, 0))
        self.assertTrue(result["compiled"])
        self.assertFalse(result["native_windows"])

    def test_compiler_error_stops_without_execution(self):
        status, result, calls = self._runner(compile_status=7)
        self.assertEqual((status, len(calls)), (7, 1))
        self.assertFalse(result["compiled"])
        self.assertFalse(result["native_windows"])

    def test_missing_compiler_artifact_never_passes(self):
        status, result, calls = self._runner(create_exe=False)
        self.assertEqual((status, len(calls)), (1, 1))
        self.assertFalse(result["compiled"])
        self.assertFalse(result["native_windows"])

    def test_wrong_or_additional_output_is_failure(self):
        for text in ("PASS unrelated fixture\n", "PASS native worker token adapter current-token\nextra\n", ""):
            with self.subTest(text=text):
                status, result, calls = self._runner(run_text=text)
                self.assertEqual((status, len(calls), result["scenarios_passed"]), (1, 2, 0))
                self.assertFalse(result["native_windows"])

    def test_nonzero_exit_or_any_stderr_is_failure_even_with_marker(self):
        for options, expected in (({"run_status": 3}, 3), ({"run_stderr": "diagnostic\n"}, 1), ({"run_stderr": " \n"}, 1)):
            with self.subTest(options=options):
                status, result, calls = self._runner(**options)
                self.assertEqual((status, len(calls), result["scenarios_passed"]), (expected, 2, 0))
                self.assertFalse(result["native_windows"])

    def test_timeout_or_os_error_is_failure_not_partial_success(self):
        for error in (subprocess.TimeoutExpired("fixture", 60), OSError("test process unavailable")):
            with self.subTest(error=error):
                status, result, calls = self._runner(execute_error=error)
                self.assertEqual((status, len(calls), result["scenarios_passed"]), (1, 2, 0))
                self.assertEqual(result["error"], type(error).__name__)
                self.assertFalse(result["native_windows"])

    def test_mock_success_requires_all_scenarios_and_retains_operational_boundaries(self):
        status, result, calls = self._runner()
        self.assertEqual((status, len(calls), result["scenarios_passed"]), (0, 4, 3))
        self.assertEqual([command[-1] for command in calls[1:]], list(fixture.SCENARIOS))
        self.assertTrue(result["native_windows"])  # Mocked branch, not native evidence.
        self.assertTrue(result["token_adapter_only"])
        self.assertFalse(result["production_integration"])
        self.assertFalse(result["installed_acceptance"])
        for field in ("connected_peer_queries", "pipe_connections", "protected_image_attestations", "worker_launches", "task_changes", "hardware_calls", "capture_tests"):
            self.assertEqual(result[field], 0)


if __name__ == "__main__":
    unittest.main()
