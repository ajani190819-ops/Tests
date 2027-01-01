/* Execute the production Notes update-stop helper with deterministic token and
   shell I/O. This is not an installed Windows/UAC acceptance test. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

typedef int BOOL;
typedef uint32_t DWORD;
typedef void *HANDLE;
typedef void *HWND;
#define TRUE 1
#define FALSE 0
#define MAX_PATH 260
#define PROCESS_QUERY_LIMITED_INFORMATION 0x1000
#define TOKEN_QUERY 8
#define TokenElevation 20
#define SEE_MASK_NOCLOSEPROCESS 0x40
#define SW_HIDE 0
#define ZeroMemory(p, n) memset((p), 0, (n))
typedef struct { DWORD TokenIsElevated; } TOKEN_ELEVATION;
typedef struct {
    DWORD cbSize, fMask;
    const wchar_t *lpVerb, *lpFile, *lpParameters, *lpDirectory;
    int nShow;
    HANDLE hProcess;
} SHELLEXECUTEINFOW;

static BOOL processOk, imageOk, tokenOk, informationOk, shellOk, returnChild;
static BOOL elevated, shortInformation, invalidImage;
static DWORD targetPid;
static int processOpens, tokenOpens, informationCalls, shellCalls, waits;
static int processCloses, tokenCloses, childCloses;
static wchar_t launchedVerb[32];
static const char *scenario;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s C%d: %s\n", scenario, __LINE__, #c); exit(1); } } while (0)

static DWORD GetWindowThreadProcessId(HWND window, DWORD *pid) {
    CHECK(window == (HWND)10); *pid = targetPid; return targetPid ? 7 : 0;
}
static HANDLE OpenProcess(DWORD access, BOOL inherit, DWORD pid) {
    CHECK(access == PROCESS_QUERY_LIMITED_INFORMATION && !inherit && pid == 42);
    processOpens++; return processOk ? (HANDLE)1 : NULL;
}
static BOOL QueryFullProcessImageNameW(HANDLE process, DWORD flags, wchar_t *path, DWORD *count) {
    CHECK(process == (HANDLE)1 && !flags && *count == MAX_PATH);
    if (!imageOk) return FALSE;
    wcscpy(path, invalidImage ? L"AgentNotes.exe" : L"C:\\suite\\Notes\\AgentNotes.exe");
    *count = (DWORD)wcslen(path); return TRUE;
}
static BOOL OpenProcessToken(HANDLE process, DWORD access, HANDLE *token) {
    CHECK(process == (HANDLE)1 && access == TOKEN_QUERY); tokenOpens++;
    *token = tokenOk ? (HANDLE)2 : NULL; return tokenOk;
}
static BOOL GetTokenInformation(HANDLE token, int kind, void *data, DWORD size, DWORD *returned) {
    CHECK(token == (HANDLE)2 && kind == TokenElevation && size == sizeof(TOKEN_ELEVATION));
    informationCalls++;
    ((TOKEN_ELEVATION *)data)->TokenIsElevated = elevated;
    *returned = shortInformation ? 0 : size; return informationOk;
}
static BOOL CloseHandle(HANDLE handle) {
    if (handle == (HANDLE)1) processCloses++;
    else if (handle == (HANDLE)2) tokenCloses++;
    else if (handle == (HANDLE)3) childCloses++;
    else CHECK(FALSE);
    return TRUE;
}
static BOOL ShellExecuteExW(SHELLEXECUTEINFOW *launch) {
    CHECK(launch->cbSize == sizeof(*launch) && launch->fMask == SEE_MASK_NOCLOSEPROCESS);
    CHECK(wcscmp(launch->lpFile, L"C:\\suite\\Notes\\AgentNotes.exe") == 0);
    CHECK(wcscmp(launch->lpDirectory, L"C:\\suite\\Notes") == 0);
    CHECK(wcscmp(launch->lpParameters, L"--stop") == 0 && launch->nShow == SW_HIDE);
    shellCalls++; wcscpy(launchedVerb, launch->lpVerb);
    launch->hProcess = returnChild ? (HANDLE)3 : NULL;
    return shellOk;
}
static DWORD WaitForSingleObject(HANDLE process, DWORD milliseconds) {
    CHECK(process == (HANDLE)3 && milliseconds == 3000); waits++; return 0;
}

#include "notes_exit_subject.h"

static void Reset(void) {
    processOk = imageOk = tokenOk = informationOk = shellOk = returnChild = TRUE;
    elevated = shortInformation = invalidImage = FALSE; targetPid = 42;
    processOpens = tokenOpens = informationCalls = shellCalls = waits = 0;
    processCloses = tokenCloses = childCloses = 0; launchedVerb[0] = 0;
}
static void ExpectNoLaunch(void) {
    CHECK(!HubRequestAgentNotesExit((HWND)10));
    CHECK(!shellCalls && !waits && !childCloses);
    CHECK(processCloses == (processOk ? processOpens : 0));
    CHECK(tokenCloses == (tokenOk ? tokenOpens : 0));
}

int main(void) {
    scenario = "normal-token"; Reset();
    CHECK(HubRequestAgentNotesExit((HWND)10));
    CHECK(shellCalls == 1 && wcscmp(launchedVerb, L"open") == 0);
    CHECK(processOpens == 1 && tokenOpens == 1 && informationCalls == 1);
    CHECK(processCloses == 1 && tokenCloses == 1 && waits == 1 && childCloses == 1);

    scenario = "legacy-elevated-token"; Reset(); elevated = TRUE;
    CHECK(HubRequestAgentNotesExit((HWND)10));
    CHECK(shellCalls == 1 && wcscmp(launchedVerb, L"runas") == 0);
    CHECK(processCloses == 1 && tokenCloses == 1 && waits == 1 && childCloses == 1);

    scenario = "invalid-window"; Reset(); CHECK(!HubRequestAgentNotesExit(NULL)); CHECK(!processOpens);
    scenario = "missing-pid"; Reset(); targetPid = 0; ExpectNoLaunch(); CHECK(!processOpens);
    scenario = "process-denied"; Reset(); processOk = FALSE; ExpectNoLaunch(); CHECK(!tokenOpens);
    scenario = "image-denied"; Reset(); imageOk = FALSE; ExpectNoLaunch(); CHECK(!tokenOpens);
    scenario = "token-denied"; Reset(); tokenOk = FALSE; ExpectNoLaunch(); CHECK(!informationCalls);
    scenario = "information-denied"; Reset(); informationOk = FALSE; ExpectNoLaunch();
    scenario = "short-information"; Reset(); shortInformation = TRUE; ExpectNoLaunch();
    scenario = "invalid-image"; Reset(); invalidImage = TRUE; ExpectNoLaunch();

    scenario = "consent-cancelled"; Reset(); elevated = TRUE; shellOk = returnChild = FALSE;
    CHECK(!HubRequestAgentNotesExit((HWND)10)); CHECK(shellCalls == 1 && !waits);
    CHECK(wcscmp(launchedVerb, L"runas") == 0 && !childCloses);
    scenario = "normal-launch-failed"; Reset(); shellOk = returnChild = FALSE;
    CHECK(!HubRequestAgentNotesExit((HWND)10)); CHECK(shellCalls == 1 && !waits);
    CHECK(wcscmp(launchedVerb, L"open") == 0 && !childCloses);
    scenario = "no-process-handle"; Reset(); returnChild = FALSE;
    CHECK(HubRequestAgentNotesExit((HWND)10)); CHECK(shellCalls == 1 && !waits && !childCloses);
    puts("Notes exit token policy: 13 scenarios passed");
    return 0;
}
