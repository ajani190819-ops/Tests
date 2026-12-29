#!/usr/bin/env python3
"""Actual peer adapter under deterministic OS faults; not installed evidence."""
from contextlib import redirect_stdout, redirect_stderr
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
from tools import test_protected_worker_peer_windows as fixture


class ProtectedWorkerPeerTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        compiler = shutil.which("cc") or shutil.which("gcc") or shutil.which("clang")
        if not compiler:
            raise RuntimeError("C compiler required for actual peer-adapter replay")
        cls.temp = tempfile.TemporaryDirectory(prefix="worker-peer-")
        cls.addClassCleanup(cls.temp.cleanup)
        cls.exe = Path(cls.temp.name) / "worker-peer"
        compiled = subprocess.run(
            [compiler, "-std=c11", "-O1", "-Wall", "-Wextra", "-Werror", "-I",
             str(ROOT / "tests/native/protected_worker_shim"),
             str(ROOT / "tests/native/protected_worker_peer_harness.c"),
             str(ROOT / "shared/win32/protected_worker_peer.c"), "-o", str(cls.exe)],
            capture_output=True, text=True, timeout=30)
        if compiled.returncode:
            raise AssertionError(compiled.stdout + compiled.stderr)

    def _run(self, scenario):
        completed = subprocess.run([str(self.exe), scenario], capture_output=True, text=True, timeout=30)
        self.assertEqual(completed.returncode, 0, completed.stdout + completed.stderr)
        self.assertEqual(completed.stdout.strip(), "PASS protected worker peer " + scenario)
        self.assertFalse(completed.stderr)

    def test_connected_client_comes_from_the_post_read_identification_token_and_holds_the_endpoint_process(self):
        self._run('connected-client')

    def test_connected_server_comes_from_its_primary_process_token_without_impersonating(self):
        self._run('connected-server')

    def test_null_invalid_roles_nonpipes_byte_pipes_and_wrong_pipe_ends_are_refused(self):
        self._run('arguments-and-ends')

    def test_endpoint_ids_sessions_liveness_and_every_query_failure_clear_output_and_release_owned_handles(self):
        self._run('endpoint-failures')

    def test_existing_or_unreadable_thread_identity_is_not_discarded_and_overpowered_clients_are_refused(self):
        self._run('thread-boundary')

    def test_every_impersonation_attempt_reverts_before_cleanup_even_when_reading_or_impersonation_fails(self):
        self._run('always-revert')

    def test_cleanup_failure_refuses_results_and_failed_reversion_terminates_instead_of_returning(self):
        self._run('cleanup-and-fatal')

    def test_another_message_requires_a_fresh_effective_token_sample_not_cached_peer_state(self):
        self._run('fresh-message')

    def test_adapter_is_staged_and_native_build_uses_real_sdk_with_checked_ci_wiring(self):
        for app in ("bluetooth-guard", "keyboard-lighting", "project-hub"):
            for source in (ROOT / app / "src").rglob("*"):
                if source.is_file() and source.suffix in (".c", ".h", ".rc"):
                    self.assertNotIn("protected_worker_peer", source.read_text(encoding="utf-8"), str(source))
        native = (ROOT / "tools/test_protected_worker_peer_windows.py").read_text()
        self.assertNotIn("protected_worker_shim", native)
        self.assertIn('"shared/win32/protected_worker_peer.c"', native)
        self.assertIn('"shared/win32/protected_worker_identity.c"', native)
        self.assertIn('"test_protected_worker_peer.py"', (ROOT / "tools/check_all.py").read_text())
        self.assertIn('"tests.test_protected_worker_peer"', (ROOT / "tools/mutate.py").read_text())
        ci = (ROOT / ".github/workflows/ci.yml").read_text()
        self.assertEqual(ci, (ROOT / "docs/ci/ci.yml").read_text())
        self.assertIn("python tools/test_protected_worker_peer_windows.py --output $workerPeerOutput", ci)
        self.assertIn('if ($LASTEXITCODE -ne 0) { Report-IsolatedFixtureFailure "Worker peer"', ci)
        self.assertIn("protected-worker-peer-windows.json", ci)
        design = (ROOT / "docs/PROTECTED-DEVICE-WORKERS.md").read_text()
        for boundary in ("NOT integrated", "Integration remains OPEN", "not a PrintScreen fix"):
            self.assertIn(boundary, design)

    def _runner(self, *, compile_only=False, compile_status=0, create_exe=True,
                run_status=0, run_text=None, run_stderr="", execute_error=None, compile_error=None):
        with tempfile.TemporaryDirectory(prefix="worker-peer-runner-") as folder:
            output = Path(folder) / "output"
            argv = ["worker-peer", "--output", str(output)]
            if compile_only:
                argv.append("--compile-only")
            calls = []

            def execute(command, **_):
                calls.append(command)
                if len(calls) == 1:
                    if compile_error is not None:
                        raise compile_error
                    if compile_status == 0 and create_exe:
                        Path(command[-1]).write_bytes(b"mock compiler artifact; never executed")
                    return subprocess.CompletedProcess(command, compile_status, "", "")
                if execute_error is not None:
                    raise execute_error
                text = "PASS native worker peer " + command[-1] + "\n" if run_text is None else run_text
                return subprocess.CompletedProcess(command, run_status, text, run_stderr)

            # These branches are explicitly mocked, not native Windows evidence.
            with patch.object(fixture, "os", SimpleNamespace(name="nt")), \
                    patch.object(fixture.sys, "argv", argv), \
                    patch.object(fixture.subprocess, "run", side_effect=execute), \
                    redirect_stdout(StringIO()):
                status = fixture.main()
            result = json.loads((output / "protected-worker-peer-windows.json").read_text())
            return status, result, calls

    def test_compile_only_records_no_windows_execution_or_installed_acceptance(self):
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
        for text in ("PASS unrelated fixture\n", "PASS native worker peer connected-pipe\nextra\n", ""):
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
        self.assertEqual((status, len(calls), result["scenarios_passed"]), (0, 3, 2))
        self.assertEqual([command[-1] for command in calls[1:]], list(fixture.SCENARIOS))
        self.assertTrue(result["native_windows"])  # Mocked branch, not native evidence.
        self.assertTrue(result["connected_token_sampling_only"])
        self.assertFalse(result["production_integration"])
        self.assertFalse(result["installed_acceptance"])
        self.assertFalse(result["local_pipe_authorization"])
        for field in ("running_image_attestations", "worker_launches", "task_changes", "hardware_calls", "capture_tests"):
            self.assertEqual(result[field], 0)



    def test_compiler_timeout_or_os_error_is_refusal_without_an_execution_claim(self):
        for error in (subprocess.TimeoutExpired("compiler", 180), OSError("fixture compiler unavailable")):
            with self.subTest(error=error):
                status, result, calls = self._runner(compile_error=error)
                self.assertEqual((status, len(calls), result["scenarios_passed"]), (1, 1, 0))
                self.assertFalse(result["compiled"])
                self.assertFalse(result["native_windows"])
                self.assertEqual(result["error"], type(error).__name__)

    def test_existing_output_is_never_reused_or_overwritten(self):
        with tempfile.TemporaryDirectory(prefix="worker-output-existing-") as folder:
            output = Path(folder) / "output"
            output.mkdir()
            sentinel = output / "sentinel"
            sentinel.write_bytes(b"earlier evidence, never overwrite")
            with patch.object(fixture, "os", SimpleNamespace(name="nt")), \
                    patch.object(fixture.sys, "argv", ["fixture", "--output", str(output)]), \
                    patch.object(fixture.subprocess, "run", side_effect=AssertionError("forbidden compiler invocation")) as execute:
                with self.assertRaises(FileExistsError):
                    fixture.main()
            execute.assert_not_called()
            self.assertEqual(sentinel.read_bytes(), b"earlier evidence, never overwrite")

    def test_non_windows_requires_explicit_compile_only_before_creating_outputs(self):
        with tempfile.TemporaryDirectory(prefix="worker-not-windows-") as folder:
            output = Path(folder) / "output"
            with patch.object(fixture, "os", SimpleNamespace(name="posix")), \
                    patch.object(fixture.sys, "argv", ["fixture", "--output", str(output)]), \
                    patch.object(fixture.subprocess, "run", side_effect=AssertionError("forbidden compiler invocation")) as execute, redirect_stderr(StringIO()):
                with self.assertRaises(SystemExit) as refused:
                    fixture.main()
            self.assertEqual(refused.exception.code, 2)
            execute.assert_not_called()
            self.assertFalse(output.exists())


if __name__ == "__main__":
    unittest.main()
