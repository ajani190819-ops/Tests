/* One finite network job. Only this snapshot/result crosses the thread
   boundary. The UI owns g_link, g_hist, preferences, status and thread handles;
   the worker owns this allocation until its thread has actually exited. */
#ifndef AGENT_NOTES_NETWORK_H
#define AGENT_NOTES_NETWORK_H

typedef struct {
    HWND notifyWindow;
    HANDLE stopEvent;
    wchar_t link[256];
    wchar_t branch[64];
    wchar_t discoveryBranch[64];
    wchar_t outboxDir[MAX_PATH];
    wchar_t receiptDir[MAX_PATH];
    ULONGLONG discoveryAt;
    ULONGLONG startedAt;
    ULONGLONG retryNotBefore;
    int flush;
    wchar_t queryReceipts[NOTES_RECEIPT_POLL_MAX][NOTES_ID_CAP];
    int queryCount;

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
