/* Actual native child pages in one isolated root. No HubWndProc startup,
   network/feed worker, external app, receiver, device or owner configuration. */
#define wWinMain HubShellOriginalWinMain
#include "../../project-hub/src/project_hub.c"
#undef wWinMain
#define HS_CHECK(x) do { if (!(x)) { fwprintf(stderr,L"FAIL Hub shell fixture L%d: %S (Windows %lu)\n",__LINE__,#x,(unsigned long)GetLastError()); return 1; } } while (0)
static BOOL HsInside(HWND child,HWND parent) {
    RECT c,r; if (!GetWindowRect(child,&c) || !GetClientRect(parent,&r)) return FALSE;
    MapWindowPoints(NULL,parent,(POINT *)&c,2);
    return c.left>=0 && c.top>=0 && c.right<=r.right && c.bottom<=r.bottom;
}
static BOOL HsOneRoot(HWND child) {
    LONG_PTR style=GetWindowLongPtrW(child,GWL_STYLE);
    return child && GetAncestor(child,GA_ROOT)==g_hwnd && (style&WS_CHILD) && !(style&WS_CAPTION);
}
static LRESULT CALLBACK HsFixtureProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    switch (msg) {
    case WM_SIZE: HubShellLayout(hwnd); return 0;
    case WM_NOTIFY: if (HubShellNotify(lp)) return 0; break;
    case WM_DRAWITEM: if (HubShellDrawTab((const DRAWITEMSTRUCT *)lp)) return TRUE; break;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: { PAINTSTRUCT ps; HDC dc=BeginPaint(hwnd,&ps); PaintHubWindow(hwnd,dc,&ps.rcPaint); EndPaint(hwnd,&ps); return 0; }
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}
static BOOL CALLBACK HsCountTop(HWND hwnd,LPARAM data) {
    if (IsWindowVisible(hwnd) && (GetWindowLongPtrW(hwnd,GWL_STYLE)&WS_CAPTION)) (*(int *)data)++;
    return TRUE;
}
int wmain(void) {
    int scenarios=0;
    g_hInst=GetModuleHandleW(NULL); g_appIcon=LoadIconW(NULL,IDI_APPLICATION); InitializeCriticalSection(&g_cs);
    wchar_t temporary[MAX_PATH],directory[MAX_PATH],dnsDir[MAX_PATH],dnsCfg[MAX_PATH];
    HS_CHECK(GetTempPathW(MAX_PATH,temporary)>0 && GetTempFileNameW(temporary,L"hsf",0,directory));
    HS_CHECK(DeleteFileW(directory) && CreateDirectoryW(directory,NULL));
    wcscpy(g_localApp,directory); wcscpy(g_hubCfgDir,directory);
    _snwprintf(dnsDir,MAX_PATH,L"%s\\DnsPilot",directory); _snwprintf(dnsCfg,MAX_PATH,L"%s\\config.ini",dnsDir);
    HS_CHECK(CreateDirectoryW(dnsDir,NULL));
    /* Seed a disposable existing preference file. Programmatic combo/check
       selection sends no change notification and must not create/save it. */
    const char dnsSaved[]="[Pilot]\r\nAuto=1\r\nIntervalMin=60\r\n";
    HS_CHECK(WriteBinaryFileAtomic(dnsCfg,(const BYTE *)dnsSaved,(DWORD)strlen(dnsSaved)));
    HRSRC resource=FindResourceW(g_hInst,MAKEINTRESOURCEW(HP_RESOURCE),RT_RCDATA); HS_CHECK(resource);
    const char *bytes=(const char *)LockResource(LoadResource(g_hInst,resource)); DWORD length=SizeofResource(g_hInst,resource);
    HS_CHECK(bytes && length && length<=HP_MAX_BYTES);
    const char *branch=strchr(bytes,'\t'); HS_CHECK(branch); branch=strchr(branch+1,'\t'); HS_CHECK(branch);
    const char *end=strchr(branch+1,'\t'); HS_CHECK(end && end-branch-1<64);
    memcpy(g_hpBranch,branch+1,(size_t)(end-branch-1)); g_hpBranch[end-branch-1]=0; HpWide(g_hpBranch,g_activeBranch,64);
    g_hpFeed=(HpFeed *)calloc(1,sizeof(*g_hpFeed)); HS_CHECK(g_hpFeed && HpParse(bytes,length,g_hpBranch,g_hpFeed));
    WNDCLASSEXW wc; ZeroMemory(&wc,sizeof(wc)); wc.cbSize=sizeof(wc); wc.hInstance=g_hInst;
    wc.lpfnWndProc=HsFixtureProc; wc.lpszClassName=L"TestsHubSingleWindowFixture"; wc.hCursor=LoadCursorW(NULL,IDC_ARROW);
    HS_CHECK(RegisterClassExW(&wc)); g_cardCount=0;
    g_hwnd=CreateWindowExW(WS_EX_CONTROLPARENT|WS_EX_TOOLWINDOW,wc.lpszClassName,L"Isolated Hub shell fixture",
        WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,0,0,1000,820,NULL,NULL,g_hInst,NULL); HS_CHECK(g_hwnd);
    RebuildFontsAndIcons(g_hwnd); ShowWindow(g_hwnd,SW_SHOWNORMAL);
    HS_CHECK(HubShellInit(g_hwnd) && HubShellInit(g_hwnd) && g_hsPage==HS_HOME && TabCtrl_GetItemCount(g_hsTabs)==4);
    HS_CHECK(!g_hpWindow && !g_hcWindow && !g_setHwnd && !g_hpThread && !g_hcHelper); scenarios++;

    HubProjectOpen(g_hwnd,1); HWND project=g_hpWindow;
    HS_CHECK(HsOneRoot(project) && GetParent(project)==g_hsViewport && g_hpPage==1 && IsWindowVisible(project)); scenarios++;
    HpLocal draft=g_hpLocal; HS_CHECK(HpAddDraft(&draft,"Isolated shell draft - not submitted") && HpCommitLocal(&draft));
    char savedLocal[65536]; size_t savedLength=HpLocalFormat(&g_hpLocal,savedLocal,sizeof(savedLocal)); HS_CHECK(savedLength);
    wchar_t localFile[MAX_PATH]; HS_CHECK(HpWinPath(g_hpBranch,L"local",localFile)); scenarios++;

    SetWindowTextW(g_hpSearch,L"Isolated shell draft"); HS_CHECK(g_hpRowCount==1);
    int detailScroll=g_hpDetailScroll,searchRows=g_hpRowCount; HWND search=g_hpSearch;
    HS_CHECK(HubShellSelect(g_hwnd,HS_HOME) && !IsWindowVisible(project) && g_hpWindow==project && g_hpDetailScroll==detailScroll); scenarios++;
    HS_CHECK(HubShellSelect(g_hwnd,HS_PROJECTS) && g_hpWindow==project && g_hpSearch==search && g_hpRowCount==searchRows && g_hpDetailScroll==detailScroll);
    wchar_t text[128]; GetWindowTextW(search,text,128); HS_CHECK(!wcscmp(text,L"Isolated shell draft"));
    char currentLocal[65536]; size_t currentLength=HpLocalFormat(&g_hpLocal,currentLocal,sizeof(currentLocal));
    HS_CHECK(currentLength==savedLength && !memcmp(currentLocal,savedLocal,savedLength)); scenarios++;
    for (int page=0;page<3;page++) { HubProjectOpen(g_hwnd,page); HS_CHECK(g_hpWindow==project && g_hpPage==page && HsOneRoot(project)); }
    HS_CHECK(!g_hpThread && !g_hpWake && !g_hpStop); scenarios++;

    OpenSettingsWindow(g_hwnd); HWND settings=g_setHwnd; HS_CHECK(HsOneRoot(settings) && g_hsPage==HS_SETTINGS);
    HS_CHECK(g_setGeometryCount>=20 && SendMessageW(g_setDnsInt,CB_GETCOUNT,0,0)==6); scenarios++;
    SendMessageW(g_setDnsInt,CB_SETCURSEL,4,0); SendMessageW(g_setAutoBranch,BM_SETCHECK,BST_UNCHECKED,0);
    SendMessageW(g_setDnsInt,CB_SHOWDROPDOWN,TRUE,0);
    HS_CHECK(HubShellSelect(g_hwnd,HS_HOME) && !SendMessageW(g_setDnsInt,CB_GETDROPPEDSTATE,0,0)); OpenSettingsWindow(g_hwnd);
    HS_CHECK(g_setHwnd==settings && SendMessageW(g_setDnsInt,CB_GETCURSEL,0,0)==4 && SendMessageW(g_setAutoBranch,BM_GETCHECK,0,0)==BST_UNCHECKED);
    DWORD dnsLength=0; char *dnsCurrent=ReadTextFileUtf8(dnsCfg,&dnsLength);
    HS_CHECK(dnsCurrent && dnsLength==strlen(dnsSaved) && !memcmp(dnsCurrent,dnsSaved,dnsLength)); free(dnsCurrent); scenarios++;

    g_hcApp=4; /* boundary page: do not even discover a companion process */
    HubControlsOpen(g_hwnd); HWND controls=g_hcWindow;
    HS_CHECK(HsOneRoot(controls) && SendMessageW(g_hcApps,CB_GETCOUNT,0,0)==9 && !g_hcLive && !g_hcHelper); scenarios++;
    RECT before,after; GetWindowRect(g_hwnd,&before);
    for (int page=0;page<HS_PAGE_COUNT;page++) HS_CHECK(HubShellSelect(g_hwnd,page));
    GetWindowRect(g_hwnd,&after); int topCount=0; EnumThreadWindows(GetCurrentThreadId(),HsCountTop,(LPARAM)&topCount);
    HS_CHECK(EqualRect(&before,&after) && topCount==1 && HsOneRoot(project) && HsOneRoot(settings) && HsOneRoot(controls)); scenarios++;

    int dpi=GetWinDpi(g_hwnd); HS_CHECK(SetWindowPos(g_hwnd,NULL,0,0,S(640,dpi),S(480,dpi),SWP_NOZORDER|SWP_NOACTIVATE));
    HS_CHECK(HubShellSelect(g_hwnd,HS_PROJECTS)); HubProjectOpen(g_hwnd,1);
    SCROLLINFO horizontal={sizeof(horizontal),SIF_ALL,0,0,0,0,0},vertical={sizeof(vertical),SIF_ALL,0,0,0,0,0};
    HS_CHECK(GetScrollInfo(g_hsViewport,SB_HORZ,&horizontal) && GetScrollInfo(g_hsViewport,SB_VERT,&vertical));
    HS_CHECK(horizontal.nPage<(UINT)horizontal.nMax+1 && vertical.nPage<(UINT)vertical.nMax+1); scenarios++;
    HsScroll(SB_VERT,SB_BOTTOM); HsScroll(SB_HORZ,SB_BOTTOM); SetFocus(g_hpButtons[3]); HsFocusVisible();
    HS_CHECK(HsInside(g_hpButtons[3],g_hsViewport)); SetFocus(g_hpButtons[11]); HsFocusVisible();
    HS_CHECK(HsInside(g_hpButtons[11],g_hsViewport)); scenarios++;
    HS_CHECK(HubShellSelect(g_hwnd,HS_SETTINGS)); SetFocus(g_setAutoBranch); HsFocusVisible();
    HS_CHECK(HsInside(g_setAutoBranch,g_hsViewport) && g_hsPages[HS_SETTINGS].y>0);
    SetFocus(g_setHold[0]); HsFocusVisible(); HS_CHECK(HsInside(g_setHold[0],g_hsViewport)); scenarios++;
    HS_CHECK(HubShellSelect(g_hwnd,HS_APPS)); HS_CHECK(GetScrollInfo(g_hsViewport,SB_VERT,&vertical));
    HS_CHECK(vertical.nPage>=(UINT)vertical.nMax+1 && !g_hsPages[HS_APPS].x && !g_hsPages[HS_APPS].y);
    HS_CHECK(GetScrollInfo(controls,SB_VERT,&vertical) && vertical.nPage<(UINT)vertical.nMax+1); scenarios++;

    HS_CHECK(HubShellSelect(g_hwnd,HS_PROJECTS)); g_hpDrag.armed=TRUE;
    MSG message={0}; message.hwnd=g_hpList; message.message=WM_KEYDOWN; message.wParam=VK_ESCAPE;
    HS_CHECK(HubShellKey(&message) && !g_hpDrag.armed && g_hsPage==HS_PROJECTS && g_hpWindow==project); scenarios++;
    HS_CHECK(HubShellKey(&message) && g_hsPage==HS_HOME && g_hpWindow==project && !IsWindowVisible(project)); scenarios++;
    message.hwnd=g_setDnsInt; message.wParam=VK_F6; HS_CHECK(HubShellKey(&message) && g_hsPage==HS_PROJECTS && g_hpPage==2);
    message.hwnd=g_hpSearch; message.wParam=VK_F7; HS_CHECK(HubShellKey(&message) && g_hsPage==HS_APPS && g_hcWindow==controls); scenarios++;
    EnableWindow(g_hwnd,FALSE); message.wParam=VK_F6;
    HS_CHECK(!HubShellKey(&message) && !HubShellSelect(g_hwnd,HS_SETTINGS) && g_hsPage==HS_APPS);
    HS_CHECK(!HubShellPageParent(g_hwnd)); EnableWindow(g_hwnd,TRUE); scenarios++;
    HS_CHECK(HubShellSelect(g_hwnd,HS_PROJECTS)); g_hpDrag.armed=TRUE;
    HubShellLayout(g_hwnd); HS_CHECK(g_hpDrag.armed); HpCancelDrag();
    GetWindowRect(g_hwnd,&before); RebuildFontsAndIcons(g_hwnd); HubShellDpi(g_hwnd);
    for (int page=0;page<HS_PAGE_COUNT;page++) {
        HS_CHECK(HubShellSelect(g_hwnd,page)); InvalidateRect(g_hwnd,NULL,TRUE); UpdateWindow(g_hwnd);
        HWND child=HsPageWindow(page); if (child) { InvalidateRect(child,NULL,TRUE); UpdateWindow(child); HS_CHECK(HsOneRoot(child)); }
    }
    GetWindowRect(g_hwnd,&after); HS_CHECK(EqualRect(&before,&after)); scenarios++;

    HubControlsShutdown(); HubShellShutdown();
    HS_CHECK(!g_hsRoot && !g_hsTabs && !g_hsViewport && !g_hpWindow && !g_hcWindow && !g_setHwnd && IsWindow(g_hwnd));
    DestroyWindow(g_hwnd); free(g_hpFeed); g_hpFeed=NULL; DeleteCriticalSection(&g_cs);
    HS_CHECK(DeleteFileW(localFile) && DeleteFileW(dnsCfg) && RemoveDirectoryW(dnsDir) && RemoveDirectoryW(directory));
    HFONT fonts[]={g_fontHero,g_fontSub,g_fontTitle,g_fontBody,g_fontBtn,g_fontBadge};
    for (int i=0;i<6;i++) if (fonts[i]) DeleteObject(fonts[i]);
    for (int i=0;i<9;i++) if (g_cardIcons[i]) DestroyIcon(g_cardIcons[i]);
    if (g_hdrEmblem) DestroyIcon(g_hdrEmblem); if (g_frameCache) DeleteObject(g_frameCache); ReleaseWayfinderEmblem(); scenarios++;
    HS_CHECK(scenarios==20);
    puts("PASS Hub single-window shell: 20 isolated native scenarios; no installed apps, network or device changes");
    return 0;
}
