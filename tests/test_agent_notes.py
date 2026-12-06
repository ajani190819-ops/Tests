#!/usr/bin/env python3
"""End-to-end tests for Agent Notes' API delivery and receipt protocol."""
from __future__ import annotations

import concurrent.futures
import json
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import unittest
from http.server import ThreadingHTTPServer
from unittest import mock
from urllib.error import HTTPError
from urllib.request import Request, urlopen

ROOT = pathlib.Path(__file__).resolve().parent.parent
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from tools import agent_notes_protocol as protocol
from tools import notes_server
from tools import test_agent_notes_windows as native_windows


class AgentNotesApiTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        state_dir = pathlib.Path(self.tmp.name) / ".agent"
        self.inbox = state_dir / "INBOX.md"
        self.state = state_dir / "NOTES_STATE.json"
        self.lock = state_dir / "NOTES_STATE.lock"
        self.path_patch = mock.patch.multiple(
            protocol, INBOX=self.inbox, STATE=self.state, STATE_LOCK=self.lock
        )
        self.path_patch.start()
        protocol.initialise_inbox()

        self.server = ThreadingHTTPServer(("127.0.0.1", 0), notes_server.Handler)
        self.thread = threading.Thread(target=self.server.serve_forever, daemon=True)
        self.thread.start()
        self.base = f"http://127.0.0.1:{self.server.server_port}"

    def tearDown(self):
        self.server.shutdown()
        self.server.server_close()
        self.thread.join(timeout=3)
        self.path_patch.stop()
        self.tmp.cleanup()

    def request(self, method: str, path: str, body: bytes | None = None,
                headers: dict[str, str] | None = None) -> tuple[int, bytes]:
        request = Request(self.base + path, data=body, headers=headers or {}, method=method)
        try:
            with urlopen(request, timeout=3) as response:
                return response.status, response.read()
        except HTTPError as response:
            return response.code, response.read()

    def post_note(self, key: str, text: str) -> tuple[int, dict]:
        status, body = self.request(
            "POST", "/note", text.encode("utf-8"),
            {"Content-Type": "text/plain; charset=utf-8", "X-Agent-Note-Key": key},
        )
        return status, json.loads(body)

    def test_delivery_checkpoint_and_read_status_are_distinct(self):
        status, body = self.request("GET", "/health")
        self.assertEqual((status, body), (200, b"ok"))
        status, body = self.request("GET", "/status")
        self.assertEqual(status, 200)
        self.assertFalse(json.loads(body)["waiting"])

        wait_id = protocol.set_waiting()
        status, body = self.request("GET", "/status")
        self.assertEqual(status, 200)
        self.assertEqual(json.loads(body), {"waiting": True, "wait_id": wait_id})
        protocol.clear_waiting()

        first_status, first = self.post_note("n-e2e-first-001", "First durable note")
        self.assertEqual(first_status, 200)
        self.assertEqual(first["state"], "saved")
        self.assertEqual(self.inbox.read_text(encoding="utf-8").count("First durable note"), 1)
        status, body = self.request("GET", "/receipt/" + first["receipt_id"])
        self.assertEqual(status, 200)
        self.assertEqual(json.loads(body)["state"], "saved")

        # Only notes that existed at the checkpoint can become Read.
        checkpoint = protocol.begin_inbox_checkpoint()
        second_status, second = self.post_note("n-e2e-second-002", "Arrived after checkpoint")
        self.assertEqual(second_status, 200)
        self.assertEqual(protocol.mark_checkpoint_read(checkpoint), 1)

        status, body = self.request("GET", "/receipt/" + first["receipt_id"])
        self.assertEqual(status, 200)
        self.assertEqual(json.loads(body)["state"], "read")
        status, body = self.request("GET", "/receipt/" + second["receipt_id"])
        self.assertEqual(status, 200)
        self.assertEqual(json.loads(body)["state"], "saved")
        self.assertEqual(self.inbox.read_text(encoding="utf-8").count("AgentNotes key="), 2)

    def test_retry_recovers_append_after_receipt_state_write_failure(self):
        key = "n-e2e-crash-003"
        real_save_state = protocol.save_state
        should_fail = True

        def fail_once(state):
            nonlocal should_fail
            if should_fail:
                should_fail = False
                raise OSError("simulated process interruption after inbox append")
            real_save_state(state)

        with mock.patch.object(protocol, "save_state", side_effect=fail_once):
            status, body = self.request(
                "POST", "/note", b"Retry must not duplicate this note",
                {"Content-Type": "text/plain", "X-Agent-Note-Key": key},
            )
        self.assertEqual(status, 500)
        self.assertIn("could not persist", json.loads(body)["error"])

        inbox_after_failure = self.inbox.read_text(encoding="utf-8")
        markers_after_failure = protocol.MARKER_RE.findall(inbox_after_failure)
        self.assertEqual(len([item for item in markers_after_failure if item[0] == key]), 1,
                         "the first attempt must have durably appended before state failure")
        original_receipt = next(receipt for note_key, receipt in markers_after_failure
                                if note_key == key)

        retry_status, retry = self.post_note(key, "Retry must not duplicate this note")
        self.assertEqual(retry_status, 200)
        self.assertEqual(retry["receipt_id"], original_receipt)
        final_inbox = self.inbox.read_text(encoding="utf-8")
        self.assertEqual(final_inbox.count("Retry must not duplicate this note"), 1)
        self.assertEqual(len([item for item in protocol.MARKER_RE.findall(final_inbox)
                              if item[0] == key]), 1)
        status, body = self.request("GET", "/receipt/" + original_receipt)
        self.assertEqual(status, 200)
        self.assertEqual(json.loads(body)["state"], "saved")

    def test_server_is_api_only_and_refuses_browser_origin_writes(self):
        for path in ("/", "/nonce"):
            status, _body = self.request("GET", path)
            self.assertEqual(status, 404, f"obsolete browser route remains at {path}")

        status, _body = self.request(
            "POST", "/note", b"must not enter inbox",
            {"Content-Type": "text/plain", "X-Agent-Note-Key": "n-browser-origin-004",
             "Origin": "https://attacker.example"},
        )
        self.assertEqual(status, 403)
        self.assertNotIn("must not enter inbox", self.inbox.read_text(encoding="utf-8"))

        status, body = self.request(
            "POST", "/note", b"missing idempotency key", {"Content-Type": "text/plain"}
        )
        self.assertEqual(status, 400)
        self.assertNotIn("missing idempotency key", self.inbox.read_text(encoding="utf-8"))


    def test_failed_inbox_flush_does_not_publish_a_partial_or_unacknowledged_record(self):
        before = self.inbox.read_bytes()
        with mock.patch.object(protocol.os, "fsync", side_effect=OSError("injected disk flush failure")):
            status, response = self.post_note("n-inbox-flush-fault-005", "A failed flush must not publish this note")
        self.assertEqual(status, 500)
        self.assertIn("could not persist", response["error"])
        self.assertEqual(self.inbox.read_bytes(), before,
                         "the live inbox changed before its complete replacement was flushed")
        self.assertFalse(self.inbox.with_name(self.inbox.name + ".tmp").exists())
        retry_status, retry = self.post_note("n-inbox-flush-fault-005", "A failed flush must not publish this note")
        self.assertEqual(retry_status, 200)
        self.assertEqual(retry["state"], "saved")
        self.assertEqual(self.inbox.read_text().count("A failed flush must not publish this note"), 1)
        self.assertFalse(self.inbox.with_name(self.inbox.name + ".tmp").exists())

    def test_failed_inbox_atomic_replace_keeps_the_previous_complete_inbox(self):
        before = self.inbox.read_bytes()
        real_replace = protocol.os.replace

        def fail_inbox_replace(source, destination):
            if pathlib.Path(destination) == self.inbox:
                raise OSError("injected inbox replace failure")
            return real_replace(source, destination)

        with mock.patch.object(protocol.os, "replace", side_effect=fail_inbox_replace):
            status, _reply = self.post_note("n-inbox-rename-fault-006", "Keep the preceding inbox on replace failure")
        self.assertEqual(status, 500)
        self.assertEqual(self.inbox.read_bytes(), before)
        self.assertFalse(self.inbox.with_name(self.inbox.name + ".tmp").exists())
        status, reply = self.post_note("n-inbox-rename-fault-006", "Keep the preceding inbox on replace failure")
        self.assertEqual(status, 200)
        self.assertEqual(reply["state"], "saved")
        self.assertEqual(self.inbox.read_text().count("Keep the preceding inbox on replace failure"), 1)

    def test_maximum_utf8_payload_is_complete_and_invalid_or_oversize_bodies_are_rejected(self):
        text = "雨" * 21333 + "a"
        self.assertEqual(len(text.encode("utf-8")), protocol.MAX_NOTE_BYTES)
        status, reply = self.post_note("n-full-limit-007", text)
        self.assertEqual(status, 200)
        self.assertEqual(reply["state"], "saved")
        self.assertIn(text, self.inbox.read_text(encoding="utf-8"))
        before = self.inbox.read_bytes()
        for suffix, body in (("oversize", b"x" * 64001), ("invalid", b"\xc0\xaf"),
                             ("empty", b" \x00\t\n")):
            with self.subTest(suffix=suffix):
                status, _reply = self.request("POST", "/note", body, {
                    "Content-Type": "text/plain; charset=utf-8", "X-Agent-Note-Key": "n-bad-payload-" + suffix,
                })
                self.assertEqual(status, 400)
                self.assertEqual(self.inbox.read_bytes(), before)

    def test_concurrent_same_key_retries_still_append_once_and_share_a_receipt(self):
        # Isolate idempotency from the unchanged public 20/minute flood guard.
        with mock.patch.object(notes_server, "rate_limit_allow", return_value=True):
            with concurrent.futures.ThreadPoolExecutor(max_workers=8) as pool:
                replies = list(pool.map(lambda _: self.post_note("n-parallel-retry-008", "One note despite concurrent retries"), range(24)))
        self.assertEqual({status for status, _reply in replies}, {200})
        self.assertEqual(len({reply["receipt_id"] for _status, reply in replies}), 1)
        self.assertEqual(self.inbox.read_text().count("One note despite concurrent retries"), 1)
        self.assertEqual(len(protocol.load_state()["receipts"]), 1)



class AgentNotesReceiverLockTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory(prefix="notes-receiver-lock-")
        self.addCleanup(self.tmp.cleanup)
        self.folder = pathlib.Path(self.tmp.name)
        self.lock = self.folder / "NOTES_STATE.lock"
        patch = mock.patch.multiple(protocol, INBOX=self.folder / "INBOX.md",
                                    STATE=self.folder / "NOTES_STATE.json", STATE_LOCK=self.lock,
                                    STATE_LOCK_SEC=0.15)
        patch.start()
        self.addCleanup(patch.stop)

    def run_receiver(self, action: str):
        # A real independent process, not a mocked lock or a second thread.
        script = """
import os, pathlib, sys
from tools import agent_notes_protocol as p
folder = pathlib.Path(sys.argv[1])
p.INBOX = folder / 'INBOX.md'
p.STATE = folder / 'NOTES_STATE.json'
p.STATE_LOCK = folder / 'NOTES_STATE.lock'
p.STATE_LOCK_SEC = 0.15
if sys.argv[2] == 'die':
    with p.state_lock():
        os._exit(23)
else:
    try:
        print(p.set_waiting(), flush=True)
    except TimeoutError:
        print('blocked', flush=True)
"""
        return subprocess.run([sys.executable, "-B", "-c", script, str(self.folder), action],
                              cwd=ROOT, capture_output=True, text=True, timeout=8)

    def test_abrupt_receiver_exit_leaves_no_permanent_busy_state(self):
        died = self.run_receiver("die")
        self.assertEqual(died.returncode, 23, died.stderr)
        self.assertTrue(self.lock.exists(), "the stable lock inode disappeared")
        inode = self.lock.stat().st_ino
        try:
            wait_id = protocol.set_waiting()
        except TimeoutError:
            self.fail("a dead receiver left the channel permanently busy")
        self.assertRegex(wait_id, r"^w_[A-Za-z0-9_-]{16,80}$")
        self.assertEqual(protocol.public_status(), {"waiting": True, "wait_id": wait_id})
        self.assertEqual(self.lock.stat().st_ino, inode)

    def test_live_cross_process_owner_is_not_bypassed_or_unlinked(self):
        with protocol.state_lock():
            inode = self.lock.stat().st_ino
            blocked = self.run_receiver("wait")
            self.assertEqual(blocked.returncode, 0, blocked.stderr)
            self.assertEqual(blocked.stdout.strip(), "blocked",
                             "a separate receiver entered another process's critical section")
            self.assertTrue(self.lock.exists())
            self.assertEqual(self.lock.stat().st_ino, inode)
        self.assertTrue(self.lock.exists(), "unlink lets later opens bypass old-inode waiters")
        acquired = self.run_receiver("wait")
        self.assertEqual(acquired.returncode, 0, acquired.stderr)
        self.assertRegex(acquired.stdout.strip(), r"^w_[A-Za-z0-9_-]{16,80}$")
        self.assertEqual(self.lock.stat().st_ino, inode)

    def test_old_pid_sentinel_and_exception_do_not_strand_the_channel(self):
        self.lock.write_bytes(b"123456789\n")
        try:
            with self.assertRaisesRegex(RuntimeError, "injected critical-section failure"):
                with protocol.state_lock():
                    raise RuntimeError("injected critical-section failure")
        except TimeoutError:
            self.fail("the old PID sentinel was mistaken for a live lock owner")
        recovered = self.run_receiver("wait")
        self.assertEqual(recovered.returncode, 0, recovered.stderr)
        self.assertRegex(recovered.stdout.strip(), r"^w_[A-Za-z0-9_-]{16,80}$")


def native_function(source: str, name: str) -> str:
    """Extract a whole actual function; these native parts use column-zero }."""
    match = re.search(r"^static [^\n]*\b" + re.escape(name) + r"\(", source, re.M)
    if not match:
        raise AssertionError("Missing native Notes function: " + name)
    end = source.index("\n}\n", match.start()) + 3
    return source[match.start():end]


class NotesNativeCompiler(unittest.TestCase):
    @classmethod
    def compile(cls, harness: str, subjects: dict[str, str]):
        cls.tmp = tempfile.TemporaryDirectory(prefix="agent-notes-native-")
        cls.addClassCleanup(cls.tmp.cleanup)
        folder = pathlib.Path(cls.tmp.name)
        for name, source in subjects.items():
            (folder / name).write_text(source, encoding="utf-8")
        compiler = shutil.which("cc") or shutil.which("gcc") or shutil.which("clang")
        if not compiler:
            raise AssertionError("A C compiler is required for actual Notes fault replays")
        cls.exe = folder / "notes-replay"
        result = subprocess.run([
            compiler, "-std=c11", "-Wall", "-Wextra", "-Werror",
            "-Wno-unused-function", "-Wno-misleading-indentation",
            "-I", str(folder), "-I", str(ROOT / "tests/native"),
            str(ROOT / "tests/native" / harness), "-o", str(cls.exe),
        ], capture_output=True, text=True, timeout=30)
        if result.returncode:
            raise AssertionError("Actual native Notes replay did not compile:\n" + result.stderr)

    def run_native(self, label: str, scenario: str):
        result = subprocess.run([str(self.exe), scenario], capture_output=True, text=True, timeout=15)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn(f"Notes {label} {scenario} passed", result.stdout)


class AgentNotesProtocolTests(NotesNativeCompiler):
    @classmethod
    def setUpClass(cls):
        cls.compile("agent_notes_protocol_harness.c", {
            "notes_protocol_subject.h": (ROOT / "agent-notes/src/parts/notes_protocol.h").read_text(),
        })

    def test_saved_requires_a_complete_object_saved_state_and_valid_unique_receipt(self):
        self.run_native("protocol", "saved")

    def test_read_requires_the_expected_receipt_and_checkpoint_state_not_time_or_200(self):
        self.run_native("protocol", "read")

    def test_waiting_requires_a_real_boolean_and_valid_wait_id_not_substrings(self):
        self.run_native("protocol", "waiting")

    def test_opaque_ids_filenames_health_and_work_caps_are_checked(self):
        self.run_native("protocol", "bounds")

    def test_parser_truncation_fuzz_and_output_canaries(self):
        self.run_native("protocol", "fuzz")


class AgentNotesNativeReliabilityTests(NotesNativeCompiler):
    @classmethod
    def setUpClass(cls):
        parts = ROOT / "agent-notes/src/parts"
        ui = (parts / "ui.c").read_text()
        watch = (parts / "wait_alerts.c").read_text()
        entry = (parts / "entry.c").read_text()
        cls.compile("agent_notes_reliability_harness.c", {
            "notes_protocol_subject.h": (parts / "notes_protocol.h").read_text(),
            "notes_network_subject.h": (parts / "notes_network.h").read_text(),
            "notes_storage_subject.h": (parts / "config_outbox.c").read_text(),
            "notes_http_subject.h": (parts / "http_agent.c").read_text(),
            "notes_delivery_subject.h": (parts / "outbox_delivery.c").read_text(),
            "notes_worker_subject.h": watch[watch.index("/* ---------------- UI-owned single-flight coordinator"):],
            "notes_composer_subject.h": "\n".join(native_function(ui, name) for name in
                ("NoteSetHint", "NowStamp", "QueueComposerNote", "OpenNotesFallback", "DeliverySummary")),
            "notes_singleton_subject.h": "static HANDLE g_instanceMutex = NULL;\n" + native_function(entry, "NotesClaimInstance"),
        })

    def run_scenario(self, scenario: str):
        self.run_native("reliability", scenario)

    def test_failed_queue_writes_preserve_the_editor_and_success_allows_the_next_draft(self):
        self.run_scenario("queue-failures")

    def test_a_failed_activity_save_does_not_block_a_durable_new_note_or_the_next_edit(self):
        self.run_scenario("composer-history-failure")

    def test_history_is_atomic_flushed_utf8_and_reads_legacy_records(self):
        self.run_scenario("history-atomic")

    def test_sixty_four_queued_notes_drain_without_any_recent_history(self):
        self.run_scenario("rollover")

    def test_each_failed_receipt_publication_keeps_the_source_and_retries_idempotently(self):
        self.run_scenario("receipt-failures")

    def test_restart_after_saved_before_delete_cleans_up_offline_without_reposting(self):
        self.run_scenario("cleanup-restart")

    def test_legacy_history_receipts_migrate_before_leftover_source_cleanup(self):
        self.run_scenario("legacy-migration")

    def test_full_64000_bytes_send_and_oversize_empty_binary_or_bad_files_are_not_discarded(self):
        self.run_scenario("file-boundaries")

    def test_failed_or_short_local_reads_never_send_a_prefix(self):
        self.run_scenario("partial-local-reads")

    def test_transport_errors_malformed_or_oversize_200_replies_keep_the_same_key(self):
        self.run_scenario("network-failures")

    def test_one_failed_receiver_stops_the_batch_and_429_has_bounded_backoff(self):
        self.run_scenario("backoff")

    def test_ui_edits_preferences_and_history_do_not_race_the_single_worker(self):
        self.run_scenario("snapshots")

    def test_a_submission_after_the_old_worker_scan_gets_its_own_followup(self):
        self.run_scenario("late-followup")

    def test_read_queries_rotate_and_failed_local_read_persistence_is_retried(self):
        self.run_scenario("read-receipts")

    def test_waits_apply_on_ui_once_and_stale_waits_are_not_presented_as_current(self):
        self.run_scenario("waiting")

    def test_discovery_recovers_a_stale_link_but_rejects_html_and_honors_branch_changes(self):
        self.run_scenario("discovery")

    def test_get_and_post_honor_windows_proxy_and_capture_each_api_failure_before_cleanup(self):
        self.run_scenario("transport-details")

    def test_fourteen_notes_survive_missing_branch_discovery_http_and_tls_failures_then_recover(self):
        self.run_scenario("discovery-details")

    def test_current_status_failure_replaces_historical_saved_and_never_displays_response_text(self):
        self.run_scenario("connection-details")

    def test_post_failure_survives_receipt_queries_and_429_backoff_until_real_retry(self):
        self.run_scenario("delivery-details")

    def test_issue_text_is_bounded_and_branch_reads_use_the_actual_hub_section_and_path(self):
        self.run_scenario("detail-bounds")

    def test_exit_and_expired_budget_keep_the_source_and_do_not_release_a_live_job(self):
        self.run_scenario("cancellation")

    def test_thread_or_job_allocation_failure_retains_the_queue_and_next_edit(self):
        self.run_scenario("start-failures")

    def test_missing_long_or_unwritable_local_appdata_never_falls_back_to_relative_writes(self):
        self.run_scenario("local-storage")

    def test_a_note_key_collision_cannot_replace_the_existing_owner(self):
        self.run_scenario("collisions")

    def test_corrupt_receipt_proof_and_original_are_preserved_without_a_new_post(self):
        self.run_scenario("corrupt-proof")

    def test_single_instance_mutex_is_owned_for_process_lifetime(self):
        self.run_scenario("singleton-new")

    def test_second_healthy_launch_nudges_only_the_existing_writer(self):
        self.run_scenario("singleton-healthy")

    def test_second_hung_launch_never_creates_another_writer(self):
        self.run_scenario("singleton-hung")

    def test_second_windowless_start_never_creates_another_writer(self):
        self.run_scenario("singleton-starting")

    def test_lock_failure_never_opens_local_stores(self):
        self.run_scenario("singleton-lock-failure")

    def test_reopen_signal_failure_never_opens_local_stores(self):
        self.run_scenario("singleton-event-failure")

    def test_browser_fallback_is_explicit_and_never_uploads_or_clears_the_draft(self):
        self.run_scenario("fallback")


    def test_hosted_device_capability_is_durable_and_corruption_never_silently_rotates_it(self):
        self.run_scenario("hosted-key")

    def test_hosted_credentials_are_pinned_and_redirects_or_pairing_fail_closed(self):
        self.run_scenario("hosted-security")

    def test_sixteen_queued_notes_stay_local_until_pairing_then_drain_with_original_keys(self):
        self.run_scenario("hosted-flow")


class AgentNotesWindowsKitTests(unittest.TestCase):
    def fixture_result(self):
        return {"schema": "tests.agent-notes-windows.v1", "checks": 40, "owner_acceptance": False,
                **{name: True for name in native_windows.FIXTURE_FIELDS}}

    def test_native_fixture_result_requires_all_flags_count_and_actual_success_exit(self):
        good = self.fixture_result()
        self.assertIs(native_windows.validate_fixture_result(good, 0), good)
        for field in native_windows.FIXTURE_FIELDS:
            for value in (False, 1, None):
                with self.subTest(field=field, value=value), self.assertRaises(ValueError):
                    native_windows.validate_fixture_result(dict(good, **{field: value}), 0)
        for changes, code in (({"owner_acceptance": True}, 0), ({"checks": True}, 0),
                              ({"checks": 0}, 0), ({"schema": "wrong"}, 0), ({}, 1), ({}, True)):
            with self.subTest(changes=changes, code=code), self.assertRaises(ValueError):
                native_windows.validate_fixture_result(dict(good, **changes), code)

    def test_public_probe_failure_is_evidence_not_success_and_cannot_grant_owner_acceptance(self):
        good = {"schema": "tests.agent-notes-public-probe.v1", "native_windows": True, "read_only": True,
                "discovery_verified": True, "status_verified": True, "stage": 4, "kind": 0, "code": 0,
                "owner_acceptance": False}
        failed = dict(good, discovery_verified=False, status_verified=False, stage=3, kind=2, code=403)
        self.assertIs(native_windows.validate_probe_result(good, 0), good)
        self.assertIs(native_windows.validate_probe_result(failed, 2), failed)
        for data, code in ((failed, 0), (good, 2), (dict(good, owner_acceptance=True), 0),
                           (dict(good, discovery_verified=False), 2), (dict(good, kind=2), 0),
                           (dict(good, read_only=False), 0),
                           (dict(good, stage=True), 0), (dict(failed, code=-1), 2),
                           (dict(good, status_verified=1), 0), (dict(failed, kind=0), 2)):
            with self.subTest(data=data, code=code), self.assertRaises(ValueError):
                native_windows.validate_probe_result(data, code)

    def test_non_windows_execution_fails_before_output_or_profile_creation(self):
        with tempfile.TemporaryDirectory() as folder:
            output = pathlib.Path(folder) / "new-native-output"
            with mock.patch.object(native_windows.os, "name", "posix"), mock.patch.object(
                    native_windows.importlib.metadata, "version", side_effect=AssertionError("native guard must run first")):
                with self.assertRaisesRegex(ValueError, "Real Windows required"):
                    native_windows.run_review(str(output), "arena/synthetic-tests")
            self.assertFalse(output.exists())

    def test_output_is_new_absolute_and_outside_the_repository(self):
        with tempfile.TemporaryDirectory() as folder:
            output = pathlib.Path(folder) / "new-output"
            self.assertEqual(native_windows.validate_output(output), output.resolve())
            for bad in (folder, ROOT / "not-created-fixture-output", pathlib.Path("relative-output")):
                with self.subTest(path=str(bad)), self.assertRaises(ValueError):
                    native_windows.validate_output(bad)
            self.assertFalse(output.exists())
            self.assertFalse((ROOT / "not-created-fixture-output").exists())
            profile = native_windows.create_fixture_profile(output)
            before = native_windows.profile_snapshot(profile)
            config = (profile / "ProjectHub" / "config.ini").read_bytes()
            self.assertIn(config[:2], (b"\xff\xfe", b"\xfe\xff"))
            decoded = config.decode("utf-16")
            self.assertEqual(decoded, "[Other]\r\nBranch=wrong-section\r\n[Update]\r\nBranch=arena/fixture-tests\r\n")
            self.assertNotIn("\r\r\n", decoded)
            self.assertEqual((profile / "AgentNotes/outbox/n-sentinel-00000001.txt").read_bytes(),
                             b"Untouched synthetic outbox sentinel")
            self.assertEqual(native_windows.profile_snapshot(profile), before)

    def test_native_source_compiles_actual_product_and_public_mode_is_get_only(self):
        source = (ROOT / "tests/native/agent_notes_windows_transport.c").read_text()
        self.assertIn('#include "../../agent-notes/src/agent_notes.c"', source)
        self.assertIn("NOTES_WINDOWS_FIXTURE_PROFILE", source)
        self.assertIn('L"http://127.0.0.1:"', source)
        public = source[source.index("static int PublicProbe("):source.index("int wmain(")]
        for forbidden in ("HttpPostNote(", "FlushOutbox(", "NotesReadHubBranch(", "CreateFileW("):
            self.assertNotIn(forbidden, public)
        for expected in ("LinkDiscoveryTick(&job)", "NOTES_STAGE_STATUS", 'owner_acceptance\\\":false'):
            self.assertIn(expected, public)
        runner = (ROOT / "tools/test_agent_notes_windows.py").read_text()
        self.assertIn('if os.name != "nt":', runner)
        self.assertIn('ZIG_VERSION = "0.17.1"', runner)
        self.assertIn('"--probe-branch"', runner)
        self.assertNotIn('"--probe-url"', runner)
        workflow = (ROOT / ".github/workflows/ci.yml").read_text()
        self.assertEqual((ROOT / "docs/ci/ci.yml").read_bytes(),
                         (ROOT / ".github/workflows/ci.yml").read_bytes())
        self.assertIn("python tools/test_agent_notes_windows.py @nativeArgs", workflow)
        self.assertIn("notes_public_probe:", workflow)
        self.assertIn("github.event_name == 'workflow_dispatch' && inputs.notes_public_probe", workflow)
        self.assertIn("if ($env:NOTES_PUBLIC_PROBE -eq 'true')", workflow)
        self.assertNotIn("tools/test_app_review_windows.py", workflow)
        self.assertNotIn("tools/test_weather_radar_windows.py", workflow)
        http = (ROOT / "agent-notes/src/parts/http_agent.c").read_text()
        self.assertIn("WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY", native_function(http, "NotesHttpOpen"))
        for forbidden in ("WINHTTP_ACCESS_TYPE_NO_PROXY", "SECURITY_FLAG_IGNORE", "WINHTTP_OPTION_SECURITY_FLAGS"):
            self.assertNotIn(forbidden, http)
        ui = (ROOT / "agent-notes/src/parts/ui.c").read_text()
        summary = native_function(ui, "DeliverySummary")
        self.assertNotIn("g_lastOk", summary)
        self.assertIn("g_connectionDetail[0] || !g_sessionOnline ? COL_WARN : COL_GOOD", ui)

    def test_loopback_fixture_contract_has_exact_query_utf8_headers_dedup_and_redirect_target_counter(self):
        from http.client import HTTPConnection
        server = native_windows.NotesTransportFixture()
        thread = threading.Thread(target=server.serve_forever, daemon=True)
        thread.start()
        connection = HTTPConnection("127.0.0.1", server.server_port, timeout=3)
        try:
            connection.request("GET", "/echo?ticket=fixture%2Fone&n=2")
            response = connection.getresponse()
            self.assertEqual((response.status, response.read()), (200, b"query-ok"))
            headers = {"Content-Type": "text/plain; charset=utf-8", "X-Agent-Note-Key": native_windows.FIXTURE_KEY}
            replies = []
            for _ in range(2):
                connection.request("POST", "/note", native_windows.FIXTURE_BODY, headers)
                response = connection.getresponse()
                self.assertEqual(response.status, 200)
                replies.append(json.loads(response.read()))
            self.assertEqual(replies[0], replies[1])
            self.assertEqual(server.notes, {native_windows.FIXTURE_KEY: native_windows.FIXTURE_BODY})
            self.assertEqual(server.note_posts, 2)
            connection.request("POST", "/redirect-note", native_windows.FIXTURE_BODY, headers)
            response = connection.getresponse()
            self.assertEqual(response.status, 307)
            self.assertEqual(response.getheader("Location"), "/must-not-receive-note")
            response.read()
            self.assertTrue(server.query_seen)
            self.assertEqual(server.redirect_targets, 0)
            connection.request("POST", "/note", b"not the synthetic fixture payload", headers)
            response = connection.getresponse()
            self.assertEqual(response.status, 400)
            response.read()
            self.assertEqual(server.note_posts, 2)
        finally:
            connection.close()
            server.shutdown()
            server.server_close()
            thread.join(timeout=3)


class AgentNotesArchitectureTests(unittest.TestCase):
    def test_startup_shows_and_focuses_the_composer_before_any_network_job(self):
        entry = (ROOT / "agent-notes/src/parts/entry.c").read_text()
        self.assertNotIn("LinkDiscoveryTick(", entry)
        for call in ("ShowWindow(g_hwnd, SW_SHOW);", "UpdateWindow(g_hwnd);", "SetForegroundWindow(g_hwnd);"):
            self.assertLess(entry.index(call), entry.index("    StartStatusPoll();"))
        self.assertIn("if (g_hNote) SetFocus(g_hNote);", entry)
        self.assertIn("ShowWindow(g_hwnd, SW_RESTORE);  /* also reveal a hidden tray window */", entry)
        self.assertNotIn("IsIconic(g_hwnd)", entry[entry.index("if (w == WAIT_OBJECT_0)"):])

    def test_worker_only_touches_its_snapshot_and_immutable_storage_paths(self):
        parts = ROOT / "agent-notes/src/parts"
        worker = native_function((parts / "wait_alerts.c").read_text(), "StatusPollThread")
        delivery = native_function((parts / "outbox_delivery.c").read_text(), "FlushOutbox")
        discovery = native_function((parts / "http_agent.c").read_text(), "LinkDiscoveryTick")
        for function in (worker, delivery, discovery):
            code = re.sub(r"/\*.*?\*/", "", function, flags=re.S)
            self.assertNotRegex(code, r"\bg_[A-Za-z0-9_]+")
            for forbidden in ("SaveConfig(", "HistSave(", "SetWindowTextW(", "InvalidateRect(", "SendMessageW("):
                self.assertNotIn(forbidden, code)
        self.assertIn("PostMessageW(result->notifyWindow, WM_NOTES_STATUS, 0, 0)", worker)

    def test_result_collection_waits_for_actual_exit_and_timer_recovers_lost_wakeups(self):
        watch = (ROOT / "agent-notes/src/parts/wait_alerts.c").read_text()
        collect = native_function(watch, "CollectStatusPoll")
        wait = "WaitForSingleObject(g_networkThread, 0) != WAIT_OBJECT_0"
        self.assertIn(wait, collect)
        self.assertLess(collect.index(wait), collect.index("free(result);"))
        ui = (ROOT / "agent-notes/src/parts/ui.c").read_text()
        self.assertIn("case WM_NOTES_STATUS:\n        CollectStatusPoll();", ui)
        self.assertIn("if (wp == TIMER_SPIN) {\n            CollectStatusPoll();", ui)
        destroy = ui[ui.index("    case WM_DESTROY:"):]
        self.assertIn("SetEvent(g_networkStop)", destroy)
        self.assertNotIn("free(g_networkJob)", destroy)
        self.assertNotIn("WaitForSingleObject", destroy)
        self.assertNotIn("CloseHandle(g_instanceMutex)", destroy)

    def test_plain_enter_stays_multiline_and_ctrl_enter_is_local_to_the_editor(self):
        entry = (ROOT / "agent-notes/src/parts/entry.c").read_text()
        self.assertIn("SendMessageW(g_hNote, EM_EXLIMITTEXT, 0, 4000);", entry)
        self.assertIn("ES_MULTILINE | ES_WANTRETURN | ES_AUTOVSCROLL", entry,
                      "dialog navigation must not steal plain Enter from the multiline composer")
        self.assertRegex(entry, r"(?s)msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN &&\s*"
                                r"\(GetKeyState\(VK_CONTROL\) & 0x8000\) && GetFocus\(\) == g_hNote")
        self.assertNotIn("RegisterHotKey", entry)
        self.assertNotIn("EnableWindow(g_hNote, FALSE)", entry)

    def test_activity_cannot_claim_saved_without_a_receiver_receipt(self):
        ui = (ROOT / "agent-notes/src/parts/ui.c").read_text()
        state = ui[ui.index("const wchar_t *receiptState ="):ui.index("COLORREF receiptCol =")]
        self.assertIn('queued ? L"Queued"', state)
        self.assertIn('g_hist[i].receipt[0]', state)
        self.assertIn('g_hist[i].read ? L"Read" : L"Saved"', state)
        self.assertIn(': L"Unverified"', state)

    def test_secondary_fallback_is_visible_keyboard_accessible_and_not_an_automatic_send(self):
        app = (ROOT / "agent-notes/src/agent_notes.c").read_text()
        entry = (ROOT / "agent-notes/src/parts/entry.c").read_text()
        ui = (ROOT / "agent-notes/src/parts/ui.c").read_text()
        self.assertIn("1XRzQ4yhq2slvH1E2r2t9c7uK-vGcI1EBAxQOmSZArN8/edit", app)
        self.assertIn('L"BUTTON", L"Open shared Notes fallback (browser; separate from Send)"', entry)
        self.assertIn("WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW", entry)
        self.assertIn("id == ID_OPEN_FALLBACK", ui)
        self.assertIn("ODS_FOCUS", ui)
        self.assertIn("Docs Saved is not Read", ui)


if __name__ == "__main__":
    unittest.main()
