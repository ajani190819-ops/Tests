/* App-owned response to an explicit Hub Open. No network, storage, startup,
   input capture or new instance is involved. Only fully offscreen normal
   placement is recovered; connected, partial and maximized windows stay put. */
static void RecoverNotesWindowPosition(HWND hwnd) {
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
static void RevealNotesPanel(HWND hwnd) {
    if (g_quitting || !IsWindow(hwnd)) return;
    ShowWindow(hwnd, IsIconic(hwnd) ? SW_RESTORE : SW_SHOW);
    HWND target = GetLastActivePopup(hwnd);
    if (!target || !IsWindowVisible(target)) target = hwnd;
    RecoverNotesWindowPosition(target);
    SetWindowPos(target, HWND_TOP, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    SetForegroundWindow(target);
}
/* Retain compatibility with an explicitly elevated Notes instance. Admit only
   the registered pointer-free show request on this window, as Guard and Lighting already do.
   Failure leaves the legacy Hub route/timeout; no wider filter or elevation. */
static void EnableHubNotesReveal(HWND hwnd) {
    UINT message = SuiteWindowRevealMessage();
    if (message) ChangeWindowMessageFilterEx(hwnd, message, MSGFLT_ALLOW, NULL);
}

static BOOL HandleHubNotesReveal(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    UINT message = SuiteWindowRevealMessage();
    if (!message || msg != message) return FALSE;
    if (SuiteWindowRevealIsCurrent(wp, lp)) RevealNotesPanel(hwnd);
    return TRUE;
}
