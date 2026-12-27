/* Optional, owner-approved protected DNS Pilot opening. No scripts, arbitrary
   paths, caller arguments, SYSTEM task, passwords, startup migration or policy
   change. Only the exact Pilot embedded in this Hub can be approved. Existing
   legacy startup tasks are not trusted, adopted or used for manual Open. */
#include <stddef.h>
#include <aclapi.h>
#include <sddl.h>
#include <taskschd.h>
#include <oleauto.h>

#define PP_RESOURCE 90
#define PP_FOLDER L"\\TestsSuiteProtectedPilot"
#define PP_ROOT L"TestsSuiteProtectedPilot"
#define PP_ARGUMENTS L"-ProtectedLaunch -Silent"
#define PP_COOKIE L"Software\\TestsSuite\\ProtectedPilot"
#define PP_MAX_LOCKS 20

typedef struct {
    HANDLE locks[PP_MAX_LOCKS];
    int count;
    wchar_t sid[192], directory[MAX_PATH], image[MAX_PATH], task[224];
    BYTE userSid[SECURITY_MAX_SID_SIZE];
    const BYTE *payload;
    DWORD size;
} PpContext;

/* Strict for files/tasks; ancestors may allow creation of *new* children, but
   not deleting/replacing an existing protected child or changing permissions.
   Unknown ACE forms fail closed rather than treating a callback/object ACE as
   a normal allow. Read-only identities are harmless on files, not task actions. */
static BOOL PpDescriptorSafe(PSECURITY_DESCRIPTOR sd, PSID user, BOOL ancestor, BOOL task) {
    BYTE admin[SECURITY_MAX_SID_SIZE], system[SECURITY_MAX_SID_SIZE];
    DWORD as = sizeof(admin), ss = sizeof(system);
    PSID owner = NULL, installer = NULL;
    PACL acl = NULL;
    BOOL present = FALSE, inherited = FALSE;
    SECURITY_DESCRIPTOR_CONTROL control = 0;
    DWORD revision = 0;
    if (!sd || !IsValidSecurityDescriptor(sd) ||
        !CreateWellKnownSid(WinBuiltinAdministratorsSid, NULL, admin, &as) ||
        !CreateWellKnownSid(WinLocalSystemSid, NULL, system, &ss) ||
        !GetSecurityDescriptorOwner(sd, &owner, &inherited) || !owner ||
        !GetSecurityDescriptorControl(sd, &control, &revision) ||
        (!ancestor && !(control & SE_DACL_PROTECTED)) ||
        !GetSecurityDescriptorDacl(sd, &present, &acl, &inherited) ||
        !present || !acl || !IsValidAcl(acl) || !acl->AceCount) return FALSE;
    BOOL ownerSafe = EqualSid(owner, admin) || EqualSid(owner, system);
    /* Windows owns Program Files through TrustedInstaller on normal installs. */
    if (ancestor && ConvertStringSidToSidW(
            L"S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464", &installer)) {
        ownerSafe = ownerSafe || EqualSid(owner, installer);
    }
    BOOL haveAdmin = FALSE, haveSystem = FALSE, safe = ownerSafe;
    for (DWORD i = 0; safe && i < acl->AceCount; i++) {
        ACE_HEADER *header = NULL;
        if (!GetAce(acl, i, (void **)&header) || !header ||
            header->AceType != ACCESS_ALLOWED_ACE_TYPE ||
            header->AceSize < offsetof(ACCESS_ALLOWED_ACE, SidStart) + 8u) { safe = FALSE; break; }
        ACCESS_ALLOWED_ACE *ace = (ACCESS_ALLOWED_ACE *)header;
        PSID sid = &ace->SidStart;
        /* The fixed SID header is eight bytes. Bound its variable portion
           before asking even the OS SID validator to read that memory. */
        DWORD available = header->AceSize - offsetof(ACCESS_ALLOWED_ACE, SidStart);
        BYTE subAuthorities = ((BYTE *)sid)[1];
        if (subAuthorities > SID_MAX_SUB_AUTHORITIES || 8u + 4u * subAuthorities > available ||
            !IsValidSid(sid) || GetLengthSid(sid) > available) { safe = FALSE; break; }
        if (header->AceFlags & INHERIT_ONLY_ACE) {
            if (!ancestor) safe = FALSE;
            continue;
        }
        if (EqualSid(sid, admin)) { haveAdmin = TRUE; continue; }
        if (EqualSid(sid, system)) { haveSystem = TRUE; continue; }
        if (ancestor && installer && EqualSid(sid, installer)) continue;
        DWORD dangerous = WRITE_DAC | WRITE_OWNER | DELETE | GENERIC_ALL | GENERIC_WRITE |
                           FILE_DELETE_CHILD | FILE_WRITE_DATA | FILE_WRITE_EA | FILE_WRITE_ATTRIBUTES;
        if (!ancestor) dangerous |= FILE_APPEND_DATA;
        if (ace->Mask & dangerous) { safe = FALSE; break; }
        DWORD allowed = GENERIC_READ | GENERIC_EXECUTE | FILE_GENERIC_READ | FILE_GENERIC_EXECUTE | SYNCHRONIZE;
        if (ancestor) allowed |= FILE_APPEND_DATA; /* FILE_ADD_SUBDIRECTORY, never FILE_ADD_FILE. */
        if (ace->Mask & ~allowed) { safe = FALSE; break; }
        if (task && (!user || !EqualSid(sid, user))) { safe = FALSE; break; }
    }
    if (installer) LocalFree(installer);
    return safe && haveAdmin && haveSystem;
}

static BOOL PpHandleSafe(HANDLE file, BOOL directory, BOOL ancestor) {
    BY_HANDLE_FILE_INFORMATION info;
    PSECURITY_DESCRIPTOR sd = NULL;
    BOOL ok = GetFileInformationByHandle(file, &info) &&
              !(info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
              !!(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == !!directory;
    if (!ok || GetSecurityInfo(file, SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION |
                               DACL_SECURITY_INFORMATION, NULL, NULL, NULL, NULL, &sd) != ERROR_SUCCESS)
        return FALSE;
    ok = PpDescriptorSafe(sd, NULL, ancestor, FALSE);
    LocalFree(sd);
    return ok;
}

static void PpClose(PpContext *p) {
    while (p->count) CloseHandle(p->locks[--p->count]);
}

static BOOL PpIdentity(PpContext *p) {
    HANDLE token = NULL;
    union { TOKEN_USER alignment; BYTE bytes[sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE]; } data;
    DWORD needed = 0;
    LPWSTR sid = NULL;
    BOOL ok = OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token) &&
              GetTokenInformation(token, TokenUser, data.bytes, sizeof(data), &needed) &&
              needed >= sizeof(TOKEN_USER);
    if (ok) {
        PSID user = ((TOKEN_USER *)data.bytes)->User.Sid;
        ok = IsValidSid(user) && GetLengthSid(user) <= sizeof(p->userSid) &&
             CopySid(sizeof(p->userSid), p->userSid, user) && ConvertSidToStringSidW(user, &sid);
    }
    if (token) CloseHandle(token);
    if (!ok || !sid) { if (sid) LocalFree(sid); return FALSE; }
    size_t len = wcslen(sid);
    ok = len > 4 && len < sizeof(p->sid) / sizeof(p->sid[0]);
    if (ok) wcscpy(p->sid, sid);
    LocalFree(sid);
    return ok;
}

static BOOL PpIsElevated(void) {
    HANDLE token = NULL;
    TOKEN_ELEVATION elevation = {0};
    DWORD size = 0;
    BOOL ok = OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token) &&
              GetTokenInformation(token, TokenElevation, &elevation, sizeof(elevation), &size) &&
              size == sizeof(elevation) && elevation.TokenIsElevated;
    if (token) CloseHandle(token);
    return ok;
}

static BOOL PpPayload(PpContext *p) {
    HMODULE module = GetModuleHandleW(NULL);
    HRSRC resource = FindResourceW(module, MAKEINTRESOURCEW(PP_RESOURCE), RT_RCDATA);
    HGLOBAL loaded = resource ? LoadResource(module, resource) : NULL;
    p->size = resource ? SizeofResource(module, resource) : 0;
    p->payload = loaded ? LockResource(loaded) : NULL;
    return p->payload && p->size >= 4096 && p->size <= 4 * 1024 * 1024 &&
           p->payload[0] == 'M' && p->payload[1] == 'Z';
}

static BOOL PpDigest(PpContext *p, wchar_t hex[65]) {
    BCRYPT_ALG_HANDLE algorithm = NULL;
    BCRYPT_HASH_HANDLE hash = NULL;
    BYTE digest[32];
    BOOL ok = BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, NULL, 0) == 0 &&
              BCryptCreateHash(algorithm, &hash, NULL, 0, NULL, 0, 0) == 0 &&
              BCryptHashData(hash, (PUCHAR)p->payload, p->size, 0) == 0 &&
              BCryptFinishHash(hash, digest, sizeof(digest), 0) == 0;
    if (hash) BCryptDestroyHash(hash);
    if (algorithm) BCryptCloseAlgorithmProvider(algorithm, 0);
    if (ok) {
        const wchar_t *digits = L"0123456789abcdef";
        for (int i = 0; i < 32; i++) { hex[2*i] = digits[digest[i] >> 4]; hex[2*i+1] = digits[digest[i] & 15]; }
        hex[64] = 0;
    }
    return ok;
}

/* O:BAG:BA stops the approving user's *unelevated* token changing ownership or
   the DACL later. Users only read/execute the protected payload; task execute
   is separately granted to just the approving interactive user. */
static BOOL PpFileSecurity(PSECURITY_DESCRIPTOR *sd) {
    return ConvertStringSecurityDescriptorToSecurityDescriptorW(
        L"O:BAG:BAD:P(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)(A;OICI;GRGX;;;BU)",
        SDDL_REVISION_1, sd, NULL);
}

static BOOL PpLockDirectory(PpContext *p, const wchar_t *path, BOOL create, BOOL ancestor) {
    if (p->count >= PP_MAX_LOCKS) return FALSE;
    if (create) {
        PSECURITY_DESCRIPTOR sd = NULL;
        if (!PpFileSecurity(&sd)) return FALSE;
        SECURITY_ATTRIBUTES sa = { sizeof(sa), sd, FALSE };
        BOOL made = CreateDirectoryW(path, &sa);
        DWORD error = made ? ERROR_SUCCESS : GetLastError();
        LocalFree(sd);
        if (!made && error != ERROR_ALREADY_EXISTS) return FALSE;
    }
    HANDLE dir = CreateFileW(path, FILE_LIST_DIRECTORY | READ_CONTROL, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (dir == INVALID_HANDLE_VALUE) return FALSE;
    if (!PpHandleSafe(dir, TRUE, ancestor)) { CloseHandle(dir); return FALSE; }
    p->locks[p->count++] = dir; /* No FILE_SHARE_DELETE: keep all path components pinned. */
    return TRUE;
}

static BOOL PpPaths(PpContext *p, BOOL create) {
    wchar_t base[MAX_PATH], partial[MAX_PATH], hash[65];
    if (!PpIdentity(p) || !PpPayload(p) || !PpDigest(p, hash) ||
        FAILED(SHGetFolderPathW(NULL, CSIDL_PROGRAM_FILES, NULL, SHGFP_TYPE_CURRENT, base))) return FALSE;
    size_t len = wcslen(base);
    if (len < 4 || len > 60 || base[1] != L':' || base[2] != L'\\') return FALSE;
    wchar_t drive[4] = {base[0], L':', L'\\', 0};
    if (GetDriveTypeW(drive) != DRIVE_FIXED || !PpLockDirectory(p, drive, FALSE, TRUE)) return FALSE;
    /* Reject intermediate junctions too, not just the final directory. */
    for (size_t i = 3; i <= len; i++) if (i == len || base[i] == L'\\') {
        wcsncpy(partial, base, i); partial[i] = 0;
        if (!PpLockDirectory(p, partial, FALSE, TRUE)) return FALSE;
    }
    int n = _snwprintf(partial, MAX_PATH, L"%s\\%s", base, PP_ROOT);
    if (n < 0 || n >= MAX_PATH || !PpLockDirectory(p, partial, create, FALSE)) return FALSE;
    n = _snwprintf(partial, MAX_PATH, L"%s\\%s\\%s", base, PP_ROOT, p->sid);
    if (n < 0 || n >= MAX_PATH || !PpLockDirectory(p, partial, create, FALSE)) return FALSE;
    n = _snwprintf(p->directory, MAX_PATH, L"%s\\%s", partial, hash);
    if (n < 0 || n >= MAX_PATH || !PpLockDirectory(p, p->directory, create, FALSE)) return FALSE;
    n = _snwprintf(p->image, MAX_PATH, L"%s\\DnsPilot.exe", p->directory);
    if (n < 0 || n >= MAX_PATH) return FALSE;
    n = _snwprintf(p->task, 224, L"Pilot-%s", p->sid);
    return n > 0 && n < 224;
}

static BOOL PpBytesMatch(HANDLE file, const BYTE *bytes, DWORD size) {
    LARGE_INTEGER length, zero = {0};
    if (!GetFileSizeEx(file, &length) || length.QuadPart != size ||
        !SetFilePointerEx(file, zero, NULL, FILE_BEGIN)) return FALSE;
    BYTE buffer[16384];
    for (DWORD offset = 0; offset < size;) {
        DWORD count = size - offset, got = 0;
        if (count > sizeof(buffer)) count = sizeof(buffer);
        if (!ReadFile(file, buffer, count, &got, NULL) || got != count ||
            memcmp(buffer, bytes + offset, count)) return FALSE;
        offset += count;
    }
    return TRUE;
}

static BOOL PpLockPayload(PpContext *p, const wchar_t *path) {
    if (p->count >= PP_MAX_LOCKS) return FALSE;
    HANDLE file = CreateFileW(path, GENERIC_READ | READ_CONTROL, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                              FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (file == INVALID_HANDLE_VALUE) return FALSE;
    if (!PpHandleSafe(file, FALSE, FALSE) || !PpBytesMatch(file, p->payload, p->size)) {
        CloseHandle(file); return FALSE;
    }
    p->locks[p->count++] = file;
    return TRUE;
}

static BOOL PpWritePayload(PpContext *p) {
    PSECURITY_DESCRIPTOR sd = NULL;
    if (!PpFileSecurity(&sd)) return FALSE;
    SECURITY_ATTRIBUTES sa = { sizeof(sa), sd, FALSE };
    HANDLE file = CreateFileW(p->image, GENERIC_WRITE | READ_CONTROL, FILE_SHARE_READ, &sa,
                              CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD error = file == INVALID_HANDLE_VALUE ? GetLastError() : ERROR_SUCCESS;
    LocalFree(sd);
    if (file == INVALID_HANDLE_VALUE) return error == ERROR_FILE_EXISTS && PpLockPayload(p, p->image);
    DWORD written = 0;
    BOOL ok = PpHandleSafe(file, FALSE, FALSE) &&
              WriteFile(file, p->payload, p->size, &written, NULL) && written == p->size && FlushFileBuffers(file);
    CloseHandle(file);
    if (!ok) { DeleteFileW(p->image); return FALSE; } /* Only our just-created file. */
    return PpLockPayload(p, p->image);
}

static BOOL PpTaskSddl(PpContext *p, wchar_t out[512]) {
    int n = _snwprintf(out, 512, L"O:BAG:BAD:P(A;;FA;;;SY)(A;;FA;;;BA)(A;;GRGX;;;%s)", p->sid);
    return n > 0 && n < 512;
}

static BOOL PpTaskDescriptor(BSTR text, PSID user) {
    PSECURITY_DESCRIPTOR sd = NULL;
    if (!text || !ConvertStringSecurityDescriptorToSecurityDescriptorW(text, SDDL_REVISION_1, &sd, NULL)) return FALSE;
    BOOL ok = PpDescriptorSafe(sd, user, FALSE, user != NULL);
    LocalFree(sd);
    return ok;
}

static HRESULT PpConnect(ITaskService **service) {
    HRESULT hr = CoCreateInstance(&CLSID_TaskScheduler, NULL, CLSCTX_INPROC_SERVER,
                                  &IID_ITaskService, (void **)service);
    VARIANT empty; VariantInit(&empty);
    if (SUCCEEDED(hr) && !*service) hr = E_FAIL;
    return FAILED(hr) ? hr : ITaskService_Connect(*service, empty, empty, empty, empty);
}

/* Inspect the *actual* registered definition and its descriptor on every Open.
   A name alone, a cookie, a registered Highest task or a content hash alone is
   never an approval. No action/working-dir/argument/principal substitutions. */
static BOOL PpDefinitionSafe(ITaskDefinition *definition, PpContext *p) {
    if (!definition || !p) return FALSE;
    IPrincipal *principal = NULL;
    IActionCollection *actions = NULL;
    ITriggerCollection *triggers = NULL;
    ITaskSettings *settings = NULL;
    IAction *action = NULL;
    IExecAction *exec = NULL;
    BSTR user = NULL, group = NULL, path = NULL, args = NULL, cwd = NULL, limit = NULL;
    TASK_LOGON_TYPE logon = TASK_LOGON_NONE;
    TASK_RUNLEVEL_TYPE level = TASK_RUNLEVEL_LUA;
    TASK_ACTION_TYPE type = TASK_ACTION_COM_HANDLER;
    TASK_INSTANCES_POLICY instances = TASK_INSTANCES_PARALLEL;
    LONG count = 0;
    VARIANT_BOOL enabled = VARIANT_FALSE, demand = VARIANT_FALSE;
    BOOL ok = SUCCEEDED(ITaskDefinition_get_Principal(definition, &principal)) && principal &&
        SUCCEEDED(IPrincipal_get_UserId(principal, &user)) && user && !wcscmp(user, p->sid) &&
        SUCCEEDED(IPrincipal_get_GroupId(principal, &group)) && (!group || !group[0]) &&
        SUCCEEDED(IPrincipal_get_LogonType(principal, &logon)) && logon == TASK_LOGON_INTERACTIVE_TOKEN &&
        SUCCEEDED(IPrincipal_get_RunLevel(principal, &level)) && level == TASK_RUNLEVEL_HIGHEST &&
        SUCCEEDED(ITaskDefinition_get_Triggers(definition, &triggers)) && triggers &&
        SUCCEEDED(ITriggerCollection_get_Count(triggers, &count)) && count == 0 &&
        SUCCEEDED(ITaskDefinition_get_Actions(definition, &actions)) && actions &&
        SUCCEEDED(IActionCollection_get_Count(actions, &count)) && count == 1 &&
        SUCCEEDED(IActionCollection_get_Item(actions, 1, &action)) && action &&
        SUCCEEDED(IAction_get_Type(action, &type)) && type == TASK_ACTION_EXEC &&
        SUCCEEDED(IAction_QueryInterface(action, &IID_IExecAction, (void **)&exec)) && exec &&
        SUCCEEDED(IExecAction_get_Path(exec, &path)) && path && !_wcsicmp(path, p->image) &&
        SUCCEEDED(IExecAction_get_Arguments(exec, &args)) && args && !wcscmp(args, PP_ARGUMENTS) &&
        SUCCEEDED(IExecAction_get_WorkingDirectory(exec, &cwd)) && cwd && !_wcsicmp(cwd, p->directory) &&
        SUCCEEDED(ITaskDefinition_get_Settings(definition, &settings)) && settings &&
        SUCCEEDED(ITaskSettings_get_Enabled(settings, &enabled)) && enabled == VARIANT_TRUE &&
        SUCCEEDED(ITaskSettings_get_AllowDemandStart(settings, &demand)) && demand == VARIANT_TRUE &&
        SUCCEEDED(ITaskSettings_get_MultipleInstances(settings, &instances)) && instances == TASK_INSTANCES_IGNORE_NEW &&
        SUCCEEDED(ITaskSettings_get_ExecutionTimeLimit(settings, &limit)) && limit && !wcscmp(limit, L"PT0S");
    SysFreeString(user); SysFreeString(group); SysFreeString(path);
    SysFreeString(args); SysFreeString(cwd); SysFreeString(limit);
    if (exec) IExecAction_Release(exec);
    if (action) IAction_Release(action);
    if (settings) ITaskSettings_Release(settings);
    if (triggers) ITriggerCollection_Release(triggers);
    if (actions) IActionCollection_Release(actions);
    if (principal) IPrincipal_Release(principal);
    return ok;
}

static HRESULT PpGetTask(ITaskService *service, PpContext *p, ITaskFolder **folder, IRegisteredTask **task) {
    BSTR name = SysAllocString(PP_FOLDER), sd = NULL;
    if (!name) return E_OUTOFMEMORY;
    HRESULT hr = ITaskService_GetFolder(service, name, folder);
    SysFreeString(name);
    if (SUCCEEDED(hr) && !*folder) hr = E_FAIL;
    if (SUCCEEDED(hr)) hr = ITaskFolder_GetSecurityDescriptor(*folder, OWNER_SECURITY_INFORMATION |
                DACL_SECURITY_INFORMATION, &sd);
    if (SUCCEEDED(hr) && !PpTaskDescriptor(sd, NULL)) hr = E_ACCESSDENIED;
    SysFreeString(sd); sd = NULL;
    if (SUCCEEDED(hr)) {
        name = SysAllocString(p->task);
        hr = name ? ITaskFolder_GetTask(*folder, name, task) : E_OUTOFMEMORY;
        SysFreeString(name);
    }
    if (SUCCEEDED(hr) && !*task) hr = E_FAIL;
    if (SUCCEEDED(hr)) hr = IRegisteredTask_GetSecurityDescriptor(*task, OWNER_SECURITY_INFORMATION |
                DACL_SECURITY_INFORMATION, &sd);
    if (SUCCEEDED(hr) && !PpTaskDescriptor(sd, p->userSid)) hr = E_ACCESSDENIED;
    SysFreeString(sd);
    return hr;
}

static HRESULT PpNewDefinition(ITaskService *service, PpContext *p, ITaskDefinition **definition) {
    IPrincipal *principal = NULL;
    ITaskSettings *settings = NULL;
    IActionCollection *actions = NULL;
    IAction *action = NULL;
    IExecAction *exec = NULL;
    HRESULT hr = ITaskService_NewTask(service, 0, definition);
    if (SUCCEEDED(hr) && !*definition) hr = E_FAIL;
    BSTR user = SysAllocString(p->sid), path = SysAllocString(p->image),
         args = SysAllocString(PP_ARGUMENTS), cwd = SysAllocString(p->directory), limit = SysAllocString(L"PT0S");
    if (!user || !path || !args || !cwd || !limit) hr = E_OUTOFMEMORY;
#define PP_SET(call) do { if (SUCCEEDED(hr)) hr = (call); } while (0)
    PP_SET(ITaskDefinition_get_Principal(*definition, &principal));
    if (SUCCEEDED(hr) && !principal) hr = E_FAIL;
    PP_SET(IPrincipal_put_UserId(principal, user));
    PP_SET(IPrincipal_put_LogonType(principal, TASK_LOGON_INTERACTIVE_TOKEN));
    PP_SET(IPrincipal_put_RunLevel(principal, TASK_RUNLEVEL_HIGHEST));
    PP_SET(ITaskDefinition_get_Settings(*definition, &settings));
    if (SUCCEEDED(hr) && !settings) hr = E_FAIL;
    PP_SET(ITaskSettings_put_Enabled(settings, VARIANT_TRUE));
    PP_SET(ITaskSettings_put_AllowDemandStart(settings, VARIANT_TRUE));
    PP_SET(ITaskSettings_put_DisallowStartIfOnBatteries(settings, VARIANT_FALSE));
    PP_SET(ITaskSettings_put_StopIfGoingOnBatteries(settings, VARIANT_FALSE));
    PP_SET(ITaskSettings_put_ExecutionTimeLimit(settings, limit));
    PP_SET(ITaskSettings_put_MultipleInstances(settings, TASK_INSTANCES_IGNORE_NEW));
    PP_SET(ITaskDefinition_get_Actions(*definition, &actions));
    if (SUCCEEDED(hr) && !actions) hr = E_FAIL;
    PP_SET(IActionCollection_Create(actions, TASK_ACTION_EXEC, &action));
    if (SUCCEEDED(hr) && !action) hr = E_FAIL;
    PP_SET(IAction_QueryInterface(action, &IID_IExecAction, (void **)&exec));
    if (SUCCEEDED(hr) && !exec) hr = E_FAIL;
    PP_SET(IExecAction_put_Path(exec, path));
    PP_SET(IExecAction_put_Arguments(exec, args));
    PP_SET(IExecAction_put_WorkingDirectory(exec, cwd));
#undef PP_SET
    SysFreeString(user); SysFreeString(path); SysFreeString(args); SysFreeString(cwd); SysFreeString(limit);
    if (exec) IExecAction_Release(exec);
    if (action) IAction_Release(action);
    if (actions) IActionCollection_Release(actions);
    if (settings) ITaskSettings_Release(settings);
    if (principal) IPrincipal_Release(principal);
    if (SUCCEEDED(hr) && !PpDefinitionSafe(*definition, p)) hr = E_ACCESSDENIED;
    return hr;
}

/* The cookie only selects the fail-closed route. It never authorizes anything.
   Deleting/spoofing it can disable the convenience or cause a visible refusal,
   not select a different privileged executable/action. */
static BOOL PpConfigured(void) {
    DWORD value = 0, size = sizeof(value);
    return RegGetValueW(HKEY_CURRENT_USER, PP_COOKIE, L"Enabled", RRF_RT_REG_DWORD,
                         NULL, &value, &size) == ERROR_SUCCESS && size == sizeof(value) && value == 1;
}

static BOOL PpSetCookie(BOOL enable) {
    if (!enable) {
        LONG error = RegDeleteKeyValueW(HKEY_CURRENT_USER, PP_COOKIE, L"Enabled");
        return error == ERROR_SUCCESS || error == ERROR_FILE_NOT_FOUND;
    }
    HKEY key = NULL;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, PP_COOKIE, 0, NULL, 0, KEY_SET_VALUE,
                        NULL, &key, NULL) != ERROR_SUCCESS) return FALSE;
    DWORD one = 1;
    LONG error = RegSetValueExW(key, L"Enabled", 0, REG_DWORD, (BYTE *)&one, sizeof(one));
    RegCloseKey(key);
    return error == ERROR_SUCCESS;
}

/* Setup is an explicit elevation-only mode, before normal Hub path/config/UI
   initialization. In over-the-shoulder consent, a different administrator is
   refused: no task is registered for a different account. */
static HRESULT PpInstall(const wchar_t *approvedSid, BOOL remove) {
    PpContext p = {0};
    ITaskService *service = NULL;
    ITaskFolder *folder = NULL, *root = NULL;
    IRegisteredTask *task = NULL;
    ITaskDefinition *definition = NULL;
    HRESULT hr = E_ACCESSDENIED;
    BSTR taskName = NULL;
    BOOL registered = FALSE;
    if (!PpIsElevated() || !PpIdentity(&p) || !approvedSid || wcscmp(approvedSid, p.sid)) goto done;
    if (remove) {
        _snwprintf(p.task, 224, L"Pilot-%s", p.sid);
    } else if (!PpPaths(&p, TRUE) || !PpWritePayload(&p)) goto done;
    hr = PpConnect(&service);
    if (FAILED(hr)) goto done;
    if (remove) {
        hr = PpGetTask(service, &p, &folder, &task);
        if (hr == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND) || hr == HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND)) {
            /* Already absent is a successful explicit removal, not a reason
               to leave a stale fail-closed route selected forever. */
            hr = PpSetCookie(FALSE) ? S_OK : E_FAIL;
            goto done;
        }
        if (SUCCEEDED(hr)) {
            BSTR name = SysAllocString(p.task);
            hr = name ? ITaskFolder_DeleteTask(folder, name, 0) : E_OUTOFMEMORY;
            SysFreeString(name);
        }
        if (SUCCEEDED(hr) && !PpSetCookie(FALSE)) hr = E_FAIL;
        goto done;
    }
    BSTR folderName = SysAllocString(PP_FOLDER), sddl = NULL;
    wchar_t descriptor[512];
    if (!folderName || !PpTaskSddl(&p, descriptor)) { SysFreeString(folderName); hr = E_OUTOFMEMORY; goto done; }
    if (!PpTaskDescriptor(descriptor, p.userSid)) { SysFreeString(folderName); hr = E_ACCESSDENIED; goto done; }
    hr = ITaskService_GetFolder(service, folderName, &folder);
    if (hr == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND) || hr == HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND)) {
        BSTR slash = SysAllocString(L"\\");
        VARIANT security; VariantInit(&security);
        security.vt = VT_BSTR; security.bstrVal = SysAllocString(L"O:BAG:BAD:P(A;;FA;;;SY)(A;;FA;;;BA)(A;;GRGX;;;BU)");
        hr = slash && security.bstrVal ? S_OK : E_OUTOFMEMORY;
        if (SUCCEEDED(hr) && !PpTaskDescriptor(security.bstrVal, NULL)) hr = E_ACCESSDENIED;
        if (SUCCEEDED(hr)) hr = ITaskService_GetFolder(service, slash, &root);
        if (SUCCEEDED(hr) && !root) hr = E_FAIL;
        if (SUCCEEDED(hr)) hr = ITaskFolder_CreateFolder(root, folderName, security, &folder);
        VariantClear(&security); SysFreeString(slash);
    }
    SysFreeString(folderName);
    if (SUCCEEDED(hr) && !folder) hr = E_FAIL;
    if (SUCCEEDED(hr)) hr = ITaskFolder_GetSecurityDescriptor(folder, OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION, &sddl);
    if (SUCCEEDED(hr) && !PpTaskDescriptor(sddl, NULL)) hr = E_ACCESSDENIED;
    SysFreeString(sddl);
    if (FAILED(hr)) goto done;
    /* Never repair/adopt an existing task with unsafe ownership/permissions. */
    taskName = SysAllocString(p.task);
    hr = taskName ? ITaskFolder_GetTask(folder, taskName, &task) : E_OUTOFMEMORY;
    if (SUCCEEDED(hr) && !task) hr = E_FAIL;
    if (SUCCEEDED(hr)) {
        sddl = NULL;
        hr = IRegisteredTask_GetSecurityDescriptor(task, OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION, &sddl);
        if (SUCCEEDED(hr) && !PpTaskDescriptor(sddl, p.userSid)) hr = E_ACCESSDENIED;
        SysFreeString(sddl);
        IRegisteredTask_Release(task); task = NULL;
    } else if (hr == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)) hr = S_OK;
    if (FAILED(hr)) goto done;
    hr = PpNewDefinition(service, &p, &definition);
    if (SUCCEEDED(hr) && !definition) hr = E_FAIL;
    if (FAILED(hr)) goto done;
    VARIANT user, password, security; VariantInit(&user); VariantInit(&password); VariantInit(&security);
    user.vt = VT_BSTR; user.bstrVal = SysAllocString(p.sid);
    security.vt = VT_BSTR; security.bstrVal = SysAllocString(descriptor);
    if (!user.bstrVal || !security.bstrVal) hr = E_OUTOFMEMORY;
    else {
        hr = ITaskFolder_RegisterTaskDefinition(folder, taskName, definition,
             TASK_CREATE_OR_UPDATE | TASK_DONT_ADD_PRINCIPAL_ACE | TASK_IGNORE_REGISTRATION_TRIGGERS,
             user, password, TASK_LOGON_INTERACTIVE_TOKEN, security, &task);
        registered = SUCCEEDED(hr);
    }
    VariantClear(&user); VariantClear(&password); VariantClear(&security);
    if (SUCCEEDED(hr) && !task) hr = E_FAIL;
    /* Register does NOT run Pilot. Read back the service's real descriptor and
       definition before making the route available. Failure is never a pass. */
    if (SUCCEEDED(hr)) {
        ITaskDefinition *readback = NULL;
        sddl = NULL;
        hr = IRegisteredTask_GetSecurityDescriptor(task, OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION, &sddl);
        if (SUCCEEDED(hr) && !PpTaskDescriptor(sddl, p.userSid)) hr = E_ACCESSDENIED;
        SysFreeString(sddl);
        if (SUCCEEDED(hr)) hr = IRegisteredTask_get_Definition(task, &readback);
        if (SUCCEEDED(hr) && !PpDefinitionSafe(readback, &p)) hr = E_ACCESSDENIED;
        if (readback) ITaskDefinition_Release(readback);
        if (SUCCEEDED(hr) && !PpSetCookie(TRUE)) hr = E_FAIL;
    }
done:
    /* A rejected readback or failed cookie must not knowingly leave our newly
       registered task behind. Keep its name allocated through verification,
       including successful-null COM results, so cleanup needs no allocation.
       Preserve the original failure even if deletion succeeds. Cleanup itself
       can fail; the UI reports possible residual state, never a rollback claim.
       An existing route cookie stays fail-closed until explicit removal/repair. */
    if (registered && FAILED(hr)) (void)ITaskFolder_DeleteTask(folder, taskName, 0);
    SysFreeString(taskName);
    if (definition) ITaskDefinition_Release(definition);
    if (task) IRegisteredTask_Release(task);
    if (folder) ITaskFolder_Release(folder);
    if (root) ITaskFolder_Release(root);
    if (service) ITaskService_Release(service);
    PpClose(&p);
    return hr;
}

static BOOL PpHandleCommandLine(int *result) {
    int argc = 0;
    LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) return FALSE;
    BOOL install = argc >= 2 && !wcscmp(argv[1], L"--install-protected-pilot");
    BOOL remove = argc >= 2 && !wcscmp(argv[1], L"--remove-protected-pilot");
    if (!install && !remove) { LocalFree(argv); return FALSE; }
    HRESULT init = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    HRESULT hr = argc == 3 && SUCCEEDED(init) ? PpInstall(argv[2], remove) : E_INVALIDARG;
    if (SUCCEEDED(init)) CoUninitialize();
    wchar_t message[800];
    if (SUCCEEDED(hr)) wcscpy(message, remove ?
        L"Protected Pilot opening removed. Protected files were retained; startup preferences and DNS were not changed." :
        L"Protected Pilot opening is ready for this Windows user. Hub Open can now request only this protected Pilot build without another consent prompt.\n\nPilot was not launched; DNS and existing startup preferences were not changed. Guard and Lighting are not included.");
    else _snwprintf(message, 800,
        L"Protected Pilot setup was not completed (0x%08lX).\n\nNo application was launched and no automatic fallback was attempted. Use the same Windows account that approved setup. Unsafe paths, permissions or tasks are refused, not repaired or adopted. Failed setup requests removal of any task it registered, but cleanup can also fail: protected files or a task may remain. Do not use a remaining task after failed setup; administrative cleanup may be needed. Existing startup preferences were not changed.", (unsigned long)hr);
    message[799] = 0;
    MessageBoxW(NULL, message, L"Project Hub - protected Pilot opening", MB_OK | (SUCCEEDED(hr) ? MB_ICONINFORMATION : MB_ICONERROR));
    *result = SUCCEEDED(hr) ? 0 : 1;
    LocalFree(argv);
    return TRUE;
}

static void PpRequestSetup(HWND owner, BOOL remove) {
    PpContext p = {0};
    if (!PpIdentity(&p)) return;
    const wchar_t *question = remove ?
        L"Remove the approved on-demand Pilot task?\n\nThis needs Windows administrator consent. It does not delete files, stop Pilot, alter DNS, or change existing startup preferences. Ordinary direct opening may ask for consent again." :
        L"Approve protected Pilot opening for this Windows user?\n\nWindows will ask for administrator consent once. Setup copies only this Hub's embedded Pilot into a versioned, administrator-owned Program Files directory and registers one fixed, interactive-user on-demand task. Future protected updates may ask again. No arbitrary programs, scripts, passwords, SYSTEM account, UAC change or automatic startup change. Guard and Lighting are not included.\n\nExisting startup tasks are not used as approval. Pilot is not launched during setup.";
    if (MessageBoxW(owner, question, L"Protected Pilot opening", MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) != IDYES) return;
    wchar_t args[256];
    _snwprintf(args, 256, L"%s %s", remove ? L"--remove-protected-pilot" : L"--install-protected-pilot", p.sid);
    SHELLEXECUTEINFOW launch = {0};
    launch.cbSize = sizeof(launch); launch.hwnd = owner;
    launch.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI;
    launch.lpVerb = L"runas"; launch.lpFile = g_exePath; launch.lpParameters = args;
    launch.lpDirectory = g_exeDir; launch.nShow = SW_SHOWNORMAL;
    BOOL ok = ShellExecuteExW(&launch);
    if (launch.hProcess) CloseHandle(launch.hProcess);
    if (!ok) MessageBoxW(owner, L"Protected setup was cancelled or could not start. No fallback launch was attempted.",
                          L"Protected Pilot opening", MB_OK | MB_ICONINFORMATION);
}

/* Scheduler RPC and file verification stay off the UI thread. One owned job
   at a time, no polling thread, detached pointers, indefinite UI wait or
   force-termination. The worker has no foreground/show authority. */
typedef struct {
    HANDLE thread;
    LONG cancel;
    ULONG serial;
    wchar_t source[MAX_PATH];
    HRESULT result;
} PpLaunchJob;
static PpLaunchJob g_ppJob;

static DWORD WINAPI PpLaunchWorker(LPVOID argument) {
    PpLaunchJob *job = argument;
    PpContext p = {0};
    ITaskService *service = NULL;
    ITaskFolder *folder = NULL;
    IRegisteredTask *task = NULL;
    ITaskDefinition *definition = NULL;
    IRunningTask *running = NULL;
    HRESULT init = CoInitializeEx(NULL, COINIT_MULTITHREADED), hr = E_ACCESSDENIED;
    HANDLE source = INVALID_HANDLE_VALUE;
    if (FAILED(init)) { hr = init; goto done; }
    if (!PpPaths(&p, FALSE) || !PpLockPayload(&p, p.image)) goto done;
    /* A newer local Pilot must not silently run an older protected build.
       Holding the source handle also prevents a replacement during approval. */
    source = CreateFileW(job->source, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                          FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (source == INVALID_HANDLE_VALUE || !PpBytesMatch(source, p.payload, p.size)) goto done;
    hr = PpConnect(&service);
    if (SUCCEEDED(hr)) hr = PpGetTask(service, &p, &folder, &task);
    if (SUCCEEDED(hr)) hr = IRegisteredTask_get_Definition(task, &definition);
    if (SUCCEEDED(hr) && !PpDefinitionSafe(definition, &p)) hr = E_ACCESSDENIED;
    if (SUCCEEDED(hr) && InterlockedCompareExchange(&job->cancel, 0, 0)) hr = HRESULT_FROM_WIN32(ERROR_CANCELLED);
    if (SUCCEEDED(hr)) {
        VARIANT empty; VariantInit(&empty);
        hr = IRegisteredTask_Run(task, empty, &running); /* No caller-supplied arguments. */
        if (SUCCEEDED(hr) && !running) hr = E_FAIL;
    }
done:
    if (running) IRunningTask_Release(running);
    if (definition) ITaskDefinition_Release(definition);
    if (task) IRegisteredTask_Release(task);
    if (folder) ITaskFolder_Release(folder);
    if (service) ITaskService_Release(service);
    if (source != INVALID_HANDLE_VALUE) CloseHandle(source);
    PpClose(&p);
    if (SUCCEEDED(init)) CoUninitialize();
    job->result = hr;
    return 0;
}

static void PpCancelLaunch(void) { InterlockedExchange(&g_ppJob.cancel, 1); }

static BOOL PpStartLaunch(const wchar_t *source, ULONG serial) {
    if (g_ppJob.thread) {
        if (WaitForSingleObject(g_ppJob.thread, 0) != WAIT_OBJECT_0) return FALSE;
        CloseHandle(g_ppJob.thread); g_ppJob.thread = NULL;
    }
    ZeroMemory(&g_ppJob, sizeof(g_ppJob));
    if (!source || wcslen(source) >= MAX_PATH) return FALSE;
    wcscpy(g_ppJob.source, source); g_ppJob.serial = serial;
    g_ppJob.thread = CreateThread(NULL, 0, PpLaunchWorker, &g_ppJob, 0, NULL);
    return g_ppJob.thread != NULL;
}

static BOOL PpPollLaunch(ULONG serial, BOOL *started, DWORD *error) {
    if (!g_ppJob.thread || g_ppJob.serial != serial ||
        WaitForSingleObject(g_ppJob.thread, 0) != WAIT_OBJECT_0) return FALSE;
    CloseHandle(g_ppJob.thread); g_ppJob.thread = NULL;
    *started = SUCCEEDED(g_ppJob.result);
    *error = (DWORD)g_ppJob.result;
    return TRUE;
}

static void PpShowSetupMenu(HWND owner) {
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    AppendMenuW(menu, MF_STRING, 1, L"Approve / update protected Pilot opening...");
    AppendMenuW(menu, MF_STRING, 2, L"Remove protected Pilot opening...");
    POINT point; GetCursorPos(&point);
    UINT choice = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_LEFTALIGN,
                                  point.x, point.y, 0, owner, NULL);
    DestroyMenu(menu);
    if (choice == 1 || choice == 2) PpRequestSetup(owner, choice == 2);
}

static BOOL PpRetargetLaunch(ULONG oldSerial, ULONG newSerial) {
    if (!g_ppJob.thread || g_ppJob.serial != oldSerial) return FALSE;
    g_ppJob.serial = newSerial; /* UI-owned; worker never reads it. */
    return TRUE;
}
