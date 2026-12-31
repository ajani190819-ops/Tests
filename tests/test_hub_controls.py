"""Hub v3 production ABI, state machines, owner dispatch and integration.
Portable/fake-OS executions are not installed Windows/device/network acceptance.
"""
from pathlib import Path
import json
import re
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
from tests.test_protected_pilot import production_function as _production_function


def production_function(source, name):
    # The older shared extractor accepts static definitions, but also matches
    # forward declarations. Remove declarations, never alter a compiled body.
    source = re.sub(r"(?m)^static [^\n{}]*\);[ \t]*\n", "", source)
    if name == "wWinMain":
        source = source.replace("\nint WINAPI wWinMain(", "\nstatic int WINAPI wWinMain(")
    return _production_function(source, name)


class ControlModelTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        compiler = shutil.which("cc") or shutil.which("gcc") or shutil.which("clang")
        if not compiler:
            raise RuntimeError("A portable C compiler is required; no skipped pass")
        cls.temp = tempfile.TemporaryDirectory(prefix="hub-controls-")
        cls.addClassCleanup(cls.temp.cleanup)
        cls.folder = Path(cls.temp.name)
        transport = (ROOT / "shared/win32/suite_control.h").read_text()
        server = transport.index("typedef struct {", transport.index("#ifdef SC_SERVER"))
        server_end = transport.index("} ScServer;", server) + len("} ScServer;")
        client = transport.index("enum { SC_IO_IDLE", transport.index("#ifdef SC_CLIENT"))
        client_end = transport.index("} ScClient;", client) + len("} ScClient;")
        callbacks = "\n".join(line for line in transport.splitlines() if line.startswith("typedef ") and "(*Sc" in line)
        (cls.folder / "control_transport_types.h").write_text(transport[server:server_end] + "\n" + callbacks + "\n" + transport[client:client_end])
        names = ("ScServerDisconnect", "ScServerPoll", "ScClientFinish", "ScClientCancel", "ScClientBegin", "ScClientPoll")
        (cls.folder / "control_transport_subject.h").write_text("static void ScSnapshotInit(ScSnapshot *,uint32_t);\n" + "\n".join(production_function(transport, name) for name in names))
        workspace = (ROOT / "project-hub/src/parts/control_workspace.c").read_text()
        (cls.folder / "control_workspace_subject.h").write_text("\n".join(production_function(workspace, name) for name in ("HcSequence", "HcSnapshotAge", "HcNumber", "HcRequest")))
        cls.executables = {}
        for kind in ("model", "transport", "workspace"):
            exe = cls.folder / kind
            built = subprocess.run([compiler, "-std=c11", "-Os", "-Wall", "-Wextra", "-Werror", "-Wno-unused-function",
                                    "-I", str(cls.folder), str(ROOT / f"tests/native/hub_controls_{kind}.c"), "-o", str(exe)],
                                   capture_output=True, text=True, timeout=30)
            if built.returncode:
                raise AssertionError(built.stdout + built.stderr)
            cls.executables[kind] = exe

    def run_case(self, kind, *cases):
        for case in cases:
            with self.subTest(case=case):
                run = subprocess.run([str(self.executables[kind]), case], capture_output=True, text=True, timeout=10)
                self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
                self.assertEqual(run.stdout.strip(), f"PASS Hub controls {kind} {case}")
                self.assertFalse(run.stderr)

    def test_fixed_bounded_wire_layout_and_complete_audio_capacity(self):
        self.run_case("model", "layout")

    def test_read_is_parameterless_and_requires_an_authorized_peer(self):
        self.run_case("model", "read", "identity")

    def test_deadline_rejects_expired_and_excessive_future_requests(self):
        self.run_case("model", "deadline")
        self.run_case("transport", "server-timeout")

    def test_dns_mutations_require_the_verified_elevated_same_image_helper(self):
        self.run_case("model", "dns-authority", "dns-interval")

    def test_stale_generation_row_and_nonempty_text_never_dispatch(self):
        self.run_case("model", "stale")
        self.run_case("transport", "server-failures")

    def test_lighting_exact_master_output_speed_and_exported_effect_choices(self):
        self.run_case("model", "lighting")

    def test_audio_endpoint_session_ranges_and_unavailable_controls(self):
        self.run_case("model", "audio")

    def test_weather_saved_place_only_and_no_private_notes_composer_api(self):
        self.run_case("model", "weather-private")

    def test_reply_bounds_identity_duplicate_rows_reserved_and_utf8(self):
        self.run_case("model", "reply", "utf8")

    def test_monotonic_replay_gate_survives_more_than_a_ring_of_commands(self):
        self.run_case("transport", "replay", "lost-reply")

    def test_cancel_waits_for_os_completion_before_reusing_owned_buffers(self):
        self.run_case("transport", "cancel", "client-owned")

    def test_client_identity_length_mismatches_and_late_completion_fail_closed(self):
        self.run_case("transport", "client-identity", "client-reject")

    def test_hub_uses_only_explicit_fixed_dns_helper_and_preserves_origin_through_uac(self):
        self.run_case("workspace", "dns-helper", "uac-cancel", "uac-reentry")

    def test_hub_builds_absolute_owner_commands_without_launch_or_restart_side_effects(self):
        self.run_case("workspace", "command", "no-start", "lost-delivery", "reject-intent")

    def test_hub_exact_number_validation_and_sequences_are_monotonic(self):
        self.run_case("workspace", "numbers", "snapshot-age")


class ControlOwnerTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        compiler = shutil.which("cc") or shutil.which("gcc") or shutil.which("clang")
        if not compiler:
            raise RuntimeError("A portable C compiler is required")
        cls.temp = tempfile.TemporaryDirectory(prefix="hub-control-owners-")
        cls.addClassCleanup(cls.temp.cleanup)
        cls.executables = {}
        configs = {
            "lighting": ("keyboard-lighting", ("ControlEffectAllowed", "ControlInputsNativeOnly", "ControlGeneration", "ControlRead", "ControlRun")),
            "dns": ("dns-pilot", ("DnsControlGeneration", "ControlRead", "ControlRun")),
            "audio": ("audio-switcher", ("AudioControlGeneration", "ControlRead", "ControlRun")),
            "weather": ("weather-radar", ("ControlGeneration", "ControlRead", "ControlRun")),
        }
        for owner, (app, names) in configs.items():
            folder = Path(cls.temp.name) / owner
            folder.mkdir()
            source = (ROOT / app / "src/parts/hub_controls.c").read_text()
            globals_text = ""
            if owner == "audio":
                start = source.index("static wchar_t g_controlAudioIds")
                end = source.index("static uint64_t AudioControlGeneration")
                globals_text = source[start:end]
            (folder / "control_owner_subject.h").write_text(globals_text + "\n" + "\n".join(production_function(source, name) for name in names))
            exe = folder / owner
            built = subprocess.run([compiler, "-std=c11", "-Os", "-Wall", "-Wextra", "-Werror", "-Wno-unused-function", "-Wno-unused-variable",
                                    "-DTEST_" + owner.upper(), "-I", str(folder),
                                    str(ROOT / "tests/native/hub_controls_owners.c"), "-lm", "-o", str(exe)], capture_output=True, text=True, timeout=30)
            if built.returncode:
                raise AssertionError(owner + ": " + built.stdout + built.stderr)
            cls.executables[owner] = exe

    def run_owner(self, owner, *cases):
        for case in cases:
            with self.subTest(owner=owner, case=case):
                result = subprocess.run([str(self.executables[owner]), case], capture_output=True, text=True, timeout=10)
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                self.assertEqual(result.stdout.strip(), "PASS Hub control owner " + case)
                self.assertFalse(result.stderr)

    def test_lighting_preserves_exact_master_and_reports_publish_failure_without_rollback_claim(self):
        self.run_owner("lighting", "master")

    def test_lighting_scoped_groups_native_link_and_input_effect_refusal(self):
        self.run_owner("lighting", "groups", "stale-pending", "inputs-native-only")

    def test_dns_uses_single_live_settings_controller_and_requires_elevated_owner(self):
        self.run_owner("dns", "settings", "work")

    def test_audio_exact_session_instances_reject_recycled_rows_even_with_same_pid_name(self):
        self.run_owner("audio", "identity")

    def test_audio_remembers_only_success_with_current_mute_level_and_partial_switch_refresh(self):
        self.run_owner("audio", "levels", "outputs")

    def test_weather_selection_refresh_and_missing_point_data_are_not_regional_odds(self):
        self.run_owner("weather", "places", "odds")


class ControlNativeRunnerTests(unittest.TestCase):
    def run_runner(self, argv, outcomes, *, native=True):
        from tools import test_hub_controls_windows as runner
        with mock.patch.object(runner, "native_platform", return_value=native), \
             mock.patch.object(runner.subprocess, "run", side_effect=outcomes) as execute, \
             mock.patch.object(runner.shutil, "copy2"):
            code = runner.main(argv)
        output = Path(argv[argv.index("--output")+1])
        return code, json.loads((output/"hub-controls-windows.json").read_text()), execute.call_count

    def test_compile_only_is_never_native_execution(self):
        good = SimpleNamespace(returncode=0, stdout="", stderr="")
        with tempfile.TemporaryDirectory() as td:
            code, result, calls = self.run_runner(["--compile-only", "--output", str(Path(td)/"compiled")], [good, good], native=False)
        self.assertEqual((code, calls), (0, 2))
        self.assertTrue(result["compiled"])
        self.assertFalse(result["native_windows"])
        self.assertEqual(result["scenarios"], 0)
        self.assertFalse(result["installed_acceptance"])

    def test_success_requires_exact_sentinel_empty_stderr_and_zero_exit(self):
        from tools import test_hub_controls_windows as runner
        good = SimpleNamespace(returncode=0, stdout="", stderr="")
        cases = [(0, runner.SENTINEL+"\n", "", True), (0, "", "", False),
                 (0, runner.SENTINEL+" extra", "", False), (0, runner.SENTINEL, "error", False),
                 (4, runner.SENTINEL, "", False)]
        with tempfile.TemporaryDirectory() as td:
            for i, (status, stdout, stderr, accepted) in enumerate(cases):
                with self.subTest(i=i):
                    code, result, calls = self.run_runner(["--output", str(Path(td)/str(i))], [good, good, SimpleNamespace(returncode=status, stdout=stdout, stderr=stderr)])
                    self.assertEqual(code, 0 if accepted else 1)
                    self.assertEqual(calls, 3)
                    self.assertEqual(result["native_windows"], accepted)
                    self.assertEqual(result["scenarios"], 20 if accepted else 0)
                    for boundary in ("installed_app_operations", "network_requests", "device_changes", "elevation_requests"):
                        self.assertEqual(result[boundary], 0)
                    self.assertFalse(result["installed_acceptance"])

    def test_compile_errors_missing_os_and_infrastructure_never_count_as_cases(self):
        from tools import test_hub_controls_windows as runner
        good = SimpleNamespace(returncode=0, stdout="", stderr="")
        failure = SimpleNamespace(returncode=3, stdout="", stderr="deliberate compiler failure")
        with tempfile.TemporaryDirectory() as td:
            for i, outcomes in enumerate(([failure], [good, failure], [good, good, OSError("fixture unavailable")],
                                          [good, good, subprocess.TimeoutExpired("fixture", 30)])):
                code, result, _ = self.run_runner(["--output", str(Path(td)/str(i))], outcomes)
                self.assertNotEqual(code, 0)
                self.assertFalse(result["native_windows"])
                self.assertEqual(result["scenarios"], 0)
                self.assertNotEqual(result["exit_code"], 0)
            output = Path(td)/"wrong-os"
            with mock.patch.object(runner, "native_platform", return_value=False), self.assertRaises(SystemExit):
                runner.main(["--output", str(output)])
            self.assertFalse(output.exists())

    def test_real_windows_ci_invokes_the_isolated_fixture_and_retains_logs(self):
        live = (ROOT/".github/workflows/ci.yml").read_bytes()
        self.assertEqual(live, (ROOT/"docs/ci/ci.yml").read_bytes())
        self.assertIn(b"python tools/test_hub_controls_windows.py --output $controlsOutput\n", live)
        self.assertIn(b'Report-IsolatedFixtureFailure "Hub v3 controls" $controlsOutput', live)
        self.assertIn(b"/hub-controls-windows.json", live)
        fixture = (ROOT/"tests/native/hub_controls_windows.c").read_text()
        for forbidden in ("InitAllPaths();", "HcRequest(", "HubControlsPoll();", "EnqueueTask(", "ShellExecute("):
            self.assertNotIn(forbidden, fixture)
        self.assertIn("ScServerPoll(&server,fixtureRead,fixtureRun)", fixture)
        self.assertIn("HubControlsOpen(owner)", fixture)
        # Hidden native controls may retain WS_DISABLED=false. Selection and
        # visibility, not that unrelated flag, define this unavailable action.
        self.assertIn("HcRow()==NULL && !IsWindowVisible(HcField(HC_SET))", fixture)
        self.assertIn("FAIL Hub v3 fixture L%d:", fixture)
        drain = production_function(fixture, "fixtureReady")
        self.assertEqual(drain.count("ScServerPoll(&server,fixtureRead,fixtureRun)"), 2)
        self.assertIn("GetTickCount64()<end", drain)
        self.assertIn("Sleep(5)", drain)
        trip = production_function(fixture, "fixtureRoundTrip")
        self.assertLess(trip.index("fixtureReady()"), trip.index("ScClientBegin"))
        self.assertIn("return fixtureReady()", trip)
        self.assertIn("SWP_NOSENDCHANGING", fixture)
        self.assertIn("small.right<S(784,dpi) && small.bottom<S(560,dpi)", fixture)
        self.assertIn("scenarios==20", fixture)


class ControlIntegrationTests(unittest.TestCase):
    def test_local_acl_and_peer_verification_are_real_os_checks_not_message_flags(self):
        source = (ROOT / "shared/win32/suite_control.h").read_text()
        peer = production_function(source, "ScPeerProcess")
        for required in ("GetNamedPipeClientProcessId", "GetNamedPipeServerProcessId", "OpenProcess(",
                         "QueryFullProcessImageNameW", "TokenUser", "EqualSid", "TokenSessionId", "session==ownSession",
                         "TokenIntegrityLevel", "SECURITY_MANDATORY_MEDIUM_RID", "TokenIsAppContainer", "!container",
                         "ScFullEqual(image,expectedImage)", "ScFullEqual(image,self)", "TokenElevation", "elevation.TokenIsElevated"):
            self.assertIn(required, peer)
        create = production_function(source, "ScServerOpen")
        for required in ("ConvertSidToStringSidW", "D:P(A;;GRGW;;;%s)", "S:(ML;;NW;;;ME)",
                         "PIPE_REJECT_REMOTE_CLIENTS", "FILE_FLAG_FIRST_PIPE_INSTANCE", "PIPE_NOWAIT",
                         "app!=SC_DNS", "!elevation.TokenIsElevated"):
            self.assertIn(required, create)
        self.assertNotIn("WD)", create)
        begin = production_function(source, "ScClientBegin")
        self.assertLess(begin.index("ScPeerProcess"), begin.index("WriteFile"))
        self.assertIn("ScProcessSession(c->peer)!=request->session", begin)
        self.assertIn("SECURITY_IDENTIFICATION", begin)
        server = production_function(source, "ScServerPoll")
        self.assertLess(server.index("ScPeerProcess"), server.index("ReadFile"))
        self.assertLess(server.index("ScPolicy"), server.index("status=run("))
        self.assertLess(server.index("ScTimely"), server.index("status=run("))
        self.assertLess(server.index("lastSequence=s->request.sequence"), server.index("status=run("))
        self.assertIn("s->replied=1", server)
        self.assertNotIn("FlushFileBuffers", source)

    def test_owning_apps_poll_on_ui_timers_and_close_the_adapter_before_teardown(self):
        for app, part, proc in (("dns-pilot", "ui", "WndProc"), ("keyboard-lighting", "picker_window_entry", "KblWndProc"),
                                ("audio-switcher", "ui_reconcile", "WndProc"), ("weather-radar", "ui", "WndProc")):
            with self.subTest(app=app):
                text = (ROOT / f"{app}/src/parts/{part}.c").read_text()
                # Audio and Weather use their existing named WndProc variants.
                if app in ("audio-switcher", "weather-radar"):
                    proc = re.search(r"LRESULT CALLBACK (\w+)\(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp\)", text).group(1)
                body = production_function(text, proc)
                self.assertIn("msg==WM_TIMER && wp==SC_TIMER", body)
                self.assertIn("ScServerPoll(&g_controlServer,ControlRead,ControlRun)", body)
                self.assertIn("SetTimer(hwnd,SC_TIMER,50,NULL)", body)
                close = body[body.index("case WM_DESTROY:"):]
                self.assertLess(close.index("ScServerClose"), close.index("PostQuitMessage"))
                self.assertIn("KillTimer(hwnd,SC_TIMER)", close)
        for app in ("agent-notes", "bluetooth-guard"):
            for path in (ROOT / app / "src").rglob("*.c"):
                self.assertNotIn("suite_control.h", path.read_text(), app)

    def test_helper_is_strict_fixed_purpose_and_exits_before_normal_startup(self):
        source = (ROOT / "dns-pilot/src/parts/hub_controls.c").read_text()
        helper = production_function(source, "DnsControlHelper")
        for required in ("argc==8", 'wcscmp(argv[1],L"--hub-control")', "digit>9", "UINT64_MAX-digit",
                         "!IsElevated()", "SC_PEER_ADMIN_APP", "ScCurrentImage(image)", "ScClientBegin", "ScClientPoll"):
            self.assertIn(required, helper)
        for forbidden in ("LoadConfig", "EnsureAutostart", "FindActiveAdapter", "StartTest", "CreateProcess", "ShellExecute"):
            self.assertNotIn(forbidden, helper)
        entry = production_function((ROOT / "dns-pilot/src/parts/ui.c").read_text(), "wWinMain")
        self.assertLess(entry.index("return DnsControlHelper()"), entry.index("CreateMutexW"))
        self.assertLess(entry.index("return DnsControlHelper()"), entry.index("LoadConfig()"))
        command = production_function((ROOT / "project-hub/src/parts/control_workspace.c").read_text(), "HcRequest")
        self.assertIn('launch.lpVerb=L"runas"', command)
        self.assertIn('launch.lpFile=image', command)
        self.assertIn('g_hcApp==0 && op!=SC_GET', command)
        self.assertNotIn('L"cmd', command)
        self.assertNotIn('L"powershell', command)

    def test_workspace_has_real_native_controls_no_second_engine_or_writer_and_preserves_lifecycle(self):
        source = (ROOT / "project-hub/src/parts/control_workspace.c").read_text()
        for required in ("HC_SET", "HC_MASTER_SET", "HC_EFFECT_SET", "HC_SPEED_SET", "HC_AUTO", "HC_INTERVAL_SET",
                         "HC_TEST", "HC_APPLY", "HC_REFRESH", "HC_SELECT", "ScClientBegin", "ScClientCancel", "g_hcSerial",
                         "HcImageAllowed", "ScFullEqual", "g_hcHelperSerial", "Outcome unknown", "SC_STALE",
                         "HcFocusVisible", "GetScrollInfo", "WS_HSCROLL|WS_VSCROLL", "HubControlsShutdown"):
            self.assertIn(required, source)
        for forbidden in ("WritePrivateProfile", "WriteFile(", "CreateThread(", "CoCreateInstance", "WinHttp",
                          "StartEngine(", "OutboxAdd", "CreateService", "ChangeWindowMessageFilter", "RegisterRawInput"):
            self.assertNotIn(forbidden, source)
        refresh = production_function(source, "HubControlsPoll")
        self.assertIn("g_hcIoSerial==g_hcSerial", refresh)
        self.assertIn("g_hcNextPoll", refresh)
        self.assertIn("g_hcSnapshotAt=GetTickCount64()", production_function(source, "HcAccept"))
        self.assertIn("HcSnapshotAge()", refresh)
        self.assertIn("SetWindowTextW(g_hcStamp,stamp)", refresh)
        self.assertLess(refresh.index("SetWindowTextW(g_hcStamp,stamp)"), refresh.index("HWND focus=GetFocus()"))
        self.assertIn("No live snapshot", production_function(source, "HcPage"))
        self.assertIn("g_hcStamp=g_hcSummary", production_function(source, "HcWndProc"))
        self.assertNotIn("SC_PRIMARY", refresh)
        self.assertNotIn("SC_APPLY", refresh)
        self.assertNotIn("SC_VALUE", refresh)
        self.assertIn("ScClientCancel", production_function(source, "HcPage"))
        self.assertIn("GetFocus()", production_function(source, "HcSetNumber"))
        router = (ROOT / "project-hub/src/parts/branch_picker_entry.c").read_text()
        self.assertIn("HubControlsOpen(hwnd)", router)
        self.assertIn("HubControlsPoll()", router)
        self.assertIn("if (wp == VK_F7) { HubControlsOpen(hwnd); return 0; }", production_function(router, "HubWndProc"))
        self.assertIn('L"App controls (F7)"', (ROOT / "project-hub/src/parts/ui_renderer.c").read_text())
        self.assertIn("IsDialogMessageW(g_hcWindow", router)
        root = (ROOT / "project-hub/src/project_hub.c").read_text()
        self.assertIn('"3.0.0"', root)
        self.assertIn('L"3.0.0"', root)
        self.assertIn('L"Local\\\\Tests_ProjectHub_SingleInstance_v2"', root)
        self.assertIn('L"Local\\\\Tests_ProjectHub_ShowWindow_v2"', root)
        self.assertIn("g_topBtns[5]", root)
        builds = (ROOT / "tools/build_windows.py").read_text()
        self.assertIn('for _control_consumer in ("hub", "kbl", "dnspilot", "audioswitcher", "weatherradar"):', builds)
        self.assertIn('"suite_control_model.h"', builds)
        self.assertIn('"suite_control.h"', builds)

    def test_privacy_privilege_input_and_host_limits_are_visible_not_faked(self):
        source = (ROOT / "project-hub/src/parts/control_workspace.c").read_text()
        for phrase in ("Queued is not Saved", "Saved is not Read", "no automatic retry", "Outcome unknown",
                       "No app is launched", "no guessed callback", "security-blocked Guard", "procedural effect"):
            self.assertIn(phrase.lower(), source.lower())
        self.assertIn("g_hcApp!=5 && g_hcApp<6", production_function(source, "HcUpdate"))
        lighting = (ROOT / "keyboard-lighting/src/parts/hub_controls.c").read_text()
        safe = production_function(lighting, "ControlEffectAllowed")
        for forbidden in ('"alive"', '"facetrack"', '"ambient"', '"vumeter"', '"spectrum"', '"beat"', '"pulsebass"'):
            self.assertNotIn(forbidden, safe)
        self.assertIn("ControlEffectAllowed(q->value-100)", production_function(lighting, "ControlRun"))
        weather = (ROOT / "weather-radar/src/parts/hub_controls.c").read_text()
        self.assertIn("EnsWindowProb", production_function(weather, "ControlRead"))
        self.assertIn("PlannerPointRainChance", production_function(weather, "ControlRead"))
        for forbidden in ("StartWindowsLocation", "Geolocator", "WinHttp", "CreateThread"):
            self.assertNotIn(forbidden, weather)


if __name__ == "__main__":
    unittest.main()
