/* Soft Slate project views. Native list/edit/combo controls retain keyboard
   navigation and readable item strings; only their surfaces are owner drawn. */
#define HP_TAB_UPDATES 4101
#define HP_TAB_PLAN 4102
#define HP_TAB_REQUEST 4103
#define HP_SEARCH 4104
#define HP_CATEGORY 4105
#define HP_FILTER 4106
#define HP_LIST 4107
#define HP_DETAIL 4108
#define HP_REFRESH 4109
#define HP_UP 4110
#define HP_DOWN 4111
#define HP_PIN 4112
#define HP_ADD 4113
#define HP_RENAME 4114
#define HP_REMOVE 4115
#define HP_RESET 4116
#define HP_COPY 4117

static HWND g_hpSearch, g_hpCategory, g_hpFilter, g_hpList, g_hpDetail, g_hpSourceLine, g_hpLocalLine;
static HWND g_hpButtons[12];
static const int g_hpButtonIds[12]={HP_TAB_UPDATES,HP_TAB_PLAN,HP_TAB_REQUEST,HP_REFRESH,HP_UP,HP_DOWN,HP_PIN,HP_ADD,HP_RENAME,HP_REMOVE,HP_RESET,HP_COPY};
static const wchar_t *g_hpButtonLabels[12]={L"Updates",L"Project plan",L"Current request",L"Refresh",L"Move up",L"Move down",L"Pin",L"Add draft",L"Rename draft",L"Remove draft",L"Reset order",L"Copy request"};
static HFONT g_hpFont, g_hpTitleFont, g_hpHeroFont;
static HBRUSH g_hpBrush, g_hpControlBrush;
static HpFeed *g_hpView;
static HpLocal g_hpLocal;
static BOOL g_hpLocalWritable=TRUE, g_hpRebuilding;
static int g_hpPage, g_hpRowCount, g_hpDetailScroll, g_hpDetailHeight;
static int g_hpRows[HP_MAX_TASKS+HP_MAX_DRAFTS];
static HpTask g_hpDraftTasks[HP_MAX_DRAFTS];
static char g_hpCategories[HP_MAX_CHANGES+1][64];
static wchar_t g_hpLocalNotice[256]=L"Local order/pins/drafts do not change published approval or completion.";
static INT_PTR PromptTextInput(HWND hwnd, const wchar_t *label, const wchar_t *preset,
                               wchar_t *out, int outCap, BOOL withBrowse, const wchar_t *okLabel);

static const HpTask *HpViewTask(int encoded) {
    if (encoded>=0) return g_hpView && encoded<g_hpView->taskCount ? &g_hpView->tasks[encoded]:NULL;
    int draft=-encoded-1;
    return draft>=0 && draft<g_hpLocal.draftCount ? &g_hpDraftTasks[draft]:NULL;
}
static int HpSelectedRow(void) {
    LRESULT selected=SendMessageW(g_hpList,LB_GETCURSEL,0,0);
    return selected==LB_ERR || selected>=g_hpRowCount ? -1:(int)selected;
}
static const HpTask *HpSelectedTask(void) {
    int row=HpSelectedRow(); return row>=0 && g_hpPage==1 ? HpViewTask(g_hpRows[row]):NULL;
}
static BOOL HpDraftSelected(void) { const HpTask *t=HpSelectedTask(); return t && !strncmp(t->id,"local-",6); }
static void HpWindowFonts(HWND hwnd) {
    int dpi=GetWinDpi(hwnd);
    HFONT previous[3]={g_hpFont,g_hpTitleFont,g_hpHeroFont};
    g_hpFont=CreateFontW(-S(12,dpi),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
    g_hpTitleFont=CreateFontW(-S(14,dpi),0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
    g_hpHeroFont=CreateFontW(-S(20,dpi),0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
    HWND controls[]={g_hpSearch,g_hpCategory,g_hpFilter,g_hpList,g_hpSourceLine,g_hpLocalLine};
    for (size_t i=0;i<sizeof(controls)/sizeof(controls[0]);i++) if (controls[i]) SendMessageW(controls[i],WM_SETFONT,(WPARAM)g_hpFont,TRUE);
    for (int i=0;i<12;i++) if (g_hpButtons[i]) SendMessageW(g_hpButtons[i],WM_SETFONT,(WPARAM)g_hpFont,TRUE);
    if (g_hpList) SendMessageW(g_hpList,LB_SETITEMHEIGHT,0,S(82,dpi));
    for (int i=0;i<3;i++) if (previous[i]) DeleteObject(previous[i]);
}
static void HpLayout(HWND hwnd) {
    RECT r; GetClientRect(hwnd,&r); int dpi=GetWinDpi(hwnd), w=r.right, h=r.bottom;
#define HP_POS(control,x,y,width,height) MoveWindow((control),S((x),dpi),S((y),dpi),S((width),dpi),S((height),dpi),TRUE)
    int logicalW=MulDiv(w,96,dpi), logicalH=MulDiv(h,96,dpi);
    HP_POS(g_hpButtons[0],20,54,100,34); HP_POS(g_hpButtons[1],128,54,124,34); HP_POS(g_hpButtons[2],260,54,142,34);
    HP_POS(g_hpButtons[3],logicalW-112,54,92,34);
    BOOL plan=g_hpPage==1, request=g_hpPage==2;
    int searchW=(logicalW-56)*44/100;
    HP_POS(g_hpSearch,20,104,searchW,30);
    HP_POS(g_hpCategory,28+searchW,104,logicalW-searchW-(plan ? 252:48),240);
    HP_POS(g_hpFilter,logicalW-216,104,196,240);
    HP_POS(g_hpSourceLine,20,request ? 101:143,logicalW-40,22);
    int top=request ? 135:174, bottom=logicalH-(plan ? 112:64);
    int leftWidth=logicalW*34/100;
    HP_POS(g_hpList,20,top,leftWidth,bottom-top);
    HP_POS(g_hpDetail,request ? 20:leftWidth+32,top,request ? logicalW-40:logicalW-leftWidth-52,bottom-top);
    for (int i=0;i<3;i++) ShowWindow(i==0 ? g_hpSearch:i==1 ? g_hpCategory:g_hpFilter,(!request && (i!=2 || plan)) ? SW_SHOW:SW_HIDE);
    ShowWindow(g_hpList,request ? SW_HIDE:SW_SHOW);
    int x=20; const int widths[7]={88,96,68,92,106,106,96};
    for (int i=4;i<=10;i++) { HP_POS(g_hpButtons[i],x,logicalH-98,widths[i-4],30); x+=widths[i-4]+8; ShowWindow(g_hpButtons[i],plan ? SW_SHOW:SW_HIDE); }
    HP_POS(g_hpButtons[11],logicalW-140,logicalH-52,120,30);
    ShowWindow(g_hpButtons[11],g_hpPage ? SW_SHOW:SW_HIDE);
    HP_POS(g_hpLocalLine,20,logicalH-52,logicalW-(g_hpPage ? 180:40),36);
#undef HP_POS
}
static void HpSourceLabel(void) {
    if (!g_hpWindow) return;
    BOOL online; wchar_t notice[128];
    EnterCriticalSection(&g_cs); online=g_hpOnline; wcsncpy(notice,g_hpNotice,127); notice[127]=0; LeaveCriticalSection(&g_cs);
    wchar_t line[512], date[48], branch[64];
    if (g_hpView) {
        HpTimeLabel(g_hpView->published,date,48); HpWide(g_hpView->branch,branch,64);
        _snwprintf(line,512,L"%s%s  \x00b7  %s  \x00b7  %s",HpCheckpointOld(g_hpView,HpNow()) ? L"Checkpoint old - ":L"",notice,date,branch);
    } else _snwprintf(line,512,L"%s - no request progress is inferred",notice);
    line[511]=0; SetWindowTextW(g_hpSourceLine,line);
    (void)online;
    SetWindowTextW(g_hpLocalLine,g_hpLocalNotice);
}
static void HpBuildCategories(void) {
    int old=(int)SendMessageW(g_hpCategory,CB_GETCURSEL,0,0); char previous[64]="";
    if (old>0 && old<=HP_MAX_CHANGES) strcpy(previous,g_hpCategories[old]);
    SendMessageW(g_hpCategory,CB_RESETCONTENT,0,0); memset(g_hpCategories,0,sizeof(g_hpCategories));
    SendMessageW(g_hpCategory,CB_ADDSTRING,0,(LPARAM)(g_hpPage==0 ? L"All apps":L"All categories"));
    int count=1;
    int total=g_hpView ? (g_hpPage==0 ? g_hpView->changeCount:g_hpView->taskCount):0;
    for (int i=0;i<total;i++) {
        const char *value=g_hpPage==0 ? g_hpView->changes[i].app:g_hpView->tasks[i].category;
        BOOL found=FALSE; for (int j=1;j<count;j++) if (!strcmp(g_hpCategories[j],value)) found=TRUE;
        if (!found && count<=HP_MAX_CHANGES) strcpy(g_hpCategories[count++],value);
    }
    if (g_hpPage==1) strcpy(g_hpCategories[count++],"Local drafts");
    for (int i=1;i<count;i++) for (int j=i+1;j<count;j++) if (strcmp(g_hpCategories[i],g_hpCategories[j])>0) {
        char swap[64]; strcpy(swap,g_hpCategories[i]); strcpy(g_hpCategories[i],g_hpCategories[j]); strcpy(g_hpCategories[j],swap);
    }
    int select=0;
    for (int i=1;i<count;i++) { wchar_t value[64]; HpWide(g_hpCategories[i],value,64); SendMessageW(g_hpCategory,CB_ADDSTRING,0,(LPARAM)value); if (!strcmp(previous,g_hpCategories[i])) select=i; }
    SendMessageW(g_hpCategory,CB_SETCURSEL,select,0);
}
static void HpUpdateButtons(void) {
    const HpTask *t=HpSelectedTask();
    HpPreference *pref=t ? HpPref(&g_hpLocal,t->id,0,0):NULL;
    SetWindowTextW(g_hpButtons[6],pref && pref->pinned ? L"Unpin":L"Pin");
    for (int i=4;i<=6;i++) EnableWindow(g_hpButtons[i],g_hpLocalWritable && t!=NULL);
    EnableWindow(g_hpButtons[7],g_hpLocalWritable && g_hpLocal.draftCount<HP_MAX_DRAFTS);
    EnableWindow(g_hpButtons[8],g_hpLocalWritable && HpDraftSelected());
    EnableWindow(g_hpButtons[9],g_hpLocalWritable && HpDraftSelected());
    EnableWindow(g_hpButtons[10],g_hpLocalWritable && g_hpLocal.count>0);
    EnableWindow(g_hpButtons[11],g_hpPage==2 ? g_hpView!=NULL:t!=NULL);
}
static BOOL HpReleaseVisible(int index, const char *category, const char *query) {
    const HpRelease *r=&g_hpView->releases[index];
    BOOL app=FALSE, match=HpContains(r->title,query) || HpContains(r->version,query) || HpContains(r->date,query);
    for (int i=0;i<g_hpView->changeCount;i++) {
        const HpChange *c=&g_hpView->changes[i];
        if (!strcmp(c->release,r->id) && (!*category || !strcmp(c->app,category))) {
            app=TRUE; if (HpContains(c->text,query) || HpContains(c->app,query)) match=TRUE;
        }
    }
    return app && match;
}
static void HpBuildRows(BOOL preserve) {
    char selected[HP_ID]=""; int row=HpSelectedRow();
    if (preserve && row>=0) {
        if (g_hpPage==0 && g_hpView && g_hpRows[row]<g_hpView->releaseCount) strcpy(selected,g_hpView->releases[g_hpRows[row]].id);
        else if (g_hpPage==1 && HpSelectedTask()) strcpy(selected,HpSelectedTask()->id);
    }
    wchar_t search[192]; char query[768]="";
    GetWindowTextW(g_hpSearch,search,192); HpNarrow(search,query,sizeof(query));
    int categoryIndex=(int)SendMessageW(g_hpCategory,CB_GETCURSEL,0,0);
    const char *category=categoryIndex>0 && categoryIndex<=HP_MAX_CHANGES ? g_hpCategories[categoryIndex]:"";
    int filter=(int)SendMessageW(g_hpFilter,CB_GETCURSEL,0,0); if (filter<0) filter=0;
    g_hpRowCount=0;
    if (g_hpPage==0 && g_hpView) {
        for (int i=0;i<g_hpView->releaseCount;i++) if (HpReleaseVisible(i,category,query)) g_hpRows[g_hpRowCount++]=i;
    } else if (g_hpPage==1) {
        if (g_hpView) for (int i=0;i<g_hpView->taskCount;i++) if (HpTaskMatches(&g_hpView->tasks[i],query,category,filter)) g_hpRows[g_hpRowCount++]=i;
        for (int i=0;i<g_hpLocal.draftCount;i++) {
            HpTask *t=&g_hpDraftTasks[i]; memset(t,0,sizeof(*t));
            strcpy(t->id,g_hpLocal.drafts[i].id); strcpy(t->title,g_hpLocal.drafts[i].title);
            strcpy(t->category,"Local drafts"); strcpy(t->state,"queued"); strcpy(t->stage,"Local only - not sent, approved or started");
            t->percent=-1; t->categoryOrder=100000; t->order=80000+(int)(strtoul(t->id+6,NULL,10)%20000);
            strcpy(t->last,"Saved as a local draft on this PC. No remote request has been submitted.");
            strcpy(t->next,"Use Copy request, review the text and paste it into Arena. A local draft does not start a new turn.");
            if ((filter==0 || filter==1 || filter==6) && (!*category || !strcmp(category,t->category)) &&
                (HpContains(t->title,query) || HpContains(t->id,query) || HpContains(t->category,query))) g_hpRows[g_hpRowCount++]=-i-1;
        }
        for (int i=0;i<g_hpRowCount;i++) for (int j=i+1;j<g_hpRowCount;j++)
            if (HpCompare(HpViewTask(g_hpRows[i]),HpViewTask(g_hpRows[j]),&g_hpLocal)>0) { int swap=g_hpRows[i]; g_hpRows[i]=g_hpRows[j]; g_hpRows[j]=swap; }
    }
    SendMessageW(g_hpList,WM_SETREDRAW,FALSE,0); SendMessageW(g_hpList,LB_RESETCONTENT,0,0);
    int selection=0;
    for (int i=0;i<g_hpRowCount;i++) {
        wchar_t title[HP_TITLE], line[512]; const char *id;
        if (g_hpPage==0) {
            const HpRelease *r=&g_hpView->releases[g_hpRows[i]]; id=r->id; HpWide(r->title,title,HP_TITLE);
            _snwprintf(line,512,L"%s - %s - %s - %s",HpW(r->date),HpW(r->version),title,HpW(r->state));
        } else {
            const HpTask *t=HpViewTask(g_hpRows[i]); id=t->id; HpWide(t->title,title,HP_TITLE);
            _snwprintf(line,512,L"%s - %s - %s - %s",HpW(t->category),title,HpW(t->id),HpStateLabel(t->state));
        }
        SendMessageW(g_hpList,LB_ADDSTRING,0,(LPARAM)line);
        if (!strcmp(selected,id)) selection=i;
    }
    if (g_hpRowCount) SendMessageW(g_hpList,LB_SETCURSEL,selection,0);
    SendMessageW(g_hpList,WM_SETREDRAW,TRUE,0); InvalidateRect(g_hpList,NULL,FALSE);
    g_hpDetailScroll=0; HpUpdateButtons(); InvalidateRect(g_hpDetail,NULL,FALSE);
}
static void HubProjectWindowRefresh(void) {
    if (!g_hpWindow) return;
    BOOL online; wchar_t notice[128]; HpFeed *snapshot=HpSnapshot(&online,notice); (void)online;
    BOOL same=g_hpView && snapshot && !strcmp(g_hpView->branch,snapshot->branch) && g_hpView->revision==snapshot->revision;
    if (!same) {
        /* Preserve selection by stable ID before replacing its backing model. */
        char selected[HP_ID]=""; int row=HpSelectedRow();
        if (row>=0 && g_hpView) {
            if (g_hpPage==0 && g_hpRows[row]<g_hpView->releaseCount) strcpy(selected,g_hpView->releases[g_hpRows[row]].id);
            if (g_hpPage==1 && HpSelectedTask()) strcpy(selected,HpSelectedTask()->id);
        }
        free(g_hpView); g_hpView=snapshot; snapshot=NULL;
        char branch[64];
        EnterCriticalSection(&g_cs); memcpy(branch,g_hpBranch,64); LeaveCriticalSection(&g_cs);
        if (strcmp(g_hpLocal.branch,branch)) {
            g_hpLocalWritable=HpLocalLoad(branch,&g_hpLocal);
            wcscpy(g_hpLocalNotice,g_hpLocalWritable ? L"Local order/pins/drafts do not change published approval or completion.":L"Local file is invalid or unsupported; edits disabled to preserve it.");
        }
        g_hpRebuilding=TRUE; HpBuildCategories(); HpBuildRows(FALSE); g_hpRebuilding=FALSE;
        for (int i=0;i<g_hpRowCount;i++) {
            const char *id=g_hpPage==0 ? g_hpView->releases[g_hpRows[i]].id:HpViewTask(g_hpRows[i])->id;
            if (!strcmp(id,selected)) { SendMessageW(g_hpList,LB_SETCURSEL,i,0); break; }
        }
        HpUpdateButtons();
    }
    free(snapshot); HpSourceLabel(); InvalidateRect(g_hpDetail,NULL,FALSE);
}
static void HpSetPage(int page) {
    g_hpRebuilding=TRUE; g_hpPage=page;
    SetWindowTextW(g_hpSearch,L""); SendMessageW(g_hpFilter,CB_SETCURSEL,0,0); SendMessageW(g_hpCategory,CB_SETCURSEL,0,0);
    HpBuildCategories(); HpBuildRows(FALSE); HpLayout(g_hpWindow);
    wcscpy(g_hpLocalNotice,page==0 ? L"Curated verified history; source-only and planned entries are not app releases.":page==2 ? L"Published checkpoints only; no internal reasoning or live Arena telemetry.":g_hpLocalWritable ? L"Reorder within a category/pin group. Drafts are local only; Copy request to send yourself.":L"Local file is invalid or unsupported; edits disabled to preserve it.");
    HpSourceLabel(); g_hpRebuilding=FALSE;
    InvalidateRect(g_hpWindow,NULL,FALSE);
}
static void HpDetailText(HDC dc, int x, int *y, int width, const wchar_t *text, HFONT font, COLORREF color, int gap, int dpi) {
    SelectObject(dc,font); SetTextColor(dc,color);
    RECT r={x,*y,x+width,*y}; DrawTextW(dc,text,-1,&r,DT_WORDBREAK|DT_CALCRECT|DT_NOPREFIX);
    if (r.bottom==r.top) r.bottom+=S(18,dpi);
    DrawTextW(dc,text,-1,&r,DT_WORDBREAK|DT_NOPREFIX); *y=r.bottom+S(gap,dpi);
}
static void HpDetailUtf8(HDC dc, int x, int *y, int width, const char *text, HFONT font, COLORREF color, int gap, int dpi) {
    wchar_t wide[HP_TEXT]; HpWide(text,wide,HP_TEXT); HpDetailText(dc,x,y,width,wide,font,color,gap,dpi);
}
static void HpDetailPaint(HWND hwnd, HDC target) {
    RECT client; GetClientRect(hwnd,&client); int w=client.right, h=client.bottom, dpi=GetWinDpi(g_hpWindow);
    if (w<=0 || h<=0) return;
    HDC dc=CreateCompatibleDC(target); BITMAPINFO info; memset(&info,0,sizeof(info));
    info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER); info.bmiHeader.biWidth=w; info.bmiHeader.biHeight=-h;
    info.bmiHeader.biPlanes=1; info.bmiHeader.biBitCount=32; info.bmiHeader.biCompression=BI_RGB;
    uint32_t *pixels=NULL; HBITMAP bitmap=CreateDIBSection(target,&info,DIB_RGB_COLORS,(void **)&pixels,NULL,0);
    if (!dc || !bitmap || !pixels) { if (bitmap) DeleteObject(bitmap); if (dc) DeleteDC(dc); return; }
    HGDIOBJ old=SelectObject(dc,bitmap); SetBkMode(dc,TRANSPARENT);
    FillCanvasRect(pixels,w,h,0,0,w,h,COL_BG);
    SmoothRoundRect(pixels,w,h,&client,(float)S(14,dpi),COL_CARD_BG,COL_CARD_BORDER,0,h);
    int saved=SaveDC(dc); IntersectClipRect(dc,S(4,dpi),S(8,dpi),w-S(4,dpi),h-S(8,dpi));
    SetViewportOrgEx(dc,0,-g_hpDetailScroll,NULL);
    int x=S(18,dpi), y=S(16,dpi), width=w-S(36,dpi); wchar_t line[1024];
    int row=HpSelectedRow();
    if (g_hpPage==2 && g_hpView) {
        const HpRequest *r=&g_hpView->request;
        HpDetailUtf8(dc,x,&y,width,r->title,g_hpHeroFont,COL_TEXT_PRIMARY,10,dpi);
        _snwprintf(line,1024,L"%s - %s - approximately %d%%",HpStageLabel(r->stage),HpStateLabel(r->state),r->percent);
        HpDetailText(dc,x,&y,width,line,g_hpTitleFont,HpStateColor(r->state),12,dpi);
        HpTimeLabel(r->updated,line,1024); HpDetailText(dc,x,&y,width,line,g_hpFont,COL_TEXT_SECONDARY,14,dpi);
        for (int i=0;i<g_hpView->stepCount;i++) {
            const HpStep *s=&g_hpView->steps[i];
            _snwprintf(line,1024,L"%s  %s",!strcmp(s->state,"done") ? L"\x2713":!strcmp(s->state,"active") ? L"\x25cf":!strcmp(s->state,"blocked") ? L"!":L"\x25cb",HpW(s->label));
            HpDetailText(dc,x,&y,width,line,g_hpFont,HpStateColor(s->state),8,dpi);
        }
        HpDetailText(dc,x,&y,width,L"Last action",g_hpTitleFont,COL_SKY,7,dpi);
        HpDetailUtf8(dc,x,&y,width,r->last,g_hpFont,COL_TEXT_PRIMARY,16,dpi);
        HpDetailText(dc,x,&y,width,L"Next action",g_hpTitleFont,COL_SKY,7,dpi);
        HpDetailUtf8(dc,x,&y,width,r->next,g_hpFont,COL_TEXT_PRIMARY,16,dpi);
        HpDetailText(dc,x,&y,width,L"A checkpoint is a deliberate public summary, not an ETA. A completed software stage is not owner, hardware or native acceptance.",g_hpFont,COL_TEXT_SECONDARY,8,dpi);
    } else if (g_hpPage==0 && row>=0 && g_hpView) {
        const HpRelease *r=&g_hpView->releases[g_hpRows[row]];
        HpDetailUtf8(dc,x,&y,width,r->title,g_hpHeroFont,COL_TEXT_PRIMARY,8,dpi);
        _snwprintf(line,1024,L"%s  \x00b7  %s  \x00b7  %s",HpW(r->version),HpW(r->date),HpW(r->state));
        HpDetailText(dc,x,&y,width,line,g_hpFont,strcmp(r->state,"released") ? COL_AMBER:COL_TEXT_SECONDARY,18,dpi);
        int ci=(int)SendMessageW(g_hpCategory,CB_GETCURSEL,0,0); const char *app=ci>0 ? g_hpCategories[ci]:"";
        const char *kinds[3]={"added","changed","fixed"}; const wchar_t *labels[3]={L"+  Added",L"\x21bb  Changed",L"\x2713  Fixed"};
        const COLORREF colors[3]={COL_MINT,COL_SKY,COL_AMBER};
        for (int kind=0;kind<3;kind++) {
            BOOL heading=FALSE;
            for (int i=0;i<g_hpView->changeCount;i++) {
                const HpChange *c=&g_hpView->changes[i];
                if (strcmp(c->release,r->id) || strcmp(c->kind,kinds[kind]) || (*app && strcmp(c->app,app))) continue;
                if (!heading) { HpDetailText(dc,x,&y,width,labels[kind],g_hpTitleFont,colors[kind],8,dpi); heading=TRUE; }
                _snwprintf(line,1024,L"\x2022  %s - %s",HpW(c->app),HpW(c->text));
                HpDetailText(dc,x+S(4,dpi),&y,width-S(4,dpi),line,g_hpFont,COL_TEXT_PRIMARY,10,dpi);
            }
            if (heading) y+=S(6,dpi);
        }
    } else if (g_hpPage==1 && row>=0 && HpSelectedTask()) {
        const HpTask *t=HpSelectedTask();
        HpDetailUtf8(dc,x,&y,width,t->title,g_hpHeroFont,COL_TEXT_PRIMARY,10,dpi);
        _snwprintf(line,1024,L"%s  \x00b7  %s",HpW(t->id),HpW(t->category)); HpDetailText(dc,x,&y,width,line,g_hpFont,COL_TEXT_SECONDARY,8,dpi);
        _snwprintf(line,1024,L"%s  \x00b7  %s",HpDraftSelected() ? L"Local draft - not sent":HpStateLabel(t->state),HpW(t->stage));
        HpDetailText(dc,x,&y,width,line,g_hpTitleFont,HpStateColor(t->state),14,dpi);
        if (t->percent>=0) { _snwprintf(line,1024,L"Approximately %d%% of this software checkpoint; not an acceptance percentage.",t->percent); HpDetailText(dc,x,&y,width,line,g_hpFont,COL_TEXT_SECONDARY,14,dpi); }
        HpDetailText(dc,x,&y,width,L"Last action",g_hpTitleFont,COL_SKY,7,dpi);
        HpDetailUtf8(dc,x,&y,width,t->last,g_hpFont,COL_TEXT_PRIMARY,16,dpi);
        HpDetailText(dc,x,&y,width,L"Next action",g_hpTitleFont,COL_SKY,7,dpi);
        HpDetailUtf8(dc,x,&y,width,t->next,g_hpFont,COL_TEXT_PRIMARY,16,dpi);
        HpDetailText(dc,x,&y,width,L"Local order and pins do not reprioritize the shared queue. Published completion/verification states are maintained with the master plan, not edited here.",g_hpFont,COL_TEXT_SECONDARY,12,dpi);
    } else HpDetailText(dc,x,&y,width,g_hpPage==2 ? L"No request snapshot for this branch. Checkpoints appear only after deliberate publication.":L"No matching items. Try clearing search or choosing another filter.",g_hpTitleFont,COL_TEXT_SECONDARY,12,dpi);
    g_hpDetailHeight=y+S(16,dpi);
    RestoreDC(dc,saved); BitBlt(target,0,0,w,h,dc,0,0,SRCCOPY);
    SelectObject(dc,old); DeleteObject(bitmap); DeleteDC(dc);
    SCROLLINFO scroll={sizeof(scroll),SIF_RANGE|SIF_PAGE|SIF_POS,0,g_hpDetailHeight-1,(UINT)h,g_hpDetailScroll,0};
    SetScrollInfo(hwnd,SB_VERT,&scroll,TRUE);
    int max=g_hpDetailHeight-h; if (max<0) max=0;
    if (g_hpDetailScroll>max) { g_hpDetailScroll=max; InvalidateRect(hwnd,NULL,FALSE); }
}
static LRESULT CALLBACK HpDetailProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg==WM_GETDLGCODE) return DLGC_WANTARROWS;
    if (msg==WM_ERASEBKGND) return 1;
    if (msg==WM_PAINT) { PAINTSTRUCT p; HDC dc=BeginPaint(hwnd,&p); HpDetailPaint(hwnd,dc); EndPaint(hwnd,&p); return 0; }
    if (msg==WM_MOUSEWHEEL || msg==WM_VSCROLL || msg==WM_KEYDOWN) {
        RECT r; GetClientRect(hwnd,&r); int step=S(36,GetWinDpi(g_hpWindow));
        int move=0; SCROLLINFO s={sizeof(s),SIF_TRACKPOS,0,0,0,0,0}; GetScrollInfo(hwnd,SB_VERT,&s);
        if (msg==WM_MOUSEWHEEL) move=GET_WHEEL_DELTA_WPARAM(wp)>0 ? -step:step;
        else if ((msg==WM_KEYDOWN && wp==VK_UP) || (msg==WM_VSCROLL && LOWORD(wp)==SB_LINEUP)) move=-step;
        else if ((msg==WM_KEYDOWN && wp==VK_DOWN) || (msg==WM_VSCROLL && LOWORD(wp)==SB_LINEDOWN)) move=step;
        else if ((msg==WM_KEYDOWN && wp==VK_PRIOR) || (msg==WM_VSCROLL && LOWORD(wp)==SB_PAGEUP)) move=-r.bottom;
        else if ((msg==WM_KEYDOWN && wp==VK_NEXT) || (msg==WM_VSCROLL && LOWORD(wp)==SB_PAGEDOWN)) move=r.bottom;
        else if (msg==WM_VSCROLL && (LOWORD(wp)==SB_THUMBTRACK || LOWORD(wp)==SB_THUMBPOSITION)) g_hpDetailScroll=s.nTrackPos;
        else if (msg==WM_KEYDOWN && wp==VK_HOME) g_hpDetailScroll=0;
        else if (msg==WM_KEYDOWN && wp==VK_END) g_hpDetailScroll=g_hpDetailHeight;
        else return DefWindowProcW(hwnd,msg,wp,lp);
        g_hpDetailScroll+=move; int max=g_hpDetailHeight-r.bottom; if (max<0) max=0;
        if (g_hpDetailScroll<0) g_hpDetailScroll=0;
        if (g_hpDetailScroll>max) g_hpDetailScroll=max;
        InvalidateRect(hwnd,NULL,FALSE); return 0;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}
static void HpDrawButton(const DRAWITEMSTRUCT *item) {
    RECT r=item->rcItem; int w=r.right-r.left,h=r.bottom-r.top,dpi=GetWinDpi(g_hpWindow);
    if (w<=0 || h<=0) return;
    BITMAPINFO info; memset(&info,0,sizeof(info)); info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth=w; info.bmiHeader.biHeight=-h; info.bmiHeader.biPlanes=1; info.bmiHeader.biBitCount=32; info.bmiHeader.biCompression=BI_RGB;
    uint32_t *pixels=NULL; HBITMAP bitmap=CreateDIBSection(item->hDC,&info,DIB_RGB_COLORS,(void **)&pixels,NULL,0);
    HDC dc=CreateCompatibleDC(item->hDC); if (!bitmap || !dc || !pixels) { if (bitmap) DeleteObject(bitmap); if (dc) DeleteDC(dc); return; }
    HGDIOBJ old=SelectObject(dc,bitmap); RECT box={0,0,w,h};
    BOOL active=(item->CtlID==HP_TAB_UPDATES && g_hpPage==0)||(item->CtlID==HP_TAB_PLAN && g_hpPage==1)||(item->CtlID==HP_TAB_REQUEST && g_hpPage==2);
    COLORREF fill=active ? COL_SKY_BG:(item->itemState&ODS_SELECTED) ? COL_BTN_HOVER:COL_BTN_BG;
    FillCanvasRect(pixels,w,h,0,0,w,h,COL_BG);
    SmoothRoundRect(pixels,w,h,&box,(float)S(9,dpi),fill,active ? COL_SKY:(item->itemState&ODS_FOCUS) ? COL_HOVER_BORDER:COL_BTN_BORDER,0,h);
    wchar_t text[128]; GetWindowTextW(item->hwndItem,text,128); SetBkMode(dc,TRANSPARENT); SelectObject(dc,g_hpFont);
    SetTextColor(dc,(item->itemState&ODS_DISABLED) ? COL_TEXT_MUTED:active ? COL_SKY:COL_TEXT_PRIMARY);
    DrawTextW(dc,text,-1,&box,DT_SINGLELINE|DT_CENTER|DT_VCENTER|DT_NOPREFIX);
    BitBlt(item->hDC,r.left,r.top,w,h,dc,0,0,SRCCOPY); SelectObject(dc,old); DeleteObject(bitmap); DeleteDC(dc);
}
static void HpDrawList(const DRAWITEMSTRUCT *item) {
    if (item->itemID==(UINT)-1 || item->itemID>=(UINT)g_hpRowCount) return;
    int w=item->rcItem.right-item->rcItem.left, h=item->rcItem.bottom-item->rcItem.top;
    int dpi=GetWinDpi(g_hpWindow); BOOL selected=item->itemState&ODS_SELECTED;
    if (w<=0 || h<=0) return;
    BITMAPINFO info; memset(&info,0,sizeof(info)); info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth=w; info.bmiHeader.biHeight=-h; info.bmiHeader.biPlanes=1; info.bmiHeader.biBitCount=32; info.bmiHeader.biCompression=BI_RGB;
    uint32_t *pixels=NULL; HBITMAP bitmap=CreateDIBSection(item->hDC,&info,DIB_RGB_COLORS,(void **)&pixels,NULL,0);
    HDC dc=CreateCompatibleDC(item->hDC);
    if (!bitmap || !dc || !pixels) { if (bitmap) DeleteObject(bitmap); if (dc) DeleteDC(dc); return; }
    HGDIOBJ previous=SelectObject(dc,bitmap); RECT r={0,0,w,h};
    FillCanvasRect(pixels,w,h,0,0,w,h,COL_BG);
    RECT surface={S(3,dpi),S(3,dpi),w-S(3,dpi),h-S(3,dpi)};
    SmoothRoundRect(pixels,w,h,&surface,(float)S(14,dpi),selected ? COL_BTN_HOVER:COL_BG,selected ? COL_HOVER_BORDER:COL_BG,0,h);
    RECT text={r.left+S(12,dpi),r.top+S(7,dpi),r.right-S(8,dpi),r.top+S(25,dpi)};
    SetBkMode(dc,TRANSPARENT); wchar_t line[512];
    if (g_hpPage==0 && g_hpView) {
        const HpRelease *release=&g_hpView->releases[g_hpRows[item->itemID]];
        _snwprintf(line,512,L"%s  \x00b7  %s",HpW(release->date),HpW(release->state));
        SelectObject(dc,g_hpFont); SetTextColor(dc,strcmp(release->state,"released") ? COL_AMBER:COL_TEXT_SECONDARY);
        DrawTextW(dc,line,-1,&text,DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
        text.top+=S(22,dpi); text.bottom+=S(22,dpi); HpWide(release->version,line,512); SelectObject(dc,g_hpTitleFont); SetTextColor(dc,COL_TEXT_PRIMARY);
        DrawTextW(dc,line,-1,&text,DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
        int counts[3]={0}; const char *kinds[]={"added","changed","fixed"};
        int app=(int)SendMessageW(g_hpCategory,CB_GETCURSEL,0,0);
        for (int i=0;i<g_hpView->changeCount;i++) { const HpChange *c=&g_hpView->changes[i]; if (!strcmp(c->release,release->id) && (app<=0 || !strcmp(c->app,g_hpCategories[app]))) for (int k=0;k<3;k++) if (!strcmp(c->kind,kinds[k])) counts[k]++; }
        text.top+=S(23,dpi); text.bottom+=S(23,dpi); SelectObject(dc,g_hpFont);
        const COLORREF colors[]={COL_MINT,COL_SKY,COL_AMBER};
        for (int k=0;k<3;k++) { RECT count=text; count.left+=S(k*76,dpi); count.right=count.left+S(74,dpi); _snwprintf(line,512,L"%s %d",k==0 ? L"+":k==1 ? L"\x21bb":L"\x2713",counts[k]); SetTextColor(dc,colors[k]); DrawTextW(dc,line,-1,&count,DT_SINGLELINE|DT_NOPREFIX); }
    } else {
        const HpTask *t=HpViewTask(g_hpRows[item->itemID]); if (!t) goto finished;
        HpPreference *pref=HpPref(&g_hpLocal,t->id,0,0);
        _snwprintf(line,512,L"%s%s",pref && pref->pinned ? L"\x2605  ":L"",HpW(t->category));
        SelectObject(dc,g_hpFont); SetTextColor(dc,COL_TEXT_SECONDARY); DrawTextW(dc,line,-1,&text,DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
        text.top+=S(22,dpi); text.bottom+=S(22,dpi); HpWide(t->title,line,512); SelectObject(dc,g_hpTitleFont); SetTextColor(dc,COL_TEXT_PRIMARY);
        DrawTextW(dc,line,-1,&text,DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
        text.top+=S(23,dpi); text.bottom+=S(23,dpi); SelectObject(dc,g_hpFont); SetTextColor(dc,HpStateColor(t->state));
        if (t->percent>=0) _snwprintf(line,512,L"%s  \x00b7  %s  \x00b7  ~%d%%",HpW(t->id),HpStateLabel(t->state),t->percent);
        else _snwprintf(line,512,L"%s  \x00b7  %s",HpW(t->id),!strncmp(t->id,"local-",6) ? L"Local draft - not sent":HpStateLabel(t->state));
        DrawTextW(dc,line,-1,&text,DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
    }
    if (item->itemState&ODS_FOCUS) { RECT focus=r; InflateRect(&focus,-S(5,dpi),-S(5,dpi)); DrawFocusRect(dc,&focus); }
finished:
    BitBlt(item->hDC,item->rcItem.left,item->rcItem.top,w,h,dc,0,0,SRCCOPY);
    SelectObject(dc,previous); DeleteObject(bitmap); DeleteDC(dc);
}
static BOOL HpCommitLocal(const HpLocal *candidate) {
    /* A modal draft/confirmation can pump a newer branch selection. Bind the
       edit to the branch on which it began, not whichever view is now open. */
    EnterCriticalSection(&g_cs);
    BOOL current=!strcmp(candidate->branch,g_hpBranch) && HpBranchMatchesLocked();
    LeaveCriticalSection(&g_cs);
    if (!current || strcmp(candidate->branch,g_hpLocal.branch)) {
        wcscpy(g_hpLocalNotice,L"Branch changed while editing. No local edit was applied; reopen the item."); HpSourceLabel(); return FALSE;
    }
    /* Disk first; failures never masquerade as persisted edits. */
    if (!g_hpLocalWritable || !HpLocalSave(candidate)) {
        wcscpy(g_hpLocalNotice,L"Could not save local changes. The previous order/drafts were kept."); HpSourceLabel(); return FALSE;
    }
    EnterCriticalSection(&g_cs);
    current=!strcmp(candidate->branch,g_hpBranch) && HpBranchMatchesLocked();
    LeaveCriticalSection(&g_cs);
    if (!current) {
        wcscpy(g_hpLocalNotice,L"Branch changed during save. The edit belongs only to the previous branch."); HpSourceLabel(); return FALSE;
    }
    g_hpLocal=*candidate; wcscpy(g_hpLocalNotice,L"Saved on this PC only. Shared queue, approval and completion are unchanged.");
    HpBuildRows(TRUE); HpSourceLabel(); return TRUE;
}
static void HpCopyRequest(void) {
    wchar_t text[4096]; const HpTask *task=HpSelectedTask();
    if (g_hpPage==2 && g_hpView) {
        const HpRequest *r=&g_hpView->request;
        _snwprintf(text,4096,L"Project request: %s\r\n%s\r\nCheckpoint: %s, %s, approximately %d%%\r\nLast action: %s\r\nNext action: %s\r\n",HpW(r->id),HpW(r->title),HpStageLabel(r->stage),HpStateLabel(r->state),r->percent,HpW(r->last),HpW(r->next));
    } else if (task) {
        if (HpDraftSelected()) _snwprintf(text,4096,L"Please review this local Hub draft for our project plan:\r\n\r\n%s\r\n\r\nAdding the draft did not send a request, approve implementation or start work. Please confirm its scope and priority before starting.\r\n",HpW(task->title));
        else _snwprintf(text,4096,L"Project plan item: %s - %s\r\nPublished stage: %s (%s)\r\nLast action: %s\r\nNext action: %s\r\n",HpW(task->id),HpW(task->title),HpW(task->stage),HpStateLabel(task->state),HpW(task->last),HpW(task->next));
    } else return;
    text[4095]=0; size_t bytes=(wcslen(text)+1)*sizeof(wchar_t); HGLOBAL memory=GlobalAlloc(GMEM_MOVEABLE,bytes);
    BOOL ok=FALSE;
    if (memory) {
        void *buffer=GlobalLock(memory);
        if (buffer) { memcpy(buffer,text,bytes); GlobalUnlock(memory);
            if (OpenClipboard(g_hpWindow)) { if (EmptyClipboard() && SetClipboardData(CF_UNICODETEXT,memory)) { ok=TRUE; memory=NULL; } CloseClipboard(); }
        }
        if (memory) GlobalFree(memory);
    }
    wcscpy(g_hpLocalNotice,ok ? L"Copied for you to review and paste into Arena. Nothing was submitted automatically.":L"Clipboard unavailable. Nothing was sent; try Copy request again."); HpSourceLabel();
}
static void HpEditLocal(int id) {
    if (id==HP_COPY) { HpCopyRequest(); return; }
    if (!g_hpLocalWritable) return;
    HpLocal candidate=g_hpLocal; const HpTask *task=HpSelectedTask();
    char selectedId[HP_ID]=""; if (task) strcpy(selectedId,task->id);
    if (id==HP_ADD || (id==HP_RENAME && HpDraftSelected())) {
        wchar_t title[HP_TITLE]=L""; char utf8[HP_TITLE];
        if (id==HP_RENAME) HpWide(task->title,title,HP_TITLE);
        if (PromptTextInput(g_hpWindow,L"Local draft title (not sent or started):",title,title,HP_TITLE,FALSE,L"Save draft")!=IDOK) return;
        /* Trim surrounding spaces, never silently truncate UTF-8. */
        wchar_t *start=title; while (*start==L' ') start++;
        size_t n=wcslen(start); while (n && start[n-1]==L' ') start[--n]=0;
        if (!HpNarrow(start,utf8,sizeof(utf8)) || !*utf8 || !HpUtf8(utf8,strlen(utf8))) {
            wcscpy(g_hpLocalNotice,L"Draft title must fit 191 UTF-8 bytes and contain no control characters."); HpSourceLabel(); return;
        }
        if (id==HP_ADD) {
            if (!HpAddDraft(&candidate,utf8)) { wcscpy(g_hpLocalNotice,L"Draft limit reached; no item was added."); HpSourceLabel(); return; }
            /* New drafts remain visible even if an old search hid their title. */
            g_hpRebuilding=TRUE; SetWindowTextW(g_hpSearch,L""); SendMessageW(g_hpCategory,CB_SETCURSEL,0,0); SendMessageW(g_hpFilter,CB_SETCURSEL,6,0); g_hpRebuilding=FALSE;
        } else for (int i=0;i<candidate.draftCount;i++) if (!strcmp(candidate.drafts[i].id,selectedId)) strcpy(candidate.drafts[i].title,utf8);
    } else if (id==HP_PIN && task) {
        HpPreference *p=HpPref(&candidate,task->id,1,task->order); if (!p) return; p->pinned=!p->pinned;
    } else if ((id==HP_UP || id==HP_DOWN) && task) {
        int row=HpSelectedRow(), other=row+(id==HP_UP ? -1:1);
        if (other<0 || other>=g_hpRowCount || !HpMove(&candidate,task,HpViewTask(g_hpRows[other]))) {
            wcscpy(g_hpLocalNotice,L"Move within the same category/pin group. Filters do not change the shared queue."); HpSourceLabel(); return;
        }
    } else if (id==HP_REMOVE && HpDraftSelected()) {
        if (MessageBoxW(g_hpWindow,L"Remove this local draft? The published plan will not change.",L"Remove local draft",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES) return;
        if (!HpRemoveDraft(&candidate,selectedId)) return;
    } else if (id==HP_RESET) {
        if (MessageBoxW(g_hpWindow,L"Reset local pins and ordering to the published order? Your drafts will remain.",L"Reset local order",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES) return;
        memset(candidate.items,0,sizeof(candidate.items)); candidate.count=0;
    } else return;
    HpCommitLocal(&candidate); HpUpdateButtons();
}
static LRESULT CALLBACK HpWindowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_NCCREATE: g_hpWindow=hwnd; break;
    case WM_CREATE: {
        ApplyModernWindowFrame(hwnd); g_hpBrush=CreateSolidBrush(COL_BG); g_hpControlBrush=CreateSolidBrush(COL_BTN_BG);
        for (int i=0;i<12;i++) g_hpButtons[i]=CreateWindowExW(0,L"BUTTON",g_hpButtonLabels[i],WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,0,0,0,0,hwnd,(HMENU)(INT_PTR)g_hpButtonIds[i],g_hInst,NULL);
        g_hpSearch=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_AUTOHSCROLL,0,0,0,0,hwnd,(HMENU)HP_SEARCH,g_hInst,NULL);
        SendMessageW(g_hpSearch,EM_SETLIMITTEXT,191,0); SendMessageW(g_hpSearch,EM_SETCUEBANNER,TRUE,(LPARAM)L"Search titles, IDs or stages");
        g_hpCategory=CreateWindowExW(0,L"COMBOBOX",L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|CBS_DROPDOWNLIST|WS_VSCROLL,0,0,0,0,hwnd,(HMENU)HP_CATEGORY,g_hInst,NULL);
        g_hpFilter=CreateWindowExW(0,L"COMBOBOX",L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|CBS_DROPDOWNLIST|WS_VSCROLL,0,0,0,0,hwnd,(HMENU)HP_FILTER,g_hInst,NULL);
        const wchar_t *filters[]={L"Remaining",L"All items",L"In progress",L"Awaiting verification",L"Complete / owner good",L"Paused / parked / deferred",L"Local drafts"};
        for (int i=0;i<7;i++) SendMessageW(g_hpFilter,CB_ADDSTRING,0,(LPARAM)filters[i]);
        SendMessageW(g_hpFilter,CB_SETCURSEL,0,0);
        g_hpList=CreateWindowExW(0,L"LISTBOX",L"Project entries",WS_CHILD|WS_VISIBLE|WS_TABSTOP|WS_VSCROLL|LBS_NOTIFY|LBS_OWNERDRAWFIXED|LBS_HASSTRINGS|LBS_NOINTEGRALHEIGHT,0,0,0,0,hwnd,(HMENU)HP_LIST,g_hInst,NULL);
        g_hpDetail=CreateWindowExW(0,L"TestsHubProjectDetail",L"Selected project details",WS_CHILD|WS_VISIBLE|WS_TABSTOP|WS_VSCROLL,0,0,0,0,hwnd,(HMENU)HP_DETAIL,g_hInst,NULL);
        g_hpSourceLine=CreateWindowExW(0,L"STATIC",L"",WS_CHILD|WS_VISIBLE|SS_LEFT|SS_ENDELLIPSIS,0,0,0,0,hwnd,NULL,g_hInst,NULL);
        g_hpLocalLine=CreateWindowExW(0,L"STATIC",L"",WS_CHILD|WS_VISIBLE|SS_LEFT,0,0,0,0,hwnd,NULL,g_hInst,NULL);
        HpWindowFonts(hwnd); HubProjectWindowRefresh(); HpSetPage(g_hpPage); SetTimer(hwnd,1,30000,NULL); return 0;
    }
    case WM_GETMINMAXINFO: { MINMAXINFO *m=(MINMAXINFO *)lp; int dpi=GetWinDpi(hwnd); m->ptMinTrackSize.x=S(820,dpi); m->ptMinTrackSize.y=S(560,dpi); return 0; }
    case WM_DPICHANGED: { HpWindowFonts(hwnd); RECT *r=(RECT *)lp; SetWindowPos(hwnd,NULL,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE); HpLayout(hwnd); return 0; }
    case WM_SIZE: if (!g_hpDetail) return 0; HpLayout(hwnd); InvalidateRect(g_hpDetail,NULL,FALSE); return 0;
    case WM_TIMER: HpSourceLabel(); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT p; HDC dc=BeginPaint(hwnd,&p); RECT r; GetClientRect(hwnd,&r); FillRect(dc,&r,g_hpBrush);
        SetBkMode(dc,TRANSPARENT); SelectObject(dc,g_hpHeroFont); SetTextColor(dc,COL_TEXT_PRIMARY);
        int dpi=GetWinDpi(hwnd); RECT title={S(20,dpi),S(14,dpi),r.right-S(20,dpi),S(42,dpi)};
        DrawTextW(dc,L"Project activity",-1,&title,DT_SINGLELINE|DT_NOPREFIX); EndPaint(hwnd,&p); return 0;
    }
    case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX: case WM_CTLCOLORSTATIC: {
        SetTextColor((HDC)wp,COL_TEXT_PRIMARY); SetBkColor((HDC)wp,msg==WM_CTLCOLOREDIT ? COL_BTN_BG:COL_BG);
        return (LRESULT)(msg==WM_CTLCOLOREDIT ? g_hpControlBrush:g_hpBrush);
    }
    case WM_MEASUREITEM: { MEASUREITEMSTRUCT *item=(MEASUREITEMSTRUCT *)lp; if (item->CtlID==HP_LIST) { item->itemHeight=S(82,GetWinDpi(hwnd)); return TRUE; } break; }
    case WM_DRAWITEM: { const DRAWITEMSTRUCT *item=(const DRAWITEMSTRUCT *)lp; if (item->CtlType==ODT_BUTTON) { HpDrawButton(item); return TRUE; } if (item->CtlID==HP_LIST) { HpDrawList(item); return TRUE; } break; }
    case WM_COMMAND: {
        int id=LOWORD(wp), event=HIWORD(wp);
        if (id>=HP_TAB_UPDATES && id<=HP_TAB_REQUEST) { HpSetPage(id-HP_TAB_UPDATES); return 0; }
        if (id==HP_REFRESH) { HubProjectRefresh(); return 0; }
        if (id>=HP_UP && id<=HP_COPY) { HpEditLocal(id); return 0; }
        if (!g_hpRebuilding && ((id==HP_SEARCH && event==EN_CHANGE) || ((id==HP_CATEGORY || id==HP_FILTER) && event==CBN_SELCHANGE))) { HpBuildRows(TRUE); return 0; }
        if (id==HP_LIST && event==LBN_SELCHANGE) { g_hpDetailScroll=0; HpUpdateButtons(); InvalidateRect(g_hpDetail,NULL,FALSE); return 0; }
        if (id==IDCANCEL) { DestroyWindow(hwnd); return 0; }
        break;
    }
    case WM_CLOSE: DestroyWindow(hwnd); return 0;
    case WM_DESTROY:
        KillTimer(hwnd,1); free(g_hpView); g_hpView=NULL; g_hpRowCount=0;
        if (g_hpFont) DeleteObject(g_hpFont); if (g_hpTitleFont) DeleteObject(g_hpTitleFont); if (g_hpHeroFont) DeleteObject(g_hpHeroFont);
        g_hpFont=NULL; g_hpTitleFont=NULL; g_hpHeroFont=NULL;
        if (g_hpBrush) DeleteObject(g_hpBrush); if (g_hpControlBrush) DeleteObject(g_hpControlBrush); g_hpBrush=NULL; g_hpControlBrush=NULL;
        memset(g_hpButtons,0,sizeof(g_hpButtons)); g_hpSearch=NULL; g_hpCategory=NULL; g_hpFilter=NULL; g_hpList=NULL; g_hpDetail=NULL; g_hpSourceLine=NULL; g_hpLocalLine=NULL;
        g_hpWindow=NULL; return 0;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}
static BOOL HubProjectKey(MSG *msg) {
    if (msg->message!=WM_KEYDOWN || !g_hpWindow || (msg->hwnd!=g_hpWindow && !IsChild(g_hpWindow,msg->hwnd))) return FALSE;
    if (msg->wParam==VK_ESCAPE) { DestroyWindow(g_hpWindow); return TRUE; }
    if (g_hpPage==1 && GetFocus()==g_hpList && (GetKeyState(VK_CONTROL)&0x8000)) {
        if (msg->wParam==VK_UP || msg->wParam==VK_DOWN) { HpEditLocal(msg->wParam==VK_UP ? HP_UP:HP_DOWN); return TRUE; }
        if (msg->wParam=='C') { HpCopyRequest(); return TRUE; }
    }
    return FALSE;
}
static void HubProjectOpen(HWND owner, int page) {
    HubProjectPoll();
    if (g_hpWindow) { HubProjectWindowRefresh(); HpSetPage(page); ShowWindow(g_hpWindow,SW_RESTORE); SetForegroundWindow(g_hpWindow); return; }
    WNDCLASSEXW wc; memset(&wc,0,sizeof(wc)); wc.cbSize=sizeof(wc); wc.hInstance=g_hInst; wc.hCursor=LoadCursorW(NULL,IDC_ARROW);
    wc.lpszClassName=L"TestsHubProjectDetail"; wc.lpfnWndProc=HpDetailProc; RegisterClassExW(&wc);
    wc.lpszClassName=L"TestsHubProjectWindow"; wc.lpfnWndProc=HpWindowProc; wc.hIcon=g_appIcon; wc.hIconSm=g_appIcon; RegisterClassExW(&wc);
    int dpi=GetWinDpi(owner); g_hpPage=page; g_hpLocal.branch[0]=0;
    RECT parent; GetWindowRect(owner,&parent);
    g_hpWindow=CreateWindowExW(0,wc.lpszClassName,L"Project Hub - Updates and project plan",WS_OVERLAPPEDWINDOW,
        parent.left+S(24,dpi),parent.top+S(24,dpi),S(980,dpi),S(720,dpi),owner,NULL,g_hInst,NULL);
    if (g_hpWindow) { ShowWindow(g_hpWindow,SW_SHOWNORMAL); SetForegroundWindow(g_hpWindow); }
}
