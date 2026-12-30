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
    HubProjectOpen(g_hwnd,0); HP_CHECK(g_hpWindow && g_hpView); HWND original=g_hpWindow;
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
            for (int b=0;b<12;b++) if (GetWindowLongPtrW(g_hpButtons[b],GWL_STYLE)&WS_VISIBLE) HP_CHECK(HpInsideClient(g_hpButtons[b],g_hpWindow));
            RECT r; GetClientRect(g_hpDetail,&r); HP_CHECK(r.right>S(260,dpi) && r.bottom>S(100,dpi));
            HDC dc=GetDC(g_hpDetail); HP_CHECK(dc); HpDetailPaint(g_hpDetail,dc); ReleaseDC(g_hpDetail,dc);
            HP_CHECK(g_hpDetailHeight>0); scenarios++;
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
    DestroyWindow(g_hpWindow); HP_CHECK(!g_hpWindow); DestroyWindow(g_hwnd);
    HP_CHECK(DeleteFileW(localFile)); HP_CHECK(RemoveDirectoryW(directory)); free(g_hpFeed); g_hpFeed=NULL;
    DeleteCriticalSection(&g_cs);
    HP_CHECK(scenarios==20);
    puts("PASS Hub project views: 20 isolated native scenarios; no network or installed-app operations");
    return 0;
}
