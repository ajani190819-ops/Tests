/* Actual Windows controls, pipe peer identity and I/O. All controller changes
   below affect fixture memory only. Never launch installed apps or providers. */
#define SC_SERVER
#define wWinMain HubControlsOriginalWinMain
#include "../../project-hub/src/project_hub.c"
#undef wWinMain
#define HC_CHECK(x) do { if (!(x)) { fwprintf(stderr,L"FAIL Hub v3 fixture L%d: %S (Windows %lu)\n",__LINE__,#x,(unsigned long)GetLastError()); return 1; } } while (0)
static int scenarios,dispatched;
static ScServer server;
static uint32_t fixtureValue;
static void fixtureRead(ScSnapshot *s) {
    s->generation=8; s->value=fixtureValue;
    strcpy(s->title,"Fixture only"); strcpy(s->summary,"No installed apps or device changes");
}
static uint32_t fixtureRun(const ScRequest *q) { dispatched++; fixtureValue=q->value; return SC_OK; }
static void fixtureRequest(ScRequest *q,uint32_t op,uint64_t seq) {
    memset(q,0,sizeof(*q)); q->magic=SC_MAGIC; q->version=SC_VERSION; q->bytes=sizeof(*q);
    q->app=SC_DNS; q->pid=GetCurrentProcessId(); q->session=ScProcessSession(GetCurrentProcess());
    q->row=SC_NO_ROW; q->op=op; q->sequence=seq;
    if (op!=SC_GET) { q->generation=8; q->value=1; }
}
/* Closing a client and rearming a PIPE_NOWAIT listener are distinct OS steps.
   Pump the real owner timer before the next test; never retry a command. */
static int fixtureReady(void) {
    uint64_t end=GetTickCount64()+SC_TIMEOUT_MS+1000;
    do {
        ScServerPoll(&server,fixtureRead,fixtureRun);
        if (!server.connectedAt) {
            /* A disconnect needs another ConnectNamedPipe poll to listen. */
            ScServerPoll(&server,fixtureRead,fixtureRun);
            return 0;
        }
        Sleep(5);
    } while (GetTickCount64()<end);
    HC_CHECK(0); return 1;
}
static int fixtureRoundTrip(ScClient *c,ScRequest *q,const wchar_t *image) {
    HC_CHECK(!fixtureReady());
    HC_CHECK(ScClientBegin(c,q,image));
    uint64_t end=GetTickCount64()+SC_TIMEOUT_MS+1000;
    do {
        ScServerPoll(&server,fixtureRead,fixtureRun);
        if (ScClientPoll(c)) { HC_CHECK(c->result==SC_IO_OK); return fixtureReady(); }
        Sleep(5);
    } while (GetTickCount64()<end);
    HC_CHECK(0); return 1;
}
static HANDLE fixtureRaw(void) {
    wchar_t name[128]; ScPipeName(GetCurrentProcessId(),name,128);
    return CreateFileW(name,GENERIC_READ|GENERIC_WRITE,0,NULL,OPEN_EXISTING,
                       SECURITY_SQOS_PRESENT|SECURITY_IDENTIFICATION,NULL);
}
static int fixturePeer(int argc,wchar_t **argv) {
    if (argc!=3) return 2;
    wchar_t *end=NULL; unsigned long pid=wcstoul(argv[2],&end,10);
    if (!pid || !end || *end) return 2;
    static ScClient c; ScRequest q; fixtureRequest(&q,SC_GET,1); q.pid=(DWORD)pid;
    HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,q.pid);
    if (!process) return 2;
    q.session=ScProcessSession(process); CloseHandle(process);
    wchar_t image[MAX_PATH]; DWORD n=GetModuleFileNameW(NULL,image,MAX_PATH);
    if (!n || n>=MAX_PATH) return 2;
    wchar_t *slash=wcsrchr(image,L'\\'); if (!slash) return 2; wcscpy(slash+1,L"ProjectHub.exe");
    if (!ScClientBegin(&c,&q,image)) return 3;
    uint64_t until=GetTickCount64()+SC_TIMEOUT_MS+1000;
    while (GetTickCount64()<until) {
        if (ScClientPoll(&c)) return c.result==SC_IO_OK ? 4 : 0; /* must be refused by image identity */
        Sleep(5);
    }
    return 5;
}
static int fixtureTransport(const wchar_t *image) {
    HANDLE token=NULL; TOKEN_ELEVATION elevation; DWORD got=0;
    HC_CHECK(OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token));
    HC_CHECK(GetTokenInformation(token,TokenElevation,&elevation,sizeof(elevation),&got)); CloseHandle(token);
    static ScServer ordinary;
    HC_CHECK(ScServerOpen(&ordinary,SC_LIGHTING)==!elevation.TokenIsElevated);
    ScServerClose(&ordinary); scenarios++;
    HC_CHECK(ScServerOpen(&server,SC_DNS)); static ScClient client; ScRequest q;
    fixtureRequest(&q,SC_GET,1); HC_CHECK(!fixtureRoundTrip(&client,&q,image));
    HC_CHECK(client.reply.sequence==1 && client.reply.pid==GetCurrentProcessId() && !dispatched); scenarios++;
    fixtureRequest(&q,SC_GET,2); HC_CHECK(!ScClientBegin(&client,&q,L"Z:\\not-the-fixture.exe") && client.result==SC_IO_INVALID);
    HC_CHECK(!fixtureReady()); scenarios++;
    fixtureRequest(&q,SC_GET,3); q.session++; HC_CHECK(!ScClientBegin(&client,&q,image) && client.result==SC_IO_INVALID);
    HC_CHECK(!fixtureReady()); scenarios++;
    fixtureRequest(&q,SC_PRIMARY,10); HC_CHECK(!fixtureRoundTrip(&client,&q,image));
    HC_CHECK(client.reply.status==(elevation.TokenIsElevated ? SC_OK : SC_DENIED));
    HC_CHECK(dispatched==(elevation.TokenIsElevated ? 1 : 0)); scenarios++;
    HC_CHECK(!fixtureRoundTrip(&client,&q,image));
    HC_CHECK(client.reply.status==(elevation.TokenIsElevated ? SC_STALE : SC_DENIED));
    HC_CHECK(dispatched==(elevation.TokenIsElevated ? 1 : 0)); scenarios++;
    wchar_t child[MAX_PATH],args[2*MAX_PATH]; wcscpy(child,image); wchar_t *slash=wcsrchr(child,L'\\'); HC_CHECK(slash); wcscpy(slash+1,L"OtherClient.exe");
    _snwprintf(args,2*MAX_PATH,L"\"%s\" --unauthorized %lu",child,(unsigned long)GetCurrentProcessId());
    STARTUPINFOW start; PROCESS_INFORMATION process; ZeroMemory(&start,sizeof(start)); start.cb=sizeof(start); ZeroMemory(&process,sizeof(process));
    HC_CHECK(CreateProcessW(child,args,NULL,NULL,FALSE,CREATE_NO_WINDOW,NULL,NULL,&start,&process)); CloseHandle(process.hThread);
    uint64_t until=GetTickCount64()+SC_TIMEOUT_MS+2000;
    while (WaitForSingleObject(process.hProcess,0)==WAIT_TIMEOUT && GetTickCount64()<until) { ScServerPoll(&server,fixtureRead,fixtureRun); Sleep(5); }
    DWORD code=9; HC_CHECK(GetExitCodeProcess(process.hProcess,&code) && code==0); CloseHandle(process.hProcess);
    HC_CHECK(!fixtureReady()); scenarios++;
    HANDLE raw=fixtureRaw(); HC_CHECK(raw!=INVALID_HANDLE_VALUE); ScServerPoll(&server,fixtureRead,fixtureRun);
    HC_CHECK(server.connectedAt); Sleep(SC_TIMEOUT_MS+30); ScServerPoll(&server,fixtureRead,fixtureRun);
    HC_CHECK(!server.connectedAt); CloseHandle(raw); HC_CHECK(!fixtureReady()); scenarios++;
    raw=fixtureRaw(); HC_CHECK(raw!=INVALID_HANDLE_VALUE); DWORD word=1,wrote=0;
    HC_CHECK(WriteFile(raw,&word,sizeof(word),&wrote,NULL) && wrote==sizeof(word)); ScServerPoll(&server,fixtureRead,fixtureRun);
    HC_CHECK(!server.connectedAt && dispatched==(elevation.TokenIsElevated ? 1 : 0)); CloseHandle(raw); HC_CHECK(!fixtureReady()); scenarios++;
    return 0;
}
static BOOL inside(HWND child,HWND parent) {
    RECT a,b; GetWindowRect(child,&a); GetClientRect(parent,&b); MapWindowPoints(NULL,parent,(POINT *)&a,2);
    return a.left>=0 && a.top>=0 && a.right<=b.right && a.bottom<=b.bottom;
}
static void fixtureSnapshot(ScSnapshot *s,uint32_t app,uint64_t generation) {
    ScSnapshotInit(s,app); s->generation=generation; s->sequence=1;
    strcpy(s->title,"Fixture"); strcpy(s->summary,"Private fixture state, no network or app operations.");
    s->count=s->total=4; s->value=673;
    for (int i=0;i<2;i++) { s->rows[i].id=i; s->rows[i].kind=app==SC_LIGHTING ? SC_LIGHT : SC_ENDPOINT; s->rows[i].value=81; s->rows[i].flags=SC_ON; s->rows[i].extra=10; s->rows[i].choice=100; snprintf(s->rows[i].label,192,"Output %d",i); }
    for (int i=2;i<4;i++) { s->rows[i].id=98+i; s->rows[i].kind=SC_EFFECT_ROW; snprintf(s->rows[i].label,192,"Effect %d",i); }
}
static int fixtureUi(const wchar_t *image) {
    g_hInst=GetModuleHandleW(NULL); g_appIcon=LoadIconW(NULL,IDI_APPLICATION);
    INITCOMMONCONTROLSEX controls={sizeof(controls),ICC_STANDARD_CLASSES}; InitCommonControlsEx(&controls);
    WNDCLASSW wc; ZeroMemory(&wc,sizeof(wc)); wc.lpfnWndProc=DefWindowProcW; wc.hInstance=g_hInst; wc.lpszClassName=L"TestsHubV3FixtureOwner";
    RegisterClassW(&wc); HWND owner=CreateWindowW(wc.lpszClassName,L"Fixture owner",WS_OVERLAPPEDWINDOW,0,0,400,400,NULL,NULL,g_hInst,NULL);
    HC_CHECK(owner); ShowWindow(owner,SW_SHOWNOACTIVATE); HC_CHECK(HubWndProc(owner,WM_KEYDOWN,VK_F7,0)==0);
    HWND workspace=g_hcWindow; HC_CHECK(workspace); HC_CHECK(GetAncestor(workspace,GA_ROOT)==owner && (GetWindowLongPtrW(workspace,GWL_STYLE)&WS_CHILD)); HubControlsOpen(owner);
    HC_CHECK(g_hcWindow==workspace && g_hcApps && g_hcList && SendMessageW(g_hcApps,CB_GETCOUNT,0,0)==9); scenarios++;
    HC_CHECK(IsWindowVisible(HcField(HC_AUTO)) && !IsWindowEnabled(HcField(HC_AUTO)) && !g_hcLive && !g_hcHelper); scenarios++;
    g_hcApp=1; HcPage(); static ScSnapshot view; fixtureSnapshot(&view,SC_LIGHTING,10); HcAccept(&view);
    SendMessageW(g_hcList,LB_SETCURSEL,0,0); HcUpdate();
    HC_CHECK(IsWindowEnabled(HcField(HC_SET)) && IsWindowEnabled(HcField(HC_MASTER_SET)) && SendMessageW(HcField(HC_EFFECT),CB_GETCOUNT,0,0)==2); scenarios++;
    int value=-1; SetWindowTextW(HcField(HC_MASTER),L"673"); HC_CHECK(HcNumber(HC_MASTER,0,1000,&value) && value==673);
    const wchar_t *invalid[]={L"-1",L"+1",L" 1",L"1 ",L"1e2",L"4294967296",L"1001",L""};
    for (int i=0;i<8;i++) { SetWindowTextW(HcField(HC_MASTER),invalid[i]); HC_CHECK(!HcNumber(HC_MASTER,0,1000,&value)); } scenarios++;
    HcAccept(&view); HC_CHECK(SendMessageW(g_hcList,LB_GETCURSEL,0,0)==0);
    view.generation++; HcAccept(&view); HC_CHECK(SendMessageW(g_hcList,LB_GETCURSEL,0,0)==LB_ERR && HcRow()==NULL && !IsWindowVisible(HcField(HC_SET))); scenarios++;
    g_hcApp=4; HcPage(); wchar_t text[1400]; GetWindowTextW(g_hcSummary,text,1400);
    HC_CHECK(wcsstr(text,L"Queued is not Saved") && wcsstr(text,L"Saved is not Read") && IsWindowEnabled(HcField(HC_NATIVE)) && !g_hcLive); scenarios++;
    g_hcApp=5; HcPage(); HC_CHECK(!IsWindowEnabled(HcField(HC_NATIVE)) && !g_hcHelper); scenarios++;
    for (int i=6;i<9;i++) { g_hcApp=i; HcPage(); HC_CHECK(!IsWindowEnabled(HcField(HC_NATIVE)) && !IsWindowVisible(HcField(HC_SET))); } scenarios++;
    g_hcApp=1; HcPage(); HcAccept(&view); SendMessageW(g_hcList,LB_SETCURSEL,0,0); HcUpdate();
    int dpi=GetWinDpi(g_hcWindow);
    const int sizes[][2]={{980,740},{800,620}};
    for (int i=0;i<2;i++) {
        SetWindowPos(g_hcWindow,NULL,0,0,S(sizes[i][0],dpi),S(sizes[i][1],dpi),SWP_NOZORDER|SWP_NOACTIVATE); HcLayout();
        for (int id=HC_APP;id<=HC_REFRESH;id++) if (HcField(id) && IsWindowVisible(HcField(id))) HC_CHECK(inside(HcField(id),g_hcWindow));
        HC_CHECK(inside(g_hcStamp,g_hcWindow) && inside(g_hcSummary,g_hcWindow) && inside(g_hcNotice,g_hcWindow));
    }
    InvalidateRect(g_hcWindow,NULL,TRUE); UpdateWindow(g_hcWindow); scenarios++;
    /* The runner has a large monitor: bypass only its normal size-clamp
       notification to emulate a smaller viewport, without changing the desktop. */
    HC_CHECK(SetWindowPos(g_hcWindow,NULL,0,0,S(640,dpi),S(480,dpi),SWP_NOZORDER|SWP_NOACTIVATE|SWP_NOSENDCHANGING)); HcLayout();
    RECT small; HC_CHECK(GetClientRect(g_hcWindow,&small) && small.right<S(784,dpi) && small.bottom<S(560,dpi));
    SCROLLINFO horizontal={sizeof(horizontal),SIF_ALL,0,0,0,0,0},vertical={sizeof(vertical),SIF_ALL,0,0,0,0,0};
    HC_CHECK(GetScrollInfo(g_hcWindow,SB_HORZ,&horizontal) && GetScrollInfo(g_hcWindow,SB_VERT,&vertical));
    HC_CHECK(horizontal.nPage<(UINT)horizontal.nMax+1 && vertical.nPage<(UINT)vertical.nMax+1);
    SetFocus(HcField(HC_EFFECT_SET)); HcFocusVisible(); HC_CHECK(inside(HcField(HC_EFFECT_SET),g_hcWindow));
    SetFocus(g_hcApps); HcFocusVisible(); HC_CHECK(inside(g_hcApps,g_hcWindow)); scenarios++;

    ScRequest q; fixtureRequest(&q,SC_GET,300); HC_CHECK(ScClientBegin(&g_hcClient,&q,image));
    HWND window=g_hcWindow; DestroyWindow(window); HC_CHECK(!g_hcWindow && g_hcClient.phase==SC_IO_CANCEL);
    uint64_t end=GetTickCount64()+3000;
    while (g_hcClient.phase!=SC_IO_DONE && GetTickCount64()<end) { ScClientPoll(&g_hcClient); Sleep(5); }
    HC_CHECK(g_hcClient.phase==SC_IO_DONE && g_hcClient.result==SC_IO_UNKNOWN && !g_hcClient.pipe);
    HubShellShutdown(); DestroyWindow(owner);
    g_hcHelper=CreateEventW(NULL,TRUE,FALSE,NULL); HC_CHECK(g_hcHelper); HubControlsShutdown(); HC_CHECK(!g_hcHelper); scenarios++;
    return 0;
}
int wmain(int argc,wchar_t **argv) {
    if (argc>1 && !wcscmp(argv[1],L"--unauthorized")) return fixturePeer(argc,argv);
    wchar_t image[MAX_PATH]; HC_CHECK(ScCurrentImage(image));
    HC_CHECK(!fixtureTransport(image)); HC_CHECK(!fixtureUi(image)); ScServerClose(&server); ReleaseWayfinderEmblem();
    HC_CHECK(scenarios==20);
    puts("PASS Hub v3 controls: 20 isolated native scenarios; no installed apps, network or device changes");
    return 0;
}
