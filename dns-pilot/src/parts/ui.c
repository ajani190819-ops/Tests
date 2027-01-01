/* ---- UI ---- */
enum { BTN_TEST = 0, BTN_APPLY, BTN_SPEED, BTN_AUTO, BTN_INTERVAL, BTN_ADMIN, BTN_COUNT };

static RECT g_rcEmblem;

/* Placement/palette only: the shared engine owns rendering and caching. */
static SuiteEmblemEngine g_dnsPilotEmblem = { 0 };

static void DrawWayfinderEmblem(uint32_t *pixels, int width, int height,
                                int x, int y, int size) {
    COLORREF nearColor, farColor;
    SuiteEmblemResolvePalette(COL_BG, COL_ACCENT, COL_TXT, &nearColor, &farColor);
    SuiteEmblemDraw(&g_dnsPilotEmblem, pixels, width, height, x, y, size,
                    SuiteEmblemAngleNow(GetTickCount64(), 30000ULL),
                    nearColor, farColor);
}

static void ReleaseDnsPilotEmblem(void) {
    SuiteEmblemRelease(&g_dnsPilotEmblem);
}

/* GDI blit wrapper: rasterize the emblem over the background colour and
   hand the finished square to SetDIBitsToDevice. */
static void PaintEmblem(HDC dc, int x, int y, int sz) {
    if (sz < 8 || sz > 512) return;
    uint32_t *px = (uint32_t *)malloc((size_t)sz * sz * sizeof(uint32_t));
    if (!px) return;
    /* Raw DIB backgrounds use the shared COLORREF-to-pixel conversion. */
    uint32_t bgP = SuiteEmblemDibPixel(COL_BG);
    for (int i = 0; i < sz * sz; i++) px[i] = bgP;
    DrawWayfinderEmblem(px, sz, sz, 0, 0, sz);
    BITMAPINFO bmi;
    ZeroMemory(&bmi, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = sz;
    bmi.bmiHeader.biHeight = -sz;   /* top-down rows */
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    SetDIBitsToDevice(dc, x, y, sz, sz, 0, 0, 0, sz, px, &bmi, DIB_RGB_COLORS);
    free(px);
}

static void BtnRect(int i, RECT *r) {
    int x = S(20), y = S(96), h = S(36);
    int w[BTN_COUNT] = { S(140), S(150), S(130), S(140), S(150), S(170) };
    for (int k = 0; k < i; k++) x += w[k] + S(10);
    SetRect(r, x, y, x + w[i], y + h);
}

static void FillSolid(HDC dc, const RECT *r, COLORREF c) {
    HBRUSH b = CreateSolidBrush(c);
    FillRect(dc, r, b);
    DeleteObject(b);
}

static void DrawBtn(HDC dc, int idx, const wchar_t *label, int primary, int amber) {
    RECT r;
    BtnRect(idx, &r);
    COLORREF fill = primary ? COL_ACCENT : (amber ? RGB(84, 70, 38) : COL_CARD);
    COLORREF edge = primary ? COL_ACCENT : (amber ? COL_WARN : COL_DIV);
    if (g_hoverBtn == idx) edge = COL_ACCENT;
    HBRUSH b = CreateSolidBrush(fill);
    HPEN p = CreatePen(PS_SOLID, 1, edge);
    HGDIOBJ ob = SelectObject(dc, b);
    HGDIOBJ op = SelectObject(dc, p);
    RoundRect(dc, r.left, r.top, r.right, r.bottom, S(10), S(10));
    SelectObject(dc, ob);
    SelectObject(dc, op);
    DeleteObject(b);
    DeleteObject(p);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, amber ? COL_WARN : COL_TXT);
    SelectObject(dc, g_fontBtn);
    DrawTextW(dc, label, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
}

static void DnsTraySync(void) {
    g_trayVisible = SuiteReconcileTrayIcon(&g_nid, g_trayVisible, 0);
}

/* All three toggle routes (button, tray and Hub one-shot) use the same
   cancellation/current-intent boundary. No network operation or join here. */
static void SetPilotAuto(int enabled) {
    g_auto = enabled != 0;
    CancelAutomaticWork();
    g_autoRun = g_testing && g_auto;
    if (!g_auto && g_testQueued && g_testQueuedAuto) g_testQueued = 0;
    SaveConfig();
    if (!g_auto) WCpy(g_status, 512, L"Auto-Pilot disabled. A DNS change already dispatched may still finish.");
    else if (!g_elevated) WCpy(g_status, 512, L"Auto-Pilot needs administrator rights - click Restart as Admin.");
    else if (InterlockedCompareExchange(&g_dnsApplyPaused, 0, 0))
        WCpy(g_status, 512, L"Auto-Pilot remains paused after a failed DNS change. Check adapter DNS before an explicit manual retry.");
    else if (!g_testing) StartTest(1);
    else WCpy(g_status, 512, L"Auto-Pilot enabled - the current test will use the selected interval when it finishes.");
    InvalidateRect(g_hwnd, NULL, FALSE);
}

static void SetPilotInterval(int minutes) {
    g_intervalMin = minutes;
    CancelAutomaticWork();
    g_autoRun = g_testing && g_auto;
    SaveConfig();
    if (g_intervalMin == 0)
        WCpy(g_status, 512, L"Interval: Auto/live watch - 20% and 20 ms faster for 3 rounds, 60 s settle gap and health revert. Auto-Pilot must be ON.");
    else {
        _snwprintf(g_status, 511, L"Interval set to %d minutes. Auto-Pilot must be ON; the current test can finish normally.", g_intervalMin);
        g_status[511] = L'\0';
    }
    if (g_auto && g_elevated && !g_testing && !InterlockedCompareExchange(&g_dnsApplyPaused, 0, 0)) StartTest(1);
    InvalidateRect(g_hwnd, NULL, FALSE);
}

static void CyclePilotInterval(void) {
    int steps[6] = { 0, 15, 30, 60, 120, 300 }, current = 2;
    for (int i = 0; i < 6; i++) if (steps[i] == g_intervalMin) current = i;
    SetPilotInterval(steps[(current + 1) % 6]);
}

/* The Hub sends this as a local one-shot rather than a window command, because
   DNS Pilot may be elevated to apply DNS while the ordinary Hub is not. */
static void ApplyHubAutoToggle(void) {
    DWORD attr = GetFileAttributesW(g_hubTogglePath);
    if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY) ||
        !DeleteFileW(g_hubTogglePath)) return;
    SetPilotAuto(!g_auto);
}

static BOOL ApplyHubExit(void) {
    DWORD attr = GetFileAttributesW(g_hubExitPath);
    if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY) ||
        !DeleteFileW(g_hubExitPath)) return FALSE;
    g_quitting = 1;
    DestroyWindow(g_hwnd);
    return TRUE;
}

static void ShowTrayContextMenu(HWND hwnd) {
    HMENU hMenu = CreatePopupMenu();
    AppendMenuW(hMenu, MF_STRING, IDM_TRAY_OPEN, L"Open DNS Pilot");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hMenu, MF_STRING, IDM_TRAY_TEST, L"Run Test & Rank Now");
    AppendMenuW(hMenu, MF_STRING | (g_auto ? MF_CHECKED : 0), IDM_TRAY_AUTO,
                L"Auto-Pilot Enabled");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hMenu, MF_STRING, IDM_TRAY_QUIT, L"Quit DNS Pilot");
    POINT pt;
    GetCursorPos(&pt);
    SetForegroundWindow(hwnd);
    TrackPopupMenu(hMenu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, NULL);
    DestroyMenu(hMenu);
}

static void RowRect(int vis, RECT *r) {
    SetRect(r, S(20), S(166) + vis * S(34), S(960), S(166) + (vis + 1) * S(34));
}

/* Static-frame cache for the spin fast-path: the 50 ms emblem timer only
   blits this snapshot plus the spinning square instead of re-rendering the
   whole window (text, rows, stats) 20 times a second. */
static HBITMAP g_frameCache = NULL;
static int    g_fcW = 0, g_fcH = 0;

static void PaintAll(HWND hwnd) {
    (void)hwnd;
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(hwnd, &ps);
    RECT rc;
    GetClientRect(hwnd, &rc);
    int W = rc.right, H = rc.bottom;

    /* Spin fast-path: an emblem-only update rect plus a cached frame means
       we blit the snapshot and repaint just the spinning square. */
    RECT ur = ps.rcPaint;
    if (g_frameCache && g_fcW == W && g_fcH == H &&
        ur.right > ur.left && ur.bottom > ur.top &&
        g_rcEmblem.right > g_rcEmblem.left &&
        ur.left >= g_rcEmblem.left && ur.top >= g_rcEmblem.top &&
        ur.right <= g_rcEmblem.right && ur.bottom <= g_rcEmblem.bottom) {
        HDC cacheDc = CreateCompatibleDC(dc);
        HGDIOBJ oldc = SelectObject(cacheDc, g_frameCache);
        BitBlt(dc, 0, 0, W, H, cacheDc, 0, 0, SRCCOPY);
        SelectObject(cacheDc, oldc);
        DeleteDC(cacheDc);
        PaintEmblem(dc, g_rcEmblem.left, g_rcEmblem.top,
                    g_rcEmblem.right - g_rcEmblem.left);
        EndPaint(hwnd, &ps);
        return;
    }

    HDC mem = CreateCompatibleDC(dc);
    HBITMAP bmp = CreateCompatibleBitmap(dc, W, H);
    HGDIOBJ old = SelectObject(mem, bmp);
    RECT all = rc;
    FillSolid(mem, &all, COL_BG);

    SetBkMode(mem, TRANSPARENT);

    /* Spinning Tri-Spoke Core emblem - identical renderer to Project Hub */
    int embSz = S(52);
    SetRect(&g_rcEmblem, S(28), S(12), S(28) + embSz, S(12) + embSz);
    PaintEmblem(mem, g_rcEmblem.left, g_rcEmblem.top, embSz);

    SetTextColor(mem, COL_TXT);
    SelectObject(mem, g_fontTitle);
    RECT tr;
    SetRect(&tr, S(94), S(12), S(600), S(42));
    DrawTextW(mem, L"DNS Pilot", -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    SelectObject(mem, g_fontUI);
    SetTextColor(mem, COL_MUTE);
    wchar_t sub[256];
    _snwprintf(sub, 255, L"Benchmarks real DNS queries and routes Windows through the fastest  |  %s  |  ifIndex %d  |  %s",
               g_adName, g_ifIndex, g_elevated ? L"Administrator" : L"not elevated");
    sub[255] = L'\0';
    SetRect(&tr, S(94), S(42), W - S(20), S(64));
    DrawTextW(mem, sub, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    /* live stats strip: GW/DNS ping + passive download/upload traffic */
    RECT sr;
    SetRect(&sr, S(94), S(62), W - S(20), S(88));
    wchar_t statsSnap[160];
    EnterCriticalSection(&g_statsCs);
    wcsncpy(statsSnap, g_statsLine, 159);
    LeaveCriticalSection(&g_statsCs);
    statsSnap[159] = L'\0';
    SetTextColor(mem, COL_TXT);
    DrawTextW(mem, statsSnap, -1, &sr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    wchar_t autoLabel[48];
    wchar_t intLabel[48];
    BOOL applyPaused = InterlockedCompareExchange(&g_dnsApplyPaused, 0, 0) != 0;
    _snwprintf(autoLabel, 47, L"Auto-Pilot: %s", !g_auto ? L"OFF" : applyPaused ? L"PAUSED" : L"ON");
    autoLabel[47] = L'\0';
    if (g_intervalMin == 0) WCpy(intLabel, 48, L"Interval: Auto");
    else _snwprintf(intLabel, 47, L"Every %d min", g_intervalMin);
    intLabel[47] = L'\0';
    DrawBtn(mem, BTN_TEST, g_testing ? L"Testing..." : g_testQueued ? L"Test queued..." : L"Test & Rank", 1, 0);
    DrawBtn(mem, BTN_APPLY, L"Apply Fastest", 0, 0);
    DrawBtn(mem, BTN_SPEED, g_speedBusy ? L"Testing Speed..." : L"Speed Test", 0, g_speedBusy ? 1 : 0);
    DrawBtn(mem, BTN_AUTO, autoLabel, 0, g_auto && !applyPaused);
    DrawBtn(mem, BTN_INTERVAL, intLabel, 0, 0);
    DrawBtn(mem, BTN_ADMIN, g_elevated ? L"Running as Admin" : L"Restart as Admin", 0, 0);

    /* table header - columns use the full window width and never overlap */
    int cwid[6] = { S(36), S(190), S(240), S(62), S(112), S(236) };
    int cx[6] = { S(32), S(72), S(272), S(522), S(592), S(712) };
    SetTextColor(mem, COL_MUTE);
    SelectObject(mem, g_fontUI);
    {
        const wchar_t *heads[6] = { L"#", L"Resolver", L"Server IP", L"Family", L"Median", L"Samples" };
        for (int i = 0; i < 6; i++) {
            RECT hr;
            SetRect(&hr, cx[i], S(142), cx[i] + cwid[i], S(166));
            DrawTextW(mem, heads[i], -1, &hr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        }
    }

    int tableH = H - S(166) - S(52);
    int visRows = tableH / S(34);
    if (visRows < 1) visRows = 1;
    if (g_topRow > g_rowCount - visRows) g_topRow = g_rowCount - visRows;
    if (g_topRow < 0) g_topRow = 0;

    for (int v = 0; v < visRows; v++) {
        int idx = g_topRow + v;
        if (idx >= g_rowCount) break;
        Row *r = &g_rows[idx];
        RECT rr;
        RowRect(v, &rr);
        FillSolid(mem, &rr, (idx & 1) ? COL_ROW2 : COL_CARD);
        if (r->rank == 1) {
            RECT hl = rr;
            HPEN hp = CreatePen(PS_SOLID, 1, COL_GOLD);
            HGDIOBJ op = SelectObject(mem, hp);
            HGDIOBJ ob = SelectObject(mem, GetStockObject(NULL_BRUSH));
            RoundRect(mem, rr.left + 1, rr.top + 1, rr.right - 1, rr.bottom - 1, S(8), S(8));
            SelectObject(mem, op);
            SelectObject(mem, ob);
            DeleteObject(hp);
            (void)hl;
        }
        wchar_t wname[64], wip[64], wfam[8], wmed[32], wsmp[48];
        Widen(SERVERS[r->srv].name, wname, 64);
        Widen(r->ip, wip, 64);
        _snwprintf(wfam, 7, L"IPv%d", r->family);
        wfam[7] = L'\0';
        if (!r->tested) {
            WCpy(wmed, 32, L"-");
            WCpy(wsmp, 48, L"not tested");
        } else if (!r->ok) {
            WCpy(wmed, 32, L"-");
            WCpy(wsmp, 48, L"timeout / no route");
        } else {
            if (r->usedTcp) _snwprintf(wmed, 31, L"%d ms (TCP)", r->med);
            else _snwprintf(wmed, 31, L"%d ms", r->med);
            wmed[31] = L'\0';
            wchar_t s1[8], s2[8], s3[8];
            if (r->ms[0] >= 0) _snwprintf(s1, 7, L"%d", r->ms[0]); else wcscpy_s(s1, 8, L"-");
            if (r->ms[1] >= 0) _snwprintf(s2, 7, L"%d", r->ms[1]); else wcscpy_s(s2, 8, L"-");
            if (r->ms[2] >= 0) _snwprintf(s3, 7, L"%d", r->ms[2]); else wcscpy_s(s3, 8, L"-");
            _snwprintf(wsmp, 47, L"%s / %s / %s ms", s1, s2, s3);
            wsmp[47] = L'\0';
        }
        wchar_t *cols[6];
        wchar_t wrank[8];
        if (r->tested && r->ok && r->rank > 0) _snwprintf(wrank, 7, L"%d", r->rank);
        else WCpy(wrank, 8, L"");
        cols[0] = wrank; cols[1] = wname; cols[2] = wip; cols[3] = wfam; cols[4] = wmed; cols[5] = wsmp;
        for (int c = 0; c < 6; c++) {
            RECT cr;
            SetRect(&cr, cx[c], rr.top, cx[c] + cwid[c], rr.bottom);
            if (c == 0 && r->rank == 1) SetTextColor(mem, COL_GOLD);
            else if (c == 4 && r->tested && r->ok) SetTextColor(mem, r->rank == 1 ? COL_GOLD : COL_TXT);
            else if (c == 5 && r->tested && !r->ok) SetTextColor(mem, COL_BAD);
            else SetTextColor(mem, c == 1 ? COL_TXT : COL_MUTE);
            if (c == 1 && r->isBackup) {
                wchar_t wnb[80];
                _snwprintf(wnb, 79, L"%s (backup)", wname);
                wnb[79] = L'\0';
                DrawTextW(mem, wnb, -1, &cr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            } else {
                DrawTextW(mem, cols[c], -1, &cr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            }
        }
    }

    /* footer */
    RECT fr;
    SetRect(&fr, 0, H - S(52), W, H);
    FillSolid(mem, &fr, COL_CARD);
    SetRect(&fr, S(20), H - S(52), W - S(20), H - S(10));
    SetTextColor(mem, COL_TXT);
    DrawTextW(mem, g_status, -1, &fr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    /* snapshot the composed frame for the spin fast-path */
    if (!g_frameCache || g_fcW != W || g_fcH != H) {
        if (g_frameCache) DeleteObject(g_frameCache);
        g_frameCache = CreateCompatibleBitmap(dc, W, H);
        g_fcW = W;
        g_fcH = H;
    }
    if (g_frameCache) {
        HDC cacheDc = CreateCompatibleDC(dc);
        HGDIOBJ oldc = SelectObject(cacheDc, g_frameCache);
        BitBlt(cacheDc, 0, 0, W, H, mem, 0, 0, SRCCOPY);
        SelectObject(cacheDc, oldc);
        DeleteDC(cacheDc);
    }

    BitBlt(dc, 0, 0, W, H, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old);
    DeleteObject(bmp);
    DeleteDC(mem);
    EndPaint(hwnd, &ps);
}

static int HitBtn(int x, int y) {
    POINT pt;
    RECT r;
    pt.x = x; pt.y = y;
    for (int i = 0; i < BTN_COUNT; i++) {
        BtnRect(i, &r);
        if (PtInRect(&r, pt)) return i;
    }
    return -1;
}

static void UpdateStatusAfterTest(void) {
    if (g_best4 >= 0 && g_best6 >= 0) {
        wchar_t n4[64], n6[64], ip4[64], ip6[64];
        Widen(SERVERS[g_rows[g_best4].srv].name, n4, 64);
        Widen(SERVERS[g_rows[g_best6].srv].name, n6, 64);
        Widen(g_rows[g_best4].ip, ip4, 64);
        Widen(g_rows[g_best6].ip, ip6, 64);
        _snwprintf(g_status, 511, L"Fastest IPv4: %s %s (%d ms)  |  Fastest IPv6: %s %s (%d ms)  |  press Apply Fastest",
                   n4, ip4, g_rows[g_best4].med, n6, ip6, g_rows[g_best6].med);
    } else if (g_best4 >= 0) {
        wchar_t n4[64], ip4[64];
        Widen(SERVERS[g_rows[g_best4].srv].name, n4, 64);
        Widen(g_rows[g_best4].ip, ip4, 64);
        _snwprintf(g_status, 511, L"Fastest IPv4: %s %s (%d ms)  |  no working IPv6 resolver  |  press Apply Fastest",
                   n4, ip4, g_rows[g_best4].med);
    } else if (g_best6 >= 0) {
        wchar_t name[64], ip[64];
        Widen(SERVERS[g_rows[g_best6].srv].name, name, 64);
        Widen(g_rows[g_best6].ip, ip, 64);
        _snwprintf(g_status, 511, L"Fastest IPv6: %s %s (%d ms)  |  no working IPv4 resolver  |  press Apply Fastest", name, ip, g_rows[g_best6].med);
    } else {
        wcsncpy(g_status, L"No resolver answered over UDP or TCP port 53 - this network may block outside DNS.", 511);
    }
    {
        int reach = 0, v6n = 0, v6ok = 0;
        wchar_t tail[160];
        for (int i = 0; i < g_rowCount; i++) {
            Row *r = &g_rows[i];
            if (r->tested && r->ok) reach++;
            if (r->family == 6) { v6n++; if (r->tested && r->ok) v6ok++; }
        }
        _snwprintf(tail, 79, L"  |  %d/%d endpoints reachable", reach, g_rowCount);
        tail[79] = L'\0';
        wcsncat(g_status, tail, 511 - wcslen(g_status));
        /* Say WHY the IPv6 rows failed instead of leaving mystery timeouts. */
        if (v6n > 0 && v6ok == 0) {
            wcsncat(g_status,
                g_hasGlobalV6
                    ? L"  |  IPv6: this PC has a v6 address but no v6 DNS answered - the network filters or does not route IPv6 DNS (common on school/filtered Wi-Fi)"
                    : L"  |  IPv6: no global IPv6 address on this network - v6 rows were skipped",
                511 - wcslen(g_status));
        } else if (v6n > 0 && v6ok < v6n) {
            wchar_t d[112];
            _snwprintf(d, 111,
                       L"  |  IPv6 partial: %d/%d answered - far v6 resolvers are often unreachable on half-working IPv6",
                       v6ok, v6n);
            d[111] = L'\0';
            wcsncat(g_status, d, 511 - wcslen(g_status));
        }
    }
    g_status[511] = L'\0';
}

static void DoApplyFastest(int announce) {
    if (g_best4 < 0 && g_best6 < 0) {
        wcsncpy(g_status, L"Run Test & Rank first - nothing to apply.", 511);
        InvalidateRect(g_hwnd, NULL, FALSE);
        return;
    }
    if (!g_elevated) {
        wchar_t args[384], wv[5][128];
        const char *pick[5];
        pick[0] = g_best4 >= 0 ? g_rows[g_best4].ip : "-";
        pick[1] = g_best4 >= 0 ? ResolverSecondary(g_rows[g_best4].srv, 4, g_rows[g_best4].ip) : "-";
        if (!pick[1][0]) pick[1] = "-";
        pick[2] = g_best6 >= 0 ? g_rows[g_best6].ip : "-";
        pick[3] = g_best6 >= 0 ? ResolverSecondary(g_rows[g_best6].srv, 6, g_rows[g_best6].ip) : "-";
        if (!pick[3][0]) pick[3] = "-";
        for (int i = 0; i < 4; i++) Widen(pick[i], wv[i], 128);
        _snwprintf(args, 383, L"-ApplyNow %d %s %s %s %s", g_ifIndex, wv[0], wv[1], wv[2], wv[3]);
        args[383] = L'\0';
        RelaunchElevated(args);
        wcsncpy(g_status, L"Approving via the UAC prompt - DNS changes need administrator rights.", 511);
        InvalidateRect(g_hwnd, NULL, FALSE);
        return;
    }
    const char *v4a = g_best4 >= 0 ? g_rows[g_best4].ip : "";
    const char *v4b = g_best4 >= 0 ? ResolverSecondary(g_rows[g_best4].srv, 4, v4a) : "";
    const char *v6a = g_best6 >= 0 ? g_rows[g_best6].ip : "";
    const char *v6b = g_best6 >= 0 ? ResolverSecondary(g_rows[g_best6].srv, 6, v6a) : "";
    wchar_t success[512], n4[64] = L"-", n6[64] = L"-", ip4[64] = L"-", ip6[64] = L"-";
    if (g_best4 >= 0) { Widen(SERVERS[g_rows[g_best4].srv].name, n4, 64); Widen(v4a, ip4, 64); }
    if (g_best6 >= 0) { Widen(SERVERS[g_rows[g_best6].srv].name, n6, 64); Widen(v6a, ip6, 64); }
    _snwprintf(success, 511, L"Applied: IPv4 %s %s   |   IPv6 %s %s", n4, ip4, n6, ip6);
    success[511] = L'\0';
    StartDnsChange(v4a, v4b, v6a, v6b, announce, success);
}

/* Called by every existing timer: completion is not dependent on delivery of
   an untagged worker message, or solely on the fast emblem timer. */
static void PollPilotWork(void) {
    if (g_quitting) return;
    PollWatch();
    int finished = PollTest();
    if (finished < 0) {
        _snwprintf(g_status, 511, L"DNS test stopped at its time limit (%d/%d endpoints finished). Partial ranks are available; no automatic DNS change. Press Test & Rank to retry.", g_testedCount, g_rowCount);
        g_status[511] = L'\0';
    } else if (finished > 0) {
        UpdateStatusAfterTest();
        g_watchDirty = 1;
        if (g_autoRun && g_auto && g_elevated && !InterlockedCompareExchange(&g_dnsApplyPaused, 0, 0)) {
            if (g_intervalMin == 0) StartWatch();
            else if ((g_best4 >= 0 && strcmp(g_rows[g_best4].ip, g_curV4)) ||
                     (g_best6 >= 0 && strcmp(g_rows[g_best6].ip, g_curV6))) DoApplyFastest(0);
        }
        g_autoRun = 0;
    }
    if (g_testQueued && !g_testing && !DnsBackgroundBusy()) {
        int automatic = g_testQueuedAuto;
        g_testQueued = 0;
        if (!automatic || (g_auto && g_elevated && !InterlockedCompareExchange(&g_dnsApplyPaused, 0, 0)))
            StartTest(automatic);
    }
    if (finished) InvalidateRect(g_hwnd, NULL, FALSE);
}

#include "hub_controls.c"

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg==WM_TIMER && wp==SC_TIMER) {
        PollPilotWork(); ScServerPoll(&g_controlServer,ControlRead,ControlRun); return 0;
    }
    if (HandleHubDnsReveal(hwnd, msg, wp, lp)) return 0;
    if (msg == SuiteTaskbarCreatedMessage()) {
        g_trayVisible = 0;
        DnsTraySync();
        return 0;
    }
    switch (msg) {
    case WM_CREATE:
        ScServerOpen(&g_controlServer,SC_DNS);
        SetTimer(hwnd,SC_TIMER,50,NULL);
        EnableHubDnsReveal(hwnd);
        return 0;
    case WM_PAINT:
        PaintAll(hwnd);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_MOUSEMOVE: {
        int b = HitBtn(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
        if (b != g_hoverBtn) {
            g_hoverBtn = b;
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    }
    case WM_LBUTTONUP: {
        int b = HitBtn(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
        if (b == BTN_TEST) {
            StartTest(0);
        } else if (b == BTN_APPLY) {
            DoApplyFastest(1);
        } else if (b == BTN_SPEED) {
            StartSpeedTest();
        } else if (b == BTN_AUTO) {
            SetPilotAuto(!g_auto);
        } else if (b == BTN_INTERVAL) {
            CyclePilotInterval();
        } else if (b == BTN_ADMIN) {
            if (!g_elevated) {
                RelaunchElevated(L"-TakeOver");
                DestroyWindow(hwnd);   /* the elevated copy takes over */
            }
        }
        return 0;
    }
    case WM_MOUSEWHEEL: {
        int delta = GET_WHEEL_DELTA_WPARAM(wp);
        g_topRow -= (delta > 0) ? 3 : -3;
        if (g_topRow < 0) g_topRow = 0;
        if (g_topRow > g_rowCount - 1) g_topRow = g_rowCount - 1;
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }
    case WM_TIMER:
        PollPilotWork();
        if (wp == 2) {
            InvalidateRect(hwnd, &g_rcEmblem, FALSE);
            return 0;
        }
        if (wp == 3) {
            DnsTraySync();
            ApplyHubAutoToggle();
            if (ApplyHubExit()) return 0;
            return 0;
        }
        if (wp == 1 && g_auto && g_elevated && !g_testing &&
            !InterlockedCompareExchange(&g_dnsApplyPaused, 0, 0)) {
            ULONGLONG now = GetTickCount64();
            if (!g_testComplete) {
                if (g_lastTestAt == 0 || now - g_lastTestAt >= 30000ULL) StartTest(1);
            } else if (g_intervalMin == 0) {
                if (g_lastTestAt == 0 || now - g_lastTestAt >= AUTO_FULLTEST_MS) StartTest(1);
                else StartWatch();
            } else {
                if (g_lastTestAt == 0 || now - g_lastTestAt >= (ULONGLONG)g_intervalMin * 60000ULL)
                    StartTest(1);
            }
        }
        return 0;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDM_TRAY_OPEN:
            ShowWindow(hwnd, SW_SHOWNORMAL);
            SetForegroundWindow(hwnd);
            return 0;
        case IDM_TRAY_TEST:
            StartTest(0);
            return 0;
        case IDM_TRAY_AUTO:
            SetPilotAuto(!g_auto);
            return 0;
        case IDM_TRAY_QUIT:
            g_quitting = 1;
            DestroyWindow(hwnd);
            return 0;
        }
        return 0;
    case WM_TRAYICON:
        if (lp == WM_LBUTTONDBLCLK || lp == WM_LBUTTONUP) {
            ShowWindow(hwnd, SW_SHOWNORMAL);
            SetForegroundWindow(hwnd);
        } else if (lp == WM_RBUTTONUP || lp == WM_CONTEXTMENU) {
            ShowTrayContextMenu(hwnd);
        }
        return 0;
    case WM_CLOSE:
        /* Closing hides to the tray just like Keyboard Lighting: Auto-Pilot,
           the watch and the stats strip all keep running in the background. */
        if (!g_quitting) {
            ShowWindow(hwnd, SW_HIDE);
            if (!g_trayHinted && g_trayVisible) {
                g_trayHinted = 1;
                g_nid.uFlags = NIF_INFO;
                wcsncpy(g_nid.szInfoTitle, L"DNS Pilot is running in the tray", 63);
                wcsncpy(g_nid.szInfo, L"Right-click the tray icon to run a test or quit.", 255);
                Shell_NotifyIconW(NIM_MODIFY, &g_nid);
                g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
            }
            return 0;
        }
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        KillTimer(hwnd,SC_TIMER);
        ScServerClose(&g_controlServer);
        g_quitting = 1;
        KillTimer(hwnd, 1);
        KillTimer(hwnd, 2);
        KillTimer(hwnd, 3);
        ReleaseDnsPilotEmblem();
        if (g_trayVisible) Shell_NotifyIconW(NIM_DELETE, &g_nid);
        g_trayVisible = 0;
        g_statsRun = 0;
        InterlockedExchange(&g_exitStop, 1);
        InterlockedExchange(&g_test.stop, 1);
        CancelAutomaticWork();
        /* Workers own static run snapshots until process teardown, and never
           enter this UI snapshot lock. Quit does not wait on network/tools or
           claim that an already-dispatched DNS command was rolled back. */
        DeleteCriticalSection(&g_watchCs);
        PostQuitMessage(0);
        return 0;
    }
    if (msg == g_exitMsg) {
        g_quitting = 1;
        DestroyWindow(hwnd);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* Report a startup failure locally instead of leaving a windowless process.
   Callers capture the original Windows code before cleanup can replace it. */
static int ReportDnsStartupFailure(const wchar_t *stage, DWORD error) {
    wchar_t details[384];
    _snwprintf(details, 383,
               L"DNS Pilot could not %ls.\n\nWindows error %lu.\n\n"
               L"The app has stopped rather than continuing without a usable window.",
               stage, (unsigned long)error);
    details[383] = L'\0';
    MessageBoxW(NULL, details, L"DNS Pilot - startup failed", MB_OK | MB_ICONERROR);
    return 1;
}

static void RequestHubOneShot(const wchar_t *name) {
    /* Only a live Pilot may receive a one-shot. The mutex probe avoids leaving
       a command behind for an unrelated future launch and works across the
       elevated Pilot / ordinary Hub integrity boundary. */
    HANDLE running = OpenMutexW(SYNCHRONIZE, FALSE, SINGLE_MUTEX_NAME);
    if (!running) return;
    CloseHandle(running);
    wchar_t dir[MAX_PATH], flag[MAX_PATH];
    GetEnvironmentVariableW(L"LOCALAPPDATA", dir, MAX_PATH);
    wcsncat(dir, APP_DIR_NAME, MAX_PATH - wcslen(dir) - 1);
    CreateDirectoryW(dir, NULL);
    _snwprintf(flag, MAX_PATH, L"%s\\%s", dir, name);
    HANDLE f = CreateFileW(flag, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    if (f != INVALID_HANDLE_VALUE) {
        DWORD wrote = 0;
        WriteFile(f, "1", 1, &wrote, NULL);
        CloseHandle(f);
    }
}

static void RequestHubAutoToggle(void) { RequestHubOneShot(L"hub-toggle-auto.flag"); }
static void RequestHubExit(void) { RequestHubOneShot(L"hub-exit.flag"); }

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE hPrev, PWSTR cmdLine, int nShow) {
    (void)hPrev;
    (void)nShow;
    if (cmdLine && !wcsncmp(cmdLine,L"--hub-control",13)) return DnsControlHelper();
    WSADATA wsa;
    g_exitMsg = RegisterWindowMessageW(L"KBLSuiteDnsPilot_Exit");

    /* --stop: ask a running pilot (even one hiding in the tray) to quit for
       real, so an updater can replace the exe. Same contract as BTG/KBL. */
    if (cmdLine && (wcsstr(cmdLine, L"--stop") != NULL || wcsstr(cmdLine, L"-Stop") != NULL)) {
        HWND other = FindWindowW(L"KBLSuiteDnsPilotWindow", NULL);
        if (other) {
            PostMessageW(other, g_exitMsg, 0, 0);
            for (int i = 0; i < 40; i++) {
                if (!FindWindowW(L"KBLSuiteDnsPilotWindow", NULL)) break;
                Sleep(50);
            }
        }
        return 0;
    }
    if (cmdLine && wcsstr(cmdLine, L"--hub-toggle-auto") != NULL) {
        RequestHubAutoToggle();
        return 0;
    }
    if (cmdLine && wcsstr(cmdLine, L"--hub-exit") != NULL) {
        RequestHubExit();
        return 0;
    }

    int skipSingle = (cmdLine && (wcsstr(cmdLine, L"-ApplyNow") != NULL ||
                                  wcsstr(cmdLine, L"-TakeOver") != NULL));
    if (!skipSingle) {
        HANDLE hMu = CreateMutexW(NULL, TRUE, SINGLE_MUTEX_NAME);
        if (!hMu) return ReportDnsStartupFailure(L"verify its single running instance", GetLastError());
        if (GetLastError() == ERROR_ALREADY_EXISTS) {
            HWND other = FindWindowW(L"KBLSuiteDnsPilotWindow", NULL);
            if (other) {
                DWORD pid = 0;
                GetWindowThreadProcessId(other, &pid);
                if (pid) AllowSetForegroundWindow(pid);
                SuitePostWindowReveal(other);
                ShowWindowAsync(other, IsIconic(other) ? SW_RESTORE : SW_SHOW);
                SetForegroundWindow(other);
            }
            if (hMu) CloseHandle(hMu);
            return 0;
        }
    }
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        MessageBoxW(NULL, L"Winsock failed to start.", APP_TITLE_W, MB_ICONERROR);
        return 1;
    }

    g_elevated = IsElevated();
    LoadConfig();
    /* A protected on-demand launch is not a new startup approval. Never
       recreate the legacy task (or point it at another writable image) here. */
    if (!cmdLine || !wcsstr(cmdLine, L"-ProtectedLaunch")) EnsureAutostart();
    BuildRows();
    FindActiveAdapter();

    /* Elevated one-shot apply from an unelevated session's Apply button. */
    if (cmdLine && wcsstr(cmdLine, L"-ApplyNow") != NULL) {
        int idx = 0;
        wchar_t args[5][128];
        int argc = 0;
        {
            wchar_t *p = cmdLine;
            while (*p && argc < 5) {
                while (*p == L' ') p++;
                if (!*p) break;
                wchar_t *q = p;
                while (*q && *q != L' ') q++;
                {
                    wchar_t save = *q;
                    *q = L'\0';
                    if (wcscmp(p, L"-ApplyNow") != 0) {
                        wcsncpy(args[argc], p, 127);
                        args[argc][127] = L'\0';
                        argc++;
                    }
                    *q = save;
                }
                p = q;
            }
        }
        if (argc >= 1) idx = _wtoi(args[0]);
        {
            char a[5][128];
            (void)argc;
            for (int i = 0; i < 5; i++) {
                if (i < argc && wcscmp(args[i], L"-") != 0)
                    WideCharToMultiByte(CP_UTF8, 0, args[i], -1, a[i], 128, NULL, NULL);
                else
                    a[i][0] = '\0';
            }
            return ApplyDns(idx, a[1], a[2], a[3], a[4]) ? 0 : 1;
        }
    }

    {
        HDC sdc = GetDC(NULL);
        g_dpi = GetDeviceCaps(sdc, LOGPIXELSX);
        ReleaseDC(NULL, sdc);
    }
    g_fontUI = CreateFontW(-S(12), 0, 0, 0, FW_NORMAL, 0, 0, 0, 0, 0, 0, 0, 0, L"Segoe UI");
    g_fontTitle = CreateFontW(-S(19), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, 0, 0, 0, 0, 0, L"Segoe UI");
    g_fontBtn = CreateFontW(-S(12), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, 0, 0, 0, 0, 0, L"Segoe UI");

    /* Window creation/show APIs can reenter WndProc. Paint takes g_statsCs
       and shutdown uses g_watchCs, so both must exist BEFORE the first HWND. */
    InitializeCriticalSection(&g_watchCs);
    InitializeCriticalSection(&g_statsCs);

    WNDCLASSEXW wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    g_hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(1));
    wc.hIcon = g_hIcon;
    wc.lpszClassName = L"KBLSuiteDnsPilotWindow";
    if (!RegisterClassExW(&wc)) {
        DWORD error = GetLastError();
        WSACleanup();
        return ReportDnsStartupFailure(L"register its window class", error);
    }

    RECT wrc = { 0, 0, S(980), S(780) };
    AdjustWindowRectEx(&wrc, WS_OVERLAPPEDWINDOW, FALSE, 0);
    g_hwnd = CreateWindowExW(0, wc.lpszClassName, APP_TITLE_W,
                             WS_OVERLAPPEDWINDOW,
                             CW_USEDEFAULT, CW_USEDEFAULT,
                             wrc.right - wrc.left, wrc.bottom - wrc.top,
                             NULL, NULL, hInst, NULL);
    if (!g_hwnd) {
        DWORD error = GetLastError();
        WSACleanup();
        return ReportDnsStartupFailure(L"create its main window", error);
    }

    /* dark title bar matching the background + smooth corners (dwmapi is
       loaded dynamically so the PE imports stay clean) */
    ApplyModernWindowFrame(g_hwnd);

    /* tray icon: closing the window hides to the tray like Keyboard Lighting */
    ZeroMemory(&g_nid, sizeof(g_nid));
    g_nid.cbSize           = sizeof(g_nid);
    g_nid.hWnd             = g_hwnd;
    g_nid.uID              = 1;
    g_nid.uFlags           = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAYICON;
    g_nid.hIcon            = g_hIcon;
    wcsncpy(g_nid.szTip, L"DNS Pilot - Auto-Pilot DNS switching", 127);
    DnsTraySync();

    /* -Silent: start hidden in the tray (the hub uses this to put an
       updated pilot back the way it was instead of popping the window) */
    BOOL silent = (cmdLine && (wcsstr(cmdLine, L"-Silent") != NULL ||
                               wcsstr(cmdLine, L"--silent") != NULL));
    if (!silent) { ShowWindow(g_hwnd, SW_SHOW); SetForegroundWindow(g_hwnd); }
    SetTimer(g_hwnd, 1, 10000, NULL);
    SetTimer(g_hwnd, 2, 50, NULL);     /* emblem spin repaint */
    SetTimer(g_hwnd, 3, 2000, NULL);   /* lightweight unified-tray fallback */

    /* live stats strip: 1 Hz, one worker thread, ping + passive counters */
    HANDLE hS = CreateThread(NULL, 0, StatsThread, NULL, 0, NULL);
    if (hS) CloseHandle(hS);

    /* every start kicks off a real test right away - including a quiet
       tray start, so an autostarted pilot benchmarks from the moment it
       appears instead of idling until someone opens the window */
    StartTest(g_auto);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    WSACleanup();
    return 0;
}
