/* One finite network job. Only this snapshot/result crosses the thread
   boundary. The UI owns g_link, g_hist, preferences, status and thread handles;
   the worker owns this allocation until its thread has actually exited. */
#ifndef AGENT_NOTES_NETWORK_H
#define AGENT_NOTES_NETWORK_H

enum {
    NOTES_STAGE_NONE, NOTES_STAGE_BRANCH, NOTES_STAGE_DISCOVERY,
    NOTES_STAGE_HEALTH, NOTES_STAGE_STATUS, NOTES_STAGE_POST, NOTES_STAGE_RECEIPT
};
enum {
    NOTES_ISSUE_NONE, NOTES_ISSUE_WINDOWS, NOTES_ISSUE_HTTP,
    NOTES_ISSUE_REPLY, NOTES_ISSUE_ADDRESS, NOTES_ISSUE_STOPPED, NOTES_ISSUE_NO_BRANCH
};

/* Only fixed stage/kind enums and numeric OS/HTTP codes cross this boundary.
   No response bodies, note text, keys, paths, URLs or credentials are logged. */
typedef struct {
    unsigned stage, kind, code;
} NotesConnectionIssue;

static const wchar_t *NotesStageName(unsigned stage) {
    switch (stage) {
    case NOTES_STAGE_BRANCH: return L"Hub branch";
    case NOTES_STAGE_DISCOVERY: return L"Session discovery";
    case NOTES_STAGE_HEALTH: return L"Receiver health";
    case NOTES_STAGE_STATUS: return L"Receiver status";
    case NOTES_STAGE_POST: return L"Note delivery";
    case NOTES_STAGE_RECEIPT: return L"Read receipt";
    default: return L"Connection";
    }
}

static void NotesIssueText(const NotesConnectionIssue *issue, wchar_t *out, int cap) {
    if (!out || cap < 2) return;
    out[0] = L'\0';
    if (!issue || !issue->kind) return;
    const wchar_t *stage = NotesStageName(issue->stage);
    if (issue->kind == NOTES_ISSUE_NO_BRANCH)
        _snwprintf(out, cap, L"Waiting for the Hub's selected branch. Unsent notes stay queued.");
    else if (issue->kind == NOTES_ISSUE_HTTP)
        _snwprintf(out, cap, L"%ls: HTTP %u. Automatic retry; fallback below.", stage, issue->code);
    else if (issue->kind == NOTES_ISSUE_WINDOWS) {
        const wchar_t *reason = L"network error";
        /* WinHTTP's documented numeric errors; do not guess a proxy/firewall
           diagnosis or recommend relaxing TLS/security from an error alone. */
        if (issue->code == 12002) reason = L"request timed out";
        else if (issue->code == 12007) reason = L"name lookup failed";
        else if (issue->code == 12029) reason = L"could not connect";
        else if (issue->code == 12175) reason = L"TLS verification failed";
        _snwprintf(out, cap, L"%ls: %ls (Windows %u).", stage, reason, issue->code);
    } else if (issue->kind == NOTES_ISSUE_STOPPED)
        _snwprintf(out, cap, L"%ls: check paused; automatic retry while this app runs.", stage);
    else if (issue->kind == NOTES_ISSUE_ADDRESS)
        _snwprintf(out, cap, L"%ls: invalid session address. Unsent notes stay queued.", stage);
    else
        _snwprintf(out, cap, L"%ls: invalid or incomplete reply. Unsent notes stay queued.", stage);
    out[cap - 1] = L'\0';
}

typedef struct {
    HWND notifyWindow;
    HANDLE stopEvent;
    wchar_t link[256];
    wchar_t branch[64];
    wchar_t deviceKey[80];
    char pairCode[16];
    int paired;
    wchar_t discoveryBranch[64];
    wchar_t outboxDir[MAX_PATH];
    wchar_t receiptDir[MAX_PATH];
    ULONGLONG discoveryAt;
    ULONGLONG startedAt;
    ULONGLONG retryNotBefore;
    int flush;
    wchar_t queryReceipts[NOTES_RECEIPT_POLL_MAX][NOTES_ID_CAP];
    int queryCount;

    /* requestIssue is reset per request. Copy a failure before the next
       request/receipt can overwrite it. Discovery survives its minute throttle. */
    NotesConnectionIssue requestIssue, discoveryIssue, receiverIssue;
    int linkFound;
    int statusOk;
    int waiting;
    wchar_t waitId[NOTES_ID_CAP];
    wchar_t readReceipts[NOTES_RECEIPT_POLL_MAX][NOTES_ID_CAP];
    int readCount;
    int sent;
    int networkFailed;
    unsigned postCode;
    int localFailed;
    int moreQueued;
    int left;
} StatusPollResult;

static int NotesWorkStopped(const StatusPollResult *job) {
    return (job->stopEvent && WaitForSingleObject(job->stopEvent, 0) != WAIT_TIMEOUT) ||
           GetTickCount64() - job->startedAt >= NOTES_WORK_BUDGET_MS;
}
#endif
