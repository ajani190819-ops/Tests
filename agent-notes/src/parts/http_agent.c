/* ---------------- HTTP to the agent session ---------------- */

static void NotesRequestBegin(StatusPollResult *job, unsigned stage) {
    job->requestIssue.stage = stage;
    job->requestIssue.kind = NOTES_ISSUE_NONE;
    job->requestIssue.code = 0;
}

static int NotesRequestFailed(StatusPollResult *job, unsigned kind, unsigned code) {
    job->requestIssue.kind = kind;
    job->requestIssue.code = code;
    return 0;
}

static int NotesWindowsFailed(StatusPollResult *job) {
    /* Capture before any WinHTTP handle cleanup can replace GetLastError. */
    DWORD error = GetLastError();
    return NotesRequestFailed(job, NOTES_ISSUE_WINDOWS, error);
}

static HINTERNET NotesHttpOpen(StatusPollResult *job) {
    /* Windows 8.1+ automatic mode honors per-user/system proxy discovery and
       failover. DEFAULT_PROXY only reads the older machine WinHTTP settings.
       Never retry via NO_PROXY or weaken certificate/security checks. */
    HINTERNET ses = WinHttpOpen(L"AgentNotes/1.4", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!ses) { NotesWindowsFailed(job); return NULL; }
    if (!WinHttpSetTimeouts(ses, 4000, 4000, 6000, 6000)) {
        NotesWindowsFailed(job);
        WinHttpCloseHandle(ses);
        return NULL;
    }
    return ses;
}

/* Complete, bounded replies only. A read error after a valid-looking prefix,
   an embedded NUL or a response larger than our protocol cap is not a receipt.
   Cancellation/budget is cooperative around WinHTTP's finite I/O timeouts. */
static int NotesHttpReadReply(HINTERNET req, char *out, int cap, StatusPollResult *job) {
    int used = 0;
    DWORD got = 0;
    if (!out || cap < 2) return NotesRequestFailed(job, NOTES_ISSUE_REPLY, 0);
    out[0] = '\0';
    while (!NotesWorkStopped(job)) {
        char extra;
        char *dst = used < cap - 1 ? out + used : &extra;
        DWORD space = used < cap - 1 ? (DWORD)(cap - 1 - used) : 1;
        if (!WinHttpReadData(req, dst, space, &got)) { NotesWindowsFailed(job); break; }
        if (!got) {
            if (!used || memchr(out, '\0', (size_t)used)) break;
            out[used] = '\0';
            return used;
        }
        if (used == cap - 1) break;
        used += (int)got;
    }
    out[0] = '\0';
    if (!job->requestIssue.kind)
        NotesRequestFailed(job, NotesWorkStopped(job) ? NOTES_ISSUE_STOPPED : NOTES_ISSUE_REPLY, 0);
    return 0;
}

static int HttpPostNote(const wchar_t *link, const wchar_t *path,
                        const wchar_t *noteKey, const char *body, int bodyLen,
                        char *receiptOut, int receiptCap, StatusPollResult *job) {
    URL_COMPONENTS uc;
    wchar_t host[128] = L"", urlPath[256] = L"";
    NotesRequestBegin(job, NOTES_STAGE_POST);
    job->postCode = 0;
    if (receiptOut && receiptCap > 0) receiptOut[0] = '\0';
    if (!link || !noteKey || !body || bodyLen <= 0 || (unsigned)bodyLen > NOTES_MAX_BYTES ||
        !receiptOut || receiptCap < 2) return NotesRequestFailed(job, NOTES_ISSUE_REPLY, 0);
    if (NotesHostedBase(link) && (!job->paired || !NotesDeviceKeyValid(job->deviceKey) || wcscmp(path, L"/note")))
        return NotesRequestFailed(job, NOTES_ISSUE_HTTP, 401);
    if (NotesWorkStopped(job)) return NotesRequestFailed(job, NOTES_ISSUE_STOPPED, 0);
    ZeroMemory(&uc, sizeof(uc));
    uc.dwStructSize = sizeof(uc);
    uc.lpszHostName = host;
    uc.dwHostNameLength = 127;
    uc.lpszUrlPath = urlPath;
    uc.dwUrlPathLength = 255;
    if (!WinHttpCrackUrl(link, 0, 0, &uc)) return NotesWindowsFailed(job);
    HINTERNET ses = NotesHttpOpen(job);
    if (!ses) return 0;
    HINTERNET con = WinHttpConnect(ses, host, uc.nPort, 0);
    if (!con) { NotesWindowsFailed(job); WinHttpCloseHandle(ses); return 0; }
    wchar_t requestPath[384];
    _snwprintf(requestPath, 384, L"%ls%ls", NotesHostedBase(link) ? L"/functions/v1/agent-notes" : L"", path);
    requestPath[383] = L'\0';
    HINTERNET req = WinHttpOpenRequest(con, L"POST", requestPath, NULL, WINHTTP_NO_REFERER,
                                       WINHTTP_DEFAULT_ACCEPT_TYPES,
                                       uc.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    if (!req) { NotesWindowsFailed(job); WinHttpCloseHandle(con); WinHttpCloseHandle(ses); return 0; }
    wchar_t headers[240];
    _snwprintf(headers, 240,
               L"Content-Type: text/plain; charset=utf-8\r\nX-Agent-Note-Key: %ls%ls%ls", noteKey,
               NotesHostedBase(link) ? L"\r\nX-Agent-Device-Key: " : L"", NotesHostedBase(link) ? job->deviceKey : L"");
    headers[239] = L'\0';
    int ok = 0;
    /* A redirect may not forward the note body/key to another origin. */
    DWORD redirects = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    if (!WinHttpSetOption(req, WINHTTP_OPTION_REDIRECT_POLICY, &redirects, sizeof(redirects)))
        NotesWindowsFailed(job);
    else if (NotesWorkStopped(job)) NotesRequestFailed(job, NOTES_ISSUE_STOPPED, 0);
    else if (!WinHttpSendRequest(req, headers, (DWORD)-1L, (LPVOID)body, (DWORD)bodyLen,
                                 (DWORD)bodyLen, 0) || !WinHttpReceiveResponse(req, NULL))
        NotesWindowsFailed(job);
    else {
        DWORD code = 0, sz = sizeof(code);
        if (!WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                 WINHTTP_HEADER_NAME_BY_INDEX, &code, &sz, WINHTTP_NO_HEADER_INDEX))
            NotesWindowsFailed(job);
        else {
            job->postCode = code;
            char reply[256];
            ok = code == 200 && NotesHttpReadReply(req, reply, sizeof(reply), job) > 0 &&
                 NotesSavedReply(reply, receiptOut, receiptCap);
            if (code != 200) NotesRequestFailed(job, NOTES_ISSUE_HTTP, code);
            else if (!ok && !job->requestIssue.kind) NotesRequestFailed(job, NOTES_ISSUE_REPLY, 0);
            if (code == 429) job->retryNotBefore = GetTickCount64() + 60000ULL;
        }
    }
    WinHttpCloseHandle(req);
    WinHttpCloseHandle(con);
    WinHttpCloseHandle(ses);
    return ok;
}

static int HttpGetText(const wchar_t *url, char *out, int cap, StatusPollResult *job, unsigned stage) {
    URL_COMPONENTS uc;
    wchar_t host[128] = L"", urlPath[384] = L"";
    NotesRequestBegin(job, stage);
    if (out && cap > 0) out[0] = '\0';
    if (!url || !out || cap < 2) return NotesRequestFailed(job, NOTES_ISSUE_REPLY, 0);
    if (NotesWorkStopped(job)) return NotesRequestFailed(job, NOTES_ISSUE_STOPPED, 0);
    ZeroMemory(&uc, sizeof(uc));
    uc.dwStructSize = sizeof(uc);
    uc.lpszHostName = host;
    uc.dwHostNameLength = 127;
    uc.lpszUrlPath = urlPath;
    uc.dwUrlPathLength = 383;
    if (!WinHttpCrackUrl(url, 0, 0, &uc)) return NotesWindowsFailed(job);
    HINTERNET ses = NotesHttpOpen(job);
    if (!ses) return 0;
    HINTERNET con = WinHttpConnect(ses, host, uc.nPort, 0);
    if (!con) { NotesWindowsFailed(job); WinHttpCloseHandle(ses); return 0; }
    HINTERNET req = WinHttpOpenRequest(con, L"GET", urlPath, NULL, WINHTTP_NO_REFERER,
                                       WINHTTP_DEFAULT_ACCEPT_TYPES,
                                       uc.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    int len = 0;
    int credentialed = (stage == NOTES_STAGE_STATUS || stage == NOTES_STAGE_RECEIPT) &&
                        NotesHostedCredentialUrl(url) && NotesDeviceKeyValid(job->deviceKey);
    wchar_t authHeader[128];
    _snwprintf(authHeader, 128, L"X-Agent-Device-Key: %ls", credentialed ? job->deviceKey : L"");
    authHeader[127] = L'\0';
    DWORD redirects = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    if (!req) NotesWindowsFailed(job);
    else if (credentialed && !WinHttpSetOption(req, WINHTTP_OPTION_REDIRECT_POLICY, &redirects, sizeof(redirects)))
        NotesWindowsFailed(job);
    else if (NotesWorkStopped(job)) NotesRequestFailed(job, NOTES_ISSUE_STOPPED, 0);
    else if (!WinHttpSendRequest(req, credentialed ? authHeader : NULL, credentialed ? (DWORD)-1L : 0, NULL, 0, 0, 0) || !WinHttpReceiveResponse(req, NULL))
        NotesWindowsFailed(job);
    else {
        DWORD code = 0, sz = sizeof(code);
        if (!WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                 NULL, &code, &sz, NULL)) NotesWindowsFailed(job);
        else if (code != 200) NotesRequestFailed(job, NOTES_ISSUE_HTTP, code);
        else len = NotesHttpReadReply(req, out, cap, job);
    }
    if (req) WinHttpCloseHandle(req);
    WinHttpCloseHandle(con);
    WinHttpCloseHandle(ses);
    return len;
}

/* ---------------- session link discovery ---------------- */
#define LINK_DISCOVERY_INTERVAL_MS 60000ULL

static int NotesOriginValid(const wchar_t *link) {
    if (NotesHostedBase(link)) return 1;
    const wchar_t *host = NULL;
    if (!wcsncmp(link, L"https://", 8)) host = link + 8;
    else if (!wcsncmp(link, L"http://", 7)) host = link + 7;
    if (!host || !*host) return 0;
    for (const wchar_t *p = host; *p; p++) {
        if (*p == L'/' && !p[1] && p > host) return 1;
        if (!((*p >= L'a' && *p <= L'z') || (*p >= L'A' && *p <= L'Z') ||
              (*p >= L'0' && *p <= L'9') || *p == L'.' || *p == L'-' ||
              *p == L':' || *p == L'[' || *p == L']')) return 0;
    }
    return 1;
}

static int HealthOk(const wchar_t *link, StatusPollResult *job) {
    wchar_t url[320];
    _snwprintf(url, 320, L"%ls/health", link);
    url[319] = L'\0';
    char buf[64];
    int ok = HttpGetText(url, buf, sizeof(buf), job, NOTES_STAGE_HEALTH) > 0 && NotesHealthReplyOk(buf);
    if (!ok) {
        if (!job->requestIssue.kind) NotesRequestFailed(job, NOTES_ISSUE_REPLY, 0);
        job->discoveryIssue = job->requestIssue;
    }
    return ok;
}

/* Read only local branch preference on the UI thread, before taking the
   snapshot. No worker writes config, g_link, history or any window state. */
static void NotesReadHubBranch(wchar_t *branch, int cap) {
    wchar_t appdata[MAX_PATH], cfg[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", appdata, MAX_PATH);
    branch[0] = L'\0';
    if (!n || n >= MAX_PATH || !NotesPath(cfg, MAX_PATH, appdata, L"ProjectHub\\config.ini")) return;
    GetPrivateProfileStringW(L"Update", L"Branch", L"", branch, (DWORD)cap, cfg);
    for (const wchar_t *p = branch; *p; p++)
        if (!(NotesIdChar((unsigned)*p) || *p == L'/' || *p == L'.')) { branch[0] = L'\0'; break; }
}

static int LinkDiscoveryTick(StatusPollResult *job) {
    /* Always refresh stale saved sessions. Missing Hub preference does not
       start the throttle; a changed branch also gets an immediate attempt. */
    if (NotesWorkStopped(job)) return 0;
    if (!job->branch[0]) {
        NotesRequestBegin(job, NOTES_STAGE_BRANCH);
        NotesRequestFailed(job, NOTES_ISSUE_NO_BRANCH, 0);
        job->discoveryIssue = job->requestIssue;
        return 0;
    }
    ULONGLONG now = GetTickCount64();
    if (job->discoveryAt && !wcscmp(job->branch, job->discoveryBranch) &&
        now - job->discoveryAt < LINK_DISCOVERY_INTERVAL_MS) return 0;
    job->discoveryAt = now;
    wcscpy(job->discoveryBranch, job->branch);
    ZeroMemory(&job->discoveryIssue, sizeof(job->discoveryIssue));
    wchar_t url[384];
    _snwprintf(url, 384,
               L"https://raw.githubusercontent.com/ajani190819-ops/Tests/%ls/"
               L".agent/AGENT_LINK.txt?t=%llu", job->branch,
               (unsigned long long)(now / 60000ULL));
    url[383] = L'\0';
    char buf[512];
    if (HttpGetText(url, buf, sizeof(buf), job, NOTES_STAGE_DISCOVERY) <= 0) {
        job->discoveryIssue = job->requestIssue;
        return 0;
    }
    int end = 0;
    while (buf[end] && buf[end] != '\r' && buf[end] != '\n') end++;
    buf[end] = '\0';
    while (end && (buf[end - 1] == ' ' || buf[end - 1] == '\t')) buf[--end] = '\0';
    wchar_t candidate[256];
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, buf, -1, candidate, 256) <= 0 ||
        !NotesOriginValid(candidate)) {
        NotesRequestFailed(job, NOTES_ISSUE_ADDRESS, 0);
        job->discoveryIssue = job->requestIssue;
        return 0;
    }
    size_t length = wcslen(candidate);
    if (candidate[length - 1] == L'/') candidate[length - 1] = L'\0';
    if (!wcscmp(candidate, job->link) || !HealthOk(candidate, job)) return 0;
    wcscpy(job->link, candidate);
    return 1;
}
