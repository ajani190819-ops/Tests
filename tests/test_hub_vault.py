"""Real portable vault/restore code and PostgreSQL/HTTP boundaries.

Synthetic fixtures only; these checks do not certify the installed Windows UI,
DPAPI account recovery, clipboard behavior or live hardware.
"""
from __future__ import annotations
import json
import re
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))


class VaultNativeTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(cls.tmp.cleanup)
        cls.exe = Path(cls.tmp.name) / "vault"
        cc = shutil.which("cc") or shutil.which("clang")
        if not cc:
            raise AssertionError("Native C compiler required, never skipped")
        run = subprocess.run([cc, "-std=c11", "-O1", "-g", "-fsanitize=address,undefined", "-fno-omit-frame-pointer", "-fno-pie", "-no-pie",
                              "-Wall", "-Wextra", "-Werror", "-Wno-misleading-indentation",
                              "-Wno-unused-function", "-I", str(ROOT / "project-hub/src/parts"),
                              "-I", str(ROOT / "keyboard-lighting/src/parts"),
                              str(ROOT / "tests/native/hub_vault_harness.c"), "-lm", "-o", str(cls.exe)],
                             capture_output=True, text=True, timeout=45)
        if run.returncode:
            raise AssertionError(run.stdout + run.stderr)

    def run_scenario(self, name):
        run = subprocess.run([str(self.exe), name], capture_output=True, text=True, timeout=15)
        self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
        self.assertIn("PASS vault " + name, run.stdout)

    def test_settings_whitelist_roundtrips_all_twelve_states_and_refuses_unknown_or_corrupt_input(self):
        self.run_scenario("settings")

    def test_strict_private_key_history_pair_and_save_protocols(self):
        self.run_scenario("protocol")

    def test_colour_import_preserves_existing_entries_refuses_conflicts_and_capacity_atomically(self):
        self.run_scenario("colours")

    def test_actual_restore_transaction_refuses_stale_views_rolls_back_and_never_overwrites_intervening_edits(self):
        self.run_scenario("transaction")


class VaultAdapterTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory(); cls.addClassCleanup(cls.tmp.cleanup)
        cls.exe = Path(cls.tmp.name) / "adapters"
        settings = (ROOT / "project-hub/src/parts/settings_page.c").read_text()
        local = (ROOT / "project-hub/src/parts/vault_local.c").read_text()
        def function(source, name):
            import re
            start = re.search(r"^static [^\n]*\b" + name + r"\(", source, re.M).start()
            # Braces inside strings/comments preclude naive brace balancing;
            # these production definitions end at an unindented closing brace.
            end = source.index("\n}", start) + 2
            return source[start:end]
        prelude = r'''
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
typedef int BOOL;
typedef uint32_t DWORD;
#define TRUE 1
#define FALSE 0
#define MAX_PATH 260
#define ZeroMemory(p,n) memset(p,0,n)
#define _snprintf snprintf
typedef struct { int hold,balance,smooth; } HvSettings;
static const char *kSetModes[3]={"tap","latch","burst"};
'''
        structs = local[local.index("typedef struct {"):local.index("static BOOL HvPath")]
        json_functions = settings[settings.index("static BOOL JsonSpace"):settings.index("static int KeyboardSettingCurrent")]
        json_functions += settings[settings.index("static BOOL AddJsonEntry"):settings.index("static int SmoothCurrent")]
        subjects = "\n".join(function(local, name) for name in ["HvFreePlan", "HvJsonFileValid", "HvReadSettingsFiles", "HvSettingsFromPlan", "HvPrepareSettings"])
        stubs = r'''
static int failRead=-1,corrupt=-1;
static const char *panel="{\"Camera\":true,\"HeadTracking\":true,\"Mic\":true,\"Kbd\":{\"Equalise\":false,\"WhiteRed\":61,\"Swatches\":[\"#123456\"]},\"Bar\":{\"Equalise\":true,\"Map\":[7,2,9]},\"Smooth\":false,\"Unknown\":{\"keep\":42}}";
static const char *theme="{\"Camera\":false,\"Kbd\":{\"Equalise\":true},\"Bar\":{\"WhiteBlue\":60},\"Smooth\":true,\"Other\":\"exact bytes\"}";
static void SetKblPath(wchar_t *out,int cap,const wchar_t *leaf) {swprintf(out,cap,L"%ls",leaf);}
static BOOL HvRead(HvFile *f,const wchar_t *path,DWORD cap) {
    (void)cap;memset(f,0,sizeof(*f));int i=!wcscmp(path,L"hold_mode.txt")?0:!wcscmp(path,L"panel.json")?1:2;
    if(i==failRead)return FALSE;
    const char *text=i==0?"burst\n":i==1?panel:theme;
    if(i==corrupt)text=i==0?"tap plus secret":"{unsupported}trailing";
    f->beforeLen=(DWORD)strlen(text);f->before=malloc(f->beforeLen+1);if(!f->before)return FALSE;
    memcpy(f->before,text,f->beforeLen+1);f->existed=TRUE;return TRUE;
}
'''
        main = r'''
int main(int argc,char **argv) {
    if(argc!=4)return 2;
    HvSettings desired={atoi(argv[1]),atoi(argv[2]),atoi(argv[3])};HvPlan plan;
    if(!HvPrepareSettings(&plan,&desired))return 3;
    HvSettings current=HvSettingsFromPlan(&plan);if(current.hold!=2||current.balance!=0||current.smooth!=0)return 4;
    printf("%s\n%s\n%s\n",plan.files[0].after,plan.files[1].after,plan.files[2].after);HvFreePlan(&plan);
    for(int i=0;i<3;i++){failRead=i;if(HvPrepareSettings(&plan,&desired))return 5;HvFreePlan(&plan);}failRead=-1;
    for(int i=0;i<3;i++){corrupt=i;if(HvPrepareSettings(&plan,&desired))return 6;HvFreePlan(&plan);}return 0;
}
'''
        subject = Path(cls.tmp.name) / "subject.c"
        subject.write_text(prelude + structs + json_functions + stubs + subjects + main)
        cc = shutil.which("cc") or shutil.which("clang")
        if not cc:
            raise AssertionError("C compiler required")
        run = subprocess.run([cc, "-std=c11", "-Wall", "-Wextra", "-Werror", "-Wno-unused-function",
                              str(subject), "-o", str(cls.exe)], capture_output=True, text=True, timeout=45)
        if run.returncode:
            raise AssertionError(run.stdout + run.stderr)

    def test_actual_read_prepare_and_patch_preserve_sensor_consent_calibration_bar_and_unknown_fields(self):
        for hold in range(3):
            for balance in range(2):
                for smooth in range(2):
                    run = subprocess.run([str(self.exe), str(hold), str(balance), str(smooth)], capture_output=True, text=True, timeout=10)
                    self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
                    mode, panel, theme = run.stdout.splitlines()
                    self.assertEqual(mode, ["tap", "latch", "burst"][hold])
                    p, t = json.loads(panel), json.loads(theme)
                    for obj in [p, t]:
                        self.assertIs(obj["Kbd"]["Equalise"], bool(balance));self.assertIs(obj["Smooth"], bool(smooth))
                    self.assertTrue(p["Camera"]);self.assertTrue(p["HeadTracking"]);self.assertTrue(p["Mic"])
                    self.assertEqual(p["Kbd"]["WhiteRed"], 61);self.assertEqual(p["Kbd"]["Swatches"], ["#123456"])
                    self.assertEqual(p["Bar"], {"Equalise": True, "Map": [7, 2, 9]});self.assertEqual(p["Unknown"], {"keep": 42})
                    self.assertFalse(t["Camera"]);self.assertEqual(t["Bar"], {"WhiteBlue": 60});self.assertEqual(t["Other"], "exact bytes")


class VaultBoundaryTests(unittest.TestCase):
    def run_node(self, file):
        node = shutil.which("node");self.assertIsNotNone(node, "Node.js required, never skipped")
        run = subprocess.run([node, "--test", str(ROOT / "tests" / file)], cwd=ROOT, capture_output=True, text=True, timeout=90)
        self.assertEqual(run.returncode, 0, run.stdout + run.stderr);self.assertIn("# skipped 0", run.stdout)

    def test_actual_edge_http_scopes_keys_complete_bodies_and_service_authority(self):
        self.run_node("test_hub_vault_http.mjs")

    def test_actual_postgresql_schema_approval_rls_scoped_versions_and_limits(self):
        self.run_node("test_hub_vault_db.mjs")

    def test_native_ui_requires_opt_in_confirmation_complete_replies_and_closed_window_result_discard(self):
        local = (ROOT / "project-hub/src/parts/vault_local.c").read_text()
        ui = (ROOT / "project-hub/src/parts/vault_window.c").read_text()
        page = (ROOT / "project-hub/src/parts/settings_page.c").read_text()
        title_width = re.search(r'L"Settings", xL, 17, (\w+), 30', page).group(1)
        title_right = 20 + (600 if title_width == "CW" else int(title_width))
        button_left = int(re.search(r'(\d+), 16, 176, 30, IDS_VAULT', page).group(1))
        self.assertLessEqual(title_right, button_left, "title static must not overlap/occlude the backup button")

        self.assertIn("if (g_hvWindow && !g_hvDiscardResult)", ui)
        self.assertIn("if (g_hvThread) g_hvDiscardResult = TRUE", ui)
        self.assertIn("WaitForSingleObject(g_hvThread, 0) != WAIT_OBJECT_0", ui)
        self.assertIn("op != HV_JOB_STATUS && !g_hvReady", ui)
        self.assertIn("!g_hvEnabled || !HvEnabledOnDisk() || !HvKey(g_hvKey)", ui)
        preview = ui[ui.index("static void HvPreviewRestore"):ui.index("static void HvCompleteJob")]
        self.assertLess(preview.index("!= IDYES"), preview.index("HvSaveOriginals"))
        self.assertLess(preview.index("HvSaveOriginals"), preview.index("HvCommit"))
        self.assertIn("MB_DEFBUTTON2", preview)
        self.assertIn("WINHTTP_OPTION_REDIRECT_POLICY_NEVER", ui)
        self.assertIn("WINHTTP_FLAG_SECURE", ui);self.assertNotIn("SECURITY_FLAG_IGNORE", ui)
        self.assertIn("memchr(job->reply, 0, used)", ui);self.assertIn("used == HV_BYTES", ui)
        self.assertIn("CryptProtectData", ui);self.assertIn("CryptUnprotectData", ui)
        self.assertIn("CopyFileW(path, archive, TRUE)", ui)
        self.assertIn("CREATE_NEW", local);self.assertIn("FlushFileBuffers(h)", local)
        self.assertIn("MOVEFILE_WRITE_THROUGH", local)
        self.assertIn("n != 40 && n != 41", local, "settings and palette suffixes differ in length")
        capture = local[local.index("static BOOL HvCapture"):local.index("static BOOL HvPrepareSettings")]
        self.assertNotIn("config.ini", capture);self.assertNotIn("AgentNotes", local+ui)
        self.assertNotIn("connection.key", local+ui);self.assertNotIn("agent_notes_", local+ui)
        opening = ui[ui.index("static void OpenVaultWindow"):]
        self.assertNotIn("HvStartJob", opening, "opening the window must not start cloud requests")
        self.assertNotIn("HvNetwork", opening)

    def test_native_windows_fixture_uses_production_adapters_in_disposable_root_and_never_network(self):
        from tools import test_hub_vault_windows as runner
        subject = runner.subject_text()
        self.assertIn("static BOOL BuildJsonBoolUpdate", subject)
        self.assertIn("static void EnsureDirTree", subject)
        fixture = (ROOT / "tests/native/hub_vault_windows.c").read_text()
        for include in ['#include "vault_local.c"', '#include "vault_window.c"']:
            self.assertIn(include, fixture)
        self.assertIn("FILE_SHARE_READ,NULL,OPEN_EXISTING", fixture)
        self.assertIn("HV_IO", fixture)
        self.assertIn("HvStoreKey(key,FALSE)", fixture)
        self.assertIn("!g_hvThread&&!networkOpens", fixture)
        self.assertIn("#define WinHttpOpen ForbiddenHttp", fixture)
        workflow = (ROOT / ".github/workflows/ci.yml").read_text()
        self.assertIn("python tools/test_hub_vault_windows.py --output $vaultOutput", workflow)
        self.assertIn('throw "Hub vault isolated file/INI/DPAPI fixture failed; not a pass"', workflow)
        self.assertIn('"native_windows": False', Path(runner.__file__).read_text())

    def test_build_tracks_shared_portable_format_and_keeps_default_off(self):
        from tools import build_windows as build
        self.assertIn(ROOT / "keyboard-lighting/src/parts/colour_library_store.h", build.TARGET_SHARED_SOURCES["hub"])
        from tools import mutate
        self.assertIn("tests.test_hub_vault", mutate.FULL_TESTS)
        ui = (ROOT / "project-hub/src/parts/vault_window.c").read_text()
        self.assertIn('GetPrivateProfileIntW(L"CloudVault", L"Enabled", 0, cfg)', ui)
        self.assertIn('id == IDS_VAULT', (ROOT / "project-hub/src/parts/settings_page.c").read_text())


if __name__ == "__main__":
    unittest.main()
