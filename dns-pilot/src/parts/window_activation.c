/* App-owned response to Hub Open. The registered message can only reveal the
   existing main window or its active dialog; it cannot change DNS, preferences,
   startup, privilege or workers. Only wholly offscreen normal placement moves. */
static void RecoverDnsWindowPosition(HWND hwnd) {
    RECT rect;
    if (IsIconic(hwnd) || IsZoomed(hwnd) || !GetWindowRect(hwnd, &rect) ||
        rect.right <= rect.left || rect.bottom <= rect.top ||
        MonitorFromRect(&rect, MONITOR_DEFAULTTONULL)) return;
    HMONITOR monitor = MonitorFromRect(&rect, MONITOR_DEFAULTTONEAREST);
    MONITORINFO info = {0};
    info.cbSize = sizeof(info);
    if (!monitor || !GetMonitorInfoW(monitor, &info)) return;
    LONG width = rect.right - rect.left, height = rect.bottom - rect.top;
    LONG spareX = info.rcWork.right - info.rcWork.left - width;
    LONG spareY = info.rcWork.bottom - info.rcWork.top - height;
    LONG x = info.rcWork.left + (spareX > 0 ? spareX / 2 : 0);
    LONG y = info.rcWork.top + (spareY > 0 ? spareY / 2 : 0);
    SetWindowPos(hwnd, NULL, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

static void RevealDnsPanel(HWND hwnd) {
    if (g_quitting || !IsWindow(hwnd)) return;
    ShowWindow(hwnd, IsIconic(hwnd) ? SW_RESTORE : SW_SHOW);
    HWND target = GetLastActivePopup(hwnd);
    if (!target || !IsWindowVisible(target)) target = hwnd;
    RecoverDnsWindowPosition(target);
    SetWindowPos(target, HWND_TOP, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    SetForegroundWindow(target);
}

static void EnableHubDnsReveal(HWND hwnd) {
    UINT message = SuiteWindowRevealMessage();
    if (message) ChangeWindowMessageFilterEx(hwnd, message, MSGFLT_ALLOW, NULL);
}

static BOOL HandleHubDnsReveal(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    UINT message = SuiteWindowRevealMessage();
    if (!message || msg != message) return FALSE;
    if (SuiteWindowRevealIsCurrent(wp, lp)) RevealDnsPanel(hwnd);
    return TRUE;
}
