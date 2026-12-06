/* ---------------- entry ---------------- */

/* Keep the owning mutex handle until process teardown, including any final
   worker I/O. A slow/hung/starting instance is NEVER permission for another
   writer to open the same outbox and receipt store. */
static HANDLE g_instanceMutex = NULL;

static int NotesClaimInstance(void) {
    g_instanceMutex = CreateMutexW(NULL, TRUE, MUTEX_NAME);
    if (!g_instanceMutex) {
        MessageBoxW(NULL, L"Could not claim the Agent Notes single-writer lock. No local notes were changed.",
                     APP_TITLE_W, MB_OK | MB_ICONERROR);
        return 0;
    }
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND other = FindWindowW(L"AgentNotesWnd", NULL);
        if (other) {
            DWORD pid = 0;
            GetWindowThreadProcessId(other, &pid);
            if (pid) AllowSetForegroundWindow(pid);
            PostMessageW(other, WM_COMMAND, MAKEWPARAM(ID_TRAY_OPEN, 0), 0);
        }
        HANDLE show = OpenEventW(EVENT_MODIFY_STATE, FALSE, SHOW_EVENT);
        if (show) { SetEvent(show); CloseHandle(show); }
        CloseHandle(g_instanceMutex);
        g_instanceMutex = NULL;
        if (other) {
            DWORD_PTR reply = 0;
            if (!SendMessageTimeoutW(other, WM_NULL, 0, 0,
                                     SMTO_ABORTIFHUNG | SMTO_BLOCK, 400, &reply))
                MessageBoxW(NULL,
                    L"Agent Notes is already running but is not responding. A second writer was not opened; existing notes were left untouched.",
                    APP_TITLE_W, MB_OK | MB_ICONINFORMATION);
        }
        return 0;
    }
    g_showEvent = CreateEventW(NULL, FALSE, FALSE, SHOW_EVENT);
    if (!g_showEvent) {
        MessageBoxW(NULL, L"Could not create the Agent Notes reopen signal. No local notes were changed.",
                     APP_TITLE_W, MB_OK | MB_ICONERROR);
        return 0;
    }
    return 1;
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE hPrev, PWSTR cmdLine, int nShow) {
    /* Project Hub invokes --stop before it replaces a resident watcher. This
       route exits rather than treating WM_CLOSE as a normal hide-to-tray. */
    if (cmdLine && wcsstr(cmdLine, L"--stop")) {
        HWND running = FindWindowW(L"AgentNotesWnd", NULL);
        if (running) {
            DWORD_PTR reply = 0;
            SendMessageTimeoutW(running, WM_COMMAND,
                                MAKEWPARAM(AGENT_NOTES_EXIT_COMMAND, 0), 0,
                                SMTO_ABORTIFHUNG | SMTO_BLOCK, 2000, &reply);
        }
        return 0;
    }

    InitPalette();
    (void)hPrev; (void)nShow;
    g_hInst = hInst;

    if (!NotesClaimInstance()) return 0;

    InitPaths();
    LoadConfig();
    LoadDeviceKey();
    HistLoad();
    HistRefreshSaved();

    WNDCLASSEXW wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(1));
    wc.hIconSm = wc.hIcon;
    wc.lpszClassName = L"AgentNotesWnd";
    RegisterClassExW(&wc);

    /* Create first at a nominal size, then size to the true DPI: S() still
       uses the default 96 dpi at this point, so sizing the window before
       GetWinDpi would cut the layout off on any scaled display. */
    g_hwnd = CreateWindowExW(0, wc.lpszClassName, APP_TITLE_W, WS_OVERLAPPEDWINDOW,
                             CW_USEDEFAULT, CW_USEDEFAULT,
                             S(620), S(690),
                             NULL, NULL, hInst, NULL);
    if (!g_hwnd) return 1;

    AgentNotesTrayInit();
    g_dpi = GetWinDpi(g_hwnd);
    {
        /* Size to the true DPI, then shrink uniformly if that would not fit
           the work area - the layout can never be cut off on any display. */
        RECT wrc = { 0, 0, S(620), S(690) };
        AdjustWindowRectEx(&wrc, WS_OVERLAPPEDWINDOW, FALSE, 0);
        RECT wa;
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
        int workW = (wa.right - wa.left) - S(32);
        int workH = (wa.bottom - wa.top) - S(32);
        int winW = wrc.right - wrc.left, winH = wrc.bottom - wrc.top;
        if (winW > workW || winH > workH) {
            int fx = MulDiv(100, workW, winW);
            int fy = MulDiv(100, workH, winH);
            g_fit = (fx < fy) ? fx : fy;
            if (g_fit < 50) g_fit = 50;
            if (g_fit > 100) g_fit = 100;
            RECT w2 = { 0, 0, S(620), S(690) };
            AdjustWindowRectEx(&w2, WS_OVERLAPPEDWINDOW, FALSE, 0);
            wrc = w2;
        }
        SetWindowPos(g_hwnd, NULL, 0, 0,
                     wrc.right - wrc.left, wrc.bottom - wrc.top,
                     SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    ApplyModernWindowFrame(g_hwnd);
    g_bgBrush = CreateSolidBrush(COL_BG);
    g_fontUI = CreateFontW(-S(13), 0, 0, 0, FW_NORMAL, 0, 0, 0, 0, 0, 0, 0, 0, L"Segoe UI");
    g_fontTitle = CreateFontW(-S(22), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, 0, 0, 0, 0, 0, L"Segoe UI");
    g_fontBtn = CreateFontW(-S(13), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, 0, 0, 0, 0, 0, L"Segoe UI");

    /* One focused composer. The session endpoint is discovered and maintained
       in the background; the owner never pastes a URL. Hosted delivery needs one-time pairing. */
    LoadLibraryW(L"msftedit.dll");
    g_hNote = CreateWindowExW(0, L"RichEdit50W", L"",
                              WS_CHILD | WS_VISIBLE | WS_TABSTOP |
                              ES_MULTILINE | ES_WANTRETURN | ES_AUTOVSCROLL | WS_VSCROLL,
                              S(20), S(194), S(580), S(198),
                              g_hwnd, (HMENU)(INT_PTR)ID_EDIT_NOTE, hInst, NULL);
    if (g_hNote) {
        SendMessageW(g_hNote, EM_SETBKGNDCOLOR, 0, (LPARAM)COL_INPUT);
        RichTextColor(g_hNote, COL_MUTED);   /* starts as hint text */
        SendMessageW(g_hNote, WM_SETFONT, (WPARAM)g_fontUI, TRUE);
        SendMessageW(g_hNote, EM_EXLIMITTEXT, 0, 4000);
        NoteSetHint(1);
    }

    g_hFallback = CreateWindowExW(0, L"BUTTON", L"Open shared Notes fallback (browser; separate from Send)",
                                  WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                                  S(20), S(595), S(580), S(26),
                                  g_hwnd, (HMENU)(INT_PTR)ID_OPEN_FALLBACK, hInst, NULL);

    if (!g_storageReady)
        wcsncpy(g_status, L"Could not open local storage. Keep your text here or use the browser fallback below.", 255);
    else if (OutboxCount() > 0)
        _snwprintf(g_status, 255, L"%d queued note(s) found - delivery will resume automatically.",
                   OutboxCount());
    else
        wcsncpy(g_status, L"Ready - type a note and press Send to Agent.", 255);

    SetTimer(g_hwnd, TIMER_FLUSH, 60000, NULL);
    /* Waiting status is intentionally checked in a worker every 15 seconds.
       There is no sign-in task or background service: this starts only after
       the owner launches Agent Notes, and ordinary window close hides it to
       the notification area until the explicit Exit command. */
    SetTimer(g_hwnd, TIMER_WATCH, 15000, NULL);
    SetTimer(g_hwnd, TIMER_TRAY_SYNC, 2000, NULL);
    g_spinAngle = SuiteEmblemAngleNow(GetTickCount64(), 30000ULL);
    SetTimer(g_hwnd, TIMER_SPIN, 50, NULL);
    /* Show and focus the usable composer BEFORE starting any network work. */
    ShowWindow(g_hwnd, SW_SHOW);
    UpdateWindow(g_hwnd);
    SetForegroundWindow(g_hwnd);
    if (g_hNote) SetFocus(g_hNote);
    StartStatusPoll();

    MSG msg;
    for (;;) {
        DWORD w = MsgWaitForMultipleObjects(1, &g_showEvent, FALSE, INFINITE, QS_ALLINPUT);
        if (w == WAIT_OBJECT_0) {
            /* second-launch nudge: bring the window forward */
            ShowWindow(g_hwnd, SW_RESTORE);  /* also reveal a hidden tray window */
            SetForegroundWindow(g_hwnd);
            continue;
        }
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) return 0;
            if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN &&
                (GetKeyState(VK_CONTROL) & 0x8000) && GetFocus() == g_hNote) {
                QueueComposerNote();  /* local Ctrl+Enter only; plain Enter stays multiline */
                continue;
            }
            if (!IsDialogMessageW(g_hwnd, &msg)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
    }
}
