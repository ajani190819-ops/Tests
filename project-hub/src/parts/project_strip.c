/* Shared snapshot labels; the main view deliberately hides last/next details. */
static const wchar_t *HpStateLabel(const char *state) {
    if (!strcmp(state,"active")) return L"In progress";
    if (!strcmp(state,"queued")) return L"Queued";
    if (!strcmp(state,"verification")) return L"Awaiting verification";
    if (!strcmp(state,"owner-good")) return L"Owner-reported good";
    if (!strcmp(state,"done") || !strcmp(state,"complete")) return L"Complete";
    if (!strcmp(state,"paused")) return L"Paused";
    if (!strcmp(state,"parked")) return L"Parked";
    if (!strcmp(state,"deferred")) return L"Deferred";
    if (!strcmp(state,"blocked")) return L"Blocked";
    if (!strcmp(state,"waiting")) return L"Waiting";
    return L"Unknown";
}
static const wchar_t *HpStageLabel(const char *stage) {
    if (!strcmp(stage,"planned")) return L"Planned";
    if (!strcmp(stage,"design")) return L"Design";
    if (!strcmp(stage,"implementation")) return L"Implementation";
    if (!strcmp(stage,"testing")) return L"Testing";
    if (!strcmp(stage,"verification")) return L"Verification";
    if (!strcmp(stage,"publishing")) return L"Publishing";
    if (!strcmp(stage,"complete")) return L"Complete";
    return L"Checkpoint";
}
static COLORREF HpStateColor(const char *state) {
    if (HpOneOf(state,"done|complete|owner-good")) return COL_MINT;
    if (HpOneOf(state,"waiting|verification|paused|deferred|parked")) return COL_AMBER;
    if (!strcmp(state,"blocked")) return COL_CORAL;
    return COL_SKY;
}
static void HpTimeLabel(uint64_t when, wchar_t *out, int cap) {
    ULARGE_INTEGER n; n.QuadPart=(when+11644473600ULL)*10000000ULL;
    FILETIME ft={n.LowPart,n.HighPart}; SYSTEMTIME time;
    if (!FileTimeToSystemTime(&ft,&time)) { if (cap) out[0]=0; return; }
    _snwprintf(out,cap,L"%04u-%02u-%02u %02u:%02u UTC",time.wYear,time.wMonth,time.wDay,time.wHour,time.wMinute);
    out[cap-1]=0;
}
/* UI-thread-only ring: all arguments in one formatting call remain alive,
   including non-ASCII draft titles. Never use the C locale's %S conversion. */
static const wchar_t *HpW(const char *text) {
    static wchar_t buffers[8][HP_TEXT];
    static unsigned next;
    wchar_t *out=buffers[(next++)%8]; HpWide(text,out,HP_TEXT); return out;
}
static BOOL HpBranchMatchesLocked(void) {
    char active[64];
    return HpNarrow(g_activeBranch,active,sizeof(active)) && !strcmp(active,g_hpBranch);
}
static HpFeed *HpSnapshot(BOOL *online, wchar_t *notice) {
    HpFeed *copy=NULL;
    EnterCriticalSection(&g_cs);
    *online=g_hpOnline; wcsncpy(notice,g_hpNotice,127); notice[127]=0;
    if (g_hpFeed && HpBranchMatchesLocked()) {
        copy=(HpFeed *)malloc(sizeof(*copy));
        if (copy) memcpy(copy,g_hpFeed,sizeof(*copy));
    }
    LeaveCriticalSection(&g_cs); return copy;
}
static void PaintProjectStrip(HDC dc, uint32_t *pixels, int width, int height, int dpi) {
    HpRequest request; memset(&request,0,sizeof(request));
    BOOL have=FALSE, online=FALSE; wchar_t notice[128];
    EnterCriticalSection(&g_cs);
    if (g_hpFeed && HpBranchMatchesLocked()) { request=g_hpFeed->request; have=TRUE; }
    online=g_hpOnline; wcsncpy(notice,g_hpNotice,127); notice[127]=0;
    LeaveCriticalSection(&g_cs);
    RECT r=g_rcProjectStrip;
    SmoothRoundRect(pixels,width,height,&r,(float)S(14,dpi),COL_CARD_BG,COL_CARD_BORDER,0,height);
    wchar_t title[HP_TITLE], line[384], when[48];
    HpWide(have ? request.title:"Current request",title,HP_TITLE);
    RECT text={r.left+S(14,dpi),r.top+S(10,dpi),g_projectBtns[0].rc.left-S(12,dpi),r.top+S(34,dpi)};
    SelectObject(dc,g_fontTitle); SetTextColor(dc,COL_TEXT_PRIMARY);
    DrawTextW(dc,title,-1,&text,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
    for (int i=0;i<3;i++) DrawActionBtn(dc,pixels,width,height,&g_projectBtns[i],dpi,0,height);
    COLORREF color=have ? HpStateColor(request.state):COL_TEXT_MUTED;
    if (have) {
        _snwprintf(line,384,L"%s  \x00b7  %s  \x00b7  ~%d%% checkpoint progress  \x00b7  Click for details",
                   HpStageLabel(request.stage),HpStateLabel(request.state),request.percent);
    } else wcscpy(line,L"No current-request snapshot for this branch - details are not inferred");
    text.left=r.left+S(14,dpi); text.right=r.right-S(14,dpi);
    text.top=r.top+S(43,dpi); text.bottom=r.top+S(62,dpi);
    SelectObject(dc,g_fontSub); SetTextColor(dc,color);
    DrawTextW(dc,line,-1,&text,DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
    if (have) {
        HpTimeLabel(request.updated,when,48);
        BOOL old=strcmp(request.state,"complete") && HpNow()>request.updated+1800;
        _snwprintf(line,384,L"%s%s  \x00b7  %s",online ? L"Published ":L"Offline snapshot \x00b7 ",when,old ? L"Checkpoint old - work may have changed":L"Explicit checkpoints, not live telemetry");
    } else { wcsncpy(line,notice,383); line[383]=0; }
    text.top=r.top+S(63,dpi); text.bottom=r.top+S(81,dpi); SetTextColor(dc,COL_TEXT_SECONDARY);
    DrawTextW(dc,line,-1,&text,DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
    RECT track={r.left+S(14,dpi),r.bottom-S(9,dpi),r.right-S(14,dpi),r.bottom-S(5,dpi)};
    SmoothRoundRect(pixels,width,height,&track,(float)S(2,dpi),COL_BTN_BG,COL_BTN_BG,0,height);
    if (have && request.percent>0) {
        track.right=track.left+(track.right-track.left)*request.percent/100;
        SmoothRoundRect(pixels,width,height,&track,(float)S(2,dpi),color,color,0,height);
    }
}
