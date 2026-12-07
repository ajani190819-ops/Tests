/* Local adapters for the optional vault. Only explicit UI commands call these.
   The portable payload contains three preferences OR named colours/widths.
   Raw rollback files stay on this PC and NEVER enter the HTTP job. */
#define PRISM_COLOUR_FORMAT_ONLY
#include "../../../keyboard-lighting/src/parts/colour_library_store.h"
#undef PRISM_COLOUR_FORMAT_ONLY
#include "vault_protocol.h"
#include "vault_transaction.h"

typedef struct {
    wchar_t path[MAX_PATH];
    char *before, *after;
    DWORD beforeLen, afterLen;
    BOOL existed;
} HvFile;
typedef struct { HvFile files[3]; int count; } HvPlan;

static BOOL HvPath(wchar_t out[MAX_PATH], const wchar_t *leaf) {
    int n = _snwprintf(out, MAX_PATH, L"%ls\\ProjectHub\\Backups\\%ls", g_localApp, leaf);
    return n > 0 && n < MAX_PATH;
}
static BOOL HvRandom(char *out, int bytes) {
    unsigned char random[32];
    if (bytes < 1 || bytes > 32 || BCryptGenRandom(NULL, random, (ULONG)bytes, BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) return FALSE;
    static const char hex[] = "0123456789abcdef";
    for (int i = 0; i < bytes; i++) { out[2*i] = hex[random[i] >> 4]; out[2*i+1] = hex[random[i] & 15]; }
    out[2*bytes] = 0; SecureZeroMemory(random, sizeof(random)); return TRUE;
}
static BOOL HvRead(HvFile *file, const wchar_t *path, DWORD cap) {
    ZeroMemory(file, sizeof(*file));
    if (wcslen(path) >= MAX_PATH) return FALSE;
    wcscpy(file->path, path);
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        if (GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND) return TRUE;
        return FALSE;
    }
    LARGE_INTEGER size; DWORD got = 0;
    BOOL ok = GetFileSizeEx(h, &size) && size.QuadPart >= 0 && size.QuadPart <= cap;
    if (ok) {
        file->beforeLen = (DWORD)size.QuadPart;
        file->before = (char *)malloc((size_t)file->beforeLen + 1);
        ok = file->before && ReadFile(h, file->before, file->beforeLen, &got, NULL) && got == file->beforeLen;
    }
    CloseHandle(h);
    if (!ok) { free(file->before); file->before = NULL; return FALSE; }
    file->before[file->beforeLen] = 0; file->existed = TRUE; return TRUE;
}
static void HvFreePlan(HvPlan *plan) {
    for (int i = 0; i < 3; i++) { free(plan->files[i].before); free(plan->files[i].after); }
    ZeroMemory(plan, sizeof(*plan));
}
static BOOL HvNewFile(const wchar_t *path, const char *body, DWORD len) {
    wchar_t dir[MAX_PATH]; wcscpy(dir, path);
    wchar_t *slash = wcsrchr(dir, L'\\'); if (!slash) return FALSE;
    *slash = 0; EnsureDirTree(dir);
    HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_NEW,
                           FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH, NULL);
    if (h == INVALID_HANDLE_VALUE) return FALSE;
    DWORD written = 0;
    BOOL ok = WriteFile(h, body, len, &written, NULL) && written == len && FlushFileBuffers(h);
    if (!CloseHandle(h)) ok = FALSE;
    if (!ok) DeleteFileW(path); /* exclusively created here; never an old version */
    return ok;
}
/* Restore/key replacement uses an exclusively-created, flushed temp file.
   Never share the updater's predictable .tmp with a concurrent setting save. */
static BOOL HvReplace(const wchar_t *path, const char *bytes, DWORD len) {
    char id[33]; wchar_t temp[MAX_PATH];
    if (!HvRandom(id, 16)) return FALSE;
    int n = _snwprintf(temp, MAX_PATH, L"%ls.%hs.tmp", path, id);
    if (n < 0 || n >= MAX_PATH || !HvNewFile(temp, bytes, len)) return FALSE;
    BOOL ok = MoveFileExW(temp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    if (!ok) DeleteFileW(temp);
    return ok;
}
static BOOL HvSnapshotPath(wchar_t path[MAX_PATH], const char *id, int kind) {
    if (!HvHexId(id, 32) || (kind != HV_SETTINGS && kind != HV_COLOURS)) return FALSE;
    wchar_t leaf[64];
    _snwprintf(leaf, 64, L"%hs.%ls", id, kind == HV_SETTINGS ? L"settings" : L"colours");
    return HvPath(path, leaf);
}
static BOOL HvSaveLocal(const char *body, int kind, char id[33]) {
    wchar_t path[MAX_PATH]; HvSettings settings; ColourLibrary colours;
    size_t len = strlen(body);
    if (kind == HV_SETTINGS ? !HvParseSettings(body, len, &settings) :
        kind != HV_COLOURS || !ParseColourLibrary(body, len, &colours)) return FALSE;
    return HvRandom(id, 16) && HvSnapshotPath(path, id, kind) && HvNewFile(path, body, (DWORD)len);
}
static BOOL HvReadLocal(const HvVersion *v, char out[HV_BYTES+1]) {
    wchar_t path[MAX_PATH]; HvFile file;
    if (!HvSnapshotPath(path, v->id, v->kind) || !HvRead(&file, path, HV_BYTES)) return FALSE;
    BOOL ok = file.existed && !memchr(file.before, 0, file.beforeLen);
    if (ok) memcpy(out, file.before, (size_t)file.beforeLen + 1);
    free(file.before); return ok;
}
static int HvVersionSort(const void *a, const void *b) {
    const HvVersion *x = (const HvVersion *)a, *y = (const HvVersion *)b;
    int c = strcmp(y->when, x->when); return c ? c : strcmp(y->id, x->id);
}
static int HvLocalHistory(HvVersion out[HV_VERSIONS]) {
    wchar_t pattern[MAX_PATH];
    if (!HvPath(pattern, L"*")) return -1;
    WIN32_FIND_DATAW data; HANDLE find = FindFirstFileW(pattern, &data); int count = 0;
    if (find == INVALID_HANDLE_VALUE)
        return GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND ? 0 : -1;
    do {
        if (data.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) continue;
        size_t n = wcslen(data.cFileName);
        if ((n != 40 && n != 41) || data.cFileName[32] != L'.') continue;
        HvVersion v; ZeroMemory(&v, sizeof(v));
        for (int i = 0; i < 32; i++) v.id[i] = (char)data.cFileName[i];
        if (!HvHexId(v.id, 32)) continue;
        if (!wcscmp(data.cFileName + 33, L"settings")) v.kind = HV_SETTINGS;
        else if (!wcscmp(data.cFileName + 33, L"colours")) v.kind = HV_COLOURS;
        else continue;
        SYSTEMTIME utc;
        if (!FileTimeToSystemTime(&data.ftLastWriteTime, &utc)) continue;
        snprintf(v.when, sizeof(v.when), "%04u-%02u-%02uT%02u:%02u:%02uZ", (unsigned)utc.wYear,
                 (unsigned)utc.wMonth, (unsigned)utc.wDay, (unsigned)utc.wHour, (unsigned)utc.wMinute, (unsigned)utc.wSecond);
        /* Retain all files; display just the newest 64. */
        if (count < HV_VERSIONS) out[count++] = v;
        else if (HvVersionSort(&v, &out[count-1]) < 0) out[count-1] = v;
        qsort(out, (size_t)count, sizeof(*out), HvVersionSort);
    } while (FindNextFileW(find, &data));
    DWORD error = GetLastError(); FindClose(find);
    return error == ERROR_NO_MORE_FILES ? count : -1;
}
static BOOL HvJsonFileValid(const HvFile *f) {
    if (!f->existed) return TRUE;
    if (memchr(f->before, 0, f->beforeLen)) return FALSE;
    char *open, *close, *end = f->before + f->beforeLen;
    if (!JsonRootSpan(f->before, end, &open, &close)) return FALSE;
    for (close++; close < end; close++) if (!JsonSpace(*close)) return FALSE;
    return TRUE;
}
static BOOL HvReadSettingsFiles(HvPlan *plan) {
    ZeroMemory(plan, sizeof(*plan)); plan->count = 3;
    const wchar_t *names[3] = {L"hold_mode.txt", L"panel.json", L"theme.json"};
    for (int i = 0; i < 3; i++) {
        wchar_t path[MAX_PATH]; SetKblPath(path, MAX_PATH, names[i]);
        if (!HvRead(&plan->files[i], path, 1024*1024)) return FALSE;
        if (i && !HvJsonFileValid(&plan->files[i])) return FALSE;
    }
    const HvFile *hold = &plan->files[0];
    if (hold->existed) {
        size_t n = hold->beforeLen;
        while (n && JsonSpace(hold->before[n-1])) n--;
        BOOL valid = FALSE;
        for (int i = 0; i < 3; i++)
            if (n == strlen(kSetModes[i]) && !memcmp(hold->before, kSetModes[i], n)) valid = TRUE;
        if (!valid) return FALSE;
    }
    return TRUE;
}
static HvSettings HvSettingsFromPlan(const HvPlan *plan) {
    HvSettings s = {0, 1, 1}; int value;
    const HvFile *hold = &plan->files[0];
    if (hold->existed && hold->beforeLen >= 5 && !memcmp(hold->before, "latch", 5)) s.hold = 1;
    else if (hold->existed && hold->beforeLen >= 5 && !memcmp(hold->before, "burst", 5)) s.hold = 2;
    for (int i = 2; i >= 1; i--) {
        const HvFile *f = &plan->files[i];
        if (!f->existed) continue;
        if (JsonReadSetting(f->before, f->beforeLen, "Kbd", "Equalise", &value)) s.balance = value;
        if (JsonReadSetting(f->before, f->beforeLen, NULL, "Smooth", &value)) s.smooth = value;
    }
    return s;
}
static BOOL HvCapture(int kind, char out[HV_BYTES+1]) {
    if (kind == HV_SETTINGS) {
        HvPlan plan; BOOL ok = HvReadSettingsFiles(&plan);
        if (ok) { HvSettings s = HvSettingsFromPlan(&plan); ok = HvFormatSettings(&s, out, HV_BYTES+1); }
        HvFreePlan(&plan); return ok;
    }
    wchar_t path[MAX_PATH]; SetKblPath(path, MAX_PATH, L"colour-library.txt");
    HvFile file; ColourLibrary lib;
    if (!HvRead(&file, path, HV_BYTES)) return FALSE;
    BOOL ok = file.existed && ParseColourLibrary(file.before, file.beforeLen, &lib);
    if (ok) memcpy(out, file.before, (size_t)file.beforeLen+1);
    free(file.before); return ok;
}
static BOOL HvPrepareSettings(HvPlan *plan, const HvSettings *desired) {
    if (!HvReadSettingsFiles(plan)) return FALSE;
    HvFile *hold = &plan->files[0]; hold->afterLen = (DWORD)strlen(kSetModes[desired->hold]);
    hold->after = (char *)malloc((size_t)hold->afterLen+1);
    if (!hold->after) return FALSE;
    memcpy(hold->after, kSetModes[desired->hold], (size_t)hold->afterLen+1);
    for (int i = 1; i < 3; i++) {
        HvFile *f = &plan->files[i]; char *first = NULL; DWORD len = 0;
        if (!BuildJsonBoolUpdate(f->before, f->beforeLen, "Kbd", "Equalise", desired->balance, &first, &len)) return FALSE;
        BOOL ok = BuildJsonBoolUpdate(first, len, NULL, "Smooth", desired->smooth, &f->after, &f->afterLen);
        free(first); if (!ok) return FALSE;
    }
    return TRUE;
}
static int HvDiskSame(void *context, int index, int updated) {
    HvPlan *plan = (HvPlan *)context; HvFile *want = &plan->files[index], got;
    if (!HvRead(&got, want->path, 1024*1024)) return 0;
    const char *bytes = updated ? want->after : want->before;
    DWORD len = updated ? want->afterLen : want->beforeLen;
    int same = got.existed == (updated ? TRUE : want->existed) && got.beforeLen == len &&
               (!len || !memcmp(bytes, got.before, len));
    free(got.before); return same;
}
static int HvDiskWrite(void *context, int index, int updated) {
    HvFile *f = &((HvPlan *)context)->files[index];
    if (!updated && !f->existed) return DeleteFileW(f->path) || GetLastError() == ERROR_FILE_NOT_FOUND;
    return HvReplace(f->path, updated ? f->after : f->before, updated ? f->afterLen : f->beforeLen);
}
static BOOL HvSaveOriginals(HvPlan *plan, wchar_t undo[MAX_PATH]) {
    char id[33]; wchar_t leaf[80];
    if (!HvRandom(id, 16)) return FALSE;
    _snwprintf(leaf, 80, L"Undo\\%hs", id);
    if (!HvPath(undo, leaf)) return FALSE;
    EnsureDirTree(undo);
    for (int i = 0; i < plan->count; i++) {
        HvFile *f = &plan->files[i]; wchar_t path[MAX_PATH];
        int n = _snwprintf(path, MAX_PATH, L"%ls\\%d.%ls", undo, i, f->existed ? L"before" : L"missing");
        if (n < 0 || n >= MAX_PATH || !HvNewFile(path, f->existed ? f->before : "", f->beforeLen)) return FALSE;
    }
    const char *manifest = plan->count == 3 ?
        "Hub local undo: preferences\n0.before -> KeyboardLighting/hold_mode.txt\n1.before -> KeyboardLighting/panel.json\n2.before -> KeyboardLighting/theme.json\n" :
        "Hub local undo: colour library\n0.before -> KeyboardLighting/colour-library.txt\n";
    wchar_t manifestPath[MAX_PATH];
    int n = _snwprintf(manifestPath, MAX_PATH, L"%ls\\README.txt", undo);
    return n > 0 && n < MAX_PATH && HvNewFile(manifestPath, manifest, (DWORD)strlen(manifest));
}
