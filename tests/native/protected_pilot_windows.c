/* Native, isolated policy/COM-definition fixture. Does not register, run or
   delete a task, elevate, touch Program Files/HKCU or start a suite app. */
#ifndef UNICODE
#define UNICODE 1
#endif
#ifndef _UNICODE
#define _UNICODE 1
#endif
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <bcrypt.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
static wchar_t g_exePath[MAX_PATH], g_exeDir[MAX_PATH];
#include "../../project-hub/src/parts/protected_pilot.c"

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL native protected Pilot L%d: %s\n", __LINE__, #x); return 1; } } while (0)

static BOOL g_descriptorParsed = TRUE;

static BOOL Descriptor(const wchar_t *sddl, PSID user, BOOL ancestor, BOOL task) {
    PSECURITY_DESCRIPTOR sd = NULL;
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl, SDDL_REVISION_1, &sd, NULL)) {
        fprintf(stderr, "FAIL native descriptor fixture parse: Windows error %lu\n", (unsigned long)GetLastError());
        g_descriptorParsed = FALSE;
        return FALSE;
    }
    BOOL ok = PpDescriptorSafe(sd, user, ancestor, task);
    LocalFree(sd);
    return ok;
}

static int SecurityChecks(void) {
    PSID user = NULL;
    CHECK(ConvertStringSidToSidW(L"S-1-5-21-111-222-333-1001", &user));
    CHECK(Descriptor(L"O:BAG:BAD:P(A;;FA;;;BA)(A;;FA;;;SY)(A;;GRGX;;;BU)", NULL, FALSE, FALSE));
    CHECK(Descriptor(L"O:BAG:BAD:P(A;;FA;;;BA)(A;;FA;;;SY)(A;;GRGX;;;S-1-5-21-111-222-333-1001)", user, FALSE, TRUE));
    CHECK(!Descriptor(L"O:BAG:BAD:P(A;;FA;;;BA)(A;;FA;;;SY)(A;;GRGX;;;BU)", user, FALSE, TRUE));
    CHECK(!Descriptor(L"O:BAG:BAD:(A;;FA;;;BA)(A;;FA;;;SY)(A;;GRGX;;;BU)", NULL, FALSE, FALSE));
    CHECK(!Descriptor(L"O:S-1-5-21-111-222-333-1001G:BAD:P(A;;FA;;;BA)(A;;FA;;;SY)(A;;GRGX;;;BU)", NULL, FALSE, FALSE));
    CHECK(!Descriptor(L"O:BAG:BAD:NO_ACCESS_CONTROL", NULL, FALSE, FALSE));
    CHECK(!Descriptor(L"O:BAG:BAD:P(A;;FA;;;SY)(A;;GRGX;;;BU)", NULL, FALSE, FALSE));
    CHECK(!Descriptor(L"O:BAG:BAD:P(A;;FA;;;BA)(A;;GRGX;;;BU)", NULL, FALSE, FALSE));
    const DWORD bad[] = {WRITE_DAC, WRITE_OWNER, DELETE, GENERIC_ALL, GENERIC_WRITE,
        FILE_DELETE_CHILD, FILE_WRITE_DATA, FILE_APPEND_DATA, FILE_WRITE_EA, FILE_WRITE_ATTRIBUTES};
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        wchar_t text[256];
        swprintf(text, 256, L"O:BAG:BAD:P(A;;FA;;;BA)(A;;FA;;;SY)(A;;0x%08lX;;;BU)", (unsigned long)bad[i]);
        CHECK(!Descriptor(text, NULL, FALSE, FALSE));
    }
    /* SDDL has no AD file-append shorthand. Use the Win32 numeric rights,
       not directory-service abbreviations, for both ancestor boundary cases. */
    wchar_t ancestor[256];
    swprintf(ancestor, 256, L"O:BAG:BAD:(A;;FA;;;BA)(A;;FA;;;SY)(A;;GRGX;;;BU)(A;;0x%08lX;;;AU)(A;OICIIO;GA;;;CO)",
             (unsigned long)FILE_ADD_SUBDIRECTORY);
    CHECK(Descriptor(ancestor, NULL, TRUE, FALSE));
    swprintf(ancestor, 256, L"O:BAG:BAD:(A;;FA;;;BA)(A;;FA;;;SY)(A;;0x%08lX;;;AU)", (unsigned long)FILE_ADD_FILE);
    CHECK(!Descriptor(ancestor, NULL, TRUE, FALSE));
    CHECK(Descriptor(L"O:S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464G:BAD:(A;;FA;;;BA)(A;;FA;;;SY)(A;;GRGX;;;BU)(A;;FA;;;S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464)", NULL, TRUE, FALSE));
    CHECK(!PpDescriptorSafe(NULL, NULL, FALSE, FALSE));
    PSECURITY_DESCRIPTOR fileSecurity = NULL;
    CHECK(PpFileSecurity(&fileSecurity));
    CHECK(PpDescriptorSafe(fileSecurity, NULL, FALSE, FALSE));
    LocalFree(fileSecurity);
    PpContext context = {0};
    wcscpy(context.sid, L"S-1-5-21-111-222-333-1001");
    wchar_t taskSddl[512];
    CHECK(PpTaskSddl(&context, taskSddl) && Descriptor(taskSddl, user, FALSE, TRUE));
    CHECK(Descriptor(taskSddl, user, FALSE, FALSE)); /* same safe rights for a file */
    wchar_t base[MAX_PATH];
    CHECK(SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_PROGRAM_FILES, NULL, SHGFP_TYPE_CURRENT, base)));
    HANDLE ancestorHandle = CreateFileW(base, FILE_LIST_DIRECTORY | READ_CONTROL,
        FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    CHECK(ancestorHandle != INVALID_HANDLE_VALUE);
    CHECK(PpHandleSafe(ancestorHandle, TRUE, TRUE));
    CloseHandle(ancestorHandle);
    LocalFree(user);
    CHECK(g_descriptorParsed); /* A malformed negative fixture is never policy coverage. */
    puts("PASS native protected ownership/ACL/ancestor policies (read-only Program Files check)");
    return 0;
}

static int DefinitionChecks(void) {
    HRESULT init = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    CHECK(SUCCEEDED(init));
    ITaskService *service = NULL;
    CHECK(SUCCEEDED(PpConnect(&service)) && service);
    PpContext p = {0};
    wcscpy(p.sid, L"S-1-5-21-111-222-333-1001");
    wcscpy(p.directory, L"C:\\Program Files\\TestsSuiteProtectedPilot\\synthetic");
    wcscpy(p.image, L"C:\\Program Files\\TestsSuiteProtectedPilot\\synthetic\\DnsPilot.exe");
    /* Only in-memory definitions. No RegisterTaskDefinition / Run call. */
    for (int scenario = 0; scenario < 14; scenario++) {
        ITaskDefinition *definition = NULL;
        CHECK(SUCCEEDED(PpNewDefinition(service, &p, &definition)) && definition);
        CHECK(PpDefinitionSafe(definition, &p));
        IPrincipal *principal = NULL; ITaskSettings *settings = NULL;
        IActionCollection *actions = NULL; IAction *action = NULL; IExecAction *exec = NULL;
        ITriggerCollection *triggers = NULL; ITrigger *trigger = NULL;
        CHECK(SUCCEEDED(ITaskDefinition_get_Principal(definition, &principal)));
        CHECK(SUCCEEDED(ITaskDefinition_get_Settings(definition, &settings)));
        CHECK(SUCCEEDED(ITaskDefinition_get_Actions(definition, &actions)));
        CHECK(SUCCEEDED(IActionCollection_get_Item(actions, 1, &action)));
        CHECK(SUCCEEDED(IAction_QueryInterface(action, &IID_IExecAction, (void **)&exec)));
        CHECK(SUCCEEDED(ITaskDefinition_get_Triggers(definition, &triggers)));
        BSTR different = SysAllocString(scenario == 0 ? L"S-1-5-18" : scenario == 12 ? L"S-1-5-32-545" : scenario == 9 ? L"PT1H" : L"unapproved");
        CHECK(different);
        HRESULT hr = S_OK;
        switch (scenario) {
        case 0: hr = IPrincipal_put_UserId(principal, different); break;
        case 1: hr = IPrincipal_put_LogonType(principal, TASK_LOGON_S4U); break;
        case 2: hr = IPrincipal_put_RunLevel(principal, TASK_RUNLEVEL_LUA); break;
        case 3: hr = IExecAction_put_Path(exec, different); break;
        case 4: hr = IExecAction_put_Arguments(exec, different); break;
        case 5: hr = IExecAction_put_WorkingDirectory(exec, different); break;
        case 6: hr = ITaskSettings_put_Enabled(settings, VARIANT_FALSE); break;
        case 7: hr = ITaskSettings_put_AllowDemandStart(settings, VARIANT_FALSE); break;
        case 8: hr = ITaskSettings_put_MultipleInstances(settings, TASK_INSTANCES_PARALLEL); break;
        case 9: hr = ITaskSettings_put_ExecutionTimeLimit(settings, different); break;
        case 10: hr = ITriggerCollection_Create(triggers, TASK_TRIGGER_LOGON, &trigger); break;
        case 11: { IAction *second = NULL; hr = IActionCollection_Create(actions, TASK_ACTION_EXEC, &second);
                   if (second) IAction_Release(second); break; }
        case 12: hr = IPrincipal_put_GroupId(principal, different); break;
        case 13: hr = IActionCollection_Clear(actions); break;
        }
        CHECK(SUCCEEDED(hr));
        CHECK(!PpDefinitionSafe(definition, &p));
        SysFreeString(different);
        if (trigger) ITrigger_Release(trigger);
        ITriggerCollection_Release(triggers); IExecAction_Release(exec); IAction_Release(action);
        IActionCollection_Release(actions); ITaskSettings_Release(settings); IPrincipal_Release(principal);
        ITaskDefinition_Release(definition);
    }
    ITaskService_Release(service);
    CoUninitialize();
    puts("PASS native Task Scheduler definition policies (no registration/run)");
    return 0;
}

static int FileChecks(void) {
    wchar_t temporary[MAX_PATH], path[MAX_PATH];
    CHECK(GetTempPathW(MAX_PATH, temporary) && GetTempFileNameW(temporary, L"PPP", 0, path));
    HANDLE file = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_TEMPORARY, NULL);
    CHECK(file != INVALID_HANDLE_VALUE);
    BYTE bytes[40001]; for (size_t i = 0; i < sizeof(bytes); i++) bytes[i] = (BYTE)(i * 17);
    DWORD written = 0;
    CHECK(WriteFile(file, bytes, sizeof(bytes), &written, NULL) && written == sizeof(bytes));
    CHECK(PpBytesMatch(file, bytes, sizeof(bytes)));
    CHECK(!PpBytesMatch(file, bytes, sizeof(bytes)-1));
    bytes[20000] ^= 1; CHECK(!PpBytesMatch(file, bytes, sizeof(bytes))); bytes[20000] ^= 1;
    CHECK(PpBytesMatch(file, bytes, sizeof(bytes)));
    CloseHandle(file); CHECK(DeleteFileW(path));
    PpContext p = {0}; wchar_t hash[65];
    CHECK(PpPayload(&p) && PpDigest(&p, hash) && wcslen(hash) == 64);
    puts("PASS native bounded byte comparisons and embedded payload digest");
    return 0;
}

int wmain(void) {
    if (SecurityChecks() || DefinitionChecks() || FileChecks()) return 1;
    puts("PASS protected Pilot isolated Windows adapters");
    return 0;
}
