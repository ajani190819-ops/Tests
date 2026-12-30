"""Real production portable C + public publisher and native integration contracts.
No network, desktop acceptance, hosted receiver, device or system settings I/O.
"""
from __future__ import annotations
import copy
import ctypes as C
import datetime as dt
import importlib.util
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
from types import SimpleNamespace
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))
from tools import hub_project_feed as publisher
PARTS = ROOT / "project-hub/src/parts"


def data_source():
    return json.loads(publisher.SOURCE.read_text(encoding="utf-8"))


class ProjectModelTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        compiler = shutil.which("cc") or shutil.which("gcc") or shutil.which("clang")
        if not compiler:
            raise unittest.SkipTest("portable C compiler unavailable")
        cls.temp = tempfile.TemporaryDirectory(prefix="hub-project-model-")
        cls.addClassCleanup(cls.temp.cleanup)
        library = Path(cls.temp.name) / "model.so"
        result = subprocess.run([compiler, "-std=c11", "-Wall", "-Wextra", "-Werror", "-shared", "-fPIC",
                                 str(ROOT / "tests/native/hub_project_model.c"), "-o", str(library)],
                                capture_output=True, text=True, timeout=30)
        if result.returncode:
            raise AssertionError(result.stderr)
        cls.c = C.CDLL(str(library))
        signatures = {
            "hp_feed": (C.c_void_p, []), "hp_free": (None, [C.c_void_p]),
            "hp_local": (C.c_void_p, [C.c_char_p]),
            "hp_parse": (C.c_int, [C.c_void_p, C.c_char_p, C.c_size_t, C.c_char_p]),
            "hp_accept": (C.c_int, [C.c_void_p, C.c_void_p, C.c_char_p, C.c_uint64]),
            "hp_old": (C.c_int, [C.c_void_p, C.c_uint64]),
            "hp_value": (C.c_int, [C.c_void_p, C.c_int]),
            "hp_text": (C.c_char_p, [C.c_void_p, C.c_int, C.c_int]),
            "hp_utf8": (C.c_int, [C.c_char_p, C.c_size_t]),
            "hp_search": (C.c_int, [C.c_void_p, C.c_int, C.c_char_p, C.c_char_p, C.c_int]),
            "hp_compare": (C.c_int, [C.c_void_p, C.c_void_p, C.c_int, C.c_int]),
            "hp_move": (C.c_int, [C.c_void_p, C.c_void_p, C.c_int, C.c_int]),
            "hp_pin": (C.c_int, [C.c_void_p, C.c_void_p, C.c_int]),
            "hp_draft": (C.c_int, [C.c_void_p, C.c_char_p]),
            "hp_remove": (C.c_int, [C.c_void_p, C.c_char_p]),
            "hp_draft_text": (C.c_char_p, [C.c_void_p, C.c_int, C.c_int]),
            "hp_local_count": (C.c_int, [C.c_void_p, C.c_int]),
            "hp_format": (C.c_size_t, [C.c_void_p, C.c_void_p, C.c_size_t]),
            "hp_local_parse": (C.c_int, [C.c_void_p, C.c_char_p, C.c_size_t, C.c_char_p]),
        }
        for name, (result, args) in signatures.items():
            fn = getattr(cls.c, name); fn.restype = result; fn.argtypes = args

    def setUp(self):
        self.data = data_source()
        self.raw = publisher.compile_feed(self.data)
        self.branch = self.data["branch"].encode()
        self.now = publisher.timestamp(self.data["published"])
        self.feed = self.new_feed(self.raw)
        self.local = self.c.hp_local(self.branch)
        self.addCleanup(self.c.hp_free, self.local)

    def new_feed(self, raw):
        pointer = self.c.hp_feed(); self.assertTrue(pointer)
        self.addCleanup(self.c.hp_free, pointer)
        self.assertEqual(self.c.hp_parse(pointer, raw, len(raw), self.branch), 1)
        return pointer

    def invalid(self, raw, branch=None):
        pointer = self.c.hp_feed(); self.addCleanup(self.c.hp_free, pointer)
        self.assertEqual(self.c.hp_parse(pointer, raw, len(raw), branch or self.branch), 0)

    def transport(self, transform):
        rows = [line.split(b"\t") for line in self.raw.splitlines()]
        transform(rows)
        rows[-1] = [b"END", str(len(rows)-1).encode()]
        return b"\n".join(b"\t".join(row) for row in rows) + b"\n"

    def index(self, id):
        return next(i for i, t in enumerate(self.data["tasks"]) if t["id"] == id)

    def local_bytes(self, local=None):
        buffer = C.create_string_buffer(65536)
        count = self.c.hp_format(local or self.local, buffer, len(buffer))
        self.assertGreater(count, 0)
        return buffer.raw[:count]

    def test_actual_c_reads_published_snapshot_without_inventing_values(self):
        self.assertEqual(self.c.hp_value(self.feed, 0), self.data["request"]["percent"])
        self.assertEqual(self.c.hp_value(self.feed, 1), len(self.data["tasks"]))
        self.assertEqual(self.c.hp_value(self.feed, 2), len(self.data["releases"]))
        self.assertEqual(self.c.hp_value(self.feed, 3), sum(len(r["changes"]) for r in self.data["releases"]))
        self.assertEqual(self.c.hp_value(self.feed, 4), len(self.data["steps"]))
        self.assertEqual(self.c.hp_text(self.feed, 0, 0).decode(), self.data["request"]["title"])

    def test_all_twenty_ids_and_distinct_acceptance_states_survive(self):
        ids = {self.c.hp_text(self.feed, 1, i).decode() for i in range(len(self.data["tasks"]))}
        self.assertTrue(publisher.STABLE_IDS <= ids)
        self.assertEqual(self.c.hp_text(self.feed, 2, self.index("APP-05")), b"verification")
        self.assertEqual(self.c.hp_text(self.feed, 2, self.index("ORCA-04")), b"parked")
        self.assertEqual(self.c.hp_text(self.feed, 2, self.index("FUTURE.neural")), b"deferred")

    def test_truncated_extra_and_embedded_zero_bodies_are_rejected(self):
        for cut in [0, 1, 24, len(self.raw)-1, self.raw.index(b"TASK"), self.raw.rindex(b"END")]:
            self.invalid(self.raw[:cut])
        self.invalid(self.raw + b"\n")
        self.invalid(self.raw + b"TASK\tforged\n")
        self.invalid(self.raw + f"END\t{len(self.raw.splitlines())}\n".encode())
        self.invalid(self.raw.replace(b"REQUEST", b"REQ\x00EST", 1))
        self.invalid(self.raw[:-1] + b"x")
        self.invalid(self.raw[:-1] + b"\0hidden trailing bytes\n")

    def test_schema_branch_count_and_unknown_record_are_checked(self):
        self.invalid(self.raw, b"arena/other-tests")
        self.invalid(self.raw.replace(b"HUB-PROJECT\t1\t", b"HUB-PROJECT\t2\t", 1))
        self.invalid(self.raw.replace(b"END\t", b"END\t9", 1))
        self.invalid(self.transport(lambda r: r.insert(-1, [b"RUN", b"command"])))
        self.invalid(self.transport(lambda r: r.insert(-1, r[1].copy())))

    def test_duplicate_task_release_and_reserved_local_ids_are_refused(self):
        self.invalid(self.transport(lambda rows: rows.insert(-1, next(r.copy() for r in rows if r[0] == b"TASK"))))
        self.invalid(self.transport(lambda rows: rows.insert(-1, next(r.copy() for r in rows if r[0] == b"RELEASE"))))
        self.invalid(self.transport(lambda rows: next(r for r in rows if r[0] == b"TASK").__setitem__(1, b"local-1")))

    def test_record_fields_limits_and_missing_required_sections(self):
        for kind in (b"REQUEST", b"STEP", b"TASK", b"RELEASE", b"CHANGE"):
            with self.subTest(kind=kind):
                self.invalid(self.transport(lambda rows: rows.__setitem__(slice(None), [r for r in rows if r[0] != kind])))
        self.invalid(self.transport(lambda rows: rows[1].append(b"extra")))
        self.invalid(self.transport(lambda rows: rows[1].__setitem__(2, b"x"*192)))
        self.invalid(self.transport(lambda rows: rows[1].__setitem__(7, b"x"*768)))
        self.invalid(b"x" * 262145 + b"\n")
        def oversize(rows):
            release = next(r[1] for r in rows if r[0] == b"RELEASE")
            rows[:] = [r for r in rows if r[0] != b"CHANGE"]
            for i in range(384):
                rows.insert(-1, [b"CHANGE", release, b"Project Hub", b"added", b"x"*750])
        too_large = self.transport(oversize)
        self.assertGreater(len(too_large), 262144)
        self.invalid(too_large)

    def test_numeric_bounds_and_coarse_request_consistency(self):
        for field, value in ((3, b"0"), (3, b"4294967296"), (3, b"01"), (4, b"4102444801"), (4, b"-1")):
            self.invalid(self.transport(lambda rows, f=field, v=value: rows[0].__setitem__(f, v)))
        for field, value in ((3, b"imaginary"), (4, b"owner-good"), (5, b"101"), (5, b"-1"), (6, b"9999999999"), (9, b"timer")):
            self.invalid(self.transport(lambda rows, f=field, v=value: rows[1].__setitem__(f, v)))
        # The live snapshot may already be complete. Exercise every valid state
        # and both mismatch directions without assuming the published milestone.
        for stage, percent in publisher.STAGES.items():
            for state in ("active", "waiting", "blocked", "complete"):
                with self.subTest(stage=stage, state=state):
                    def checkpoint(rows):
                        rows[1][3:6] = [stage.encode(), state.encode(), str(percent).encode()]
                    raw = self.transport(checkpoint)
                    if (stage == "complete") == (state == "complete"):
                        f = self.new_feed(raw)
                        self.assertEqual(self.c.hp_value(f, 0), percent)
                    else:
                        self.invalid(raw)
            # In-range percentages still have to match their actual milestone.
            def wrong_percent(rows):
                state = "complete" if stage == "complete" else "active"
                rows[1][3:6] = [stage.encode(), state.encode(), str((percent+1) % 101).encode()]
            self.invalid(self.transport(wrong_percent))

    def test_task_and_release_enums_references_and_calendar(self):
        def change(kind, index, value):
            return self.transport(lambda rows: next(r for r in rows if r[0] == kind).__setitem__(index, value))
        for raw in (change(b"TASK", 3, b"approved-by-local-click"), change(b"TASK", 5, b"-2"),
                    change(b"TASK", 6, b"100001"), change(b"RELEASE", 2, b"2025-02-29"),
                    change(b"RELEASE", 5, b"installed-good"), change(b"CHANGE", 1, b"missing"),
                    change(b"CHANGE", 3, b"launch"), change(b"STEP", 2, b"timer")):
            self.invalid(raw)
        self.new_feed(change(b"RELEASE", 2, b"2024-02-29"))

    def test_utf8_text_is_validated_not_truncated_or_interpreted(self):
        good = "Palette café, 日本語 and a star ★".encode()
        self.assertEqual(self.c.hp_utf8(good, len(good)), 1)
        for bad in (b"x\x01", b"x\x7f", b"\xc2\x85", b"\xc0\xaf", b"\xe0\x80\xaf", b"\xed\xa0\x80", b"\xf4\x90\x80\x80", b"\x80", b"\xf0\x9f", "a\u202eb".encode()):
            self.assertEqual(self.c.hp_utf8(bad, len(bad)), 0, repr(bad))
            self.invalid(self.transport(lambda rows, v=bad: rows[1].__setitem__(2, v)))
        f = self.new_feed(self.transport(lambda rows: rows[1].__setitem__(2, good)))
        self.assertEqual(self.c.hp_text(f, 0, 0), good)
        self.new_feed(self.raw.replace(b"\n", b"\r\n"))

    def test_acceptance_rejects_old_wrong_branch_future_and_same_revision_edits(self):
        self.assertEqual(self.c.hp_accept(None, self.feed, self.branch, self.now), 1)
        self.assertEqual(self.c.hp_accept(self.feed, self.feed, self.branch, self.now), 1)
        self.assertEqual(self.c.hp_accept(None, self.feed, b"other", self.now), 0)
        self.assertEqual(self.c.hp_accept(None, self.feed, self.branch, self.now-301), 0)
        self.assertEqual(self.c.hp_accept(None, self.feed, self.branch, self.now-300), 1)
        d = copy.deepcopy(self.data); d["request"]["last"] = "A different snapshot with the same revision."
        changed = self.new_feed(publisher.compile_feed(d))
        self.assertEqual(self.c.hp_accept(self.feed, changed, self.branch, self.now), 0)
        d["revision"] += 1; changed = self.new_feed(publisher.compile_feed(d))
        self.assertEqual(self.c.hp_accept(self.feed, changed, self.branch, self.now), 1)
        self.assertEqual(self.c.hp_accept(changed, self.feed, self.branch, self.now), 0)
        d["revision"] += 1; d["published"] = "2020-01-01T00:00:00Z"; d["request"]["updated"] = d["published"]; d["request"]["id"] = "backdated-new-request"
        changed = self.new_feed(publisher.compile_feed(d))
        self.assertEqual(self.c.hp_accept(self.feed, changed, self.branch, self.now), 0)

    def test_request_update_rollback_is_refused_but_new_message_progress_can_reset(self):
        d = copy.deepcopy(self.data); d["revision"] += 1
        d["request"]["updated"] = "2020-01-01T00:00:00Z"
        old_request = self.new_feed(publisher.compile_feed(d))
        self.assertEqual(self.c.hp_accept(self.feed, old_request, self.branch, self.now), 0)
        d["request"].update(id="next-owner-message", stage="planned", percent=0, state="active")
        new_request = self.new_feed(publisher.compile_feed(d))
        self.assertEqual(self.c.hp_accept(self.feed, new_request, self.branch, self.now), 1)

    def test_checkpoint_age_is_publication_age_not_poll_success(self):
        d = copy.deepcopy(self.data); d["request"].update(stage="testing", percent=70, state="waiting")
        f = self.new_feed(publisher.compile_feed(d))
        self.assertEqual(self.c.hp_old(f, self.now+1800), 0)
        self.assertEqual(self.c.hp_old(f, self.now+1801), 1)
        self.assertEqual(self.c.hp_old(f, self.now-1), 0)
        d["request"].update(stage="complete", percent=100, state="complete")
        f = self.new_feed(publisher.compile_feed(d))
        self.assertEqual(self.c.hp_old(f, self.now+999999), 0)

    def test_search_category_and_state_filters_keep_accepted_history_separate(self):
        accepted = self.index("WX-01"); verify = self.index("APP-05"); parked = self.index("ORCA-04")
        self.assertEqual(self.c.hp_search(self.feed, accepted, b"weather", b"", 0), 0)
        self.assertEqual(self.c.hp_search(self.feed, accepted, b"WEATHER", b"Weather", 1), 1)
        self.assertEqual(self.c.hp_search(self.feed, accepted, b"", b"Lighting", 1), 0)
        self.assertEqual(self.c.hp_search(self.feed, accepted, b"", b"", 4), 1)
        self.assertEqual(self.c.hp_search(self.feed, verify, b"APP-05", b"", 3), 1)
        self.assertEqual(self.c.hp_search(self.feed, verify, b"", b"", 2), 0)
        self.assertEqual(self.c.hp_search(self.feed, parked, b"", b"", 5), 1)
        self.assertEqual(self.c.hp_search(self.feed, verify, b"", b"", 6), 0)

    def test_local_pin_and_category_reorder_never_mutate_public_tasks(self):
        a, b, other = self.index("APP-01"), self.index("APP-05"), self.index("FUTURE.neural")
        self.assertLess(self.c.hp_compare(self.feed, self.local, a, b), 0)
        self.assertEqual(self.c.hp_move(self.feed, self.local, a, b), 1)
        self.assertGreater(self.c.hp_compare(self.feed, self.local, a, b), 0)
        before = self.local_bytes()
        self.assertEqual(self.c.hp_move(self.feed, self.local, a, other), 0)
        self.assertEqual(self.local_bytes(), before)
        self.assertEqual(self.c.hp_pin(self.feed, self.local, b), 1)
        self.assertEqual(self.c.hp_move(self.feed, self.local, a, b), 0)
        self.assertLess(self.c.hp_compare(self.feed, self.local, b, a), 0)
        self.assertEqual(self.c.hp_text(self.feed, 2, b), b"verification")
        self.assertEqual(self.c.hp_text(self.feed, 1, a), b"APP-01")

    def test_public_category_order_is_retained_before_future_experiments(self):
        a, b = self.index("APP-01"), self.index("FUTURE.neural")
        self.assertLess(self.c.hp_compare(self.feed, self.local, a, b), 0)
        self.assertEqual(self.c.hp_pin(self.feed, self.local, b), 1)
        self.assertLess(self.c.hp_compare(self.feed, self.local, b, a), 0)

    def test_local_drafts_have_independent_ids_capacity_and_utf8(self):
        title = "Investigate café palettes ★".encode()
        self.assertEqual(self.c.hp_draft(self.local, title), 1)
        self.assertEqual(self.c.hp_draft_text(self.local, 0, 0), b"local-1")
        self.assertEqual(self.c.hp_draft_text(self.local, 0, 1), title)
        self.assertEqual(self.c.hp_draft(self.local, b"line\ncontrol"), 0)
        self.assertEqual(self.c.hp_draft(self.local, b"x"*192), 0)
        for i in range(23): self.assertEqual(self.c.hp_draft(self.local, f"Draft {i}".encode()), 1)
        before = self.local_bytes()
        self.assertEqual(self.c.hp_draft(self.local, b"Overflow"), 0)
        self.assertEqual(self.local_bytes(), before)
        self.assertEqual(self.c.hp_remove(self.local, b"APP-01"), 0)
        self.assertEqual(self.c.hp_remove(self.local, b"local-1"), 1)
        self.assertEqual(self.c.hp_local_count(self.local, 0), 23)
        self.assertEqual(self.c.hp_draft(self.local, b"Replacement"), 1)
        self.assertEqual(self.c.hp_draft_text(self.local, 23, 0), b"local-25")

    def test_local_overlay_roundtrip_branch_and_atomic_rejection(self):
        self.c.hp_draft(self.local, b"A local draft")
        self.c.hp_pin(self.feed, self.local, self.index("APP-05"))
        raw = self.local_bytes()
        other = self.c.hp_local(self.branch); self.addCleanup(self.c.hp_free, other)
        self.assertEqual(self.c.hp_local_parse(other, raw, len(raw), self.branch), 1)
        self.assertEqual(self.local_bytes(other), raw)
        for bad in (raw[:-1], raw + b"bad\n", raw.replace(b"HUB-LOCAL\t1", b"HUB-LOCAL\t2"),
                    raw.replace(b"PREF\t", b"PUBLIC\t"), raw.replace(b"local-1\t", b"local-2\t"),
                    raw.replace(b"END\t", b"END\t1"), raw.replace(b"A local draft", b"A\x00local draft")):
            self.assertEqual(self.c.hp_local_parse(other, bad, len(bad), self.branch), 0)
            self.assertEqual(self.local_bytes(other), raw)
        self.assertEqual(self.c.hp_local_parse(other, raw, len(raw), b"another-branch"), 0)
        tiny = C.create_string_buffer(3)
        self.assertEqual(self.c.hp_format(other, tiny, len(tiny)), 0)


    def test_full_preference_table_and_equal_ranks_cannot_partially_reorder(self):
        a, b = self.index("APP-01"), self.index("APP-05")
        raw = (f"HUB-LOCAL\t1\t{self.data['branch']}\t0\n" +
               "".join(f"PREF\tretained-{i}\t{i}\t0\n" for i in range(119)) + "END\t120\n").encode()
        self.assertEqual(self.c.hp_local_parse(self.local, raw, len(raw), self.branch), 1)
        before = self.local_bytes()
        self.assertEqual(self.c.hp_move(self.feed, self.local, a, b), 0)
        self.assertEqual(self.local_bytes(), before)
        raw = f"HUB-LOCAL\t1\t{self.data['branch']}\t0\nPREF\tAPP-01\t5\t0\nPREF\tAPP-05\t5\t0\nEND\t3\n".encode()
        self.assertEqual(self.c.hp_local_parse(self.local, raw, len(raw), self.branch), 1)
        self.assertEqual(self.c.hp_move(self.feed, self.local, a, b), 0)
        self.assertEqual(self.local_bytes(), raw)

    def test_local_overlay_limits_duplicate_fields_and_serial_overflow_are_closed(self):
        header = f"HUB-LOCAL\t1\t{self.data['branch']}\t1\n".encode()
        bad_rows = (b"PREF\tAPP-01\t100001\t0\n", b"PREF\tAPP-01\t0\t2\n", b"PREF\tAPP-01\t-1\t0\n",
                    b"PREF\tAPP-01\t0\t0\nPREF\tAPP-01\t0\t0\n", b"DRAFT\tlocal-0\ttitle\n",
                    b"DRAFT\tlocal-1\ttitle\nDRAFT\tlocal-1\ttitle\n", b"DRAFT\tAPP-01\ttitle\n")
        before = self.local_bytes()
        for rows in bad_rows:
            raw = header + rows + f"END\t{1+rows.count(bytes([10]))}\n".encode()
            self.assertEqual(self.c.hp_local_parse(self.local, raw, len(raw), self.branch), 0)
            self.assertEqual(self.local_bytes(), before)
        raw = f"HUB-LOCAL\t1\t{self.data['branch']}\t4294967295\nEND\t1\n".encode()
        self.assertEqual(self.c.hp_local_parse(self.local, raw, len(raw), self.branch), 1)
        self.assertEqual(self.c.hp_draft(self.local, b"No wraparound"), 0)
        self.assertEqual(self.local_bytes(), raw)


class ProjectPublisherTests(unittest.TestCase):
    def setUp(self):
        self.data = data_source()
        # Successful CLI fixtures must stay newer than any legitimate public
        # snapshot, including later requests on another day or in another year.
        self.checkpoint_at = (dt.datetime.strptime(self.data["published"], "%Y-%m-%dT%H:%M:%SZ")
                              + dt.timedelta(seconds=1)).strftime("%Y-%m-%dT%H:%M:%SZ")

    def test_checked_in_transport_is_exact_and_schema_is_closed(self):
        self.assertEqual(publisher.compile_feed(self.data), publisher.TRANSPORT.read_bytes())
        for key, value in (("secret", "not allowed"), ("schema", True), ("schema", 2), ("revision", 0), ("branch", "../wrong"), ("branch", "arena//bad"), ("branch", "arena/bad/")):
            d = copy.deepcopy(self.data); d[key] = value
            with self.assertRaises(ValueError): publisher.compile_feed(d)

    def test_privacy_lint_rejects_obvious_paths_tokens_and_hidden_controls(self):
        for bad in ("C:\\Users\\somebody\\private", "/home/user/raw.log", "ghp_example", "api_key=example", "a\tb", "a\u202eb", "a\nmessage"):
            d = copy.deepcopy(self.data); d["request"]["last"] = bad
            with self.assertRaises(ValueError): publisher.compile_feed(d)

    def test_retained_ids_unknown_percent_and_no_false_completion(self):
        d = copy.deepcopy(self.data); d["tasks"] = [t for t in d["tasks"] if t["id"] != "APP-05"]
        with self.assertRaises(ValueError): publisher.compile_feed(d)
        d = copy.deepcopy(self.data); d["tasks"][0].update(state="done", percent=-1)
        with self.assertRaises(ValueError): publisher.compile_feed(d)
        d = copy.deepcopy(self.data); d["request"]["percent"] += 1
        with self.assertRaises(ValueError): publisher.compile_feed(d)
        d = copy.deepcopy(self.data); d["tasks"][0]["percent"] = True
        with self.assertRaises(ValueError): publisher.compile_feed(d)

    def run_tool(self, args):
        with tempfile.TemporaryDirectory(prefix="hub-public-feed-") as folder:
            source = Path(folder) / "source.json"; wire = Path(folder) / "feed.tsv"
            original = json.dumps(self.data, ensure_ascii=False, indent=2) + "\n"
            source.write_text(original, encoding="utf-8"); wire.write_bytes(publisher.compile_feed(self.data))
            with mock.patch.object(publisher, "SOURCE", source), mock.patch.object(publisher, "TRANSPORT", wire):
                result = publisher.main(args)
            return result, json.loads(source.read_text(encoding="utf-8")), wire.read_bytes(), original

    def test_checkpoint_helper_requires_explicit_time_and_never_autopublishes(self):
        result, after, wire, _ = self.run_tool(["--checkpoint", "testing", "--last", "Regression tests are executing.", "--next", "Review the results.", "--at", self.checkpoint_at])
        self.assertEqual(result, 0); self.assertEqual(after["revision"], self.data["revision"]+1)
        self.assertEqual(after["request"]["percent"], 70)
        self.assertEqual([s["state"] for s in after["steps"]], ["done", "done", "active", "queued", "queued"])
        self.assertEqual(wire, publisher.compile_feed(after))
        text = (ROOT / "tools/hub_project_feed.py").read_text()
        self.assertNotIn("subprocess", text)
        self.assertNotIn("git push", text)
        self.assertNotIn(".agent/INBOX", text)
        result, after, _, _ = self.run_tool(["--checkpoint", "testing", "--last", "Testing.", "--next", "Review."])
        self.assertEqual(result, 1); self.assertEqual(after, self.data)

    def test_new_message_gets_a_new_public_id_and_backdates_are_refused(self):
        args = ["--checkpoint", "design", "--last", "The new scope is being reviewed.", "--next", "Confirm the plan.", "--at", self.checkpoint_at, "--request-id", "owner-next-message", "--title", "A reviewed public title"]
        result, after, _, _ = self.run_tool(args)
        self.assertEqual(result, 0); self.assertEqual(after["request"]["id"], "owner-next-message")
        self.assertEqual(after["request"]["percent"], 10)
        result, after, _, _ = self.run_tool(["--checkpoint", "testing", "--last", "Testing.", "--next", "Review.", "--at", "2020-01-01T00:00:00Z"])
        self.assertEqual(result, 1); self.assertEqual(after, self.data)


    def test_publisher_rejects_invalid_enums_times_capacities_and_duplicate_ids(self):
        variants = []
        def vary(section, key, value):
            d = copy.deepcopy(self.data)
            target = d[section]
            if isinstance(target, list): target = target[0]
            target[key] = value; variants.append(d)
        for section, key, value in (("request", "stage", "timer"), ("request", "state", "approved"),
                                    ("request", "updated", "2100-01-01T00:00:00Z"), ("request", "updated", "2026-02-30T00:00:00Z"),
                                    ("steps", "state", "inferred"), ("tasks", "state", "accepted-by-pin"),
                                    ("tasks", "percent", -2), ("tasks", "order", 100001),
                                    ("releases", "state", "installed"), ("releases", "date", "2025-02-29")):
            vary(section, key, value)
        for section in ("tasks", "releases"):
            d = copy.deepcopy(self.data); d[section].append(copy.deepcopy(d[section][0])); variants.append(d)
        for section, maximum in (("steps", 12), ("tasks", 96), ("releases", 64)):
            d = copy.deepcopy(self.data); d[section] = [copy.deepcopy(d[section][0]) for _ in range(maximum+1)]; variants.append(d)
        d = copy.deepcopy(self.data); d["releases"][0]["changes"] = [d["releases"][0]["changes"][0]]*385; variants.append(d)
        for d in variants:
            with self.subTest(variant=variants.index(d)), self.assertRaises(ValueError): publisher.compile_feed(d)

    def test_checkpoint_pair_reuse_check_only_and_invalid_source_never_write(self):
        base = ["--checkpoint", "testing", "--last", "Tests.", "--next", "Review.", "--at", self.checkpoint_at]
        for extra in (["--request-id", "new-only"], ["--title", "Title only"],
                      ["--request-id", self.data["request"]["id"], "--title", "Reused ID"]):
            code, after, wire, _ = self.run_tool(base+extra)
            self.assertEqual(code, 1); self.assertEqual(after, self.data); self.assertEqual(wire, publisher.compile_feed(self.data))
        code, after, _, _ = self.run_tool(["--check"])
        self.assertEqual(code, 0); self.assertEqual(after, self.data)
        with tempfile.TemporaryDirectory(prefix="hub-invalid-publisher-") as directory:
            source, wire = Path(directory)/"source.json", Path(directory)/"feed.tsv"
            source.write_text(json.dumps(self.data)); wire.write_bytes(b"stale")
            with mock.patch.object(publisher, "SOURCE", source), mock.patch.object(publisher, "TRANSPORT", wire):
                self.assertEqual(publisher.main(["--check"]), 1)
                self.assertEqual(wire.read_bytes(), b"stale")
                invalid = copy.deepcopy(self.data); invalid["tasks"] = []
                raw = json.dumps(invalid); source.write_text(raw)
                self.assertEqual(publisher.main(base), 1)
                self.assertEqual(source.read_text(), raw); self.assertEqual(wire.read_bytes(), b"stale")


class ProjectIntegrationTests(unittest.TestCase):
    def test_fixed_inert_feed_is_separate_from_install_and_release_authority(self):
        feed = (PARTS / "project_feed.c").read_text()
        self.assertIn('L"raw.githubusercontent.com"', feed)
        self.assertIn('project-hub/data/project-feed.tsv', feed)
        for forbidden in ("DownloadRawRepoFile(", "EnsureProbeRef(", "EnqueueTask(", "ShellExecuteW(", "TASK_INSTALL", "Authorization:", "TerminateThread("):
            self.assertNotIn(forbidden, feed)
        self.assertIn('WinHttpSetOption(request,WINHTTP_OPTION_REDIRECT_POLICY', feed)
        self.assertIn("status==200", feed)
        self.assertIn("used+read>HP_MAX_BYTES", feed)
        self.assertIn("if (!WinHttpReadData", feed)
        self.assertIn("if (!read) { ok=TRUE; break; }", feed)
        self.assertIn("GetTickCount64()-started>15000", feed)

    def test_branch_generation_atomic_publication_and_lifetime_are_checked(self):
        feed = (PARTS / "project_feed.c").read_text()
        self.assertIn("generation==g_hpGeneration && !strcmp(branch,g_hpBranch)", feed)
        self.assertLess(feed.index("HpCanAccept(g_hpFeed,candidate"), feed.index("g_hpFeed=candidate"))
        self.assertIn("HpParse(bytes,size,branch,candidate) && HpPublish", feed)
        stop = feed[feed.index("static BOOL HubProjectStop"):feed.index("static BOOL HpLocalLoad")]
        self.assertLess(stop.index("!=WAIT_OBJECT_0) return FALSE"), stop.index("CloseHandle(g_hpThread)"))
        entry = (PARTS / "branch_picker_entry.c").read_text()
        self.assertIn("if (HubProjectStop()) DeleteCriticalSection(&g_cs);", entry)
        self.assertIn("HubProjectPoll();", entry)
        self.assertIn("HubProjectWindowRefresh();", entry)

    def test_strip_is_fixed_above_cards_and_details_stay_out_of_main_view(self):
        renderer = (PARTS / "ui_renderer.c").read_text()
        strip = (PARTS / "project_strip.c").read_text()
        self.assertIn("int bodyTop = HubContentTop(w, dpi);", renderer)
        self.assertIn("int viewH = h - bodyTop - footerH;", renderer)
        self.assertIn("int startY = bodyTop + S(12, dpi)", renderer)
        self.assertIn("headerBottom = contentTop", renderer)
        self.assertIn("PaintProjectStrip(hdc, px, w, h, dpi)", renderer)
        self.assertNotIn("request.last", strip)
        self.assertNotIn("request.next", strip)
        self.assertIn("request.percent/100", strip)
        self.assertIn("Checkpoint old", strip)
        self.assertIn("HpBranchMatchesLocked()", strip)
        entry = (PARTS / "branch_picker_entry.c").read_text()
        self.assertIn("id == ID_PROJECT_UPDATES || id == ID_PROJECT_PLAN || id == ID_PROJECT_REQUEST", entry)
        self.assertIn("HubProjectOpen(hwnd, id == ID_PROJECT_UPDATES ? 0 : id == ID_PROJECT_PLAN ? 1 : 2)", entry)

    def test_local_edits_persist_only_after_success_and_requests_are_copy_only(self):
        ui = (PARTS / "project_window.c").read_text()
        commit = ui[ui.index("static BOOL HpCommitLocal"):ui.index("static void HpCopyRequest")]
        self.assertLess(commit.index("HpLocalSave(candidate)"), commit.index("g_hpLocal=*candidate"))
        self.assertIn("MB_YESNO|MB_DEFBUTTON2", ui)
        self.assertIn("HpDraftSelected()", ui)
        self.assertIn("SetClipboardData(CF_UNICODETEXT,memory)", ui)
        self.assertIn("Nothing was submitted automatically", ui)
        self.assertIn("Unknown", (PARTS / "project_strip.c").read_text())
        self.assertNotIn("Http", ui)
        self.assertNotIn("ShellExecute", ui)
        self.assertNotIn("L\"%S", ui)
        self.assertIn("HpW(task->title)", ui)
        self.assertIn("!strcmp(candidate->branch,g_hpBranch) && HpBranchMatchesLocked()", commit)
        self.assertIn("HpRemoveDraft(&candidate,selectedId)", ui)

    def test_filters_native_keyboard_and_independent_scroll_surfaces_are_present(self):
        ui = (PARTS / "project_window.c").read_text()
        for marker in ("HP_TAB_UPDATES", "HP_TAB_PLAN", "HP_TAB_REQUEST", "HpReleaseVisible", "HpTaskMatches", "CBN_SELCHANGE", "LBN_SELCHANGE", "ES_AUTOHSCROLL", "LBS_HASSTRINGS", "g_hpDetailScroll", "SB_THUMBTRACK", "VK_ESCAPE", "VK_CONTROL"):
            self.assertIn(marker, ui)
        root = (ROOT / "project-hub/src/project_hub.c").read_text()
        self.assertIn('#include "parts/project_feed.c"', root)
        self.assertIn('#include "parts/project_window.c"', root)
        build = (ROOT / "tools/build_windows.py").read_text()
        self.assertIn('ROOT / "project-hub" / "data" / "project-feed.tsv"', build)
        self.assertIn('91 RCDATA "../data/project-feed.tsv"', (ROOT / "project-hub/src/hub.rc").read_text())
        from tools import mutate
        self.assertIn("tests.test_hub_project", mutate.FULL_TESTS)
        self.assertIn('"test_hub_project.py"', (ROOT / "tools/check_all.py").read_text())
        self.assertIn('"tools/hub_project_feed.py", "--check"', (ROOT / "tools/check_all.py").read_text())


class ProjectTransportTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        compiler = shutil.which("cc") or shutil.which("gcc") or shutil.which("clang")
        if not compiler:
            raise unittest.SkipTest("portable C compiler unavailable")
        cls.temp = tempfile.TemporaryDirectory(prefix="hub-project-http-")
        cls.addClassCleanup(cls.temp.cleanup)
        folder = Path(cls.temp.name)
        source = (PARTS / "project_feed.c").read_text()
        subject = source[source.index("static BOOL HpFeedPath"):source.index("static DWORD WINAPI HpWorker")]
        (folder / "hub_project_http_subject.h").write_text(subject)
        cls.executable = folder / "http-replay"
        result = subprocess.run([compiler, "-std=c11", "-Wall", "-Wextra", "-Werror", "-I", str(folder),
                                 str(ROOT / "tests/native/hub_project_http.c"), "-o", str(cls.executable)],
                                capture_output=True, text=True, timeout=30)
        if result.returncode:
            raise AssertionError(result.stderr)

    def scenario(self, *scenarios):
        for scenario in scenarios:
            with self.subTest(scenario=scenario):
                result = subprocess.run([str(self.executable), str(scenario)], capture_output=True, text=True, timeout=10)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn(f"PASS project transport scenario {scenario}", result.stdout)

    def test_complete_split_and_exact_limit_bodies(self):
        self.scenario(0, 1, 15)

    def test_partial_error_over_limit_and_empty_are_not_complete(self):
        self.scenario(2, 3, 16)

    def test_http_error_rate_limit_and_header_failure_never_publish(self):
        self.scenario(4, 5, 13)

    def test_stop_deadline_and_redirect_policy_fail_closed(self):
        self.scenario(6, 7, 14)

    def test_open_connect_request_send_and_receive_failures_release_owners(self):
        self.scenario(8, 9, 10, 11, 12, 17, 18, 19, 20)


class ProjectWorkerTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        compiler = shutil.which("cc") or shutil.which("gcc") or shutil.which("clang")
        if not compiler:
            raise unittest.SkipTest("portable C compiler unavailable")
        cls.temp = tempfile.TemporaryDirectory(prefix="hub-project-worker-")
        cls.addClassCleanup(cls.temp.cleanup)
        folder = Path(cls.temp.name)
        source = (PARTS / "project_feed.c").read_text()
        subject = (source[source.index("static void HpNotify"):source.index("static BOOL HpFeedPath")] +
                   source[source.index("static DWORD WINAPI HpWorker"):source.index("static BOOL HpLocalLoad")])
        (folder / "hub_project_worker_subject.h").write_text(subject)
        data = data_source(); cls.bodies = []
        for name in ("original", "newer", "other"):
            if name == "newer":
                data["revision"] += 1
                data["request"]["last"] = "A reviewed later public checkpoint."
            if name == "other":
                data["branch"] = "arena/worker-other"
            path = folder / (name+".tsv"); path.write_bytes(publisher.compile_feed(data)); cls.bodies.append(str(path))
        cls.executable = folder / "worker-replay"
        result = subprocess.run([compiler, "-std=c11", "-Wall", "-Wextra", "-Werror", "-I", str(folder),
                                 str(ROOT / "tests/native/hub_project_worker.c"), "-o", str(cls.executable)],
                                capture_output=True, text=True, timeout=30)
        if result.returncode:
            raise AssertionError(result.stderr)

    def scenario(self, *scenarios):
        for scenario in scenarios:
            with self.subTest(scenario=scenario):
                result = subprocess.run([str(self.executable), str(scenario), *self.bodies], capture_output=True, text=True, timeout=10)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn(f"PASS project worker scenario {scenario}", result.stdout)

    def test_publication_owns_candidates_and_preserves_monotonic_last_good(self):
        self.scenario(0)

    def test_generation_branch_and_shutdown_reject_late_publication(self):
        self.scenario(1)

    def test_worker_promotes_embedded_cache_then_complete_network_snapshot(self):
        self.scenario(2)

    def test_worker_keeps_last_good_on_offline_partial_and_rollback(self):
        self.scenario(3, 4, 5, 14, 15)

    def test_inflight_old_branch_never_publishes_or_writes_new_branch_cache(self):
        self.scenario(6)

    def test_poll_refresh_and_unsupported_selection_do_not_keep_previous_branch(self):
        self.scenario(7)

    def test_worker_start_failure_closes_only_created_owners_and_reports_it(self):
        self.scenario(8, 9, 10)

    def test_shutdown_wait_failure_keeps_live_handles_and_model_owned(self):
        self.scenario(11, 12, 13)


class ProjectNativeRunnerTests(unittest.TestCase):
    def test_compile_only_and_missing_native_sentinel_are_not_native_passes(self):
        from tools import test_hub_project_windows as runner
        with tempfile.TemporaryDirectory(prefix="hub-native-runner-") as directory:
            output = Path(directory) / "compiled"
            good = SimpleNamespace(returncode=0, stdout="", stderr="")
            with mock.patch.object(runner.subprocess, "run", return_value=good) as execute:
                code = runner.main(["--compile-only", "--output", str(output)])
            self.assertEqual(code, 0); self.assertEqual(execute.call_count, 2)
            result = json.loads((output / "hub-project-windows.json").read_text())
            self.assertTrue(result["compiled"]); self.assertFalse(result["native_windows"])
            self.assertEqual(result["scenarios"], 0)
            output = Path(directory) / "missing-sentinel"
            with mock.patch.object(runner, "os", SimpleNamespace(name="nt")), mock.patch.object(runner.subprocess, "run", return_value=good):
                code = runner.main(["--output", str(output)])
            self.assertEqual(code, 1)
            result = json.loads((output / "hub-project-windows.json").read_text())
            self.assertFalse(result["native_windows"]); self.assertEqual(result["scenarios"], 0)

    def test_success_requires_exit_and_sentinel_and_ci_invokes_real_sdk_fixture(self):
        from tools import test_hub_project_windows as runner
        with tempfile.TemporaryDirectory(prefix="hub-native-runner-") as directory:
            good = SimpleNamespace(returncode=0, stdout=runner.SENTINEL+"\n", stderr="")
            with mock.patch.object(runner, "os", SimpleNamespace(name="nt")), mock.patch.object(runner.subprocess, "run", return_value=good):
                code = runner.main(["--output", str(Path(directory) / "native")])
            self.assertEqual(code, 0)
            result = json.loads((Path(directory) / "native/hub-project-windows.json").read_text())
            self.assertTrue(result["native_windows"]); self.assertEqual(result["scenarios"], 20)
            self.assertFalse(result["installed_visual_acceptance"])
        live = (ROOT / ".github/workflows/ci.yml").read_bytes()
        self.assertEqual(live, (ROOT / "docs/ci/ci.yml").read_bytes())
        self.assertIn(b"python tools/test_hub_project_windows.py --output $projectOutput", live)
        fixture = (ROOT / "tests/native/hub_project_windows.c").read_text()
        for forbidden in ("InitAllPaths();", "HubProjectStart();", "HpCopyRequest();", "EnqueueTask(", "OpenClipboard("):
            self.assertNotIn(forbidden, fixture)
        self.assertIn("!g_hpThread && !g_hpWake && !g_hpStop", fixture)
        self.assertIn("!HpCommitLocal(&local)", fixture)


    def test_compile_errors_timeout_and_nonzero_fixture_cannot_claim_execution(self):
        from tools import test_hub_project_windows as runner
        good = SimpleNamespace(returncode=0, stdout="", stderr="")
        failed = SimpleNamespace(returncode=4, stdout=runner.SENTINEL, stderr="deliberate fixture refusal")
        for failure in (failed, subprocess.TimeoutExpired("fixture", 45), OSError("unavailable")):
            with tempfile.TemporaryDirectory(prefix="hub-native-failure-") as directory:
                output = Path(directory)/"result"
                with mock.patch.object(runner, "os", SimpleNamespace(name="nt")), mock.patch.object(runner.subprocess, "run", side_effect=[good, good, failure]):
                    self.assertNotEqual(runner.main(["--output", str(output)]), 0)
                result = json.loads((output/"hub-project-windows.json").read_text())
                self.assertTrue(result["compiled"]); self.assertFalse(result["native_windows"]); self.assertEqual(result["scenarios"], 0)
        with tempfile.TemporaryDirectory(prefix="hub-compile-failure-") as directory:
            output = Path(directory)/"result"
            with mock.patch.object(runner.subprocess, "run", return_value=failed) as execute:
                self.assertNotEqual(runner.main(["--compile-only", "--output", str(output)]), 0)
            result = json.loads((output/"hub-project-windows.json").read_text())
            self.assertFalse(result["compiled"]); self.assertFalse(result["native_windows"]); self.assertEqual(execute.call_count, 1)


if __name__ == "__main__":
    unittest.main()
