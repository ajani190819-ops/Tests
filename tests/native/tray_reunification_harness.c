/* Actual Hub producer + all six companion sync functions, deterministic I/O.
   On Windows the real Win32 types/layouts are used, but no real shell, event,
   config, window, startup or hardware operation is performed. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#else
typedef int BOOL;
typedef uint32_t DWORD;
typedef unsigned int UINT;
typedef void *HANDLE;
typedef void *HWND;
typedef void *HICON;
typedef const wchar_t *LPCWSTR;
typedef void *LPSECURITY_ATTRIBUTES;
#define WINAPI
#define TRUE 1
#define FALSE 0
#define MAX_PATH 260
#define SYNCHRONIZE 0x00100000
#define NIM_ADD 0
#define NIM_MODIFY 1
#define NIM_DELETE 2
#define NIM_SETVERSION 4
#define NIF_MESSAGE 1
#define NIF_ICON 2
#define NIF_TIP 4
#define NIF_INFO 16
#define NOTIFYICON_VERSION_4 4
#define ZeroMemory(p, n) memset(p, 0, n)
typedef struct {
    DWORD cbSize;
    HWND hWnd;
    UINT uID, uFlags, uCallbackMessage, uVersion;
    HICON hIcon;
    wchar_t szTip[128];
} NOTIFYICONDATAW, *PNOTIFYICONDATAW;
#endif

#define WM_HUB_TRAYICON 0x800d
#define APP_COUNT 6
#define HUB_SLOT APP_COUNT
#define FULL_FLAGS (NIF_MESSAGE | NIF_ICON | NIF_TIP)

static HANDLE WINAPI FakeCreateEventW(LPSECURITY_ATTRIBUTES security, BOOL manual,
                                       BOOL signaled, LPCWSTR name);
static HANDLE WINAPI FakeOpenEventW(DWORD access, BOOL inherit, LPCWSTR name);
static BOOL WINAPI FakeCloseHandle(HANDLE handle);
static BOOL WINAPI FakeShellNotifyIconW(DWORD command, PNOTIFYICONDATAW icon);
static UINT WINAPI FakeRegisterWindowMessageW(LPCWSTR name);
static UINT WINAPI FakeGetPrivateProfileIntW(LPCWSTR section, LPCWSTR key,
                                             int fallback, LPCWSTR path);
static DWORD WINAPI FakeGetPrivateProfileStringW(LPCWSTR section, LPCWSTR key,
                                                 LPCWSTR fallback, wchar_t *out,
                                                 DWORD cap, LPCWSTR path);
#define CreateEventW FakeCreateEventW
#define OpenEventW FakeOpenEventW
#define CloseHandle FakeCloseHandle
#define Shell_NotifyIconW FakeShellNotifyIconW
#define RegisterWindowMessageW FakeRegisterWindowMessageW
#define GetPrivateProfileIntW FakeGetPrivateProfileIntW
#define GetPrivateProfileStringW FakeGetPrivateProfileStringW
#include "../../shared/win32/hub_tray_host.h"

static const char *scenario = "startup";
static int target;
static unsigned iteration;
#define CHECK(c) do { if (!(c)) { \
    fprintf(stderr, "FAIL %s app %d iteration %u C line %d: %s\n", \
            scenario, target, iteration, __LINE__, #c); exit(1); } } while (0)

typedef struct {
    BOOL present;
    unsigned adds, modifies, deletes, versions;
    unsigned failAdd, failModify, failDelete;
    BOOL loseOnDelete;
    UINT callback, version;
} FakeShellIcon;
static FakeShellIcon shell[APP_COUNT + 1];
static BOOL shellOnline, denyMarker;
static int marker, markerRefs, failMarker;
static unsigned markerCreates, markerOpens, markerCloses, registrations;
static HWND g_hwnd;
static HICON g_appIcon;
static NOTIFYICONDATAW g_hubNid, g_nid;
static BOOL g_hubTrayVisible, g_hubQuitting;
static HANDLE g_trayHostEvent;
static wchar_t g_hubSeenAgentWait[80], g_hubSeenRainAlert[80];
static int g_trayVisible, g_waitSound;
static const wchar_t g_cfgPath[] = L"isolated-notes.ini";
static UINT preferenceSound;
static NOTIFYICONDATAW appNids[APP_COUNT];
static int appVisible[APP_COUNT];
static const BOOL version4[APP_COUNT] = { FALSE, FALSE, FALSE, TRUE, FALSE, TRUE };

static HANDLE WINAPI FakeCreateEventW(LPSECURITY_ATTRIBUTES security, BOOL manual,
                                       BOOL signaled, LPCWSTR name) {
    CHECK(!security && manual && signaled && wcscmp(name, HUB_TRAY_HOST_EVENT) == 0);
    CHECK(shell[HUB_SLOT].present && g_hubTrayVisible && !g_hubQuitting);
    markerCreates++;
    if (failMarker) { failMarker--; return NULL; }
    CHECK(markerRefs == 0);
    markerRefs++;
    return &marker;
}
static HANDLE WINAPI FakeOpenEventW(DWORD access, BOOL inherit, LPCWSTR name) {
    CHECK(access == SYNCHRONIZE && !inherit && wcscmp(name, HUB_TRAY_HOST_EVENT) == 0);
    markerOpens++;
    if (!markerRefs || denyMarker) return NULL;
    CHECK(markerRefs == 1); /* callers must not retain discovery handles */
    markerRefs++;
    return &marker;
}
static BOOL WINAPI FakeCloseHandle(HANDLE handle) {
    CHECK(handle == &marker && markerRefs > 0);
    markerRefs--;
    markerCloses++;
    return TRUE;
}
static UINT WINAPI FakeRegisterWindowMessageW(LPCWSTR name) {
    CHECK(wcscmp(name, L"TaskbarCreated") == 0);
    registrations++;
    return 0xc123;
}
static UINT WINAPI FakeGetPrivateProfileIntW(LPCWSTR section, LPCWSTR key,
                                             int fallback, LPCWSTR path) {
    CHECK(wcscmp(section, L"AgentNotes") == 0 && wcscmp(key, L"WaitSound") == 0);
    CHECK(wcscmp(path, g_cfgPath) == 0 && (fallback == 0 || fallback == 1));
    return preferenceSound;
}
static DWORD WINAPI FakeGetPrivateProfileStringW(LPCWSTR section, LPCWSTR key,
                                                 LPCWSTR fallback, wchar_t *out,
                                                 DWORD cap, LPCWSTR path) {
    CHECK(wcscmp(section, L"Tray") == 0 && key[0] && fallback[0] == 0 && cap == 79);
    CHECK(wcscmp(path, L"isolated-hub.ini") == 0);
    wcsncpy(out, fallback, cap);
    return 0;
}
static BOOL WINAPI FakeShellNotifyIconW(DWORD command, PNOTIFYICONDATAW icon) {
    uintptr_t owner = (uintptr_t)icon->hWnd;
    CHECK(icon->cbSize == sizeof(*icon) && owner > 0 && owner <= APP_COUNT + 1 && icon->uID == 1);
    FakeShellIcon *slot = &shell[owner - 1];
    CHECK(icon->uCallbackMessage == (owner == APP_COUNT + 1 ? WM_HUB_TRAYICON : 0x9000 + owner));
    CHECK(icon->hIcon == (HICON)(uintptr_t)(100 + owner));
    if (command == NIM_DELETE) {
        slot->deletes++;
        if (slot->loseOnDelete) { slot->loseOnDelete = FALSE; slot->present = FALSE; return FALSE; }
        if (slot->failDelete) { slot->failDelete--; return FALSE; }
        if (!shellOnline || !slot->present) return FALSE;
        slot->present = FALSE;
        return TRUE;
    }
    if (command == NIM_ADD) {
        CHECK(icon->uFlags == FULL_FLAGS);
        slot->adds++;
        if (slot->failAdd) { slot->failAdd--; return FALSE; }
        if (!shellOnline || slot->present) return FALSE;
        slot->present = TRUE;
        slot->callback = icon->uCallbackMessage;
        slot->version = 0;
        return TRUE;
    }
    if (command == NIM_MODIFY) {
        /* Callback-only probing must not replay an old notification. Hub's
           existing duplicate registration recovery also permits full flags. */
        CHECK(icon->uFlags == NIF_MESSAGE || (owner == APP_COUNT + 1 && icon->uFlags == FULL_FLAGS));
        slot->modifies++;
        if (slot->failModify) { slot->failModify--; return FALSE; }
        if (!shellOnline || !slot->present) return FALSE;
        slot->callback = icon->uCallbackMessage;
        return TRUE;
    }
    CHECK(command == NIM_SETVERSION);
    CHECK(shellOnline && slot->present && icon->uVersion == NOTIFYICON_VERSION_4);
    slot->versions++;
    slot->version = icon->uVersion;
    return TRUE;
}
static void HubTrayConfig(wchar_t *out, size_t cap) { wcsncpy(out, L"isolated-hub.ini", cap); }

/* Generated verbatim from current production, including all six wrappers. */
#include "tray_reunification_production.h"
static void (*const syncFunctions[APP_COUNT])(void) = {
    BluetoothTraySync, KeyboardTraySync, DnsTraySync,
    AgentNotesTraySync, AudioTraySync, WeatherTraySync
};

static void Reset(void) {
    ZeroMemory(shell, sizeof(shell));
    ZeroMemory(appNids, sizeof(appNids));
    ZeroMemory(appVisible, sizeof(appVisible));
    ZeroMemory(&g_hubNid, sizeof(g_hubNid));
    g_hubTrayVisible = g_hubQuitting = denyMarker = FALSE;
    g_trayHostEvent = NULL;
    markerRefs = failMarker = 0;
    markerCreates = markerOpens = markerCloses = 0;
    shellOnline = TRUE;
    g_hwnd = (HWND)(uintptr_t)(APP_COUNT + 1);
    g_appIcon = (HICON)(uintptr_t)(100 + APP_COUNT + 1);
    g_waitSound = 0;
    preferenceSound = 1;
    for (int app = 0; app < APP_COUNT; app++) {
        NOTIFYICONDATAW *nid = &appNids[app];
        nid->cbSize = sizeof(*nid);
        nid->hWnd = (HWND)(uintptr_t)(app + 1);
        nid->hIcon = (HICON)(uintptr_t)(101 + app);
        nid->uID = 1;
        nid->uFlags = FULL_FLAGS;
        nid->uCallbackMessage = 0x9001 + app;
        wcsncpy(nid->szTip, L"unchanged companion tip", 127);
    }
}
static void Sync(int app) {
    NOTIFYICONDATAW before = appNids[app];
    g_nid = before;
    g_trayVisible = appVisible[app];
    syncFunctions[app]();
    appVisible[app] = g_trayVisible;
    appNids[app] = g_nid;
    CHECK(g_nid.uFlags == before.uFlags && g_nid.cbSize == before.cbSize);
    CHECK(g_nid.hWnd == before.hWnd && g_nid.hIcon == before.hIcon && g_nid.uID == before.uID);
    CHECK(g_nid.uCallbackMessage == before.uCallbackMessage && wcscmp(g_nid.szTip, before.szTip) == 0);
    CHECK(markerRefs == (g_trayHostEvent ? 1 : 0));
}
static void SyncAll(void) { for (int app = 0; app < APP_COUNT; app++) Sync(app); }
static void ClearShell(void) {
    for (int app = 0; app <= APP_COUNT; app++) shell[app].present = FALSE;
}
static void AssertOwn(int app) {
    CHECK(appVisible[app] && shell[app].present);
    CHECK(shell[app].callback == appNids[app].uCallbackMessage);
    CHECK(shell[app].version == (version4[app] ? NOTIFYICON_VERSION_4 : 0));
}
static void StopHub(void) {
    g_hubQuitting = TRUE;
    HubTrayRemove();
    CHECK(!markerRefs && !g_trayHostEvent && !g_hubTrayVisible && !g_hubNid.cbSize);
}
static void DeleteRetry(void) {
    Sync(target); AssertOwn(target);
    HubTrayInit();
    shell[target].failDelete = 1;
    Sync(target);
    CHECK(shell[target].present);
    Sync(target);
    CHECK(!shell[target].present && !appVisible[target]);
    CHECK(shell[target].deletes >= 2 && markerRefs == 1);
}
static void DeleteAmbiguous(void) {
    for (int lost = 0; lost < 2; lost++) {
        Reset(); Sync(target); AssertOwn(target); HubTrayInit();
        if (lost) shell[target].loseOnDelete = TRUE;
        else shell[target].failDelete = 1;
        Sync(target);
        CHECK(shell[target].present == !lost);
        StopHub();
        Sync(target); AssertOwn(target);
        CHECK(!markerRefs && shell[target].adds <= 2);
    }
}
static void SilentLoss(void) {
    Sync(target); AssertOwn(target);
    shell[target].present = FALSE; /* deliberately no TaskbarCreated */
    Sync(target); AssertOwn(target);
    CHECK(shell[target].adds == 2 && shell[target].modifies >= 1);
}
static void DuplicateBroadcast(void) {
    Sync(target); AssertOwn(target);
    appVisible[target] = FALSE; /* duplicate/delayed broadcast, icon still exists */
    Sync(target); AssertOwn(target);
    CHECK(shell[target].modifies >= 1);
    HubTrayInit();
    shell[target].failDelete = 1;
    Sync(target); CHECK(shell[target].present);
    appVisible[target] = FALSE; /* another broadcast must not erase the retry */
    Sync(target); CHECK(!shell[target].present && !appVisible[target]);
}
static void HostStartOrder(void) {
    for (int first = 0; first < 2; first++) {
        Reset();
        if (first) HubTrayInit();
        Sync(target);
        if (!first) { AssertOwn(target); HubTrayInit(); }
        Sync(target);
        CHECK(!shell[target].present && !appVisible[target] && markerRefs == 1);
        StopHub(); Sync(target); AssertOwn(target);
    }
}
static void MarkerRetry(void) {
    failMarker = 2;
    HubTrayInit();
    CHECK(shell[HUB_SLOT].present && !markerRefs);
    Sync(target); AssertOwn(target);
    HubTrayEnsureLive(); CHECK(!markerRefs);
    Sync(target); AssertOwn(target);
    HubTrayEnsureLive(); CHECK(markerRefs == 1 && markerCreates == 3);
    Sync(target); CHECK(!shell[target].present && !appVisible[target]);
    denyMarker = TRUE;
    Sync(target); AssertOwn(target); /* unreadable host must not hide access */
    denyMarker = FALSE;
    Sync(target); CHECK(!shell[target].present && !appVisible[target]);
}
static void ExplorerRecovery(void) {
    HubTrayInit(); Sync(target);
    shellOnline = FALSE; ClearShell();
    HubTrayEnsureLive();
    CHECK(!markerRefs && !g_hubTrayVisible);
    Sync(target); CHECK(!appVisible[target]);
    shellOnline = TRUE;
    Sync(target); AssertOwn(target); /* companion can recover before Hub */
    shell[HUB_SLOT].failAdd = 1;
    HubTrayEnsureLive(); CHECK(!markerRefs);
    Sync(target); AssertOwn(target);
    HubTrayEnsureLive(); CHECK(markerRefs == 1);
    shell[target].failDelete = 1;
    Sync(target); CHECK(shell[target].present);
    Sync(target); CHECK(!shell[target].present && !appVisible[target]);
    ClearShell(); /* restart with a missed broadcast on both sides */
    Sync(target);
    HubTrayEnsureLive(); Sync(target);
    CHECK(shell[HUB_SLOT].present && !shell[target].present && markerRefs == 1);
}
static void HostExit(void) {
    for (int crash = 0; crash < 2; crash++) {
        Reset(); HubTrayInit(); Sync(target);
        if (crash) { CloseHandle(g_trayHostEvent); g_trayHostEvent = NULL; ClearShell(); }
        else StopHub();
        unsigned calls = markerCreates;
        Sync(target); AssertOwn(target); CHECK(markerCreates == calls && !markerRefs);
        if (crash) { ZeroMemory(&g_hubNid, sizeof(g_hubNid)); g_hubTrayVisible = FALSE; }
        g_hubQuitting = FALSE;
        HubTrayInit(); Sync(target);
        CHECK(markerRefs == 1 && shell[HUB_SLOT].present && !shell[target].present);
    }
}
static void FallbackRegistration(void) {
    shell[target].failAdd = 2;
    Sync(target); CHECK(!appVisible[target]);
    Sync(target); CHECK(!appVisible[target]);
    Sync(target); AssertOwn(target);
    shell[target].failModify = 1;
    Sync(target); AssertOwn(target); /* duplicate ADD then callback-only recovery */
    CHECK(shell[target].adds == 4);
    shell[target].present = FALSE;
    shell[target].failAdd = 1;
    Sync(target); CHECK(!appVisible[target] && !shell[target].present);
    Sync(target); AssertOwn(target);
}
static void NotificationState(void) {
    Sync(target); AssertOwn(target);
    unsigned versions = shell[target].versions;
    /* Simulate an earlier balloon's data. Probing must not replay its flags. */
    appNids[target].uFlags |= NIF_INFO;
    Sync(target); AssertOwn(target);
    CHECK(shell[target].versions == versions);
    appNids[target].uFlags = FULL_FLAGS;
    if (target == 3) {
        CHECK(g_waitSound == 1);
        preferenceSound = 0; Sync(target); CHECK(g_waitSound == 0);
    }
    HubTrayInit(); Sync(target);
    CHECK(!appVisible[target] && !shell[target].present);
    StopHub(); Sync(target); AssertOwn(target);
    CHECK(shell[target].versions == (version4[target] ? versions + 1 : 0));
}
static void InertLifetime(void) {
    ZeroMemory(&appNids[target], sizeof(appNids[target]));
    Sync(target);
    CHECK(!appVisible[target]);
    CHECK(!shell[target].adds && !shell[target].modifies && !shell[target].deletes);
    HubTrayInit(); StopHub();
    unsigned calls = markerCreates + shell[HUB_SLOT].adds + shell[HUB_SLOT].modifies;
    HubTrayRestore(); HubTrayEnsureLive();
    CHECK(calls == markerCreates + shell[HUB_SLOT].adds + shell[HUB_SLOT].modifies);
    g_hubQuitting = FALSE;
    HubTrayRestore(); HubTrayEnsureLive();
    CHECK(calls == markerCreates + shell[HUB_SLOT].adds + shell[HUB_SLOT].modifies);
}
static void Discovery(void) {
    CHECK(!SuiteHubOwnsTray());
    HubTrayInit();
    for (iteration = 0; iteration < 10000; iteration++) {
        CHECK(SuiteHubOwnsTray() && markerRefs == 1);
        CHECK(SuiteTaskbarCreatedMessage() == 0xc123);
    }
    CHECK(markerOpens == 10001 && registrations == 1);
    StopHub(); CHECK(!SuiteHubOwnsTray() && !markerRefs);
}
static void Churn(void) {
    uint32_t random = 0x1a2b3c4d;
    for (iteration = 0; iteration < 10000; iteration++) {
        random = random * 1664525u + 1013904223u;
        if (g_hubNid.cbSize) StopHub();
        Reset();
        for (int app = 0; app < APP_COUNT; app++) {
            if (random & (1u << app)) Sync(app);
        }
        failMarker = (random >> 6) % 3;
        HubTrayInit();
        for (int app = 0; app < APP_COUNT; app++) {
            shell[app].failDelete = (random >> (app + 9)) % 3;
            if (random & (1u << (app + 18))) appVisible[app] = FALSE;
        }
        SyncAll();
        if (random & (1u << 24)) { shellOnline = FALSE; ClearShell(); HubTrayEnsureLive(); SyncAll(); }
        shellOnline = TRUE;
        for (int tick = 0; tick < 7; tick++) { HubTrayEnsureLive(); SyncAll(); }
        CHECK(markerRefs == 1 && shell[HUB_SLOT].present);
        for (int app = 0; app < APP_COUNT; app++) CHECK(!shell[app].present && !appVisible[app]);
        StopHub(); SyncAll();
        for (int app = 0; app < APP_COUNT; app++) AssertOwn(app);
        CHECK(!markerRefs);
    }
}
int main(int argc, char **argv) {
    CHECK(argc == 3);
    scenario = argv[1]; target = atoi(argv[2]);
    CHECK(target >= 0 && target < APP_COUNT);
    Reset();
    if (!strcmp(scenario, "delete-retry")) DeleteRetry();
    else if (!strcmp(scenario, "delete-ambiguous")) DeleteAmbiguous();
    else if (!strcmp(scenario, "silent-loss")) SilentLoss();
    else if (!strcmp(scenario, "duplicate-broadcast")) DuplicateBroadcast();
    else if (!strcmp(scenario, "host-start-order")) HostStartOrder();
    else if (!strcmp(scenario, "marker-retry")) MarkerRetry();
    else if (!strcmp(scenario, "explorer-recovery")) ExplorerRecovery();
    else if (!strcmp(scenario, "host-exit")) HostExit();
    else if (!strcmp(scenario, "fallback-registration")) FallbackRegistration();
    else if (!strcmp(scenario, "notification-state")) NotificationState();
    else if (!strcmp(scenario, "inert-lifetime")) InertLifetime();
    else if (!strcmp(scenario, "discovery")) Discovery();
    else { CHECK(!strcmp(scenario, "churn")); Churn(); }
    printf("PASS tray reunification %s app %d\n", scenario, target);
    return 0;
}
