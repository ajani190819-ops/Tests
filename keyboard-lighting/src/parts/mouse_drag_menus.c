/* ============================================================================
 *  Mouse Drag, Color Picker, Menus & Window Procedure
 * ============================================================================ */

static void ApplySliderDrag(int kind, int idx, RECT r, int mouseX) {
    /* Match the maximum-radius thumb travel used by DrawSmoothSlider. Using
       the full box made grabbing a drawn knob near either end jump its value. */
    int inset = S(9, GetWinDpi(g_hwnd));
    r.left += inset;
    r.right -= inset;
    int w = r.right - r.left;
    if (w <= 2) return;
    double t = (double)(mouseX - r.left) / (double)w;
    if (t < 0.0) t = 0.0;
    if (t > 1.0) t = 1.0;

    GroupCfg *cg = CurGroup();
    if (kind == HIT_SLIDER_MASTER) {
        SetMasterBrightnessLevel((int)floor(t * 100.0 + 0.5) * 10);
        ScheduleLiveApply();
    } else if (kind == HIT_SLIDER_SPEED) {
        cg->speed = 1 + (int)floor(t * 49.0 + 0.5);
        SyncLinkedZone();
        ScheduleLiveApply();
    } else if (kind == HIT_SLIDER_UPDATE) {
        g_cfg.updateHz = 5 + (int)floor(t * 235.0 + 0.5);
        ScheduleLiveApply();
    } else if (kind == HIT_SLIDER_BRIGHT) {
        cg->brightness = (int)floor(t * 100.0 + 0.5);
        SyncLinkedZone();
        ScheduleLiveApply();
    } else if (kind >= HIT_WHITE_RED && kind <= HIT_WHITE_BLUE) {
        cg->white[kind - HIT_WHITE_RED] = (int)floor(t * 100.0 + 0.5);
        ScheduleLiveApply(); /* per-output calibration is never linked */
    } else if (kind >= HIT_WIDTH_0 && kind < HIT_WIDTH_0 + 8 && idx >= 0 && idx < cg->swatchCount) {
        cg->widths[idx] = 0.25 * pow(16.0, t);
        SyncLinkedZone();
        ScheduleLiveApply();
    }
    InvalidateRect(g_hwnd, NULL, FALSE);
}

static void OpenEffectPopup(HWND hwnd, RECT anchor) {
    HMENU hMenu = CreatePopupMenu();
    GroupCfg *cg = CurGroup();
    for (int i = 0; i < EFFECT_COUNT; i++) {
        wchar_t lbl[64];
        _snwprintf(lbl, 63, L"%S", kEffects[i].label);
        AppendMenuW(hMenu, MF_STRING | (cg->effectIdx == i ? MF_CHECKED : 0),
                    (UINT_PTR)(IDM_EFF_BASE + i), lbl);
    }
    POINT pt = { anchor.left, anchor.bottom + 2 };
    ClientToScreen(hwnd, &pt);
    TrackPopupMenu(hMenu, TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, NULL);
    DestroyMenu(hMenu);
}

static void OpenUpdateRatePopup(HWND hwnd, RECT anchor) {
    HMENU menu = CreatePopupMenu();
    for (int i = 0; i < UPDATE_HZ_PRESET_COUNT; i++) {
        wchar_t label[48];
        _snwprintf(label, 47, L"%d updates / second%s", kUpdateHzPresets[i],
                   kUpdateHzPresets[i] == 60 ? L" (default)" : L"");
        AppendMenuW(menu, MF_STRING | (g_cfg.updateHz == kUpdateHzPresets[i] ? MF_CHECKED : 0),
                    (UINT_PTR)(IDM_HZ_BASE + i), label);
    }
    POINT point = {anchor.left, anchor.bottom + 2};
    ClientToScreen(hwnd, &point);
    TrackPopupMenu(menu, TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RIGHTBUTTON,
                   point.x, point.y, 0, hwnd, NULL);
    DestroyMenu(menu);
}

/* Clear before ReleaseCapture: Windows may synchronously send
   WM_CAPTURECHANGED while giving capture to a dialog or the shell. Never
   release another window's capture or retain a drag after cancellation. */
static BOOL EndSliderDrag(HWND hwnd, BOOL release) {
    if (g_dragKind == HIT_NONE) return FALSE;
    g_dragKind = HIT_NONE;
    g_dragIdx = -1;
    if (release && GetCapture() == hwnd) ReleaseCapture();
    if (!g_quitting) FlushLiveApply();
    InvalidateRect(hwnd, NULL, FALSE);
    return TRUE;
}
