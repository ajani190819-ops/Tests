/* ---------------- config + durable outbox + receipt history ---------------- */

#define NOTES_PATH_CAP (MAX_PATH + 128)

static int NotesPath(wchar_t *out, int cap, const wchar_t *dir, const wchar_t *name) {
    if (!out || cap < 2 || !dir || !dir[0] || !name) return 0;
    int n = _snwprintf(out, cap, L"%ls\\%ls", dir, name);
    out[cap - 1] = L'\0';
    return n > 0 && n < cap;
}

static int FileExistsW(const wchar_t *p) {
    DWORD a = GetFileAttributesW(p);
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

static int NotesEnsureDirectory(const wchar_t *path) {
    if (!CreateDirectoryW(path, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) return 0;
    DWORD a = GetFileAttributesW(path);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

static void InitPaths(void) {
    wchar_t appdata[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", appdata, MAX_PATH);
    if (!n || n >= MAX_PATH) return;
    if (!NotesPath(g_cfgDir, MAX_PATH, appdata, L"AgentNotes") ||
        !NotesPath(g_cfgPath, MAX_PATH, g_cfgDir, L"config.ini") ||
        !NotesPath(g_histPath, MAX_PATH, g_cfgDir, L"history.txt") ||
        !NotesPath(g_outboxDir, MAX_PATH, g_cfgDir, L"outbox") ||
        !NotesPath(g_receiptDir, MAX_PATH, g_cfgDir, L"receipts")) return;
    g_storageReady = NotesEnsureDirectory(g_cfgDir) &&
                     NotesEnsureDirectory(g_outboxDir) && NotesEnsureDirectory(g_receiptDir);
}

static void LoadConfig(void) {
    if (!g_storageReady) return;
    GetPrivateProfileStringW(L"AgentNotes", L"Link", L"", g_link, 256, g_cfgPath);
    g_waitSound = GetPrivateProfileIntW(L"AgentNotes", L"WaitSound", 0, g_cfgPath) ? 1 : 0;
    GetPrivateProfileStringW(L"AgentNotes", L"SeenWait", L"", g_seenWait, 80, g_cfgPath);
}

static void SaveConfig(void) {
    if (!g_storageReady) return;
    WritePrivateProfileStringW(L"AgentNotes", L"Link", g_link, g_cfgPath);
    WritePrivateProfileStringW(L"AgentNotes", L"WaitSound", g_waitSound ? L"1" : L"0", g_cfgPath);
    WritePrivateProfileStringW(L"AgentNotes", L"SeenWait", g_seenWait, g_cfgPath);
}

/* Publish only complete, flushed bytes. A failed write/flush/close/rename
   never truncates the previous file or exposes a partial *.txt outbox item.
   A new note also refuses replacement on collision; its key is immutable. */
static int NotesWriteAtomic(const wchar_t *path, const void *bytes, DWORD length, int replace) {
    wchar_t temporary[NOTES_PATH_CAP];
    int n = _snwprintf(temporary, NOTES_PATH_CAP, L"%ls.tmp", path);
    temporary[NOTES_PATH_CAP - 1] = L'\0';
    if (n <= 0 || n >= NOTES_PATH_CAP || (!bytes && length)) return 0;
    HANDLE h = CreateFileW(temporary, GENERIC_WRITE, 0, NULL,
                           replace ? CREATE_ALWAYS : CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    DWORD wrote = 0;
    int ok = WriteFile(h, bytes, length, &wrote, NULL) && wrote == length && FlushFileBuffers(h);
    if (!CloseHandle(h)) ok = 0;
    if (ok) ok = MoveFileExW(temporary, path,
                              MOVEFILE_WRITE_THROUGH | (replace ? MOVEFILE_REPLACE_EXISTING : 0));
    if (!ok) DeleteFileW(temporary);
    return ok;
}

static char *NotesReadAll(const wchar_t *path, DWORD maximum, DWORD *length) {
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    DWORD sz = GetFileSize(h, NULL), rd = 0;
    char *bytes = sz <= maximum ? (char *)malloc((size_t)sz + 1) : NULL;
    if (bytes && (!ReadFile(h, bytes, sz, &rd, NULL) || rd != sz)) {
        free(bytes);
        bytes = NULL;
    }
    CloseHandle(h);
    if (bytes) { bytes[sz] = '\0'; if (length) *length = sz; }
    return bytes;
}

/* Generate and durably store the per-install device capability before using
   it. The user's LocalAppData ACL protects it; no secret enters config.ini,
   the public repo, diagnostics or URLs. Corrupt/existing keys are preserved. */
static void LoadDeviceKey(void) {
    wchar_t path[MAX_PATH];
    g_deviceKey[0] = L'\0';
    if (!g_storageReady || !NotesPath(path, MAX_PATH, g_cfgDir, L"connection.key")) return;
    DWORD length = 0;
    char *bytes = NotesReadAll(path, 66, &length);
    if (bytes) {
        wchar_t key[80];
        int valid = length == 66 && MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes, (int)length, key, 79) == 66;
        key[66] = L'\0';
        if (valid && NotesDeviceKeyValid(key)) wcscpy(g_deviceKey, key);
        free(bytes);
        return;
    }
    if (GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES || GetLastError() != ERROR_FILE_NOT_FOUND) return;
    unsigned char random[32];
    if (BCryptGenRandom(NULL, random, sizeof(random), BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) return;
    char key[67] = "d_";
    const char hex[] = "0123456789abcdef";
    for (int i = 0; i < 32; i++) { key[2+i*2] = hex[random[i] >> 4]; key[3+i*2] = hex[random[i] & 15]; }
    key[66] = '\0';
    if (NotesWriteAtomic(path, key, 66, 0))
        MultiByteToWideChar(CP_UTF8, 0, key, -1, g_deviceKey, 80);
}

static int OutboxCountAt(const wchar_t *dir) {
    int n = 0;
    wchar_t pat[NOTES_PATH_CAP];
    WIN32_FIND_DATAW fd;
    if (!NotesPath(pat, NOTES_PATH_CAP, dir, L"*.txt")) return 0;
    HANDLE h = FindFirstFileW(pat, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do { if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) n++; }
        while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    return n;
}

static int OutboxCount(void) { return g_storageReady ? OutboxCountAt(g_outboxDir) : 0; }

/* Independent per-note records are the deletion proof, not the 20-row recent
   activity view. Old/orphaned queue items can drain even after history rolls
   over or its write failed. Interrupted cleanup reuses this proof without
   posting the same note to a different session. */
static int NotesReceiptLoad(const wchar_t *dir, const wchar_t *name, wchar_t *receipt) {
    wchar_t path[NOTES_PATH_CAP];
    if (!NotesNameValid(name) || !NotesPath(path, NOTES_PATH_CAP, dir, name)) return 0;
    DWORD length = 0;
    char *bytes = NotesReadAll(path, NOTES_ID_CAP + 2, &length);
    if (!bytes) return 0;
    while (length && (bytes[length - 1] == '\r' || bytes[length - 1] == '\n')) bytes[--length] = '\0';
    int ok = strlen(bytes) == length && NotesIdValid(bytes, "r_") &&
             MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes, -1, receipt, NOTES_ID_CAP) > 0;
    free(bytes);
    return ok;
}

static int NotesReceiptStore(const wchar_t *dir, const wchar_t *name, const wchar_t *receipt) {
    wchar_t path[NOTES_PATH_CAP];
    char bytes[NOTES_ID_CAP];
    if (!NotesNameValid(name) || !NotesReceiptValidW(receipt) ||
        !NotesPath(path, NOTES_PATH_CAP, dir, name)) return 0;
    int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, receipt, -1,
                                bytes, sizeof(bytes), NULL, NULL);
    return n > 1 && NotesWriteAtomic(path, bytes, (DWORD)(n - 1), 1);
}

/* Recent notes, newest first. A surviving outbox file is Queued. Saved means
   a validated receiver receipt is durable locally; Read requires the actual
   later inbox checkpoint, never time, a health probe or an HTTP 200 alone. */
typedef struct {
    wchar_t name[80];
    wchar_t stamp[16];
    wchar_t snip[80];
    wchar_t receipt[NOTES_ID_CAP];
    int read;
} HistEnt;
static HistEnt g_hist[HIST_MAX];
static int g_histN = 0;

static int HistSave(void) {
    char bytes[HIST_MAX * 900];
    size_t used = 0;
    for (int i = 0; i < g_histN; i++) {
        char n8[320], s8[64], p8[320], r8[NOTES_ID_CAP];
        if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, g_hist[i].name, -1, n8, sizeof(n8), NULL, NULL) ||
            !WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, g_hist[i].stamp, -1, s8, sizeof(s8), NULL, NULL) ||
            !WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, g_hist[i].snip, -1, p8, sizeof(p8), NULL, NULL) ||
            !WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, g_hist[i].receipt, -1, r8, sizeof(r8), NULL, NULL)) return 0;
        int n = snprintf(bytes + used, sizeof(bytes) - used, "%s\t%s\t%s\t%s\t%d\r\n",
                         n8, s8, p8, r8, g_hist[i].read ? 1 : 0);
        if (n < 0 || (size_t)n >= sizeof(bytes) - used) return 0;
        used += (size_t)n;
    }
    return g_storageReady && NotesWriteAtomic(g_histPath, bytes, (DWORD)used, 1);
}

static void HistLoad(void) {
    if (!g_storageReady) return;
    char *buf = NotesReadAll(g_histPath, 200000, NULL);
    if (!buf) return;
    g_histN = 0;
    char *p = buf;
    while (*p && g_histN < HIST_MAX) {
        char *nl = strchr(p, '\n');
        if (nl) *nl = '\0';
        size_t n = strlen(p);
        if (n && p[n - 1] == '\r') p[n - 1] = '\0';
        char *fields[5] = { p, NULL, NULL, NULL, NULL };
        int count = 1;
        while (count < 5 && (fields[count] = strchr(fields[count - 1], '\t')) != NULL) {
            *fields[count]++ = '\0';
            count++;
        }
        if (count >= 3) {
            HistEnt e;
            ZeroMemory(&e, sizeof(e));
            int ok = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, fields[0], -1, e.name, 80) &&
                     MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, fields[1], -1, e.stamp, 16) &&
                     MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, fields[2], -1, e.snip, 80);
            if (count == 5 && MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, fields[3], -1,
                                                  e.receipt, NOTES_ID_CAP) && NotesReceiptValidW(e.receipt))
                e.read = !strcmp(fields[4], "1");
            else { e.receipt[0] = L'\0'; e.read = 0; }
            if (ok && NotesNameValid(e.name)) g_hist[g_histN++] = e;
        }
        if (!nl) break;
        p = nl + 1;
    }
    free(buf);
}

static int HistAdd(const wchar_t *name, const wchar_t *stamp, const wchar_t *snip) {
    if (g_histN == HIST_MAX) g_histN--;
    memmove(&g_hist[1], &g_hist[0], (size_t)g_histN * sizeof(HistEnt));
    HistEnt *e = &g_hist[0];
    ZeroMemory(e, sizeof(*e));
    wcsncpy(e->name, name, 79); e->name[79] = L'\0';
    wcsncpy(e->stamp, stamp, 15); e->stamp[15] = L'\0';
    wcsncpy(e->snip, snip, 79); e->snip[79] = L'\0';
    g_histN++;
    return HistSave();
}

static int HistMarkReceiptRead(const wchar_t *receipt) {
    if (!NotesReceiptValidW(receipt)) return 0;
    for (int i = 0; i < g_histN; i++) {
        if (!wcscmp(g_hist[i].receipt, receipt) && !g_hist[i].read) {
            g_hist[i].read = 1;
            return 1;
        }
    }
    return 0;
}

/* Called on the UI thread only. Sidecars recover a receipt even if the view's
   last atomic save failed. Old receipt-history/outbox pairs migrate without
   changing their existing key or asserting a new Read acknowledgement. */
static void HistRefreshSaved(void) {
    int changed = 0;
    for (int i = 0; i < g_histN; i++) {
        wchar_t receipt[NOTES_ID_CAP], path[NOTES_PATH_CAP], proof[NOTES_PATH_CAP];
        if (NotesReceiptLoad(g_receiptDir, g_hist[i].name, receipt)) {
            if (wcscmp(receipt, g_hist[i].receipt)) {
                wcscpy(g_hist[i].receipt, receipt);
                g_hist[i].read = 0;
                changed = 1;
            }
        } else if (NotesReceiptValidW(g_hist[i].receipt) &&
                   NotesPath(proof, NOTES_PATH_CAP, g_receiptDir, g_hist[i].name) && !FileExistsW(proof) &&
                   NotesPath(path, NOTES_PATH_CAP, g_outboxDir, g_hist[i].name) && FileExistsW(path)) {
            /* The older app stored its receipt in history before deletion. */
            NotesReceiptStore(g_receiptDir, g_hist[i].name, g_hist[i].receipt);
        }
    }
    if (changed) HistSave();
}

static void HistSnip(const wchar_t *text, wchar_t *out, int cap) {
    int n = 0;
    while (text[n] && n + 1 < cap) n++;
    /* Do not leave half of a UTF-16 pair at the snippet boundary. */
    if (n && (unsigned)text[n - 1] >= 0xd800 && (unsigned)text[n - 1] <= 0xdbff) n--;
    for (int i = 0; i < n; i++) {
        wchar_t c = text[i];
        out[i] = (c == L'\r' || c == L'\n' || c == L'\t') ? L' ' : c;
    }
    out[n] = L'\0';
}

static int OutboxAdd(const wchar_t *text, wchar_t *nameOut, int nameCap) {
    if (!g_storageReady || !NotesTextHasContent(text)) return 0;
    int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text, -1, NULL, 0, NULL, NULL);
    if (n <= 1 || (unsigned)(n - 1) > NOTES_MAX_BYTES) return 0;
    char *bytes = (char *)malloc((size_t)n);
    if (!bytes) return 0;
    if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text, -1, bytes, n, NULL, NULL) != n) {
        free(bytes); return 0;
    }
    static LONG seq = 0;
    LONG i = InterlockedIncrement(&seq);
    unsigned char random[4] = { 0, 0, 0, 0 };
    if (BCryptGenRandom(NULL, random, sizeof(random), BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) {
        DWORD fallback = GetTickCount() ^ GetCurrentProcessId() ^ (DWORD)i;
        memcpy(random, &fallback, sizeof(random));
    }
    wchar_t name[80], path[NOTES_PATH_CAP];
    _snwprintf(name, 80, L"n-%08lx-%08lx-%08lx-%02x%02x%02x%02x.txt",
               (unsigned long)GetCurrentProcessId(), (unsigned long)GetTickCount(),
               (unsigned long)i, (unsigned)random[0], (unsigned)random[1],
               (unsigned)random[2], (unsigned)random[3]);
    name[79] = L'\0';
    int ok = NotesPath(path, NOTES_PATH_CAP, g_outboxDir, name) &&
             NotesWriteAtomic(path, bytes, (DWORD)(n - 1), 0);
    free(bytes);
    if (ok && nameOut && nameCap > 0) {
        wcsncpy(nameOut, name, nameCap - 1);
        nameOut[nameCap - 1] = L'\0';
    }
    return ok;
}
