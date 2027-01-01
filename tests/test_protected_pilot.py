"""Protected Pilot security policy, pinned payload and non-privileged fixtures."""
from __future__ import annotations
import importlib.util
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
PART = ROOT / "project-hub/src/parts/protected_pilot.c"


def pe_resource(data: bytes, kind: int, name: int) -> bytes:
    """Read the real PE resource tree, not bytes belonging to an embedded EXE."""
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    if data[pe:pe+4] != b"PE\0\0":
        raise ValueError("not PE")
    optional = pe + 24
    directory = optional + (112 if struct.unpack_from("<H", data, optional)[0] == 0x20B else 96)
    rva, _ = struct.unpack_from("<II", data, directory + 16)
    sections = optional + struct.unpack_from("<H", data, pe + 20)[0]
    count = struct.unpack_from("<H", data, pe + 6)[0]

    def offset(address):
        for i in range(count):
            size, virtual, raw_size, raw = struct.unpack_from("<IIII", data, sections + i * 40 + 8)
            if virtual <= address < virtual + max(size, raw_size):
                return raw + address - virtual
        raise ValueError("unmapped resource RVA")

    base = offset(rva)

    def entries(relative):
        at = base + relative
        named, ids = struct.unpack_from("<HH", data, at + 12)
        return [struct.unpack_from("<II", data, at + 16 + 8*i) for i in range(named+ids)]

    relative = 0
    for desired in (kind, name):
        found = [child for ident, child in entries(relative) if ident == desired]
        if len(found) != 1 or not found[0] & 0x80000000:
            raise ValueError("resource not uniquely present")
        relative = found[0] & 0x7FFFFFFF
    leaves = entries(relative)
    if len(leaves) != 1 or leaves[0][1] & 0x80000000:
        raise ValueError("expected one language")
    address, size = struct.unpack_from("<II", data, base + leaves[0][1])
    start = offset(address)
    return data[start:start+size]


def production_function(source: str, name: str) -> str:
    """Extract the unchanged production body; the fixture supplies only I/O."""
    import re
    found = re.search(r"(?m)^static [^\n]*\b" + re.escape(name) + r"\(", source)
    if not found:
        raise ValueError(name)
    start = found.start()
    at = source.index("{", found.end())
    depth, quote, comment, escaped = 0, None, None, False
    i = at
    while i < len(source):
        char, following = source[i], source[i:i+2]
        if comment == "line":
            if char == "\n":
                comment = None
        elif comment == "block":
            if following == "*/":
                comment = None
                i += 1
        elif quote:
            if escaped:
                escaped = False
            elif char == "\\":
                escaped = True
            elif char == quote:
                quote = None
        elif following in ("//", "/*"):
            comment = "line" if following == "//" else "block"
            i += 1
        elif char in ("\"", "'"):
            quote = char
        elif char == "{":
            depth += 1
        elif char == "}":
            depth -= 1
            if depth == 0:
                return source[start:i+1] + "\n"
        i += 1
    raise ValueError("unterminated production function: " + name)


class ProtectedPilotTests(unittest.TestCase):
    def test_hub_embeds_exact_pilot_but_keeps_its_own_as_invoker_manifest(self):
        hub = (ROOT / "project-hub/ProjectHub.exe").read_bytes()
        self.assertIn('90 RCDATA "../../dns-pilot/DnsPilot.exe"', (ROOT / "project-hub/src/hub.rc").read_text())
        self.assertEqual(pe_resource(hub, 10, 90), (ROOT / "dns-pilot/DnsPilot.exe").read_bytes())
        self.assertEqual(pe_resource(hub, 24, 1), (ROOT / "project-hub/src/manifest.xml").read_bytes())
        self.assertIn(b'level="asInvoker" uiAccess="false"', pe_resource(hub, 24, 1))
        self.assertIn(b'level="requireAdministrator" uiAccess="false"',
                      pe_resource(pe_resource(hub, 10, 90), 24, 1))

    def test_pilot_dependency_closure_contains_only_system_imports_and_no_script_loader(self):
        import re
        compiler_tool = shutil.which("objdump")
        self.assertIsNotNone(compiler_tool)
        result = subprocess.run([compiler_tool, "-p", str(ROOT / "dns-pilot/DnsPilot.exe")],
                                capture_output=True, text=True, timeout=30)
        self.assertEqual(result.returncode, 0, result.stderr)
        imports = {name.lower() for name in re.findall(r"DLL Name:\s*(\S+)", result.stdout)}
        self.assertTrue(imports)
        system = {"kernel32.dll", "user32.dll", "gdi32.dll", "shell32.dll", "advapi32.dll",
                  "ws2_32.dll", "iphlpapi.dll", "winhttp.dll"}
        self.assertTrue(all(name in system or name.startswith("api-ms-win-crt-") for name in imports), imports)
        source = "\n".join(path.read_text() for path in sorted((ROOT / "dns-pilot/src").rglob("*.c")))
        self.assertEqual(source.count('LoadLibraryExW('), 1)
        self.assertIn('LoadLibraryExW(L"dwmapi.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32)', source)
        self.assertEqual(source.count('CreateProcessW('), 1)
        for forbidden in ('LoadLibraryW(', 'LoadLibraryA(', 'Engine.dll', 'PowerShell', 'cmd.exe',
                          'WinExec(', 'SetDllDirectory', 'AddDllDirectory', 'GetEnvironmentVariableW(L"PATH"'):
            self.assertNotIn(forbidden, source)

    def test_payload_dependency_is_built_before_hub_hash_or_compile(self):
        source = (ROOT / "tools/build_windows.py").read_text()
        hub = source[source.index('"hub":'):source.index('"btguard":')]
        self.assertIn('ROOT / "dns-pilot" / "DnsPilot.exe"', hub)
        main = source[source.index("def main()") :]
        self.assertLess(main.index('target[0] == "dnspilot"'), main.index("ThreadPoolExecutor"))
        self.assertIn('result = build_target(zig_py, env, *prerequisite, zig_ver, force)', main)
        self.assertIn('if result.startswith("FAIL"):\n        return 1', main)
        self.assertIn('targets = [target for target in targets if target is not prerequisite]', main)

    def test_production_acl_task_and_file_policy_with_mocked_os_io(self):
        compiler = shutil.which("gcc") or shutil.which("cc")
        self.assertIsNotNone(compiler, "native policy compiler required, not a skipped pass")
        names = ("PpDescriptorSafe", "PpHandleSafe", "PpBytesMatch", "PpDefinitionSafe", "PpNewDefinition")
        subject = "\n".join(production_function(PART.read_text(), name) for name in names)
        with tempfile.TemporaryDirectory(prefix="protected-pilot-policy-") as directory:
            directory = Path(directory)
            (directory / "protected_pilot_subject.h").write_text(subject)
            executable = directory / "policy"
            command = [compiler, "-std=c11", "-Wall", "-Wextra", "-Werror", "-I", str(directory),
                       str(ROOT / "tests/native/protected_pilot_policy.c"), "-o", str(executable)]
            built = subprocess.run(command, capture_output=True, text=True, timeout=30)
            self.assertEqual(built.returncode, 0, built.stderr)
            run = subprocess.run([str(executable)], capture_output=True, text=True, timeout=10)
            self.assertEqual(run.returncode, 0, run.stderr)
            self.assertIn("PASS protected Pilot production policies", run.stdout)

    def test_production_installer_launcher_and_job_lifetime_with_mocked_io(self):
        compiler = shutil.which("gcc") or shutil.which("cc")
        self.assertIsNotNone(compiler)
        names = ("PpConnect", "PpGetTask", "PpInstall", "PpLaunchWorker", "PpCancelLaunch", "PpStartLaunch", "PpPollLaunch", "PpRetargetLaunch")
        subject = "\n".join(production_function(PART.read_text(), name) for name in names)
        with tempfile.TemporaryDirectory(prefix="protected-pilot-lifetime-") as directory:
            directory = Path(directory)
            (directory / "protected_pilot_lifecycle_subject.h").write_text(subject)
            executable = directory / "lifetime"
            built = subprocess.run([compiler, "-std=c11", "-Wall", "-Wextra", "-Werror", "-I", str(directory),
                str(ROOT / "tests/native/protected_pilot_lifecycle.c"), "-o", str(executable)],
                capture_output=True, text=True, timeout=30)
            self.assertEqual(built.returncode, 0, built.stderr)
            run = subprocess.run([str(executable)], capture_output=True, text=True, timeout=10)
            self.assertEqual(run.returncode, 0, run.stderr)
            self.assertIn("PASS protected Pilot install/remove/launch/lifetime scenarios", run.stdout)

    def test_production_storage_pins_every_component_and_never_overwrites_existing_files(self):
        compiler = shutil.which("gcc") or shutil.which("cc")
        self.assertIsNotNone(compiler)
        names = ("PpClose", "PpLockDirectory", "PpPaths", "PpLockPayload", "PpWritePayload")
        subject = "\n".join(production_function(PART.read_text(), name) for name in names)
        with tempfile.TemporaryDirectory(prefix="protected-pilot-storage-") as directory:
            directory = Path(directory)
            (directory / "protected_pilot_storage_subject.h").write_text(subject)
            executable = directory / "storage"
            built = subprocess.run([compiler, "-std=c11", "-Wall", "-Wextra", "-Werror", "-I", str(directory),
                str(ROOT / "tests/native/protected_pilot_storage.c"), "-o", str(executable)],
                capture_output=True, text=True, timeout=30)
            self.assertEqual(built.returncode, 0, built.stderr)
            run = subprocess.run([str(executable)], capture_output=True, text=True, timeout=10)
            self.assertEqual(run.returncode, 0, run.stderr)
            self.assertIn("PASS protected Pilot production path/storage/pinning policies", run.stdout)

    def test_installer_is_explicit_same_user_native_mode_before_normal_hub_startup(self):
        source = PART.read_text()
        entry = (ROOT / "project-hub/src/parts/branch_picker_entry.c").read_text()
        entry = entry[entry.index("int WINAPI wWinMain") :]
        self.assertLess(entry.index("PpHandleCommandLine"), entry.index("CreateMutexW"))
        self.assertLess(entry.index("PpHandleCommandLine"), entry.index("InitAllPaths"))
        install = production_function(source, "PpInstall")
        self.assertIn('!PpIsElevated() || !PpIdentity(&p) || !approvedSid || wcscmp(approvedSid, p.sid)', install)
        self.assertLess(install.index("!PpIsElevated()"), install.index("PpPaths(&p, TRUE)"))
        self.assertLess(install.index("PpWritePayload"), install.index("ITaskFolder_RegisterTaskDefinition"))
        self.assertLess(install.index('PpTaskDescriptor(descriptor, p.userSid)'), install.index('ITaskFolder_RegisterTaskDefinition'))
        self.assertLess(install.index('PpTaskDescriptor(security.bstrVal, NULL)'), install.index('ITaskFolder_CreateFolder'))
        self.assertIn('TASK_CREATE_OR_UPDATE | TASK_DONT_ADD_PRINCIPAL_ACE | TASK_IGNORE_REGISTRATION_TRIGGERS', install)
        self.assertIn('user, password, TASK_LOGON_INTERACTIVE_TOKEN, security, &task', install)
        self.assertLess(install.index("IRegisteredTask_get_Definition(task, &readback)"), install.index("PpSetCookie(TRUE)"))
        self.assertIn('PpDefinitionSafe(readback, &p)', install)
        self.assertIn('PpTaskDescriptor(sddl, p.userSid)', install)
        self.assertIn('registered = SUCCEEDED(hr);', install)
        self.assertIn('if (registered && FAILED(hr)) (void)ITaskFolder_DeleteTask(folder, taskName, 0);', install)
        self.assertGreater(install.index('SysFreeString(taskName)'), install.index('if (registered && FAILED(hr))'))
        self.assertIn('argc == 3 && SUCCEEDED(init)', source)
        request = production_function(source, "PpRequestSetup")
        self.assertIn('MB_YESNO | MB_DEFBUTTON2', request)
        self.assertIn('launch.lpVerb = L"runas"; launch.lpFile = g_exePath;', request)
        for forbidden in ('IRegisteredTask_Run(', 'CreateProcess', 'PowerShell', 'cmd.exe', 'Download',
                          'TestsSuite-DnsPilot', 'schtasks', 'TASK_LOGON_SERVICE_ACCOUNT', 'TASK_LOGON_PASSWORD'):
            self.assertNotIn(forbidden, install)

    def test_protected_paths_are_immutable_locked_and_reparse_rejecting(self):
        source = PART.read_text()
        paths = production_function(source, "PpPaths")
        lock_dir = production_function(source, "PpLockDirectory")
        lock_file = production_function(source, "PpLockPayload")
        writer = production_function(source, "PpWritePayload")
        self.assertIn('CSIDL_PROGRAM_FILES', paths)
        self.assertIn('GetDriveTypeW(drive) != DRIVE_FIXED', paths)
        self.assertIn('for (size_t i = 3; i <= len; i++)', paths)
        self.assertIn('PpLockDirectory(p, partial, FALSE, TRUE)', paths)
        self.assertIn('PpLockDirectory(p, p->directory, create, FALSE)', paths)
        self.assertIn('L"%s\\\\%s", partial, hash', paths)
        self.assertIn('FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT', lock_dir)
        self.assertIn('PpHandleSafe(dir, TRUE, ancestor)', lock_dir)
        self.assertIn('PpHandleSafe(file, FALSE, FALSE)', lock_file)
        self.assertIn('PpBytesMatch(file, p->payload, p->size)', lock_file)
        for function in (lock_dir, lock_file):
            # comments may explain the denied sharing; actual argument must not grant it.
            self.assertNotIn('| FILE_SHARE_DELETE', function)
        self.assertIn('CREATE_NEW, FILE_ATTRIBUTE_NORMAL', writer)
        self.assertIn('written == p->size && FlushFileBuffers(file)', writer)
        self.assertNotIn('CREATE_ALWAYS', writer)
        self.assertNotIn('MOVEFILE_REPLACE', source)
        self.assertIn('O:BAG:BAD:P(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)(A;OICI;GRGX;;;BU)', source)

    def test_launch_revalidates_the_actual_task_payload_and_source_without_fallback(self):
        source = PART.read_text()
        worker = production_function(source, "PpLaunchWorker")
        for needle in ('!PpPaths(&p, FALSE) || !PpLockPayload(&p, p.image)',
                       'PpBytesMatch(source, p.payload, p.size)', 'PpGetTask(service, &p, &folder, &task)',
                       'IRegisteredTask_get_Definition(task, &definition)', 'PpDefinitionSafe(definition, &p)',
                       'InterlockedCompareExchange(&job->cancel, 0, 0)', 'IRegisteredTask_Run(task, empty, &running)',
                       'if (SUCCEEDED(hr) && !running) hr = E_FAIL;'):
            self.assertIn(needle, worker)
        self.assertLess(worker.index('PpDefinitionSafe'), worker.index('IRegisteredTask_Run'))
        self.assertIn('VariantInit(&empty)', worker)
        for forbidden in ('ShellExecute', 'runas', 'RegisterTask', 'Download', 'PpInstall', 'SetForeground', 'ShowWindow'):
            self.assertNotIn(forbidden, worker)
        task = production_function(source, "PpGetTask")
        self.assertIn('PpTaskDescriptor(sd, NULL)', task)
        self.assertIn('PpTaskDescriptor(sd, p->userSid)', task)
        definition = production_function(source, "PpDefinitionSafe")
        self.assertIn('count == 0', definition)
        self.assertIn('count == 1', definition)
        self.assertIn('PP_ARGUMENTS', definition)
        self.assertIn('#define PP_ARGUMENTS L"-ProtectedLaunch -Silent"', source)

    def test_async_job_lifecycle_ui_and_settings_remain_show_only(self):
        source = PART.read_text()
        activation = (ROOT / "project-hub/src/parts/app_activation.c").read_text()
        start = production_function(source, "PpStartLaunch")
        poll = production_function(source, "PpPollLaunch")
        self.assertIn('WaitForSingleObject(g_ppJob.thread, 0) != WAIT_OBJECT_0', start)
        self.assertIn('WaitForSingleObject(g_ppJob.thread, 0) != WAIT_OBJECT_0', poll)
        self.assertIn('g_ppJob.serial != serial', poll)
        self.assertIn('CloseHandle(g_ppJob.thread); g_ppJob.thread = NULL;', poll)
        self.assertIn('PpCancelLaunch();', activation)
        self.assertIn('prior.launching && PpRetargetLaunch(prior.serial, g_openRequest.serial)', activation)
        self.assertIn('if (!PpPollLaunch(g_openRequest.serial, &started, &error)) {', activation)
        self.assertIn('g_openRequest.protectedLaunch &&', activation)
        self.assertLess(activation.index('if (app) {', activation.index('static BOOL HubOpenApp')),
                        activation.index('PpConfigured()', activation.index('static BOOL HubOpenApp')))
        settings = (ROOT / 'project-hub/src/parts/settings_page.c').read_text()
        self.assertIn('if (id == IDS_PROTECTED_PILOT && code == BN_CLICKED) { PpShowSetupMenu(HubDialogOwner(hwnd)); return 0; }', settings)
        entry = (ROOT / 'dns-pilot/src/parts/ui.c').read_text()
        self.assertIn('if (!cmdLine || !wcsstr(cmdLine, L"-ProtectedLaunch")) EnsureAutostart();', entry)
        for forbidden in ('TerminateThread', 'TASK_LOGON_SERVICE_ACCOUNT', 'AdjustTokenPrivileges',
                          'HKEY_LOCAL_MACHINE', 'ExecutionPolicy', 'BlockInput', 'SetWindowsHookEx'):
            self.assertNotIn(forbidden, source)

    def test_native_windows_fixture_is_gated_and_never_installs_or_runs_a_task(self):
        tool = (ROOT / 'tools/test_protected_pilot_windows.py').read_text()
        fixture = (ROOT / 'tests/native/protected_pilot_windows.c').read_text()
        self.assertIn('os.name != "nt" and not args.compile_only', tool)
        self.assertIn('"installed_acceptance": False', tool)
        for forbidden in ('PpInstall(', 'PpLaunchWorker(', 'RegisterTaskDefinition(', 'IRegisteredTask_Run(',
                          'PpSetCookie(', 'PpRequestSetup(', 'PpPaths('):
            self.assertNotIn(forbidden, fixture)
        self.assertIn('PpNewDefinition(service, &p, &definition)', fixture)
        self.assertIn('PpDescriptorSafe(sd, user, ancestor, task)', fixture)
        self.assertNotIn('(A;;AD;;;AU)', fixture)
        self.assertIn('(unsigned long)FILE_ADD_SUBDIRECTORY', fixture)
        self.assertIn('(unsigned long)FILE_ADD_FILE', fixture)
        self.assertIn('g_descriptorParsed = FALSE;', fixture)
        self.assertIn('CHECK(g_descriptorParsed);', fixture)
        ci = (ROOT / '.github/workflows/ci.yml').read_text()
        self.assertIn('tools/test_protected_pilot_windows.py --output', ci)


if __name__ == '__main__':
    unittest.main()
