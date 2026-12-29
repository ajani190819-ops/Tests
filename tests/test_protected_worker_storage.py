#!/usr/bin/env python3
"""Actual storage adapter under deterministic OS faults; not installed evidence."""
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
from tools import test_protected_worker_storage_windows as fixture


class ProtectedWorkerStorageTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        compiler = shutil.which("cc") or shutil.which("gcc") or shutil.which("clang")
        if not compiler:
            raise RuntimeError("C compiler required for actual storage-adapter replay")
        cls.temp = tempfile.TemporaryDirectory(prefix="worker-storage-")
        cls.addClassCleanup(cls.temp.cleanup)
        cls.exe = Path(cls.temp.name) / "worker-storage"
        compiled = subprocess.run(
            [compiler, "-std=c11", "-O1", "-Wall", "-Wextra", "-Werror", "-I",
             str(ROOT / "tests/native/protected_worker_shim"),
             str(ROOT / "tests/native/protected_worker_storage_harness.c"),
             str(ROOT / "shared/win32/protected_worker_storage.c"), "-o", str(cls.exe)],
            capture_output=True, text=True, timeout=30)
        if compiled.returncode:
            raise AssertionError(compiled.stdout + compiled.stderr)

    def _run(self, scenario):
        completed = subprocess.run([str(self.exe), scenario], capture_output=True, text=True, timeout=30)
        self.assertEqual(completed.returncode, 0, completed.stdout + completed.stderr)
        self.assertEqual(completed.stdout.strip(), "PASS protected worker storage " + scenario)
        self.assertFalse(completed.stderr)

    def test_fixed_feature_and_actual_user_hash_paths_pin_all_parents_and_exact_bytes_without_claiming_a_running_image(self):
        self._run('pinned-payload')

    def test_owners_descriptors_missing_acls_privileged_entries_and_servicing_ancestor_rules(self):
        self._run('descriptor-policy')

    def test_unknown_ace_forms_flags_and_sid_header_variable_lengths_are_rejected_before_sid_apis(self):
        self._run('ace-bounds')

    def test_every_access_mask_bit_preserves_read_only_users_and_distinguishes_new_subdirectory_from_replacement(self):
        self._run('access-bits')

    def test_windows_hash_provider_failures_and_cleanup_errors_clear_the_digest(self):
        self._run('hash-failures')

    def test_only_os_derived_fixed_volume_program_files_and_canonical_sid_paths_are_used(self):
        self._run('paths-and-identity')

    def test_all_open_metadata_reparse_final_path_link_acl_size_seek_read_and_byte_failures_release_and_refuse(self):
        self._run('file-failures')

    def test_bad_arguments_and_reported_close_failures_clear_evidence_and_attempt_all_cleanup(self):
        self._run('arguments-and-cleanup')

    def test_adapter_is_staged_and_native_build_uses_real_sdk_with_checked_ci_wiring(self):
        for app in ("bluetooth-guard", "keyboard-lighting", "project-hub"):
            for source in (ROOT / app / "src").rglob("*"):
                if source.is_file() and source.suffix in (".c", ".h", ".rc"):
                    self.assertNotIn("protected_worker_storage", source.read_text(encoding="utf-8"), str(source))
        native = (ROOT / "tools/test_protected_worker_storage_windows.py").read_text()
        self.assertNotIn("protected_worker_shim", native)
        self.assertIn('"shared/win32/protected_worker_storage.c"', native)
        self.assertIn('"shared/win32/protected_worker_identity.c"', native)
        self.assertIn('"test_protected_worker_storage.py"', (ROOT / "tools/check_all.py").read_text())
        self.assertIn('"tests.test_protected_worker_storage"', (ROOT / "tools/mutate.py").read_text())
        ci = (ROOT / ".github/workflows/ci.yml").read_text()
        self.assertEqual(ci, (ROOT / "docs/ci/ci.yml").read_text())
        self.assertIn("python tools/test_protected_worker_storage_windows.py --output $workerStorageOutput", ci)
        self.assertIn('if ($LASTEXITCODE -ne 0) { Report-IsolatedFixtureFailure "Worker storage"', ci)
        self.assertIn("protected-worker-storage-windows.json", ci)
        design = (ROOT / "docs/PROTECTED-DEVICE-WORKERS.md").read_text()
        for boundary in ("NOT integrated", "Integration remains OPEN", "not a PrintScreen fix"):
            self.assertIn(boundary, design)

    def _runner(self, *, compile_only=False, compile_status=0, create_exe=True,
                run_status=0, run_text=None, run_stderr="", execute_error=None, compile_error=None):
        with tempfile.TemporaryDirectory(prefix="worker-storage-runner-") as folder:
            output = Path(folder) / "output"
            argv = ["worker-storage", "--output", str(output)]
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
                text = "PASS native worker storage " + command[-1] + "\n" if run_text is None else run_text
                return subprocess.CompletedProcess(command, run_status, text, run_stderr)

            # These branches are explicitly mocked, not native Windows evidence.
            with patch.object(fixture, "os", SimpleNamespace(name="nt")), \
                    patch.object(fixture.sys, "argv", argv), \
                    patch.object(fixture.subprocess, "run", side_effect=execute), \
                    redirect_stdout(StringIO()):
                status = fixture.main()
            result = json.loads((output / "protected-worker-storage-windows.json").read_text())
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
        for text in ("PASS unrelated fixture\n", "PASS native worker storage descriptor-policy\nextra\n", ""):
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
        self.assertTrue(result["storage_adapter_only"])
        self.assertFalse(result["production_integration"])
        self.assertFalse(result["installed_acceptance"])
        self.assertFalse(result["positive_protected_installation"])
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
