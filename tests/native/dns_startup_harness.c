/* Execute DNS Pilot's production entry point with deterministic Win32/domain
   I/O. No real task, profile, network probe or DNS setting is touched. A legal
   reentrant window callback checks paint-state readiness during creation.
   This is a startup contract replay, not installed Windows acceptance. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

typedef int BOOL;
typedef uint32_t DWORD;
typedef uint32_t UINT;
typedef uintptr_t UINT_PTR;
typedef uintptr_t WPARAM;
typedef intptr_t LPARAM;
typedef intptr_t LRESULT;
typedef void *HANDLE;
typedef HANDLE HWND;
typedef HANDLE HINSTANCE;
typedef HANDLE HICON;
typedef HANDLE HFONT;
typedef HANDLE HDC;
typedef wchar_t *PWSTR;
typedef struct { int ready; } CRITICAL_SECTION;
typedef struct { int unused; } WSADATA;
typedef struct { int unused; } MSG;
typedef struct { int left, top, right, bottom; } RECT;
typedef LRESULT (*WINDOW_PROC)(HWND, UINT, WPARAM, LPARAM);
typedef struct {
    UINT cbSize, style;
    WINDOW_PROC lpfnWndProc;
    HINSTANCE hInstance;
    HANDLE hCursor;
    HICON hIcon;
    const wchar_t *lpszClassName;
} WNDCLASSEXW;
typedef struct {
    DWORD cbSize;
    HWND hWnd;
    UINT uID, uFlags, uCallbackMessage;
    HICON hIcon;
    wchar_t szTip[128];
} NOTIFYICONDATAW;
#define WINAPI
#define TRUE 1
#define FALSE 0
#define MAX_PATH 260
#define ERROR_ALREADY_EXISTS 183
#define MB_OK 0
#define MB_ICONERROR 16
#define SW_RESTORE 9
#define SW_SHOW 5
#define LOGPIXELSX 88
#define FW_NORMAL 400
#define FW_SEMIBOLD 600
#define CS_HREDRAW 2
#define CS_VREDRAW 1
#define IDC_ARROW ((const wchar_t *)32512)
#define WS_OVERLAPPEDWINDOW 0x00CF0000U
#define CW_USEDEFAULT ((int)0x80000000U)
#define NIF_ICON 2
#define NIF_MESSAGE 1
#define NIF_TIP 4
#define WM_TRAYICON 0x8002
#define WM_PAINT 15
#define SINGLE_MUTEX_NAME L"Local\\Tests_DnsPilot_SingleInstance"
#define APP_TITLE_W L"DNS Pilot"
#define ZeroMemory(p, n) memset((p), 0, (n))
#define MAKEWORD(a, b) ((unsigned)(a) | ((unsigned)(b) << 8))
#define MAKEINTRESOURCEW(i) ((const wchar_t *)(uintptr_t)(i))
#define _snwprintf swprintf
#define _wtoi(p) ((int)wcstol((p), NULL, 10))

static CRITICAL_SECTION g_watchCs, g_statsCs;
static HWND g_hwnd;
static UINT g_exitMsg;
static int g_elevated, g_dpi, g_auto, configAuto;
static HFONT g_fontUI, g_fontTitle, g_fontBtn;
static HICON g_hIcon;
static NOTIFYICONDATAW g_nid;
static const HWND ownWindow = (HWND)(uintptr_t)10;
static const HWND priorWindow = (HWND)(uintptr_t)20;
static const HANDLE mutexHandle = (HANDLE)(uintptr_t)30;
static const HANDLE workerHandle = (HANDLE)(uintptr_t)40;
static const char *scenario;
static DWORD lastError;
static int winsockResult, mutexResult;
static BOOL classOk, createOk, priorExists, priorIconic;
static int revealRequests, foregroundGrants;
static int winsockStarts, winsockStops, configs, tasks, builds, adapters;
static int mutexCreates, handleCloses, windowCreates, callbacks, initCalls;
static int shows, foregrounds, frames, trays, timers, workers, tests, applies;
static int posts, sleeps, toggles, exits, dialogs, dispatches;
static int applyIndex;
static char applyV4[128], applyV6[128];
static wchar_t dialogText[512];
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s C%d: %s\n", scenario, __LINE__, #c); exit(1); } } while (0)

static UINT RegisterWindowMessageW(const wchar_t *name) {
    CHECK(wcscmp(name, L"KBLSuiteDnsPilot_Exit") == 0); return 0xC100;
}
static HWND FindWindowW(const wchar_t *klass, const wchar_t *title) {
    CHECK(wcscmp(klass, L"KBLSuiteDnsPilotWindow") == 0 && !title);
    return priorExists ? priorWindow : NULL;
}
static BOOL PostMessageW(HWND window, UINT message, WPARAM wp, LPARAM lp) {
    CHECK(window == priorWindow && message == 0xC100 && !wp && !lp);
    posts++; priorExists = FALSE; return TRUE;
}
static void Sleep(DWORD ms) { CHECK(ms == 50); sleeps++; }
static void RequestHubAutoToggle(void) { toggles++; }
static void RequestHubExit(void) { exits++; }
static HANDLE CreateMutexW(void *security, BOOL owner, const wchar_t *name) {
    CHECK(!security && owner && wcscmp(name, SINGLE_MUTEX_NAME) == 0);
    mutexCreates++;
    lastError = mutexResult == 1 ? ERROR_ALREADY_EXISTS : mutexResult < 0 ? 5 : 0;
    return mutexResult < 0 ? NULL : mutexHandle;
}
static DWORD GetLastError(void) { return lastError; }
static BOOL CloseHandle(HANDLE handle) {
    CHECK(handle == mutexHandle || handle == workerHandle); handleCloses++; return TRUE;
}
static int WSAStartup(unsigned version, WSADATA *data) {
    CHECK(version == MAKEWORD(2, 2) && data); winsockStarts++; return winsockResult;
}
static int WSACleanup(void) { winsockStops++; lastError = 9999; return 0; }
static int MessageBoxW(HWND owner, const wchar_t *text, const wchar_t *title, UINT flags) {
    CHECK(!owner && title && wcsstr(title, L"DNS Pilot") && flags == (MB_OK | MB_ICONERROR));
    CHECK(text && wcslen(text) < 512); wcscpy(dialogText, text); dialogs++; return 1;
}
static int IsElevated(void) { return TRUE; }
static void LoadConfig(void) { configs++; g_auto=configAuto; }
static void EnsureAutostart(void) { tasks++; }
static void BuildRows(void) { builds++; }
static void FindActiveAdapter(void) { adapters++; }
static int WideCharToMultiByte(UINT code, DWORD flags, const wchar_t *from, int length,
                               char *to, int size, const char *fallback, BOOL *used) {
    CHECK(code == 65001 && !flags && from && length == -1 && to && size == 128 && !fallback && !used);
    size_t count = wcslen(from); CHECK(count < (size_t)size);
    for (size_t i = 0; i <= count; i++) { CHECK(from[i] < 128); to[i] = (char)from[i]; }
    return (int)count + 1;
}
#define CP_UTF8 65001
static int applyOk;
static int ApplyDns(int index, const char *a, const char *b, const char *c, const char *d) {
    CHECK(a && b && c && d); applies++; applyIndex = index;
    strcpy(applyV4, a); strcpy(applyV6, c);
    return applyOk;
}
static int S(int value) { return value; }
static HDC GetDC(HWND window) { CHECK(!window); return (HDC)(uintptr_t)50; }
static int GetDeviceCaps(HDC dc, int what) { CHECK(dc && what == LOGPIXELSX); return 96; }
static int ReleaseDC(HWND window, HDC dc) { CHECK(!window && dc); return 1; }
static HFONT CreateFontW(int height, int width, int angle, int orientation, int weight,
                         DWORD italic, DWORD underline, DWORD strike, DWORD charset,
                         DWORD precision, DWORD clip, DWORD quality, DWORD pitch,
                         const wchar_t *face) {
    CHECK(height < 0 && !width && !angle && !orientation && (weight == 400 || weight == 600));
    CHECK(!italic && !underline && !strike && !charset && !precision && !clip && !quality && !pitch);
    CHECK(wcscmp(face, L"Segoe UI") == 0); return (HFONT)(uintptr_t)60;
}
static HANDLE LoadCursorW(HINSTANCE instance, const wchar_t *name) {
    CHECK(!instance && name == IDC_ARROW); return (HANDLE)(uintptr_t)70;
}
static HICON LoadIconW(HINSTANCE instance, const wchar_t *name) {
    CHECK(instance && name == MAKEINTRESOURCEW(1)); return (HICON)(uintptr_t)80;
}
static void InitializeCriticalSection(CRITICAL_SECTION *section) {
    CHECK((section == &g_statsCs || section == &g_watchCs) && !section->ready);
    section->ready = TRUE; initCalls++;
}
/* Creation/show APIs may synchronously dispatch paint/destruction callbacks.
   PaintAll takes g_statsCs; shutdown takes the watch section. Check them at
   this legal callback boundary, not merely after the message loop starts. */
static LRESULT WndProc(HWND window, UINT msg, WPARAM wp, LPARAM lp) {
    CHECK(window == ownWindow && msg == WM_PAINT && !wp && !lp);
    CHECK(g_statsCs.ready && g_watchCs.ready); callbacks++; return 0;
}
static unsigned RegisterClassExW(const WNDCLASSEXW *klass) {
    CHECK(klass->cbSize == sizeof(*klass) && klass->lpfnWndProc == WndProc);
    CHECK(wcscmp(klass->lpszClassName, L"KBLSuiteDnsPilotWindow") == 0);
    lastError = classOk ? 0 : 1410; return classOk;
}
static BOOL AdjustWindowRectEx(RECT *rect, DWORD style, BOOL menu, DWORD ex) {
    CHECK(rect->right == 980 && rect->bottom == 780 && style == WS_OVERLAPPEDWINDOW && !menu && !ex);
    return TRUE;
}
static HWND CreateWindowExW(DWORD ex, const wchar_t *klass, const wchar_t *title, DWORD style,
                            int x, int y, int width, int height, HWND parent, HANDLE menu,
                            HINSTANCE instance, void *param) {
    CHECK(!ex && wcscmp(klass, L"KBLSuiteDnsPilotWindow") == 0 && wcscmp(title, APP_TITLE_W) == 0);
    CHECK(style == WS_OVERLAPPEDWINDOW && x == CW_USEDEFAULT && y == CW_USEDEFAULT);
    CHECK(width == 980 && height == 780 && !parent && !menu && instance && !param);
    windowCreates++;
    WndProc(ownWindow, WM_PAINT, 0, 0);
    lastError = createOk ? 0 : 8; return createOk ? ownWindow : NULL;
}
static DWORD GetWindowThreadProcessId(HWND window, DWORD *pid) {
    CHECK(window == priorWindow && pid); *pid = 200; return 1;
}
static BOOL AllowSetForegroundWindow(DWORD pid) { CHECK(pid == 200); foregroundGrants++; return TRUE; }
static BOOL SuitePostWindowReveal(HWND window) { CHECK(window == priorWindow); revealRequests++; return TRUE; }
static BOOL IsIconic(HWND window) { CHECK(window == priorWindow); return priorIconic; }
static BOOL ShowWindowAsync(HWND window, int command) {
    CHECK(window == priorWindow && command == (priorIconic ? SW_RESTORE : SW_SHOW)); shows++; return TRUE;
}
static BOOL ShowWindow(HWND window, int command) {
    CHECK(window == priorWindow || window == ownWindow);
    if (window == ownWindow) CHECK(g_statsCs.ready && g_watchCs.ready && command == SW_SHOW);
    else CHECK(command == SW_RESTORE);
    shows++; return TRUE;
}
static BOOL SetForegroundWindow(HWND window) {
    CHECK(window == priorWindow || window == ownWindow); foregrounds++; return TRUE;
}
static void ApplyModernWindowFrame(HWND window) {
    CHECK(window == ownWindow && g_statsCs.ready && g_watchCs.ready); frames++;
}
static void DnsTraySync(void) { CHECK(g_nid.hWnd == ownWindow); trays++; }
static UINT_PTR SetTimer(HWND window, UINT_PTR id, UINT delay, void *callback) {
    CHECK(window == ownWindow && !callback && g_statsCs.ready && g_watchCs.ready);
    CHECK((id == 1 && delay == 10000) || (id == 2 && delay == 50) || (id == 3 && delay == 2000));
    timers++; return id;
}
static DWORD StatsThread(void *data) { CHECK(!data); return 0; }
static HANDLE CreateThread(void *security, size_t stack, DWORD (*function)(void *),
                            void *data, DWORD flags, DWORD *id) {
    CHECK(!security && !stack && function == StatsThread && !data && !flags && !id);
    CHECK(g_statsCs.ready && g_watchCs.ready && g_hwnd == ownWindow); workers++; return workerHandle;
}
static void StartTest(int automatic) {
    CHECK(automatic==g_auto && g_hwnd == ownWindow && g_statsCs.ready && g_watchCs.ready); tests++;
}
static BOOL GetMessageW(MSG *message, HWND window, UINT first, UINT last) {
    CHECK(message && !window && !first && !last); return FALSE;
}
static BOOL TranslateMessage(const MSG *message) { CHECK(message); dispatches++; return TRUE; }
static LRESULT DispatchMessageW(const MSG *message) { CHECK(message); dispatches++; return 0; }

static int hubControlHelpers;
static int DnsControlHelper(void) { hubControlHelpers++; return 37; }

#include "dns_startup_production.h"

static void Reset(const char *name) {
    scenario = name;
    g_auto=configAuto=0; hubControlHelpers=0;
    memset(&g_watchCs, 0, sizeof(g_watchCs)); memset(&g_statsCs, 0, sizeof(g_statsCs));
    memset(&g_nid, 0, sizeof(g_nid)); g_hwnd = NULL; g_exitMsg = 0;
    lastError = 0; winsockResult = mutexResult = 0; classOk = createOk = TRUE; priorExists = FALSE;
    winsockStarts = winsockStops = configs = tasks = builds = adapters = 0;
    mutexCreates = handleCloses = windowCreates = callbacks = initCalls = 0;
    shows = foregrounds = frames = trays = timers = workers = tests = applies = 0;
    revealRequests = foregroundGrants = 0; priorIconic = FALSE;
    posts = sleeps = toggles = exits = dialogs = dispatches = 0;
    applyOk = 1; applyIndex = 0; applyV4[0] = applyV6[0] = '\0'; dialogText[0] = L'\0';
}
static int Run(wchar_t *command) { return wWinMain((HINSTANCE)(uintptr_t)100, NULL, command, 1); }
static void CheckNoDomainStart(void) {
    CHECK(!winsockStarts && !winsockStops && !configs && !tasks && !builds && !adapters);
    CHECK(!windowCreates && !initCalls && !frames && !trays && !timers && !workers && !tests && !applies);
}
int main(void) {
    Reset("cold Pilot initializes paint/watch state before window callbacks");
    CHECK(Run(NULL) == 0);
    CHECK(initCalls == 2 && callbacks == 1 && windowCreates == 1);
    CHECK(shows == 1 && foregrounds == 1 && frames == 1 && trays == 1 && timers == 3);
    CHECK(workers == 1 && tests == 1 && !applies && !dialogs && winsockStarts == 1 && winsockStops == 1);

    Reset("silent startup remains hidden but initialized and starts existing work once");
    wchar_t silent[] = L"-Silent";
    CHECK(Run(silent) == 0);
    CHECK(!shows && !foregrounds && initCalls == 2 && tests == 1 && workers == 1 && timers == 3 && !applies);

    Reset("saved Auto permission also covers the initial completed rank, without rewriting that preference");
    configAuto=1;CHECK(Run(silent)==0);CHECK(g_auto==1&&tests==1&&!applies&&!shows);

    Reset("window registration failure cannot leave an invisible background instance");
    classOk = FALSE;
    CHECK(Run(NULL) == 1);
    CHECK(dialogs == 1 && wcsstr(dialogText, L"1410") && winsockStops == 1);
    CHECK(!windowCreates && !frames && !trays && !timers && !workers && !tests && !applies);

    Reset("window creation failure cannot launch workers or hide the original error");
    createOk = FALSE;
    CHECK(Run(NULL) == 1);
    CHECK(dialogs == 1 && wcsstr(dialogText, L"8") && !wcsstr(dialogText, L"9999") && winsockStops == 1);
    CHECK(!frames && !trays && !timers && !workers && !tests && !applies);

    Reset("Winsock failure stops before loading preferences or scheduling anything");
    winsockResult = 1;
    CHECK(Run(NULL) == 1);
    CHECK(dialogs == 1 && winsockStarts == 1 && !winsockStops && !configs && !tasks && !initCalls);

    Reset("existing instance is shown without another task or DNS operation");
    mutexResult = 1; priorExists = TRUE;
    CHECK(Run(NULL) == 0);
    CHECK(shows == 1 && foregrounds == 1 && handleCloses == 1 && !dialogs);
    CHECK(revealRequests == 1 && foregroundGrants == 1); CheckNoDomainStart();

    Reset("existing minimized instance restores asynchronously without another task or DNS operation");
    mutexResult = 1; priorExists = priorIconic = TRUE;
    CHECK(Run(NULL) == 0);
    CHECK(shows == 1 && foregrounds == 1 && revealRequests == 1 && foregroundGrants == 1);
    CheckNoDomainStart();

    Reset("an existing pre-window instance is not permission to start another owner");
    mutexResult = 1;
    CHECK(Run(NULL) == 0);
    CHECK(!shows && !foregrounds && !revealRequests && !foregroundGrants && handleCloses == 1 && !dialogs);
    CheckNoDomainStart();

    Reset("denied mutex fails closed instead of creating another owner");
    mutexResult = -1;
    CHECK(Run(NULL) == 1);
    CHECK(dialogs == 1 && wcsstr(dialogText, L"5") && !shows && !foregrounds);
    CheckNoDomainStart();

    Reset("explicit stop keeps its existing no-start contract");
    priorExists = TRUE; wchar_t stop[] = L"--stop";
    CHECK(Run(stop) == 0); CHECK(posts == 1 && !dialogs); CheckNoDomainStart();

    Reset("Hub toggle remains a no-start command");
    wchar_t toggle[] = L"--hub-toggle-auto";
    CHECK(Run(toggle) == 0); CHECK(toggles == 1 && !dialogs); CheckNoDomainStart();

    Reset("Hub exit remains a no-start command");
    wchar_t quit[] = L"--hub-exit";
    CHECK(Run(quit) == 0); CHECK(exits == 1 && !dialogs); CheckNoDomainStart();

    Reset("explicit ApplyNow keeps its existing command arguments without a new UI");
    wchar_t apply[] = L"-ApplyNow 7 1.1.1.1 - 2606:4700:4700::1111 -";
    CHECK(Run(apply) == 0);
    CHECK(applies == 1 && applyIndex == 7 && strcmp(applyV4, "1.1.1.1") == 0);
    CHECK(strcmp(applyV6, "2606:4700:4700::1111") == 0 && !mutexCreates && !windowCreates && !initCalls);
    CHECK(!timers && !workers && !tests && !dialogs);
    Reset("failed ApplyNow returns a failure without a false success or a new UI");
    applyOk = 0;
    wchar_t failedApply[] = L"-ApplyNow 7 1.1.1.1 - - -";
    CHECK(Run(failedApply) == 1 && applies == 1 && !windowCreates && !workers && !timers);
    Reset("protected on-demand start does not rewrite any legacy startup approval");
    wchar_t protectedStart[] = L"-ProtectedLaunch -Silent";
    CHECK(Run(protectedStart) == 0);
    CHECK(!tasks && configs == 1 && tests == 1 && workers == 1 && !shows && !foregrounds);
    Reset("explicit Hub command helper cannot start a second Pilot engine");
    wchar_t control[] = L"--hub-control 71 900 8 10 2 1";
    CHECK(Run(control) == 37 && hubControlHelpers == 1 && !mutexCreates);
    CheckNoDomainStart();
    puts("DNS Pilot startup: 17 scenarios passed");
    return 0;
}
