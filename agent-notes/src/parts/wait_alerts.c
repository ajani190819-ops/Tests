/* ---------------- waiting watcher + native notification area ----------------

   This is a tray-resident watcher only while Agent Notes itself is running.
   It intentionally creates no Run key, task, service, or sign-in behavior.
   Windows may defer/suppress notification-area visuals under Focus Assist or
   notification policy, so the UI calls the state "alert shown", never an
   impossible guarantee that a disconnected/sleeping device displayed it. */

/* The unified Project Hub icon is opt-in by presence, not a new startup
   facility. If Hub is not running (or it crashes), this app restores its own
   normal tray fallback on the next watcher tick. */
static void AgentNotesTraySync(void) {
    /* Hub's shared tray menu writes this existing preference in the same
       config file; refresh it here so a fallback alert honors the choice too. */
    g_waitSound = GetPrivateProfileIntW(L"AgentNotes", L"WaitSound", g_waitSound ? 1 : 0,
                                        g_cfgPath) ? 1 : 0;
    int wantOwnIcon = !SuiteHubOwnsTray();
    if (wantOwnIcon && !g_trayVisible) {
        if (Shell_NotifyIconW(NIM_ADD, &g_nid)) {
            g_trayVisible = 1;
            g_nid.uVersion = NOTIFYICON_VERSION_4;
            Shell_NotifyIconW(NIM_SETVERSION, &g_nid);
        }
    } else if (!wantOwnIcon && g_trayVisible) {
        Shell_NotifyIconW(NIM_DELETE, &g_nid);
        g_trayVisible = 0;
    }
}

static void UpdateAgentNotesTrayTip(void) {
    if (!g_nid.cbSize || !g_trayVisible) return;
    g_nid.uFlags = NIF_TIP;
    wcsncpy(g_nid.szTip, g_activeWait[0]
                         ? L"Agent Notes - agent is waiting for input"
                         : L"Agent Notes - direct notes and waiting alerts", 127);
    g_nid.szTip[127] = L'\0';
    Shell_NotifyIconW(NIM_MODIFY, &g_nid);
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
}

static void AgentNotesTrayInit(void) {
    ZeroMemory(&g_nid, sizeof(g_nid));
    g_nid.cbSize = sizeof(g_nid);
    g_nid.hWnd = g_hwnd;
    g_nid.uID = 1;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAYICON;
    g_nid.hIcon = LoadIconW(g_hInst, MAKEINTRESOURCEW(1));
    wcsncpy(g_nid.szTip, L"Agent Notes - direct notes and waiting alerts", 127);
    g_nid.szTip[127] = L'\0';
    AgentNotesTraySync();
}

static void AgentNotesTrayRemove(void) {
    if (g_trayVisible) Shell_NotifyIconW(NIM_DELETE, &g_nid);
    g_trayVisible = 0;
    ZeroMemory(&g_nid, sizeof(g_nid));
}

/* The Hub reads only this opaque wait id and creates the visible notification
   when it owns the tray. No question text or note content crosses this local
   handoff. The legacy Agent Notes icon still alerts whenever Hub is absent. */
static void PublishHubWaitRelay(const wchar_t *waitId) {
    if (!g_storageReady) return;
    WritePrivateProfileStringW(L"HubRelay", L"WaitId", waitId ? waitId : L"", g_cfgPath);
}

static void ShowAgentWaitingAlert(void) {
    if (!g_nid.cbSize || !g_trayVisible) return;
    g_nid.uFlags = NIF_INFO;
    /* NIIF_NOSOUND asks Windows to keep the standard visual alert quiet. When
       the owner enables sound we deliberately omit that flag: Windows uses
       its normal notification sound path; Agent Notes has no custom mixer or
       audio engine to bypass the owner's Windows/EarTrumpet controls. */
    g_nid.dwInfoFlags = NIIF_INFO | (g_waitSound ? 0 : NIIF_NOSOUND);
    wcsncpy(g_nid.szInfoTitle, L"Agent is waiting for input", 63);
    wcsncpy(g_nid.szInfo,
             L"A question needs your reply in Arena. Open the Arena chat when you are ready.",
             255);
    g_nid.szInfoTitle[63] = L'\0';
    g_nid.szInfo[255] = L'\0';
    Shell_NotifyIconW(NIM_MODIFY, &g_nid);
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
}

static void ShowAgentNotesTrayMenu(HWND hwnd) {
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    AppendMenuW(menu, MF_STRING, ID_TRAY_OPEN, L"Open Agent Notes");
    AppendMenuW(menu, MF_STRING | (g_waitSound ? MF_CHECKED : MF_UNCHECKED),
                ID_TRAY_SOUND, L"Play a sound for waiting alerts");
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(menu, MF_STRING, ID_TRAY_EXIT, L"Exit (stop waiting alerts)");
    POINT pt;
    GetCursorPos(&pt);
    SetForegroundWindow(hwnd);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, hwnd, NULL);
    DestroyMenu(menu);
    PostMessageW(hwnd, WM_NULL, 0, 0);
}

/* ---------------- UI-owned single-flight coordinator ---------------- */
static HANDLE g_networkThread = NULL;
static HANDLE g_networkStop = NULL;
static StatusPollResult *g_networkJob = NULL;
static int g_flushRequested = 0;
static int g_receiptCursor = 0;
static ULONGLONG g_discoveryAt = 0, g_retryNotBefore = 0;
static wchar_t g_discoveryBranch[64] = L"";
static NotesConnectionIssue g_discoveryIssue;
static wchar_t g_connectionDetail[256] = L"";

static DWORD WINAPI StatusPollThread(LPVOID parameter) {
    StatusPollResult *result = (StatusPollResult *)parameter;
    result->startedAt = GetTickCount64();
    /* A saved address is only last-known. Discovery must also run when a
       previous sandbox's non-empty saved link no longer answers. */
    if (LinkDiscoveryTick(result)) result->linkFound = 1;
    if (NotesOriginValid(result->link) && !NotesWorkStopped(result)) {
        wchar_t url[384];
        char body[256], id8[NOTES_ID_CAP];
        _snwprintf(url, 384, L"%ls/status", result->link);
        url[383] = L'\0';
        if (HttpGetText(url, body, sizeof(body), result, NOTES_STAGE_STATUS) > 0) {
            int waiting = NotesWaitingReply(body, id8, sizeof(id8));
            int paired = NotesHostedBase(result->link) ? NotesPairReply(body, result->pairCode, sizeof(result->pairCode)) : 1;
            if (waiting >= 0 && paired >= 0) {
                result->paired = paired;
                result->statusOk = 1;
                result->waiting = waiting;
                if (waiting) MultiByteToWideChar(CP_UTF8, 0, id8, -1, result->waitId, NOTES_ID_CAP);
            } else NotesRequestFailed(result, NOTES_ISSUE_REPLY, 0);
        }
        if (!result->statusOk) result->receiverIssue = result->requestIssue;
        /* Delivery precedes the bounded receipt queries, so a long history
           cannot hold a newly queued note behind 20 network timeouts. */
        if (result->flush && !NotesWorkStopped(result)) FlushOutbox(result);
        for (int i = 0; result->statusOk && i < result->queryCount && !NotesWorkStopped(result); i++) {
            char receipt8[NOTES_ID_CAP], reply[384];
            if (WideCharToMultiByte(CP_UTF8, 0, result->queryReceipts[i], -1,
                                    receipt8, sizeof(receipt8), NULL, NULL) <= 0 ||
                !NotesIdValid(receipt8, "r_")) continue;
            _snwprintf(url, 384, L"%ls/receipt/%ls", result->link, result->queryReceipts[i]);
            url[383] = L'\0';
            if (HttpGetText(url, reply, sizeof(reply), result, NOTES_STAGE_RECEIPT) > 0 && NotesReadReply(reply, receipt8))
                wcscpy(result->readReceipts[result->readCount++], result->queryReceipts[i]);
        }
    } else if (!NotesWorkStopped(result)) {
        if (result->link[0]) {
            NotesRequestBegin(result, NOTES_STAGE_STATUS);
            NotesRequestFailed(result, NOTES_ISSUE_ADDRESS, 0);
            result->receiverIssue = result->requestIssue;
        }
        /* Local cleanup with an already durable proof also works offline. */
        result->link[0] = L'\0';
        if (result->flush) FlushOutbox(result);
    }
    result->left = OutboxCountAt(result->outboxDir);
    /* This is only a wake-up, never a heap pointer. A failed/early post cannot
       leak the job, race free(), or clear the busy gate before thread exit. */
    if (WaitForSingleObject(result->stopEvent, 0) == WAIT_TIMEOUT)
        PostMessageW(result->notifyWindow, WM_NOTES_STATUS, 0, 0);
    return 0;
}

static void StartStatusPoll(void) {
    if (g_quitting || g_networkThread || !g_storageReady) return;
    if (!g_networkStop) g_networkStop = CreateEventW(NULL, TRUE, FALSE, NULL);
    StatusPollResult *result = g_networkStop ? (StatusPollResult *)calloc(1, sizeof(*result)) : NULL;
    if (!result) {
        wcsncpy(g_status, L"Background delivery could not start. Notes stay queued; retry is automatic.", 255);
        g_status[255] = L'\0';
        g_lastOk = 0;
        return;
    }
    result->notifyWindow = g_hwnd;
    result->stopEvent = g_networkStop;
    wcscpy(result->link, g_link);
    wcscpy(result->deviceKey, g_deviceKey);
    wcscpy(result->outboxDir, g_outboxDir);
    wcscpy(result->receiptDir, g_receiptDir);
    NotesReadHubBranch(result->branch, 64);
    wcscpy(result->discoveryBranch, g_discoveryBranch);
    result->discoveryAt = g_discoveryAt;
    result->discoveryIssue = g_discoveryIssue;
    result->retryNotBefore = g_retryNotBefore;
    result->flush = g_flushRequested || OutboxCount() > 0;
    g_flushRequested = 0;
    for (int seen = 0; seen < g_histN && result->queryCount < NOTES_RECEIPT_POLL_MAX; seen++) {
        int i = (g_receiptCursor + seen) % g_histN;
        if (!g_hist[i].read && NotesReceiptValidW(g_hist[i].receipt))
            wcscpy(result->queryReceipts[result->queryCount++], g_hist[i].receipt);
    }
    if (g_histN) g_receiptCursor = (g_receiptCursor + NOTES_RECEIPT_POLL_MAX) % g_histN;
    g_sending = result->flush;
    g_networkJob = result;
    g_networkThread = CreateThread(NULL, 0, StatusPollThread, result, 0, NULL);
    if (!g_networkThread) {
        g_flushRequested = result->flush;
        g_networkJob = NULL;
        g_sending = 0;
        free(result);
        g_lastOk = 0;
        wcsncpy(g_status, L"Background delivery could not start. Your queued notes are retained.", 255);
        g_status[255] = L'\0';
    }
}

static void StartFlush(void) {
    /* Sending while a poll is active schedules a follow-up; it never edits a
       running job or makes an additional concurrent network writer. */
    g_flushRequested = 1;
    StartStatusPoll();
}

static void HandleStatusPoll(StatusPollResult *result) {
    g_discoveryAt = result->discoveryAt;
    g_discoveryIssue = result->discoveryIssue;
    wcscpy(g_discoveryBranch, result->discoveryBranch);
    g_retryNotBefore = result->retryNotBefore;
    if (result->linkFound) {
        wcscpy(g_link, result->link);
        SaveConfig();
        wcsncpy(g_status, L"Agent session found - notes will deliver automatically.", 255);
    }
    g_sessionOnline = result->statusOk;
    /* A failed new-session discovery is more useful than the stale saved
       receiver's error. A POST failure still matters after a good status poll.
       Do not let later receipt requests or historical Saved hide that cause. */
    const NotesConnectionIssue *issue = NULL;
    if (!result->statusOk || result->networkFailed)
        issue = !result->statusOk && result->discoveryIssue.kind
                  ? &result->discoveryIssue : &result->receiverIssue;
    HistRefreshSaved();
    int left = OutboxCount();
    NotesConnectionIssue backoff = { NOTES_STAGE_POST, NOTES_ISSUE_HTTP, 429 };
    if (!issue && left && GetTickCount64() < g_retryNotBefore) issue = &backoff;
    NotesIssueText(issue, g_connectionDetail, 256);
    if (result->flush) {
        if (result->sent > 0) {
            g_lastOk = 1;
            _snwprintf(g_status, 256,
                       L"Saved %d note(s) at the receiver; %d queued. Read is a separate checkpoint.",
                       result->sent, left);
        } else if (result->localFailed) {
            g_lastOk = 0;
            _snwprintf(g_status, 256,
                       L"%d queued. A local file needs attention; nothing was truncated or discarded. Fallback is below.", left);
        } else if (left) {
            g_lastOk = 0;
            _snwprintf(g_status, 256,
                       L"%d queued safely on this PC. Delivery will retry; the shared Notes fallback is below.", left);
        }
    }
    if (result->statusOk) {
        if (result->waiting) {
            wcscpy(g_activeWait, result->waitId);
            PublishHubWaitRelay(result->waitId);
            if (wcscmp(result->waitId, g_seenWait) != 0) {
                ShowAgentWaitingAlert();
                wcscpy(g_seenWait, result->waitId);
                SaveConfig();
            }
            if (!left) wcsncpy(g_status, L"Agent is waiting for your input in Arena.", 255);
        } else {
            g_activeWait[0] = L'\0';
            PublishHubWaitRelay(L"");
        }
        int changed = 0;
        HistEnt before[HIST_MAX];
        memcpy(before, g_hist, sizeof(before));
        for (int i = 0; i < result->readCount; i++)
            if (HistMarkReceiptRead(result->readReceipts[i])) changed = 1;
        if (changed) {
            if (HistSave()) {
                wcsncpy(g_status, L"Agent read your note at its inbox checkpoint.", 255);
            } else {
                memcpy(g_hist, before, sizeof(before));
                wcsncpy(g_status, L"A read receipt could not be saved locally; it will be checked again.", 255);
            }
        }
    } else {
        /* A previously observed wait is not proof the agent is still waiting
           through an outage. Persisted SeenWait still prevents duplicate alerts. */
        g_activeWait[0] = L'\0';
        PublishHubWaitRelay(L"");
    }
    if (NotesHostedBase(result->link) && result->statusOk && !result->paired && result->pairCode[0]) {
        wcsncpy(g_connectionDetail, L"One-time connection approval needed. Your notes stay queued.", 255);
        _snwprintf(g_status, 256, L"Send pairing code %hs to this Arena chat. No password or API key is needed.", result->pairCode);
        g_lastOk = 0;
    }
    UpdateAgentNotesTrayTip();
    g_status[255] = L'\0';
    if (result->moreQueued && result->sent > 0 && !result->networkFailed && !result->localFailed &&
        left > 0 && GetTickCount64() >= g_retryNotBefore) g_flushRequested = 1;
    InvalidateRect(g_hwnd, NULL, FALSE);
}

static void CollectStatusPoll(void) {
    if (!g_networkThread || WaitForSingleObject(g_networkThread, 0) != WAIT_OBJECT_0) return;
    CloseHandle(g_networkThread);
    g_networkThread = NULL;
    StatusPollResult *result = g_networkJob;
    g_networkJob = NULL;
    g_sending = 0;
    if (!g_quitting) HandleStatusPoll(result);
    free(result);
    if (g_flushRequested && !g_quitting) StartStatusPoll();
}
