/* DNS actions use only OS-owned tools, never PATH/current-directory lookup.
   This is also required before an approved protected on-demand launch is safe.
   Arguments stay separate from the selected executable; no command shell. */
static int RunDnsSystemTool(const wchar_t *tool, const wchar_t *args) {
    wchar_t system[MAX_PATH], app[MAX_PATH], command[1024];
    UINT n = GetSystemDirectoryW(system, MAX_PATH);
    if (!n || n >= MAX_PATH || !tool || !args ||
        (wcscmp(tool, L"netsh.exe") && wcscmp(tool, L"ipconfig.exe") &&
         wcscmp(tool, L"schtasks.exe"))) return 0;
    int count = _snwprintf(app, MAX_PATH, L"%s\\%s", system, tool);
    if (count < 0 || count >= MAX_PATH) return 0;
    count = _snwprintf(command, 1024, L"\"%s\" %s", app, args);
    if (count < 0 || count >= 1024) return 0;
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    ZeroMemory(&pi, sizeof(pi));
    si.cb = sizeof(si);
    if (!CreateProcessW(app, command, NULL, NULL, FALSE, CREATE_NO_WINDOW,
                        NULL, system, &si, &pi)) return 0;
    DWORD wait = WaitForSingleObject(pi.hProcess, 10000), exitCode = 1;
    int ok = wait == WAIT_OBJECT_0 && GetExitCodeProcess(pi.hProcess, &exitCode) && exitCode == 0;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return ok;
}

/* -ApplyNow can be supplied at process creation as well as by our UI. Validate
   every address before starting even the first privileged action. Whitespace,
   options, hostnames and command syntax are not DNS server addresses. */
static int DnsAddressValid(const char *address, int family) {
    unsigned char parsed[16];
    if (!address || !address[0]) return 1;
    if (strlen(address) >= 64) return 0;
    return InetPtonA(family, address, parsed) == 1;
}

/* Failures are not a transaction rollback. Keep the saved winners unchanged
   and pause automatic actions for this process instead of claiming success or
   repeatedly applying over a partial/timed-out operation. Preferences stay put. */
static volatile LONG g_dnsApplyPaused;
static int DnsApplyFailure(void) {
    InterlockedExchange(&g_dnsApplyPaused, 1);
    wcscpy(g_status, L"DNS change did not finish; some settings may have changed and a timed-out command may still finish. Auto-Pilot is paused for this session. Check adapter DNS before a manual retry.");
    if (g_hwnd) InvalidateRect(g_hwnd, NULL, FALSE);
    return 0;
}

/* Worker-safe execution only: no UI, preferences or shared result writes.
   A dispatched tool can finish after a timeout; never pretend to roll it back. */
static int RunDnsApplyCommands(int ifIndex, const char *v4a, const char *v4b, const char *v6a, const char *v6b) {
    wchar_t cmd[512], w1[128], w2[128];
    if (ifIndex <= 0 || !DnsAddressValid(v4a, AF_INET) || !DnsAddressValid(v4b, AF_INET) ||
        !DnsAddressValid(v6a, AF_INET6) || !DnsAddressValid(v6b, AF_INET6) ||
        (v4b && v4b[0] && (!v4a || !v4a[0])) ||
        (v6b && v6b[0] && (!v6a || !v6a[0])) ||
        ((!v4a || !v4a[0]) && (!v6a || !v6a[0]))) return 0;
    if (v4a && v4a[0]) {
        Widen(v4a, w1, 128);
        _snwprintf(cmd, 511, L"interface ipv4 set dnsservers %d static %s primary", ifIndex, w1);
        if (!RunDnsSystemTool(L"netsh.exe", cmd)) return 0;
        if (v4b && v4b[0]) {
            Widen(v4b, w2, 128);
            _snwprintf(cmd, 511, L"interface ipv4 add dnsservers %d %s index=2", ifIndex, w2);
            if (!RunDnsSystemTool(L"netsh.exe", cmd)) return 0;
        }
    }
    if (v6a && v6a[0]) {
        Widen(v6a, w1, 128);
        _snwprintf(cmd, 511, L"interface ipv6 set dnsservers %d static %s primary", ifIndex, w1);
        if (!RunDnsSystemTool(L"netsh.exe", cmd)) return 0;
        if (v6b && v6b[0]) {
            Widen(v6b, w2, 128);
            _snwprintf(cmd, 511, L"interface ipv6 add dnsservers %d %s index=2", ifIndex, w2);
            if (!RunDnsSystemTool(L"netsh.exe", cmd)) return 0;
        }
    }
    if (!RunDnsSystemTool(L"ipconfig.exe", L"/flushdns")) return 0;
    return 1;
}

/* Publish only on the UI/one-shot owner, after actual checked completion. */
static int PublishDnsApply(int ok, const char *v4a, const char *v6a) {
    if (!ok) return DnsApplyFailure();
    if (v4a && v4a[0]) { strncpy(g_curV4, v4a, 63); g_curV4[63] = '\0'; }
    if (v6a && v6a[0]) { strncpy(g_curV6, v6a, 63); g_curV6[63] = '\0'; }
    strncpy(g_lastV4, g_curV4, 63);
    strncpy(g_lastV6, g_curV6, 63);
    InterlockedExchange(&g_dnsApplyPaused, 0);
    return 1;
}

static int ApplyDns(int ifIndex, const char *v4a, const char *v4b, const char *v6a, const char *v6b) {
    return PublishDnsApply(RunDnsApplyCommands(ifIndex, v4a, v4b, v6a, v6b), v4a, v6a);
}
