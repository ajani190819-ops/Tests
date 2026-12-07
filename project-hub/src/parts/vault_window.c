/* Manual local backup + isolated opt-in cloud vault. Network/file payloads are
   never UI markup or executable input. Workers own immutable jobs and no HWND;
   the UI reads a result only after the thread has actually exited. */
#include <wincrypt.h>
#define HV_HOST L"ckwxwjorkqlrkiwmfkcp.supabase.co"
#define HV_API L"/functions/v1/hub-vault"
#define HV_SOURCE 2101
#define HV_LIST 2102
#define HV_SAVE_SETTINGS 2103
#define HV_SAVE_COLOURS 2104
#define HV_UPLOAD 2105
#define HV_RESTORE 2106
#define HV_REFRESH 2107
#define HV_FOLDER 2108
#define HV_ENABLE 2109
#define HV_DISABLE 2110
#define HV_CHECK 2111
#define HV_COPY_KEY 2112
#define HV_KEY_EDIT 2113
#define HV_IMPORT_KEY 2114
#define HV_STATUS 2115
#define HV_DELETE 2116

enum { HV_JOB_STATUS, HV_JOB_LIST, HV_JOB_UPLOAD, HV_JOB_GET, HV_JOB_DELETE };
typedef struct {
    int op, kind; DWORD code;
    char key[67], id[33], body[HV_BYTES+1], reply[HV_BYTES+1];
} HvJob;
static HWND g_hvWindow, g_hvList, g_hvSource, g_hvStatus, g_hvKeyEdit;
static HBRUSH g_hvBrush;
static HvVersion g_hvVersions[HV_VERSIONS];
static int g_hvCount;
static char g_hvKey[67];
static BOOL g_hvEnabled, g_hvReady;
static HANDLE g_hvThread;
static HvJob *g_hvJob;
static BOOL g_hvDiscardResult;
static int g_hvScrollX, g_hvScrollY;

static void HvMessage(const wchar_t *text) {
    if (g_hvStatus) SetWindowTextW(g_hvStatus, text);
}
static BOOL HvCloudSource(void) { return SendMessageW(g_hvSource, CB_GETCURSEL, 0, 0) == 1; }
static int HvSelection(void) {
    LRESULT index = SendMessageW(g_hvList, LB_GETCURSEL, 0, 0);
    return index >= 0 && index < g_hvCount ? (int)index : -1;
}
static BOOL HvEnabledOnDisk(void) {
    wchar_t cfg[MAX_PATH]; BranchCfgPath(cfg, MAX_PATH);
    return GetPrivateProfileIntW(L"CloudVault", L"Enabled", 0, cfg) == 1;
}
static BOOL HvSetEnabled(BOOL on) {
    wchar_t cfg[MAX_PATH]; BranchCfgPath(cfg, MAX_PATH);
    return WritePrivateProfileStringW(L"CloudVault", L"Enabled", on ? L"1" : L"0", cfg);
}
static BOOL HvKeyPath(wchar_t path[MAX_PATH]) {
    int n = _snwprintf(path, MAX_PATH, L"%ls\\ProjectHub\\vault-key.dpapi", g_localApp);
    return n > 0 && n < MAX_PATH;
}
static BOOL HvLoadKey(char out[67]) {
    wchar_t path[MAX_PATH]; HvFile file;
    out[0] = 0;
    if (!HvKeyPath(path) || !HvRead(&file, path, 4096)) return FALSE;
    if (!file.existed) return FALSE;
    DATA_BLOB input = {file.beforeLen, (BYTE *)file.before}, clear = {0, NULL};
    BOOL ok = CryptUnprotectData(&input, NULL, NULL, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &clear);
    if (ok) {
        ok = clear.cbData == 66 && !memchr(clear.pbData, 0, clear.cbData);
        if (ok) { memcpy(out, clear.pbData, 66); out[66] = 0; ok = HvKey(out); }
        SecureZeroMemory(clear.pbData, clear.cbData); LocalFree(clear.pbData);
    }
    free(file.before); if (!ok) SecureZeroMemory(out, 67); return ok;
}
static BOOL HvStoreKey(const char *key, BOOL replace) {
    if (!HvKey(key)) return FALSE;
    wchar_t path[MAX_PATH]; if (!HvKeyPath(path)) return FALSE;
    DATA_BLOB input = {66, (BYTE *)key}, encrypted = {0, NULL};
    if (!CryptProtectData(&input, L"Project Hub vault capability", NULL, NULL, NULL,
                          CRYPTPROTECT_UI_FORBIDDEN, &encrypted)) return FALSE;
    BOOL ok;
    if (replace && FileExistsW(path)) {
        char id[33]; wchar_t leaf[90], archive[MAX_PATH];
        ok = HvRandom(id, 16);
        if (ok) {
            _snwprintf(leaf, 90, L"Keys\\%hs.dpapi", id);
            ok = HvPath(archive, leaf);
            if (ok) {
                wchar_t dir[MAX_PATH]; wcscpy(dir, archive); *wcsrchr(dir, L'\\') = 0; EnsureDirTree(dir);
                ok = CopyFileW(path, archive, TRUE);
            }
        }
        if (ok) ok = HvReplace(path, (const char *)encrypted.pbData, encrypted.cbData);
    } else ok = HvNewFile(path, (const char *)encrypted.pbData, encrypted.cbData);
    SecureZeroMemory(encrypted.pbData, encrypted.cbData); LocalFree(encrypted.pbData); return ok;
}
static void HvControls(void) {
    if (!g_hvWindow) return;
    BOOL idle = !g_hvThread, cloud = HvCloudSource(), selected = HvSelection() >= 0;
    const int ordinary[] = {HV_SOURCE, HV_SAVE_SETTINGS, HV_SAVE_COLOURS, HV_FOLDER, HV_KEY_EDIT, HV_IMPORT_KEY};
    for (size_t i = 0; i < sizeof(ordinary)/sizeof(*ordinary); i++) EnableWindow(GetDlgItem(g_hvWindow, ordinary[i]), idle);
    EnableWindow(GetDlgItem(g_hvWindow, HV_ENABLE), idle && !g_hvEnabled);
    EnableWindow(GetDlgItem(g_hvWindow, HV_DISABLE), idle && g_hvEnabled);
    EnableWindow(GetDlgItem(g_hvWindow, HV_CHECK), idle && g_hvEnabled);
    EnableWindow(GetDlgItem(g_hvWindow, HV_COPY_KEY), idle && HvKey(g_hvKey));
    EnableWindow(GetDlgItem(g_hvWindow, HV_UPLOAD), idle && !cloud && selected && g_hvEnabled && g_hvReady);
    EnableWindow(GetDlgItem(g_hvWindow, HV_DELETE), idle && cloud && selected && g_hvEnabled && g_hvReady);
    EnableWindow(GetDlgItem(g_hvWindow, HV_REFRESH), idle && (!cloud || (g_hvEnabled && g_hvReady)));
    EnableWindow(GetDlgItem(g_hvWindow, HV_RESTORE), idle && selected && (!cloud || (g_hvEnabled && g_hvReady)));
    EnableWindow(g_hvList, idle);
}
static void HvFillList(void) {
    SendMessageW(g_hvList, LB_RESETCONTENT, 0, 0);
    for (int i = 0; i < g_hvCount; i++) {
        wchar_t text[160]; const HvVersion *v = &g_hvVersions[i];
        _snwprintf(text, 160, L"%hs  |  %ls  |  %.8hs", v->when,
                    v->kind == HV_SETTINGS ? L"Preferences" : L"Named colours / palettes", v->id);
        SendMessageW(g_hvList, LB_ADDSTRING, 0, (LPARAM)text);
    }
    if (g_hvCount) SendMessageW(g_hvList, LB_SETCURSEL, 0, 0);
    HvControls();
}
static void HvLoadLocalList(void) {
    int count = HvLocalHistory(g_hvVersions); g_hvCount = count < 0 ? 0 : count;
    HvFillList();
    HvMessage(count < 0 ? L"Could not read local backups. Nothing was changed." :
        L"Local history: newest 64 shown; no files are automatically deleted. Select a version to preview its restore.");
}
static DWORD WINAPI HvNetwork(void *context) {
    HvJob *job = (HvJob *)context;
    HINTERNET session = NULL, connection = NULL, request = NULL;
    ULONGLONG started = GetTickCount64();
    if (!HvKey(job->key)) return 0;
    session = WinHttpOpen(L"ProjectHub-Vault/1", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
                           WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) goto done;
    if (!WinHttpSetTimeouts(session, 5000, 5000, 5000, 5000)) goto done;
    connection = WinHttpConnect(session, HV_HOST, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!connection) goto done;
    wchar_t path[180], headers[300]; const wchar_t *method = L"GET";
    if (job->op == HV_JOB_STATUS) wcscpy(path, HV_API L"/status");
    else if (job->op == HV_JOB_GET || job->op == HV_JOB_DELETE) {
        if (!HvHexId(job->id, 32)) goto done;
        _snwprintf(path, 180, HV_API L"/version/%hs", job->id);
        if (job->op == HV_JOB_DELETE) method = L"DELETE";
    } else { wcscpy(path, HV_API L"/versions"); if (job->op == HV_JOB_UPLOAD) method = L"POST"; }
    request = WinHttpOpenRequest(connection, method, path, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!request) goto done;
    /* Fixed HTTPS origin and no redirects: a key/body never follows Location. */
    DWORD redirect = WINHTTP_OPTION_REDIRECT_POLICY_NEVER, disabled = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION;
    if (!WinHttpSetOption(request, WINHTTP_OPTION_REDIRECT_POLICY, &redirect, sizeof(redirect)) ||
        !WinHttpSetOption(request, WINHTTP_OPTION_DISABLE_FEATURE, &disabled, sizeof(disabled))) goto done;
    _snwprintf(headers, 300, L"X-Hub-Vault-Key: %hs\r\nContent-Type: text/plain; charset=utf-8\r\nX-Hub-Request-Key: %hs\r\nX-Hub-Kind: %ls\r\n",
                job->key, job->id, job->kind == HV_SETTINGS ? L"s" : L"c");
    DWORD bodyLen = job->op == HV_JOB_UPLOAD ? (DWORD)strlen(job->body) : 0;
    if (!WinHttpSendRequest(request, headers, (DWORD)-1, bodyLen ? job->body : WINHTTP_NO_REQUEST_DATA, bodyLen, bodyLen, 0) ||
        !WinHttpReceiveResponse(request, NULL)) goto done;
    DWORD size = sizeof(job->code);
    if (!WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &job->code, &size, WINHTTP_NO_HEADER_INDEX)) goto done;
    size_t used = 0;
    for (;;) {
        if (GetTickCount64() - started > 20000) { job->code = 0; break; }
        char extra; DWORD got = 0;
        if (!WinHttpReadData(request, used < HV_BYTES ? job->reply + used : &extra,
                            used < HV_BYTES ? (DWORD)(HV_BYTES-used) : 1, &got)) { job->code = 0; break; }
        if (!got) {
            if (!used || memchr(job->reply, 0, used)) job->code = 0;
            else job->reply[used] = 0;
            break;
        }
        if (used == HV_BYTES) { job->code = 0; break; }
        used += got;
    }
    SecureZeroMemory(headers, sizeof(headers));
done:
    if (request) WinHttpCloseHandle(request);
    if (connection) WinHttpCloseHandle(connection);
    if (session) WinHttpCloseHandle(session);
    SecureZeroMemory(job->key, sizeof(job->key));
    return 0;
}
static BOOL HvStartJob(int op, const HvVersion *version, const char *body) {
    if (g_hvThread || !g_hvEnabled || !HvEnabledOnDisk() || !HvKey(g_hvKey) || (op != HV_JOB_STATUS && !g_hvReady)) return FALSE;
    HvJob *job = (HvJob *)calloc(1, sizeof(*job)); if (!job) return FALSE;
    job->op = op; memcpy(job->key, g_hvKey, sizeof(job->key));
    if (version) { memcpy(job->id, version->id, sizeof(job->id)); job->kind = version->kind; }
    if (body) {
        if (strlen(body) > HV_BYTES) { SecureZeroMemory(job, sizeof(*job)); free(job); return FALSE; }
        strcpy(job->body, body);
    }
    g_hvDiscardResult = FALSE;
    g_hvJob = job; g_hvThread = CreateThread(NULL, 0, HvNetwork, job, 0, NULL);
    if (!g_hvThread) { SecureZeroMemory(job, sizeof(*job)); free(job); g_hvJob = NULL; return FALSE; }
    HvControls(); HvMessage(L"Working on your explicit request. You can close this window; no restore happens unless you confirm it here."); return TRUE;
}
static void HvPreviewRestore(const char *text, int kind) {
    HvPlan plan; ZeroMemory(&plan, sizeof(plan));
    wchar_t prompt[4200]; prompt[0] = 0;
    if (kind == HV_SETTINGS) {
        HvSettings desired;
        if (!HvParseSettings(text, strlen(text), &desired) || !HvPrepareSettings(&plan, &desired)) goto invalid;
        HvSettings current = HvSettingsFromPlan(&plan);
        static const wchar_t *modes[3] = {L"Sweep while held", L"Press-to-glide", L"Short glide"};
        _snwprintf(prompt, 4200,
            L"Restore these three preferences?\n\nHold: %ls -> %ls\nKeyboard Balance Colours: %ls -> %ls\nSteady Colours: %ls -> %ls\n\n"
            L"Only these fields change. Local undo originals are kept first.\nHardware/calibration, Bar settings, palettes, camera/mic consent, DNS, security and update sources stay local and unchanged.",
            modes[current.hold], modes[desired.hold], current.balance ? L"On" : L"Off", desired.balance ? L"On" : L"Off",
            current.smooth ? L"On" : L"Off", desired.smooth ? L"On" : L"Off");
    } else if (kind == HV_COLOURS) {
        wchar_t path[MAX_PATH]; ColourLibrary incoming, local, merged; int added = 0;
        SetKblPath(path, MAX_PATH, L"colour-library.txt"); plan.count = 1;
        if (!ParseColourLibrary(text, strlen(text), &incoming) || !HvRead(&plan.files[0], path, HV_BYTES)) goto invalid;
        HvFile *f = &plan.files[0]; ZeroMemory(&local, sizeof(local));
        if (f->existed && !ParseColourLibrary(f->before, f->beforeLen, &local)) goto invalid;
        if (!HvMergeColours(&local, &incoming, &merged, &added)) {
            HvMessage(L"Import refused: a name has different colours/widths, or the 32-entry library is full. Rename or free an entry in Prism first; nothing was overwritten.");
            HvFreePlan(&plan); return;
        }
        if (!added) { HvMessage(L"All imported names already match. No change is needed."); HvFreePlan(&plan); return; }
        f->after = FormatColourLibrary(&merged); if (!f->after) goto invalid;
        f->afterLen = (DWORD)strlen(f->after);
        _snwprintf(prompt, 4200, L"Import %d new named colours/palettes?\n\nExisting names are preserved. This copies only names, RGB stops and widths.\n"
            L"It does not apply an effect, change LEDs, transfer calibration/mappings or enable sensors.\n\nIncoming names:\n", added);
        for (int i = 0; i < COLOUR_LIBRARY_MAX; i++) if (incoming.entry[i].name[0]) {
            wcsncat(prompt, incoming.entry[i].name, 48); wcscat(prompt, L"\n");
        }
    } else goto invalid;
    if (MessageBoxW(g_hvWindow, prompt, L"Preview restore - no changes yet", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) {
        HvMessage(L"Restore cancelled. Nothing was changed."); HvFreePlan(&plan); return;
    }
    wchar_t undo[MAX_PATH];
    if (!HvSaveOriginals(&plan, undo)) { HvMessage(L"Could not save local undo originals. Restore refused; no settings changed."); HvFreePlan(&plan); return; }
    int result = HvCommit(&plan, plan.count, HvDiskSame, HvDiskWrite);
    if (result == HV_APPLIED) {
        HvMessage(L"Restore saved. Reopen Prism's colour library to see new names. Local undo originals are in Backups\\Undo; no cloud settings were applied automatically.");
        if (g_setHwnd) {
            int mode = HoldModeCurrent();
            for (int i = 0; i < 3; i++) SendMessageW(g_setHold[i], BM_SETCHECK, i == mode ? BST_CHECKED : BST_UNCHECKED, 0);
            SendMessageW(g_setBalance, BM_SETCHECK, BalanceCurrent() ? BST_CHECKED : BST_UNCHECKED, 0);
            SendMessageW(g_setSmooth, BM_SETCHECK, SmoothCurrent() ? BST_CHECKED : BST_UNCHECKED, 0);
        }
    } else if (result == HV_PARTIAL) {
        HvMessage(L"Restore did not complete and an original could not be put back safely. Local originals remain in Backups\\Undo; no success is claimed. Open that folder before making further edits.");
    } else HvMessage(result == HV_CONFLICT ? L"Local files changed after preview. Restore refused/rolled back; preview again. Undo originals are retained." :
         L"A local write failed. Completed writes were rolled back. Undo originals are retained; retry only when ready.");
    HvFreePlan(&plan); return;
invalid:
    HvFreePlan(&plan); HvMessage(L"Unsupported, corrupt or unreadable snapshot/local file. Nothing was changed. Newer formats are never treated as empty/default data.");
}
static void HvCompleteJob(void) {
    if (!g_hvThread || WaitForSingleObject(g_hvThread, 0) != WAIT_OBJECT_0) return;
    CloseHandle(g_hvThread); g_hvThread = NULL;
    HvJob *job = g_hvJob; g_hvJob = NULL;
    if (g_hvWindow && !g_hvDiscardResult) {
        if (job->code != 200) {
            wchar_t message[400];
            _snwprintf(message, 400, L"Cloud request not confirmed (HTTP %lu; 0 means incomplete/network failure). Local backups are intact. "
                L"Approval may be needed; 429 means retry later, 507 means storage/version limit. An upload retry uses the SAME selected local snapshot and key.", (unsigned long)job->code);
            HvMessage(message); if (job->code == 401 || job->code == 403) g_hvReady = FALSE;
        } else if (job->op == HV_JOB_STATUS) {
            char pair[13]; int state = HvReady(job->reply, pair); g_hvReady = state == 1;
            if (state == 2) {
                wchar_t message[300]; _snwprintf(message, 300, L"Cloud approval code: %hs\r\nTell the agent this CODE only, not your recovery key. Approval expires after 20 minutes; then click Check connection. No snapshots have been uploaded.", pair); HvMessage(message);
            } else HvMessage(state == 1 ? L"Cloud connection approved. Choose Cloud history and Refresh, or explicitly upload a selected local snapshot. Nothing syncs automatically." : L"Invalid cloud response; access is not enabled.");
        } else if (job->op == HV_JOB_LIST) {
            int count = 0;
            if (HvHistory(job->reply, g_hvVersions, &count)) { g_hvCount = count; HvFillList(); HvMessage(L"Cloud version list loaded. Select a version to preview; restoring still requires confirmation."); }
            else { g_hvCount = 0; HvFillList(); HvMessage(L"Invalid cloud history; no version can be restored."); }
        } else if (job->op == HV_JOB_UPLOAD) {
            char id[33]; HvMessage(HvSaved(job->reply, id) ? L"Cloud save confirmed. Your local snapshot remains. Switch to Cloud history and Refresh to view saved versions." :
                L"Upload reply was invalid; saved state is unknown. Retry the same local snapshot, which retains its original retry key.");
        } else if (job->op == HV_JOB_DELETE) {
            HvMessage(!strcmp(job->reply, "HVD1\ndeleted\n") ? L"Chosen cloud version deleted. Local backups are untouched. Refresh Cloud history." : L"Deletion not confirmed. Refresh the list before taking another action.");
        } else if (job->op == HV_JOB_GET) HvPreviewRestore(job->reply, job->kind);
        HvControls();
    }
    if (g_hvWindow && g_hvDiscardResult) { HvMessage(L"The previous closed-window request has finished. Its result was discarded; no restore was applied. Refresh/check when ready."); HvControls(); }
    SecureZeroMemory(job, sizeof(*job)); free(job);
}
static void HvEnableCloud(BOOL import) {
    char key[67] = ""; wchar_t entered[80] = L"";
    if (import) {
        GetWindowTextW(g_hvKeyEdit, entered, 80);
        int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, entered, -1, key, 67, NULL, NULL);
        SecureZeroMemory(entered, sizeof(entered)); SetWindowTextW(g_hvKeyEdit, L"");
        if (!n || !HvKey(key)) { HvMessage(L"Recovery key must be v_ followed by exactly 64 lowercase hexadecimal characters. Existing keys are preserved."); goto done; }
    }
    if (MessageBoxW(g_hvWindow,
        import ? L"Use this recovery key for optional cloud access? Any previous encrypted key is retained locally. The key grants access to its backups; never send it in chat. No snapshot is uploaded now." :
        L"Enable manual cloud backup on Supabase? This creates/opens a SEPARATE vault key, not your Notes key. Pairing approval is required. No snapshot is uploaded now, no automatic sync runs, and you can disable access anytime. Free-service limits/outages can apply.",
        L"Optional cloud access", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) goto done;
    if (import) {
        if (!HvStoreKey(key, TRUE)) { HvMessage(L"Could not protect/store the recovery key. Existing key retained; cloud remains unchanged."); goto done; }
    } else if (!HvLoadKey(key)) {
        wchar_t path[MAX_PATH];
        if (!HvKeyPath(path) || GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES || GetLastError() != ERROR_FILE_NOT_FOUND) {
            HvMessage(L"Existing key is unreadable or unavailable. It was NOT reset or rotated. Use your saved recovery key explicitly if needed."); goto done;
        }
        strcpy(key, "v_");
        if (!HvRandom(key + 2, 32) || !HvStoreKey(key, FALSE)) { HvMessage(L"Could not create/protect the key. Cloud access remains off."); goto done; }
    }
    if (!HvSetEnabled(TRUE)) { HvMessage(L"Key retained safely, but could not save opt-in. Cloud access is off."); goto done; }
    memcpy(g_hvKey, key, sizeof(g_hvKey)); g_hvEnabled = TRUE; g_hvReady = FALSE;
    if (!HvStartJob(HV_JOB_STATUS, NULL, NULL)) HvMessage(L"Cloud enabled locally. Click Check connection when ready; no snapshot was uploaded.");
done:
    SecureZeroMemory(key, sizeof(key)); HvControls();
}
static void HvCopyKey(void) {
    if (!HvKey(g_hvKey) || MessageBoxW(g_hvWindow,
        L"Copy your recovery key to the Windows clipboard? Anyone with it can read/delete cloud backups. Clipboard history or clipboard syncing may retain it. Save it privately, never send it in chat. Local DPAPI key storage alone will not survive loss of this Windows account.",
        L"Private recovery key", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return;
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, 67*sizeof(wchar_t)); if (!memory) return;
    wchar_t *text = (wchar_t *)GlobalLock(memory);
    if (!text) { GlobalFree(memory); return; }
    for (int i = 0; i < 67; i++) text[i] = (wchar_t)g_hvKey[i];
    GlobalUnlock(memory);
    BOOL copied = FALSE;
    if (OpenClipboard(g_hvWindow)) {
        if (EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, memory)) copied = TRUE;
        CloseClipboard();
    }
    if (!copied) GlobalFree(memory);
    HvMessage(copied ? L"Recovery key copied at your request. Save it privately; do not share it in chat." : L"Could not copy the recovery key. It is still stored locally.");
}
static void HvSaveSnapshot(int kind) {
    char *body = (char *)malloc(HV_BYTES+1), id[33];
    BOOL ok = body && HvCapture(kind, body) && HvSaveLocal(body, kind, id);
    free(body);
    if (ok) { SendMessageW(g_hvSource, CB_SETCURSEL, 0, 0); HvLoadLocalList();
        for (int i = 0; i < g_hvCount; i++) if (!strcmp(g_hvVersions[i].id, id)) { SendMessageW(g_hvList, LB_SETCURSEL, i, 0); break; }
        HvMessage(L"New immutable LOCAL snapshot saved. Nothing was uploaded. Select it and choose Upload selected only if you want a cloud copy."); }
    else HvMessage(kind == HV_COLOURS ? L"Could not save the colour library. Save a named colour/palette in Prism first; corrupt/newer files are never overwritten." : L"Could not read/validate/write the supported preferences. No snapshot was saved or uploaded.");
}
/* Small screens/high DPI keep every control reachable without changing the
   system DPI or shrinking text. Scroll actual child positions, not just paint. */
static BOOL CALLBACK HvMoveChild(HWND child, LPARAM offset) {
    const POINT *delta = (const POINT *)offset; RECT r;
    GetWindowRect(child, &r); MapWindowPoints(NULL, GetParent(child), (POINT *)&r, 2);
    SetWindowPos(child, NULL, r.left + delta->x, r.top + delta->y, 0, 0,
                 SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE); return TRUE;
}
static void HvScrollTo(HWND hwnd, int x, int y) {
    SCROLLINFO info; ZeroMemory(&info, sizeof(info)); info.cbSize = sizeof(info); info.fMask = SIF_POS;
    info.nPos = x; SetScrollInfo(hwnd, SB_HORZ, &info, TRUE); int nextX = GetScrollPos(hwnd, SB_HORZ);
    info.nPos = y; SetScrollInfo(hwnd, SB_VERT, &info, TRUE); int nextY = GetScrollPos(hwnd, SB_VERT);
    POINT delta = {g_hvScrollX-nextX, g_hvScrollY-nextY}; g_hvScrollX = nextX; g_hvScrollY = nextY;
    if (delta.x || delta.y) { EnumChildWindows(hwnd, HvMoveChild, (LPARAM)&delta); InvalidateRect(hwnd, NULL, TRUE); }
}
static void HvScrollRanges(HWND hwnd) {
    RECT r; GetClientRect(hwnd, &r); int dpi = GetWinDpi(hwnd);
    SCROLLINFO info; ZeroMemory(&info, sizeof(info)); info.cbSize = sizeof(info); info.fMask = SIF_RANGE | SIF_PAGE;
    info.nMax = SetScale(678, dpi)-1; info.nPage = (UINT)(r.right > 0 ? r.right : 1); SetScrollInfo(hwnd, SB_HORZ, &info, TRUE);
    GetClientRect(hwnd, &r); info.nMax = SetScale(614, dpi)-1; info.nPage = (UINT)(r.bottom > 0 ? r.bottom : 1); SetScrollInfo(hwnd, SB_VERT, &info, TRUE);
    HvScrollTo(hwnd, g_hvScrollX, g_hvScrollY);
}
static LRESULT CALLBACK HvWindowProc(HWND hwnd, UINT message, WPARAM wp, LPARAM lp) {
    if (message == WM_SIZE) { HvScrollRanges(hwnd); return 0; }
    if (message == WM_HSCROLL || message == WM_VSCROLL || message == WM_MOUSEWHEEL) {
        int bar = message == WM_HSCROLL ? SB_HORZ : SB_VERT;
        SCROLLINFO info; ZeroMemory(&info, sizeof(info)); info.cbSize = sizeof(info); info.fMask = SIF_ALL;
        GetScrollInfo(hwnd, bar, &info); int target = info.nPos, step = SetScale(28, GetWinDpi(hwnd));
        if (message == WM_MOUSEWHEEL) target -= (GET_WHEEL_DELTA_WPARAM(wp)/WHEEL_DELTA)*step*3;
        else switch (LOWORD(wp)) {
            case SB_LINEUP: target -= step; break; case SB_LINEDOWN: target += step; break;
            case SB_PAGEUP: target -= (int)info.nPage; break; case SB_PAGEDOWN: target += (int)info.nPage; break;
            case SB_THUMBTRACK: target = info.nTrackPos; break; case SB_TOP: target = 0; break; case SB_BOTTOM: target = info.nMax; break;
        }
        HvScrollTo(hwnd, bar == SB_HORZ ? target : g_hvScrollX, bar == SB_VERT ? target : g_hvScrollY); return 0;
    }
    if (message == WM_TIMER) { HvCompleteJob(); return 0; }
    if (message == WM_COMMAND) {
        int id = LOWORD(wp), code = HIWORD(wp), selected = HvSelection();
        if (g_hvThread) return 0;
        if (id == HV_LIST && code == LBN_SELCHANGE) { HvControls(); return 0; }
        if (id == HV_SOURCE && code == CBN_SELCHANGE) {
            g_hvCount = 0; HvFillList();
            if (!HvCloudSource()) HvLoadLocalList();
            else HvMessage(L"Cloud history is manual. Enable/check cloud access, then click Refresh. No network request was made by changing this view.");
        } else if (id == HV_SAVE_SETTINGS) HvSaveSnapshot(HV_SETTINGS);
        else if (id == HV_SAVE_COLOURS) HvSaveSnapshot(HV_COLOURS);
        else if (id == HV_ENABLE) HvEnableCloud(FALSE);
        else if (id == HV_IMPORT_KEY) HvEnableCloud(TRUE);
        else if (id == HV_DISABLE) {
            if (HvSetEnabled(FALSE)) { g_hvEnabled = g_hvReady = FALSE; SecureZeroMemory(g_hvKey, sizeof(g_hvKey)); HvMessage(L"Cloud access disabled locally. Encrypted key, local files and cloud versions are retained. No network requests run in the background."); }
            else HvMessage(L"Could not save disabled state. Cloud opt-in is unchanged; no automatic requests run.");
        } else if (id == HV_COPY_KEY) HvCopyKey();
        else if (id == HV_FOLDER) {
            wchar_t path[MAX_PATH]; if (HvPath(path, L"")) { EnsureDirTree(path); ShellExecuteW(hwnd, L"open", path, NULL, NULL, SW_SHOWNORMAL); }
        } else if (id == HV_CHECK) { if (!HvStartJob(HV_JOB_STATUS, NULL, NULL)) HvMessage(L"Could not start connection check. Cloud must be explicitly enabled."); }
        else if (id == HV_REFRESH) {
            if (HvCloudSource()) { if (!HvStartJob(HV_JOB_LIST, NULL, NULL)) HvMessage(L"Enable cloud and Check connection first."); }
            else HvLoadLocalList();
        } else if (selected >= 0 && (id == HV_RESTORE || id == HV_UPLOAD || id == HV_DELETE)) {
            HvVersion version = g_hvVersions[selected];
            if (id == HV_DELETE && HvCloudSource()) {
                if (MessageBoxW(hwnd, L"Permanently delete ONLY the selected cloud version? Local files are kept. This cannot be undone in the cloud.", L"Delete cloud version", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES)
                    HvStartJob(HV_JOB_DELETE, &version, NULL);
            } else if (HvCloudSource()) HvStartJob(HV_JOB_GET, &version, NULL);
            else {
                char *body = (char *)malloc(HV_BYTES+1);
                if (!body || !HvReadLocal(&version, body)) HvMessage(L"Could not read the selected local snapshot; nothing changed.");
                else if (id == HV_RESTORE) HvPreviewRestore(body, version.kind);
                else {
                    HvSettings settings; ColourLibrary lib;
                    BOOL valid = version.kind == HV_SETTINGS ? HvParseSettings(body, strlen(body), &settings) : ParseColourLibrary(body, strlen(body), &lib);
                    if (!valid) HvMessage(L"Corrupt/unsupported local snapshot; upload refused.");
                    else if (MessageBoxW(hwnd, L"Upload the selected portable snapshot to your private Supabase vault? Preferences contain only Hold/keyboard Balance/Steady; colour snapshots contain names, RGB stops and widths. This is a manual cloud copy, not sync.", L"Confirm cloud upload", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES)
                        HvStartJob(HV_JOB_UPLOAD, &version, body);
                }
                free(body);
            }
        }
        HvControls(); return 0;
    }
    if (message == WM_CTLCOLORSTATIC || message == WM_CTLCOLORBTN || message == WM_CTLCOLOREDIT || message == WM_CTLCOLORLISTBOX) {
        HDC dc = (HDC)wp; SetTextColor(dc, COL_TEXT_PRIMARY); SetBkColor(dc, COL_CARD_BG); return (LRESULT)g_hvBrush;
    }
    if (message == WM_ERASEBKGND) { RECT r; GetClientRect(hwnd, &r); FillRect((HDC)wp, &r, g_hvBrush); return 1; }
    if (message == WM_CLOSE) { DestroyWindow(hwnd); return 0; }
    if (message == WM_DESTROY) {
        if (g_hvThread) g_hvDiscardResult = TRUE;
        KillTimer(hwnd, 1); g_hvWindow = g_hvStatus = g_hvList = g_hvKeyEdit = g_hvSource = NULL;
        if (g_hvBrush) DeleteObject(g_hvBrush); g_hvBrush = NULL;
        SecureZeroMemory(g_hvKey, sizeof(g_hvKey)); g_hvReady = FALSE; return 0;
    }
    return DefWindowProcW(hwnd, message, wp, lp);
}
static void OpenVaultWindow(HWND owner) {
    if (g_hvWindow) { SetForegroundWindow(g_hvWindow); return; }
    HvCompleteJob(); /* discard a closed window's result; never restore unattended */
    WNDCLASSEXW cls; ZeroMemory(&cls, sizeof(cls)); cls.cbSize = sizeof(cls); cls.lpfnWndProc = HvWindowProc;
    cls.hInstance = g_hInst; cls.lpszClassName = L"HubBackupVaultWnd"; cls.hCursor = LoadCursorW(NULL, IDC_ARROW);
    if (!RegisterClassExW(&cls) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return;
    int dpi = GetWinDpi(owner); RECT r; GetWindowRect(owner, &r);
    int width = SetScale(696,dpi), height = SetScale(650,dpi), left = r.left+SetScale(12,dpi), top = r.top+SetScale(20,dpi);
    MONITORINFO monitor; ZeroMemory(&monitor, sizeof(monitor)); monitor.cbSize = sizeof(monitor);
    if (GetMonitorInfoW(MonitorFromWindow(owner, MONITOR_DEFAULTTONEAREST), &monitor)) {
        RECT work = monitor.rcWork;
        if (width > work.right-work.left) width = work.right-work.left;
        if (height > work.bottom-work.top) height = work.bottom-work.top;
        if (left+width > work.right) left = work.right-width; if (left < work.left) left = work.left;
        if (top+height > work.bottom) top = work.bottom-height; if (top < work.top) top = work.top;
    }
    g_hvScrollX = g_hvScrollY = 0;
    g_hvBrush = CreateSolidBrush(COL_CARD_BG);
    g_hvWindow = CreateWindowExW(0, cls.lpszClassName, L"Project Hub - Backups & palettes",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN | WS_HSCROLL | WS_VSCROLL, left, top,
        width, height, owner, NULL, g_hInst, NULL);
    if (!g_hvWindow) { DeleteObject(g_hvBrush); g_hvBrush = NULL; return; }
    ApplyModernWindowFrame(g_hvWindow);
#define HV_CTL(style,cl,text,x,y,w,h,id) SetCtl(style,cl,text,x,y,w,h,id,g_hvWindow,dpi)
    HWND title = HV_CTL(0,L"STATIC",L"Backups & named palettes",20,16,640,30,0); SetSettingsFont(title,g_fontTitle);
    HV_CTL(0,L"STATIC",L"Offline first. Nothing uploads or restores automatically.",20,48,640,22,0);
    HV_CTL(BS_PUSHBUTTON|WS_TABSTOP,L"BUTTON",L"Save preferences locally",20,82,208,30,HV_SAVE_SETTINGS);
    HV_CTL(BS_PUSHBUTTON|WS_TABSTOP,L"BUTTON",L"Save named palettes locally",238,82,224,30,HV_SAVE_COLOURS);
    HV_CTL(BS_PUSHBUTTON|WS_TABSTOP,L"BUTTON",L"Open backup folder",472,82,186,30,HV_FOLDER);
    g_hvSource = HV_CTL(CBS_DROPDOWNLIST|WS_TABSTOP,L"COMBOBOX",L"",20,126,208,100,HV_SOURCE);
    SendMessageW(g_hvSource,CB_ADDSTRING,0,(LPARAM)L"Local history (offline)"); SendMessageW(g_hvSource,CB_ADDSTRING,0,(LPARAM)L"Cloud history (manual)"); SendMessageW(g_hvSource,CB_SETCURSEL,0,0);
    HV_CTL(BS_PUSHBUTTON|WS_TABSTOP,L"BUTTON",L"Refresh",238,124,100,30,HV_REFRESH);
    HV_CTL(BS_PUSHBUTTON|WS_TABSTOP,L"BUTTON",L"Upload selected",348,124,150,30,HV_UPLOAD);
    HV_CTL(BS_PUSHBUTTON|WS_TABSTOP,L"BUTTON",L"Preview restore",508,124,150,30,HV_RESTORE);
    g_hvList = HV_CTL(LBS_NOTIFY|WS_VSCROLL|WS_BORDER|WS_TABSTOP,L"LISTBOX",L"",20,168,638,178,HV_LIST);
    HV_CTL(BS_PUSHBUTTON|WS_TABSTOP,L"BUTTON",L"Delete cloud version",472,354,186,28,HV_DELETE);
    HV_CTL(0,L"STATIC",L"Optional cloud access - separate from Notes",20,354,438,26,0);
    HV_CTL(BS_PUSHBUTTON|WS_TABSTOP,L"BUTTON",L"Enable cloud",20,392,140,30,HV_ENABLE);
    HV_CTL(BS_PUSHBUTTON|WS_TABSTOP,L"BUTTON",L"Disable cloud",170,392,140,30,HV_DISABLE);
    HV_CTL(BS_PUSHBUTTON|WS_TABSTOP,L"BUTTON",L"Check connection",320,392,160,30,HV_CHECK);
    HV_CTL(BS_PUSHBUTTON|WS_TABSTOP,L"BUTTON",L"Copy recovery key",490,392,168,30,HV_COPY_KEY);
    g_hvKeyEdit = HV_CTL(ES_PASSWORD|ES_AUTOHSCROLL|WS_BORDER|WS_TABSTOP,L"EDIT",L"",20,438,440,28,HV_KEY_EDIT);
    SendMessageW(g_hvKeyEdit,EM_SETLIMITTEXT,66,0);
    HV_CTL(BS_PUSHBUTTON|WS_TABSTOP,L"BUTTON",L"Use recovery key",472,436,186,30,HV_IMPORT_KEY);
    g_hvStatus = HV_CTL(0,L"STATIC",L"",20,482,638,112,HV_STATUS);
#undef HV_CTL
    g_hvEnabled = HvEnabledOnDisk(); g_hvReady = FALSE;
    HvLoadLocalList();
    if (g_hvEnabled && !HvLoadKey(g_hvKey)) HvMessage(L"Cloud opt-in exists but the encrypted key is unreadable. It was not reset. Local backups still work; use your recovery key explicitly.");
    HvScrollRanges(g_hvWindow);
    SetTimer(g_hvWindow, 1, 150, NULL); HvControls(); ShowWindow(g_hvWindow,SW_SHOWNORMAL);
}
