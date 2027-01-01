"""Single-window Hub shell. Fake-OS C and compile-only are not native UX proof."""
from pathlib import Path
import json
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
from tests.test_hub_controls import production_function

PARTS = ROOT / "project-hub/src/parts"


class ShellModelTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        compiler = shutil.which("cc") or shutil.which("clang") or shutil.which("gcc")
        if not compiler:
            raise RuntimeError("A portable C compiler is required; no skipped pass")
        cls.temp = tempfile.TemporaryDirectory(prefix="hub-shell-model-")
        cls.addClassCleanup(cls.temp.cleanup)
        cls.folder = Path(cls.temp.name)
        source = (PARTS / "shell_pages.c").read_text()
        names = ("HubDialogOwner", "HsClampOffset", "HsRevealOffset", "HsMinimum", "HsPageWindow",
                 "HsValidFocus", "HubShellSelect", "HubShellKey")
        (cls.folder / "hub_shell_subject.h").write_text("\n".join(production_function(source, name) for name in names))
        cls.executable = cls.folder / "shell"
        run = subprocess.run([compiler, "-std=c11", "-Os", "-Wall", "-Wextra", "-Werror", "-Wno-unused-function",
                              "-I", str(cls.folder), str(ROOT / "tests/native/hub_shell.c"), "-o", str(cls.executable)],
                             capture_output=True, text=True, timeout=30)
        if run.returncode:
            raise AssertionError(run.stdout + run.stderr)

    def run_case(self, case):
        run = subprocess.run([str(self.executable), case], capture_output=True, text=True, timeout=10)
        self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
        self.assertEqual(run.stdout.strip(), "PASS Hub shell " + case)
        self.assertFalse(run.stderr)

    def test_scroll_offsets_are_clamped_to_the_actual_viewport(self):
        self.run_case("clamp")

    def test_focus_reveal_preserves_visible_items_and_reaches_both_edges(self):
        self.run_case("reveal")

    def test_logical_minimums_scale_without_nested_controls_scrolling(self):
        self.run_case("dpi")

    def test_modal_owner_is_the_one_root_not_a_child_page(self):
        self.run_case("root")

    def test_navigation_reuses_pages_preserves_state_and_hides_only_the_previous_page(self):
        self.run_case("navigate")

    def test_focus_is_restored_and_stale_handles_fall_back_to_a_live_tabstop(self):
        self.run_case("focus")

    def test_invalid_disabled_and_failed_pages_never_replace_the_current_page(self):
        self.run_case("refuse")

    def test_global_shortcuts_work_from_children_and_cycle_in_both_directions(self):
        self.run_case("keys")

    def test_escape_first_cancels_drag_or_dropdown_then_navigates_home(self):
        self.run_case("escape")

    def test_keyboard_routing_refuses_modals_other_windows_and_unrelated_events(self):
        self.run_case("key-admission")


class ShellIntegrationTests(unittest.TestCase):
    def test_all_workspaces_are_our_own_child_pages_with_one_main_frame(self):
        for file, function in (("project_window.c", "HubProjectEnsure"), ("settings_page.c", "HubSettingsEnsure"),
                               ("control_workspace.c", "HubControlsEnsure")):
            source = (PARTS / file).read_text()
            body = production_function(source, function)
            with self.subTest(file=file):
                self.assertIn("CreateWindowExW(WS_EX_CONTROLPARENT", body)
                self.assertIn("WS_CHILD", body)
                self.assertIn("WS_CLIPCHILDREN", body)
                self.assertIn("WS_CLIPSIBLINGS", body)
                for forbidden in ("WS_OVERLAPPEDWINDOW", "WS_CAPTION", "SetForegroundWindow", "SetParent", "ApplyModernWindowFrame"):
                    self.assertNotIn(forbidden, body)
        for file, proc in (("project_window.c", "HpWindowProc"), ("settings_page.c", "SettingsWndProc"), ("control_workspace.c", "HcWndProc")):
            body = production_function((PARTS / file).read_text(), proc)
            self.assertNotIn("DestroyWindow(hwnd)", body)
            self.assertIn("HubShellSelect(HubDialogOwner(hwnd),HS_HOME)", body)
        entry = (PARTS / "branch_picker_entry.c").read_text()
        self.assertIn("WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN", entry)
        self.assertIn("ApplyModernWindowFrame(hwnd);", production_function(entry, "HubWndProc"))
        self.assertIn("HubShellInit(hwnd)", production_function(entry, "HubWndProc"))
        self.assertIn('"parts/shell_pages.c"', (ROOT / "project-hub/src/project_hub.c").read_text())

    def test_home_hit_testing_and_paint_are_not_active_beneath_another_page(self):
        source = (PARTS / "ui_renderer.c").read_text()
        hit = production_function(source, "HitTestButtons")
        self.assertIn("if (g_hsPage != HS_HOME) return 0", hit)
        self.assertLess(hit.index("if (g_hsPage != HS_HOME) return 0"), hit.index("g_projectBtns[i].rc"))
        paint = production_function(source, "PaintHubWindow")
        self.assertIn("if (g_hsPage == HS_HOME)", paint)
        self.assertLess(paint.index("if (g_hsPage == HS_HOME)"), paint.index("PaintProjectStrip("))
        self.assertIn("+ S(44 + 118, dpi)", production_function(source, "HubContentTop"))
        self.assertIn("headerH + S(44 + 10, dpi)", production_function(source, "ComputeLayout"))
        entry = production_function((PARTS / "branch_picker_entry.c").read_text(), "HubWndProc")
        self.assertIn("if (g_hsPage!=HS_HOME) return SendMessageW(g_hsViewport,msg,wp,lp)", entry)
        self.assertIn("if (g_hsPage!=HS_HOME) break;", entry)

    def test_tab_and_keyboard_wiring_is_accessible_reachable_and_modal_safe(self):
        source = (PARTS / "shell_pages.c").read_text()
        init = production_function(source, "HubShellInit")
        for required in ("WC_TABCONTROLW", "WS_TABSTOP", "TCIF_TEXT", 'L"Home"', 'L"Projects / reports"',
                         'L"App controls (partial)"', 'L"Settings"', "SetWindowSubclass(g_hsTabs,HsTabsProc"):
            self.assertIn(required, init)
        notify = production_function(source, "HubShellNotify")
        for required in ("header->hwndFrom!=g_hsTabs", "header->idFrom!=HS_NAV", "header->code!=TCN_SELCHANGE", "SetFocus(g_hsTabs)"):
            self.assertIn(required, notify)
        layout = production_function(source, "HubShellLayout")
        for required in ("HubHeaderHeight(r.right,dpi)", "HS_NAV_HEIGHT", "footer=S(42,dpi)", "available", "TabCtrl_SetItemSize", "HsViewportLayout()"):
            self.assertIn(required, layout)
        entry = (PARTS / "branch_picker_entry.c").read_text()
        loop = production_function(entry, "wWinMain")
        self.assertIn("IsDialogMessageW(g_hwnd,&msg)", loop)
        self.assertLess(loop.index("HubShellKey(&msg)"), loop.index("IsDialogMessageW(g_hwnd,&msg)"))
        self.assertIn("IsChild(g_hwnd,msg.hwnd)", loop)
        self.assertIn("HsFocusVisible(); continue", loop)
        self.assertIn("HubShellNotify(lp)", production_function(entry, "HubWndProc"))
        self.assertIn("HubShellDrawTab((const DRAWITEMSTRUCT *)lp)", production_function(entry, "HubWndProc"))
        parent = production_function(source, "HubShellPageParent")
        self.assertIn("IsWindowEnabled(root) && HubShellInit(root)", parent)
        self.assertIn("hwnd = HubDialogOwner(hwnd)", production_function(entry, "PromptTextInput"))
        project = (PARTS / "project_window.c").read_text()
        self.assertIn("PromptTextInput(HubDialogOwner(g_hpWindow)", project)
        self.assertIn("MessageBoxW(HubDialogOwner(g_hpWindow)", project)

    def test_resize_dpi_scroll_focus_and_teardown_have_one_position_owner(self):
        source = (PARTS / "shell_pages.c").read_text()
        layout = production_function(source, "HsViewportLayout")
        for required in ("g_hsLayoutBusy", "pass<3", "SB_HORZ", "SB_VERT", "SIF_RANGE|SIF_PAGE|SIF_POS",
                         "HsPlace(page,-state->x,-state->y,canvasW,canvasH)"):
            self.assertIn(required, layout)
        place = production_function(source, "HsPlace")
        self.assertIn("EqualRect(&current,&wanted)", place)
        self.assertLess(place.index("EqualRect"), place.index("MoveWindow"))
        self.assertIn("HsCloseDropdowns(previous)", production_function(source, "HubShellSelect"))
        self.assertIn("CB_SHOWDROPDOWN,FALSE", production_function(source, "HsCloseCombo"))
        reveal = production_function(source, "HsFocusVisible")
        for required in ("IsChild(page,focus)", "int x=HsRevealOffset", "int y=HsRevealOffset", "HcFocusVisible()", "SetScrollInfo", "HsViewportLayout()"):
            self.assertIn(required, reveal)
        dpi = production_function(source, "HubShellDpi")
        for required in ("HpWindowFonts", "HpLayout", "HcFonts", "HcLayout", "HubSettingsLayout", "HubShellLayout", "HsFocusVisible"):
            self.assertIn(required, dpi)
        entry = production_function((PARTS / "branch_picker_entry.c").read_text(), "HubWndProc")
        self.assertIn("HubShellDpi(hwnd)", entry)
        self.assertIn("HubShellLayout(hwnd)", entry)
        self.assertIn("min(S(720, dpi),work.right-work.left)", entry)
        shutdown = production_function(source, "HubShellShutdown")
        self.assertIn("DestroyWindow(g_hsViewport)", shutdown)
        self.assertIn("ZeroMemory(g_hsPages", shutdown)
        self.assertLess(entry.index("HubControlsShutdown()"), entry.index("HubShellShutdown()"))
        self.assertNotIn("DestroyWindow(g_hpWindow)", production_function((PARTS / "project_window.c").read_text(), "HubProjectKey"))

    def test_revisiting_the_project_page_does_not_reset_filters_details_or_local_edits(self):
        source = (PARTS / "shell_pages.c").read_text()
        select = production_function(source, "HubShellSelect")
        self.assertIn("page==HS_PROJECTS && !g_hpWindow", select)
        self.assertNotIn("HpSetPage", select)
        ensure = production_function((PARTS / "project_window.c").read_text(), "HubProjectEnsure")
        self.assertIn("if (g_hpPage!=page) HpSetPage(page)", ensure)
        settings = (PARTS / "settings_page.c").read_text()
        layout = production_function(settings, "HubSettingsLayout")
        for required in ("g_setGeometryCount", "MoveWindow", "WM_SETFONT"):
            self.assertIn(required, layout)
        for forbidden in ("BM_SETCHECK", "CB_SETCURSEL", "Apply", "WritePrivateProfile"):
            self.assertNotIn(forbidden, layout)
        self.assertIn("g_setGeometryCount=0", production_function(settings, "SettingsWndProc"))

    def test_the_shell_is_not_a_private_writer_engine_launcher_or_claim_of_full_integration(self):
        source = (PARTS / "shell_pages.c").read_text()
        for forbidden in ("ShellExecute", "CreateProcess", "CreateThread", "WritePrivateProfile", "NotesReceipt", "OutboxAdd", "StartTest", "runas", "SendInput", "SetParent("):
            self.assertNotIn(forbidden, source)
        poll = production_function((PARTS / "control_workspace.c").read_text(), "HubControlsPoll")
        self.assertIn("!IsWindowVisible(g_hcWindow)", poll)
        ensure = production_function((PARTS / "control_workspace.c").read_text(), "HubControlsEnsure")
        self.assertNotIn("HcRequest", ensure)
        self.assertIn("migration in progress", ensure)
        self.assertIn('L"App controls (partial)"', source)
        from tools import check_all, mutate
        self.assertIn("test_hub_shell.py", check_all.TESTS)
        self.assertIn("tests.test_hub_shell", mutate.FULL_TESTS)


class ShellNativeRunnerTests(unittest.TestCase):
    def run_runner(self, arguments, outcomes, native=True):
        from tools import test_hub_shell_windows as runner
        with mock.patch.object(runner, "native_platform", return_value=native), \
                mock.patch.object(runner.subprocess, "run", side_effect=outcomes) as run:
            code = runner.main(arguments)
        output = Path(arguments[arguments.index("--output") + 1])
        return code, json.loads((output / "hub-shell-windows.json").read_text()), run.call_count

    def test_compile_only_never_claims_executed_scenarios(self):
        good = SimpleNamespace(returncode=0, stdout="", stderr="")
        with tempfile.TemporaryDirectory() as name:
            code, result, calls = self.run_runner(["--compile-only", "--output", str(Path(name) / "compile")], [good, good], False)
            self.assertEqual((code, calls), (0, 2))
            self.assertTrue(result["compiled"])
            self.assertFalse(result["native_windows"])
            self.assertEqual(result["scenarios"], 0)

    def test_native_success_requires_exact_sentinel_empty_stderr_and_zero_exit(self):
        from tools import test_hub_shell_windows as runner
        good = SimpleNamespace(returncode=0, stdout="", stderr="")
        cases = [(0, runner.SENTINEL + "\n", "", True), (0, "", "", False),
                 (0, runner.SENTINEL + " extra", "", False), (0, runner.SENTINEL, "error", False),
                 (7, runner.SENTINEL, "", False)]
        with tempfile.TemporaryDirectory() as name:
            for i, (status, stdout, stderr, accepted) in enumerate(cases):
                with self.subTest(i=i):
                    code, result, calls = self.run_runner(["--output", str(Path(name) / str(i))], [good, good, SimpleNamespace(returncode=status, stdout=stdout, stderr=stderr)])
                    self.assertEqual((code, calls), (0 if accepted else 1, 3))
                    self.assertEqual(result["native_windows"], accepted)
                    self.assertEqual(result["scenarios"], 20 if accepted else 0)
                    self.assertFalse(result["installed_acceptance"])
                    for field in ("installed_app_operations", "network_requests", "device_changes", "elevation_requests"):
                        self.assertEqual(result[field], 0)

    def test_build_infrastructure_and_wrong_platform_cannot_pass(self):
        from tools import test_hub_shell_windows as runner
        good = SimpleNamespace(returncode=0, stdout="", stderr="")
        bad = SimpleNamespace(returncode=2, stdout="", stderr="compiler error")
        with tempfile.TemporaryDirectory() as name:
            outcomes = ([bad], [good, bad], [good, good, OSError("unavailable")], [good, good, subprocess.TimeoutExpired("fixture", 45)])
            for i, outcome in enumerate(outcomes):
                code, result, _ = self.run_runner(["--output", str(Path(name) / str(i))], outcome)
                self.assertNotEqual(code, 0)
                self.assertFalse(result["native_windows"])
                self.assertEqual(result["scenarios"], 0)
                self.assertNotEqual(result["exit_code"], 0)
            output = Path(name) / "wrong-os"
            with mock.patch.object(runner, "native_platform", return_value=False), self.assertRaises(SystemExit):
                runner.main(["--output", str(output)])
            self.assertFalse(output.exists())

    def test_windows_ci_executes_the_isolated_fixture_and_retains_its_evidence(self):
        live = (ROOT / ".github/workflows/ci.yml").read_bytes()
        self.assertEqual(live, (ROOT / "docs/ci/ci.yml").read_bytes())
        self.assertIn(b"python tools/test_hub_shell_windows.py --output $shellOutput\n", live)
        self.assertIn(b'Report-IsolatedFixtureFailure "Hub single-window shell" $shellOutput', live)
        self.assertIn(b"/hub-shell-windows.json", live)
        fixture = (ROOT / "tests/native/hub_shell_windows.c").read_text()
        for forbidden in ("InitAllPaths();", "HubProjectStart();", "HubControlsPoll();", "EnqueueTask(", "HcRequest(", "ShellExecuteW("):
            self.assertNotIn(forbidden, fixture)
        for required in ("scenarios==20", "HubShellKey(&message)", "EnableWindow(g_hwnd,FALSE)", "HsOneRoot", "HubShellDpi", "HsFocusVisible", "HsCountTop", "HpCommitLocal"):
            self.assertIn(required, fixture)
        self.assertIn("FAIL Hub shell fixture L%d:", fixture)


if __name__ == "__main__":
    unittest.main()
