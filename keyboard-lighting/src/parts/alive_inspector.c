/* Runtime values, not an animated diagram. Dense layers are shown as columns;
   there are no invented firing particles, edge strengths or causal claims. */
static void AliveTraceText(HDC dc, RECT r, const wchar_t *text, COLORREF colour) {
    SetTextColor(dc, colour);
    DrawTextW(dc, text, -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
}

static void AliveTraceBar(uint32_t *px, int W, int H, RECT r, int value, BOOL signedValue,
                          int clipTop, int clipBottom) {
    SmoothRoundRect(px, W, H, &r, 2.0f, COL_PILL_MUTED, COL_PILL_MUTED, clipTop, clipBottom);
    int width = r.right - r.left;
    RECT fill = r;
    if (signedValue) {
        int zero = r.left + width / 2;
        int end = zero + value * (width / 2) / 1000;
        fill.left = value < 0 ? end : zero;
        fill.right = value < 0 ? zero : end;
        RECT axis = {zero, r.top - 1, zero + 1, r.bottom + 1};
        SmoothRoundRect(px, W, H, &axis, 0.0f, COL_MUTED, COL_MUTED, clipTop, clipBottom);
    } else fill.right = r.left + width * value / 1000;
    if (fill.right > fill.left)
        SmoothRoundRect(px, W, H, &fill, 2.0f, value < 0 ? COL_WARN : COL_ACCENT,
                        value < 0 ? COL_WARN : COL_ACCENT, clipTop, clipBottom);
}

/* Inverse of the Alive-only sampling map; drawing is never lamp calibration. */
static int AliveBarPosition(int u, int front, BOOL loop) {
    if (loop) {
        int value = u + front - 500;
        if (value < 0) value += 1000;
        else if (value >= 1000) value -= 1000;
        return value;
    }
    return u <= 500 ? (2*u*front+500)/1000 : front+(2*(1000-front)*(u-500)+500)/1000;
}

static void DrawAliveInspector(HDC dc, uint32_t *px, int W, int H, RECT area,
                                HFONT titleFont, HFONT font, HFONT buttonFont,
                                int dpi, int clipTop, int clipBottom) {
    int left = area.left, right = area.right, y = area.top;
    SelectObject(dc, titleFont);
    RECT title = {left, y, right - S(142, dpi), y + S(24, dpi)};
    AliveTraceText(dc, title, L"Alive decision inspector", COL_TEXT);
    for (int z = 0; z < 2; z++) {
        RECT tab = {right - S(136 - 70*z, dpi), y, right - S(72 - 70*z, dpi), y + S(24, dpi)};
        int hit = g_hitCount;AddHit(tab, z == 0 ? HIT_TAB_KBD : HIT_TAB_BAR, 0);
        DrawSuiteBtn(dc, px, W, H, buttonFont, tab, z == 0 ? L"Keys" : L"Bar",
                     g_tab == z ? 1 : 0, g_hoverIdx == hit, dpi, clipTop, clipBottom);
    }
    SelectObject(dc, font);
    const GroupCfg *cfg = CurGroup();
    const AliveGroupTrace *g = &g_aliveTrace.group[g_tab == 0 ? 0 : 1];
    int expected = (cfg->reverse ? 2 : 0) | (cfg->mirror ? 4 : 0) | (cfg->loop ? 8 : 0);
    BOOL active = g_aliveTraceLive && (g->flags & 1) && (g->flags & 14) == expected &&
                  cfg->on && cfg->brightness > 0 && g_cfg.masterBrightness > 0 &&
                  !strcmp(kEffects[cfg->effectIdx].token, "alive");
    RECT subtitle = {left, y + S(28, dpi), right, y + S(49, dpi)};
    if (!active) {
        AliveTraceText(dc, subtitle, L"No current Alive trace for this group. Select Alive and turn its lights on.", COL_MUTED);
        RECT note = {left, y + S(54, dpi), right, y + S(80, dpi)};
        AliveTraceText(dc, note, L"Waiting, Off, stale or mismatched data stays blank; it is never simulated.", COL_MUTED);
        return;
    }
    const wchar_t *modes[] = {L"off", L"rest", L"explore", L"attend", L"listen"};
    wchar_t line[192];
    const wchar_t *stages[] = {L"awake",L"drowsy",L"nap / light sleep",L"deep sleep",L"waking"};
    _snwprintf(line, 191, L"Selected: %s | Network winner: %s%s | Drive winner: %s",
               g->stage ? stages[g->stage] : modes[g->mode], modes[g->candidate],
               g->mode == g->candidate && !g->stage ? L"" : L" (supervised)", modes[g->behaviour]);
    AliveTraceText(dc, subtitle, line, COL_TELEMETRY);

    int width = right - left;
    int inputLeft = left, inputRight = left + width * 33 / 100;
    int hiddenLeft = left + width * 39 / 100, hiddenRight = left + width * 62 / 100;
    int outputLeft = left + width * 68 / 100, outputRight = right;
    RECT ih = {inputLeft, y + S(54, dpi), inputRight, y + S(74, dpi)};
    RECT hh = {hiddenLeft, ih.top, hiddenRight, ih.bottom};
    RECT oh = {outputLeft, ih.top, outputRight, ih.bottom};
    AliveTraceText(dc, ih, L"10 sampled inputs ->", COL_TEXT);
    AliveTraceText(dc, hh, L"12 tanh units ->", COL_TEXT);
    AliveTraceText(dc, oh, L"7 outputs (net / drive)", COL_TEXT);
    const wchar_t *names[] = {L"Activity",L"CPU load",L"Sound",L"Move A",L"Move B",L"Move C",L"Move D",L"Low battery",L"Curiosity",L"Goal distance"};
    for (int i = 0; i < 12; i++) {
        int row = y + S(78 + i*16, dpi);
        RECT label = {hiddenLeft, row, hiddenLeft + S(58, dpi), row + S(16, dpi)};
        _snwprintf(line, 191, L"H%02d %+.2f", i+1, g->hidden[i]/1000.0);
        AliveTraceText(dc, label, line, g->hidden[i] < 0 ? COL_WARN : COL_TELEMETRY);
        RECT bar = {label.right + S(3, dpi), row + S(5, dpi), hiddenRight, row + S(11, dpi)};
        AliveTraceBar(px,W,H,bar,g->hidden[i],TRUE,clipTop,clipBottom);
        if (i < 10) {
            int inputRow = y + S(78 + i*19, dpi);
            RECT text = {inputLeft, inputRow, inputRight - S(50,dpi), inputRow + S(18,dpi)};
            _snwprintf(line, 191, L"%s %.2f", names[i], g->input[i]/1000.0);
            AliveTraceText(dc,text,line,COL_TELEMETRY);
            RECT meter = {text.right + S(3,dpi), inputRow + S(6,dpi), inputRight, inputRow + S(12,dpi)};
            AliveTraceBar(px,W,H,meter,g->input[i],FALSE,clipTop,clipBottom);
        }
        if (i < 7) {
            int outputRow = y + S(78 + i*27,dpi);
            int value = i < 4 ? g->score[i] : g->action[i-4];
            const wchar_t *name = i < 4 ? modes[i+1] : i == 4 ? L"Aim" : i == 5 ? L"Split target" : L"Pace target";
            RECT text = {outputLeft, outputRow, outputRight, outputRow + S(17,dpi)};
            if (i < 4) _snwprintf(line,191,L"%s%s %.2f / %.2f",i+1 == g->mode ? L"> " : L"",name,value/1000.0,g->drive[i]/1000.0);
            else _snwprintf(line,191,L"%s %.2f",name,value/1000.0);
            AliveTraceText(dc,text,line,i+1 == g->mode && i<4 ? COL_GOOD : COL_TELEMETRY);
            RECT meter = {outputLeft,outputRow+S(19,dpi),outputRight,outputRow+S(24,dpi)};
            AliveTraceBar(px,W,H,meter,value,FALSE,clipTop,clipBottom);
        }
    }
    RECT explain = {left,y+S(274,dpi),right,y+S(294,dpi)};
    AliveTraceText(dc,explain,L"Hidden: -1..+1. State net / supervised drive: sigmoid, NOT probabilities. > marks current state.",COL_MUTED);
    RECT track = {left+S(5,dpi),y+S(308,dpi),right-S(5,dpi),y+S(312,dpi)};
    SmoothRoundRect(px,W,H,&track,2.0f,COL_IDLE_SLATE,COL_IDLE_SLATE,clipTop,clipBottom);
    for (int copy = 0; copy < ((g->flags & 4) ? 2 : 1); copy++) {
        int p=g->position, goal=g->goal;
        if (g->flags & 4) {p=copy==0?p/2:1000-p/2;goal=copy==0?goal/2:1000-goal/2;}
        if (g_tab == 1) {p=AliveBarPosition(p,g_aliveTrace.barFront,g->flags&8);goal=AliveBarPosition(goal,g_aliveTrace.barFront,g->flags&8);}
        float gx=(float)(track.left+(track.right-track.left)*goal/1000);
        float pos=(float)(track.left+(track.right-track.left)*p/1000);
        float cy=(float)((track.top+track.bottom)/2);
        SmoothCircle(px,W,H,gx,cy,(float)S(6,dpi),COL_CARD,COL_WARN,clipTop,clipBottom);
        SmoothCircle(px,W,H,pos,cy,(float)S(4,dpi),COL_ACCENT,COL_ACCENT,clipTop,clipBottom);
    }
    const wchar_t *heading = g->velocity < -2 ? (g_tab == 1 ? L"path <-" : L"left <-") :
                             g->velocity > 2 ? (g_tab == 1 ? L"path ->" : L"right ->") : L"settling";
    _snwprintf(line,191,L"Neural centre (blue) %d%% | Goal (gold) %d%% | Heading %s | Split %.2f / Pace %.2f",
               (g->position+5)/10,(g->goal+5)/10,heading,g->split/1000.0,g->pace/1000.0);
    RECT result = {left,y+S(322,dpi),right,y+S(343,dpi)};
    AliveTraceText(dc,result,line,COL_TELEMETRY);
    RECT geometry = {left,y+S(345,dpi),right,y+S(365,dpi)};
    _snwprintf(line,191,L"Effect coordinate, not lamp colours.%s%s%s No recordings or history.",
               (g->flags&2)?L" Reverse.":L"",(g->flags&4)?L" Mirrored copies.":L"",(g->flags&8)?L" Loop wraps.":L"");
    AliveTraceText(dc,geometry,line,COL_MUTED);
    _snwprintf(line,191,L"Animation energy %d%% | Focus interest %d%% | Habituation %d%% | Novelty %d%%",
               (g->energy+5)/10,(g->interest+5)/10,(g->habituation+5)/10,(g->novelty+5)/10);
    RECT vitality={left,y+S(369,dpi),right,y+S(390,dpi)};
    AliveTraceText(dc,vitality,line,COL_TELEMETRY);
    _snwprintf(line,191,L"Sleep: %s | Depth %d%% | Night preference %d%% (local clock, not a schedule)",
               stages[g->stage],(g->depth+5)/10,(g->night+5)/10);
    RECT sleep={left,y+S(392,dpi),right,y+S(413,dpi)};
    AliveTraceText(dc,sleep,line,COL_TELEMETRY);
    const wchar_t *reasons[]={L"initial settling",L"policy drive",L"committed to current behaviour",L"interest faded / habituated",
        L"target-loss grace",L"target lost",L"energy needs rest",L"night-biased rest",L"sleep protection / quiet",
        L"sustained wake stimulus",L"sleep completed",L"input revoked",L"recovery / attention cooldown",L"stronger fresh stimulus"};
    _snwprintf(line,191,L"Now: %s | Minimum hold %.1fs",reasons[g->reason],g->commit/10.0);
    RECT reason={left,y+S(415,dpi),right,y+S(436,dpi)};
    AliveTraceText(dc,reason,line,COL_TELEMETRY);
    _snwprintf(line,191,L"Last change: %s (%.1fs ago)",reasons[g->event],g->eventAge/10.0);
    RECT event={left,y+S(438,dpi),right,y+S(459,dpi)};
    AliveTraceText(dc,event,line,COL_TELEMETRY);
    const wchar_t *targets[]={L"none",L"Computer",L"Sound (not directional)",L"Move A",L"Move B",L"Move C",L"Move D",L"Face position (not identity)"};
    _snwprintf(line,191,L"Focus: %s | Lost %.1fs / 3s grace | Sleep left %.1fs | Bar front %.1f%% of saved path",
               targets[g->target],g->targetAge/10.0,g->sleepLeft/10.0,g_aliveTrace.barFront/10.0);
    RECT focus={left,y+S(461,dpi),right,y+S(482,dpi)};
    AliveTraceText(dc,focus,line,COL_MUTED);
    const wchar_t *headStates[]={L"off",L"opening",L"searching",L"TRACKED",L"unavailable",L"paused",L"stopping",L"acquiring",L"stale"};
    if(g_aliveTrace.headState==3)
        _snwprintf(line,191,L"Face frame: x %d%% / y %d%% | box %dx%d%% | %d candidate(s), age %dms. Position, not gaze.",
            (g_aliveTrace.headX+5)/10,(g_aliveTrace.headY+5)/10,(g_aliveTrace.headW+5)/10,(g_aliveTrace.headH+5)/10,
            g_aliveTrace.headCount,g_aliveTrace.headAge);
    else _snwprintf(line,191,L"Face position: %s. Separate opt-in under Options / Front; no identity recognition.",headStates[g_aliveTrace.headState]);
    RECT head={left,y+S(485,dpi),right,y+S(506,dpi)};
    AliveTraceText(dc,head,line,COL_TELEMETRY);
}
