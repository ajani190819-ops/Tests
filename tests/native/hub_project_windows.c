/* Actual hidden Win32 controls/paint/local overlay; no network or installed app
   starts. Full unity build is compiled so UI declarations cannot drift apart. */
#define wWinMain HubOriginalWinMain
#include "../../project-hub/src/project_hub.c"
#undef wWinMain
#define HP_CHECK(c) do { if (!(c)) { fwprintf(stderr,L"Project fixture line %d: %S (error %lu)\n",__LINE__,#c,(unsigned long)GetLastError()); return 1; } } while (0)
static BOOL HpInsideClient(HWND child,HWND parent) {
    RECT childRect,client; GetWindowRect(child,&childRect); GetClientRect(parent,&client);
    MapWindowPoints(NULL,parent,(POINT *)&childRect,2);
    return childRect.left>=0 && childRect.top>=0 && childRect.right<=client.right && childRect.bottom<=client.bottom;
}
static BOOL HpDisjoint(HWND a,HWND b) {
    RECT ra,rb,overlap; GetWindowRect(a,&ra); GetWindowRect(b,&rb); return !IntersectRect(&overlap,&ra,&rb);
}
static HpLocal g_hpFixtureEmpty;
static void HpFixturePlan(void) {
    HpCancelDrag(); g_hpLocal=g_hpFixtureEmpty; g_hpLocalWritable=TRUE;
    HpSetPage(1); SendMessageW(g_hpFilter,CB_SETCURSEL,1,0); HpBuildRows(FALSE);
    SendMessageW(g_hpList,LB_SETTOPINDEX,0,0);
}
static BOOL HpFixtureStart(int from,int target,BOOL after) {
    int dpi=GetWinDpi(g_hpWindow); RECT a,b;
    SendMessageW(g_hpList,LB_SETTOPINDEX,0,0);
    if (SendMessageW(g_hpList,LB_GETITEMRECT,from,(LPARAM)&a)==LB_ERR || SendMessageW(g_hpList,LB_GETITEMRECT,target,(LPARAM)&b)==LB_ERR) return FALSE;
    SendMessageW(g_hpList,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(S(12,dpi),a.top+S(20,dpi)));
    if (!g_hpDrag.armed || GetCapture()!=g_hpList) return FALSE;
    SendMessageW(g_hpList,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(S(12,dpi),after ? b.bottom-S(5,dpi):b.top+S(5,dpi)));
    return g_hpDrag.active;
}
static void HpFixtureRelease(int target,BOOL after) {
    int dpi=GetWinDpi(g_hpWindow); RECT r;
    SendMessageW(g_hpList,LB_GETITEMRECT,target,(LPARAM)&r);
    SendMessageW(g_hpList,WM_LBUTTONUP,0,MAKELPARAM(S(12,dpi),after ? r.bottom-S(5,dpi):r.top+S(5,dpi)));
}
static BOOL HpSameUnmoved(const int *before,int count,int moved) {
    int at=0;
    for (int i=0;i<g_hpAllCount;i++) if (g_hpAllRows[i]!=moved) {
        while (at<count && before[at]==moved) at++;
        if (at>=count || g_hpAllRows[i]!=before[at++]) return FALSE;
    }
    return TRUE;
}
static int HpReorderFixture(void) {
    int scenarios=0,dpi=GetWinDpi(g_hpWindow); SetWindowPos(g_hpWindow,NULL,0,0,S(980,dpi),S(720,dpi),SWP_NOZORDER|SWP_NOACTIVATE);
    HpFixturePlan(); int boundary=-1;
    for (int i=0;i<g_hpRowCount-1;i++) if (strcmp(HpViewTask(g_hpRows[i])->category,HpViewTask(g_hpRows[i+1])->category)) { boundary=i; break; }
    HP_CHECK(boundary>=0); char source[HP_ID]; strcpy(source,HpViewTask(g_hpRows[boundary])->id);
    SendMessageW(g_hpList,LB_SETCURSEL,boundary,0); HpUpdateButtons(); HP_CHECK(IsWindowEnabled(g_hpButtons[5]));
    HpEditLocal(HP_DOWN); HP_CHECK(HpRowForId(source)==boundary+1 && !strcmp(HpSelectedTask()->id,source)); scenarios++;
    HpEditLocal(HP_UP); HP_CHECK(HpRowForId(source)==boundary);
    SendMessageW(g_hpList,LB_SETCURSEL,0,0); HpUpdateButtons(); HP_CHECK(!IsWindowEnabled(g_hpButtons[4]));
    SendMessageW(g_hpList,LB_SETCURSEL,g_hpRowCount-1,0); HpUpdateButtons(); HP_CHECK(!IsWindowEnabled(g_hpButtons[5])); scenarios++;

    HpFixturePlan(); int original[HP_MAX_TASKS+HP_MAX_DRAFTS],count=g_hpAllCount; memcpy(original,g_hpAllRows,sizeof(original));
    int moved=g_hpRows[0]; strcpy(source,HpViewTask(moved)->id);
    HP_CHECK(HpFixtureStart(0,2,TRUE) && g_hpDrag.valid && g_hpLocal.count==0);
    HpFixtureRelease(2,TRUE); HP_CHECK(!g_hpDrag.armed && GetCapture()!=g_hpList && HpRowForId(source)==2 && !strcmp(HpSelectedTask()->id,source));
    HP_CHECK(HpSameUnmoved(original,count,moved)); scenarios++;
    HpFixturePlan(); moved=g_hpRows[2]; strcpy(source,HpViewTask(moved)->id);
    HP_CHECK(HpFixtureStart(2,0,FALSE) && g_hpDrag.valid); HpFixtureRelease(0,FALSE);
    HP_CHECK(HpRowForId(source)==0 && !strcmp(HpSelectedTask()->id,source)); scenarios++;

    HpFixturePlan(); const HpTask *first=HpViewTask(g_hpRows[0]); HpPref(&g_hpLocal,first->id,1,first->order)->pinned=1; HpBuildRows(FALSE);
    HpLocal before=g_hpLocal; SendMessageW(g_hpList,LB_SETCURSEL,1,0); HpUpdateButtons(); HP_CHECK(!IsWindowEnabled(g_hpButtons[4]));
    HP_CHECK(HpFixtureStart(1,0,FALSE) && !g_hpDrag.valid); HpFixtureRelease(0,FALSE);
    HP_CHECK(!memcmp(&before,&g_hpLocal,sizeof(before))); scenarios++;
    const HpTask *second=HpViewTask(g_hpRows[1]); HpPref(&g_hpLocal,second->id,1,second->order)->pinned=1; strcpy(source,first->id); HpBuildRows(FALSE);
    HP_CHECK(HpFixtureStart(0,1,TRUE) && g_hpDrag.valid); HpFixtureRelease(1,TRUE);
    HP_CHECK(HpRowForId(source)==1 && HpPref(&g_hpLocal,source,0,0)->pinned); scenarios++;

    HpFixturePlan(); SendMessageW(g_hpList,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(S(12,dpi),S(20,dpi)));
    SendMessageW(g_hpList,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(S(13,dpi),S(21,dpi)));
    HP_CHECK(g_hpDrag.armed && !g_hpDrag.active); SendMessageW(g_hpList,WM_LBUTTONUP,0,MAKELPARAM(S(13,dpi),S(21,dpi)));
    HP_CHECK(!g_hpDrag.armed && g_hpLocal.count==0); scenarios++;
    HP_CHECK(HpFixtureStart(0,2,TRUE)); MSG escape={0}; escape.hwnd=g_hpList; escape.message=WM_KEYDOWN; escape.wParam=VK_ESCAPE;
    HP_CHECK(HubProjectKey(&escape) && g_hpWindow && !g_hpDrag.armed && g_hpLocal.count==0); scenarios++;
    HP_CHECK(HpFixtureStart(0,2,TRUE)); SetCapture(g_hwnd);
    HP_CHECK(!g_hpDrag.armed && g_hpLocal.count==0); if (GetCapture()==g_hwnd) ReleaseCapture(); scenarios++;
    HP_CHECK(HpFixtureStart(0,2,TRUE)); SendMessageW(g_hpList,WM_KILLFOCUS,(WPARAM)g_hpDetail,0);
    HP_CHECK(!g_hpDrag.armed && g_hpLocal.count==0);
    HP_CHECK(HpFixtureStart(0,2,TRUE)); SendMessageW(g_hpList,WM_CANCELMODE,0,0); HP_CHECK(!g_hpDrag.armed && g_hpLocal.count==0); scenarios++;

    HP_CHECK(HpFixtureStart(0,2,TRUE)); SetWindowTextW(g_hpSearch,L"No native fixture entry has this phrase");
    HP_CHECK(!g_hpDrag.armed && g_hpRowCount==0 && g_hpLocal.count==0); SetWindowTextW(g_hpSearch,L""); scenarios++;
    HpFixturePlan(); strcpy(source,HpSelectedTask()->id); HP_CHECK(HpFixtureStart(0,2,TRUE));
    g_hpFeed->revision++; HubProjectWindowRefresh();
    HP_CHECK(!g_hpDrag.armed && g_hpLocal.count==0 && !strcmp(HpSelectedTask()->id,source)); scenarios++;
    HP_CHECK(HpFixtureStart(0,2,TRUE)); wchar_t active[64]; wcscpy(active,g_activeBranch); wcscpy(g_activeBranch,L"arena/other-native-fixture");
    HpFixtureRelease(2,TRUE); HP_CHECK(!g_hpDrag.armed && g_hpLocal.count==0); wcscpy(g_activeBranch,active); scenarios++;
    HP_CHECK(HpFixtureStart(0,2,TRUE)); g_hpLocalWritable=FALSE; HpFixtureRelease(2,TRUE);
    HP_CHECK(!g_hpDrag.armed && g_hpLocal.count==0); g_hpLocalWritable=TRUE; scenarios++;

    HpFixturePlan(); RECT client; GetClientRect(g_hpList,&client);
    SendMessageW(g_hpList,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(S(12,dpi),S(20,dpi)));
    SendMessageW(g_hpList,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(S(12,dpi),client.bottom-1)); HP_CHECK(g_hpDrag.active);
    SendMessageW(g_hpList,WM_TIMER,HP_DRAG_TIMER,0);
    HP_CHECK(SendMessageW(g_hpList,LB_GETTOPINDEX,0,0)>0 && g_hpLocal.count==0); HpCancelDrag(); scenarios++;
    HpFixturePlan(); HP_CHECK(HpFixtureStart(0,2,TRUE));
    SendMessageW(g_hpList,WM_LBUTTONUP,0,MAKELPARAM(client.right+S(8,dpi),S(170,dpi)));
    HP_CHECK(!g_hpDrag.armed && g_hpLocal.count==0); scenarios++;
    HpFixturePlan(); wchar_t directory[MAX_PATH],localPath[MAX_PATH]; wcscpy(directory,g_hubCfgDir); HP_CHECK(HpWinPath(g_hpBranch,L"local",localPath));
    wcscpy(g_hubCfgDir,localPath); before=g_hpLocal;
    HP_CHECK(HpFixtureStart(0,2,TRUE) && g_hpDrag.valid); HpFixtureRelease(2,TRUE);
    HP_CHECK(!memcmp(&before,&g_hpLocal,sizeof(before)) && wcsstr(g_hpLocalNotice,L"Could not save")); wcscpy(g_hubCfgDir,directory); scenarios++;
    HpFixturePlan(); HP_CHECK(HpFixtureStart(0,2,TRUE)); HpFixtureRelease(2,TRUE);
    HpLocal reloaded; HP_CHECK(HpLocalLoad(g_hpBranch,&reloaded));
    char disk[65536],memory[65536]; size_t diskSize=HpLocalFormat(&reloaded,disk,sizeof(disk)),memorySize=HpLocalFormat(&g_hpLocal,memory,sizeof(memory));
    HP_CHECK(diskSize && diskSize==memorySize && !memcmp(disk,memory,diskSize)); scenarios++;

    HpFixturePlan(); count=g_hpAllCount; memcpy(original,g_hpAllRows,sizeof(original)); moved=g_hpRows[0];
    char titles[2][HP_TITLE]; int titleItems[2]={g_hpRows[0],g_hpRows[5]};
    for (int i=0;i<2;i++) { strcpy(titles[i],g_hpView->tasks[titleItems[i]].title); strcpy(g_hpView->tasks[titleItems[i]].title,"Native filtered anchor"); }
    SetWindowTextW(g_hpSearch,L"Native filtered anchor"); HP_CHECK(g_hpRowCount==2);
    HP_CHECK(HpFixtureStart(0,1,TRUE) && g_hpDrag.valid); HpFixtureRelease(1,TRUE);
    HP_CHECK(HpSameUnmoved(original,count,moved) && g_hpAllRows[5]==moved);
    for (int i=0;i<2;i++) strcpy(g_hpView->tasks[titleItems[i]].title,titles[i]);
    SetWindowTextW(g_hpSearch,L""); scenarios++;
    HpFixturePlan(); HpLocal draft=g_hpLocal; HP_CHECK(HpAddDraft(&draft,"Native ordered local draft") && HpCommitLocal(&draft));
    int draftRow=HpRowForId("local-1"); HP_CHECK(draftRow>=0); SendMessageW(g_hpList,LB_SETCURSEL,draftRow,0);
    draft=g_hpLocal; HP_CHECK(HpMoveCandidate(&draft,"local-1",HpViewTask(g_hpRows[0])->id,FALSE) && HpCommitLocal(&draft));
    HP_CHECK(HpRowForId("local-1")==0 && !strcmp(HpSelectedTask()->id,"local-1"));
    SendMessageW(g_hpList,LB_SETCURSEL,1,0); strcpy(source,HpSelectedTask()->id); draft=g_hpLocal;
    HP_CHECK(HpRemoveDraft(&draft,"local-1") && HpCommitLocal(&draft));
    HP_CHECK(HpRowForId("local-1")==-1 && !strcmp(HpSelectedTask()->id,source)); scenarios++;
    HpFixturePlan(); HP_CHECK(scenarios==20); return scenarios;
}

int wmain(void) {
    g_hInst=GetModuleHandleW(NULL); InitializeCriticalSection(&g_cs);
    INITCOMMONCONTROLSEX controls={sizeof(controls),ICC_STANDARD_CLASSES}; HP_CHECK(InitCommonControlsEx(&controls));
    wchar_t temporary[MAX_PATH],directory[MAX_PATH]; HP_CHECK(GetTempPathW(MAX_PATH,temporary)>0);
    HP_CHECK(GetTempFileNameW(temporary,L"hpf",0,directory)); HP_CHECK(DeleteFileW(directory)); HP_CHECK(CreateDirectoryW(directory,NULL));
    wcscpy(g_hubCfgDir,directory); g_appIcon=LoadIconW(NULL,IDI_APPLICATION);
    HRSRC resource=FindResourceW(g_hInst,MAKEINTRESOURCEW(HP_RESOURCE),RT_RCDATA); HP_CHECK(resource);
    HGLOBAL loaded=LoadResource(g_hInst,resource); HP_CHECK(loaded);
    const char *bytes=(const char *)LockResource(loaded); HP_CHECK(bytes);
    DWORD length=SizeofResource(g_hInst,resource); HP_CHECK(length && length<=HP_MAX_BYTES);
    const char *branch=strchr(bytes,'\t'); HP_CHECK(branch); branch=strchr(branch+1,'\t'); HP_CHECK(branch);
    const char *end=strchr(branch+1,'\t'); HP_CHECK(end && end-branch-1<64);
    memcpy(g_hpBranch,branch+1,(size_t)(end-branch-1)); g_hpBranch[end-branch-1]=0; HpWide(g_hpBranch,g_activeBranch,64);
    g_hpFeed=(HpFeed *)calloc(1,sizeof(*g_hpFeed)); HP_CHECK(g_hpFeed && HpParse(bytes,length,g_hpBranch,g_hpFeed));
    /* No HubWndProc/InitAllPaths: never enumerate/install/launch the suite. */
    g_hwnd=CreateWindowExW(0,L"STATIC",L"Isolated Hub project fixture",WS_OVERLAPPEDWINDOW,0,0,1000,800,NULL,NULL,g_hInst,NULL); HP_CHECK(g_hwnd);
    HubProjectOpen(g_hwnd,0); HP_CHECK(g_hpWindow && g_hpView); HP_CHECK(GetAncestor(g_hpWindow,GA_ROOT)==g_hwnd && (GetWindowLongPtrW(g_hpWindow,GWL_STYLE)&WS_CHILD)); HWND original=g_hpWindow;
    ShowWindow(g_hpWindow,SW_HIDE); HP_CHECK(!g_hpThread && !g_hpWake && !g_hpStop);
    HP_CHECK(SendMessageW(g_hpList,LB_GETCOUNT,0,0)>0);
    int scenarios=1;
    HubProjectOpen(g_hwnd,1); ShowWindow(g_hpWindow,SW_HIDE); HP_CHECK(g_hpWindow==original && g_hpPage==1); scenarios++;
    int dpi=GetWinDpi(g_hpWindow);
    const int sizes[][2]={{820,560},{980,720},{1280,900}};
    for (int i=0;i<3;i++) {
        SetWindowPos(g_hpWindow,NULL,0,0,S(sizes[i][0],dpi),S(sizes[i][1],dpi),SWP_NOZORDER|SWP_NOACTIVATE);
        for (int page=0;page<3;page++) {
            HpSetPage(page); HP_CHECK(HpInsideClient(g_hpDetail,g_hpWindow));
            for (int b=0;b<HP_BUTTON_COUNT;b++) if (GetWindowLongPtrW(g_hpButtons[b],GWL_STYLE)&WS_VISIBLE) HP_CHECK(HpInsideClient(g_hpButtons[b],g_hpWindow));
            RECT r; GetClientRect(g_hpDetail,&r); HP_CHECK(r.right>S(260,dpi) && r.bottom>S(100,dpi));
            HDC dc=GetDC(g_hpDetail); HP_CHECK(dc); HpDetailPaint(g_hpDetail,dc); ReleaseDC(g_hpDetail,dc);
            HP_CHECK(g_hpDetailHeight>0);
            if (page==1) {
                HP_CHECK(HpDisjoint(g_hpButtons[12],g_hpButtons[11]) && HpDisjoint(g_hpButtons[7],g_hpButtons[12]));
                HP_CHECK(!(GetWindowLongPtrW(g_hpButtons[8],GWL_STYLE)&WS_VISIBLE));
                HP_CHECK(HpDisjoint(g_hpLocalLine,g_hpButtons[11]) && HpDisjoint(g_hpDetail,g_hpButtons[4]));
            }
            if (page==2) HP_CHECK(HpDisjoint(g_hpLocalLine,g_hpButtons[11]));
            scenarios++;
        }
    }
    HpSetPage(1); int remaining=g_hpRowCount;
    SendMessageW(g_hpFilter,CB_SETCURSEL,1,0); HpBuildRows(FALSE); HP_CHECK(g_hpRowCount>=remaining);
    SetWindowTextW(g_hpSearch,L"a query which does not match any project item"); HpBuildRows(FALSE); HP_CHECK(g_hpRowCount==0);
    SetWindowTextW(g_hpSearch,L""); SendMessageW(g_hpFilter,CB_SETCURSEL,0,0); HpBuildRows(FALSE); HP_CHECK(g_hpRowCount==remaining); scenarios++;
    SetWindowPos(g_hpWindow,NULL,0,0,S(820,dpi),S(560,dpi),SWP_NOZORDER|SWP_NOACTIVATE);
    HpSetPage(2);
    HDC detailDc=GetDC(g_hpDetail); HP_CHECK(detailDc); HpDetailPaint(g_hpDetail,detailDc); ReleaseDC(g_hpDetail,detailDc);
    HP_CHECK(SendMessageW(g_hpDetail,WM_GETDLGCODE,0,0)&DLGC_WANTARROWS);
    SendMessageW(g_hpDetail,WM_KEYDOWN,VK_END,0); HP_CHECK(g_hpDetailScroll>0);
    SendMessageW(g_hpDetail,WM_KEYDOWN,VK_HOME,0); HP_CHECK(g_hpDetailScroll==0); scenarios++;
    HpSetPage(0); HP_CHECK(g_hpRowCount>0);
    HDC listDc=GetDC(g_hpList); HP_CHECK(listDc);
    DRAWITEMSTRUCT row={0}; row.CtlType=ODT_LISTBOX; row.CtlID=HP_LIST; row.itemID=0; row.itemAction=ODA_DRAWENTIRE;
    row.itemState=ODS_SELECTED|ODS_FOCUS; row.hwndItem=g_hpList; row.hDC=listDc; GetClientRect(g_hpList,&row.rcItem); row.rcItem.bottom=S(82,dpi);
    HpDrawList(&row); ReleaseDC(g_hpList,listDc);
    HDC buttonDc=GetDC(g_hpButtons[0]); HP_CHECK(buttonDc); row.CtlType=ODT_BUTTON; row.CtlID=HP_TAB_UPDATES; row.hwndItem=g_hpButtons[0]; row.hDC=buttonDc;
    GetClientRect(g_hpButtons[0],&row.rcItem); HpDrawButton(&row); ReleaseDC(g_hpButtons[0],buttonDc); scenarios++;
    g_hpFixtureEmpty=g_hpLocal; int reordered=HpReorderFixture(); HP_CHECK(reordered==20); scenarios+=reordered;
    HpSetPage(1);
    HpLocal local=g_hpLocal; HP_CHECK(HpAddDraft(&local,"Isolated caf\xc3\xa9 draft - not sent")); HP_CHECK(HpLocalSave(&local));
    HpLocal reloaded; HP_CHECK(HpLocalLoad(g_hpBranch,&reloaded) && reloaded.draftCount==1);
    HP_CHECK(!strcmp(local.drafts[0].title,reloaded.drafts[0].title)); scenarios++;
    wchar_t localFile[MAX_PATH]; HP_CHECK(HpWinPath(g_hpBranch,L"local",localFile));
    HP_CHECK(WriteBinaryFileAtomic(localFile,(const BYTE *)"unsupported",11)); HP_CHECK(!HpLocalLoad(g_hpBranch,&reloaded)); scenarios++;
    DestroyWindow(g_hpWindow); HubProjectOpen(g_hwnd,1); ShowWindow(g_hpWindow,SW_HIDE);
    HP_CHECK(g_hpWindow && !g_hpLocalWritable); HpEditLocal(HP_PIN); HP_CHECK(g_hpLocal.count==0 && g_hpLocal.draftCount==0); scenarios++;
    g_hpLocalWritable=TRUE;
    wchar_t savedDirectory[MAX_PATH],tooLongPath[MAX_PATH]; wcscpy(savedDirectory,g_hubCfgDir);
    for (int i=0;i<MAX_PATH-1;i++) g_hubCfgDir[i]=L'x';
    g_hubCfgDir[MAX_PATH-1]=0; HP_CHECK(!HpWinPath(g_hpBranch,L"local",tooLongPath) && !tooLongPath[0]);
    wcscpy(g_hubCfgDir,savedDirectory); scenarios++;
    /* A write to an uncreatable target does not replace in-memory local state. */
    wcscpy(g_hubCfgDir,localFile); local=g_hpLocal;
    HP_CHECK(!HpCommitLocal(&local)); HP_CHECK(g_hpLocal.draftCount==0); wcscpy(g_hubCfgDir,directory); scenarios++;
    wcscpy(g_activeBranch,L"arena/different-branch");
    HP_CHECK(!HpCommitLocal(&local)); HP_CHECK(g_hpLocal.draftCount==0);
    BOOL online; wchar_t notice[128]; HpFeed *snapshot=HpSnapshot(&online,notice); HP_CHECK(!snapshot); scenarios++;
    DestroyWindow(g_hpWindow); HP_CHECK(!g_hpWindow); HubShellShutdown(); DestroyWindow(g_hwnd);
    HP_CHECK(DeleteFileW(localFile)); HP_CHECK(RemoveDirectoryW(directory)); free(g_hpFeed); g_hpFeed=NULL;
    DeleteCriticalSection(&g_cs);
    HP_CHECK(scenarios==40);
    puts("PASS Hub project views: 40 isolated native scenarios; no network or installed-app operations");
    return 0;
}
