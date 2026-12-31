/* Hub v3 native shared workspace. Presentation only: no COM/HID/provider,
   config, outbox or public-feed writer. Engines are never started by refresh. */
#define SC_CLIENT
#include "../../../shared/win32/suite_control.h"
#define HC_APP 3101
#define HC_NATIVE 3102
#define HC_GET 3103
#define HC_LIST 3104
#define HC_VALUE 3105
#define HC_SET 3106
#define HC_TOGGLE 3107
#define HC_SELECT 3108
#define HC_EFFECT 3109
#define HC_EFFECT_SET 3110
#define HC_SPEED 3111
#define HC_SPEED_SET 3112
#define HC_MASTER 3113
#define HC_MASTER_SET 3114
#define HC_AUTO 3115
#define HC_INTERVAL 3116
#define HC_INTERVAL_SET 3117
#define HC_TEST 3118
#define HC_APPLY 3119
#define HC_REFRESH 3120
static HWND g_hcWindow,g_hcApps,g_hcStamp,g_hcSummary,g_hcList,g_hcSelected,g_hcNotice;
static HWND g_hcFields[21],g_hcValueLabel,g_hcEffectLabel,g_hcSpeedLabel,g_hcMasterLabel;
static HFONT g_hcFont,g_hcTitleFont;
static HBRUSH g_hcBrush,g_hcInput;
static ScClient g_hcClient;
static ScSnapshot g_hcView;
static HANDLE g_hcHelper;
static unsigned g_hcSerial,g_hcIoSerial,g_hcHelperSerial;
static uint64_t g_hcNextPoll,g_hcSequence,g_hcSnapshotAt;
static int g_hcApp,g_hcRows[SC_ROWS],g_hcRowCount;
static BOOL g_hcLive,g_hcLayoutBusy;
static int g_hcScrollX,g_hcScrollY;
static const wchar_t *g_hcNames[]={L"DNS Pilot",L"Prism Lighting",L"Audio Switcher",L"Weather Report",
    L"Agent Notes",L"Bluetooth Guard",L"Undahang",L"Unlayered Infill",L"Spatial HUD"};
static const int g_hcIdentity[]={2,1,4,5};
static const wchar_t *g_hcSubdirs[]={L"DnsPilot",L"KeyboardLighting",L"AudioSwitcher",L"WeatherRadar"};
static const wchar_t *g_hcRepoDirs[]={L"dns-pilot",L"keyboard-lighting",L"audio-switcher",L"weather-radar"};
static const int g_hcIntervals[]={0,15,30,60,120,300};
static void HandleActionCommand(HWND hwnd,int id);
static void HcUpdate(void);
static void HcRequest(uint32_t op,int row,int value);
static void HcNotice(const wchar_t *text) { if (g_hcNotice) SetWindowTextW(g_hcNotice,text); }
static uint64_t HcSequence(void) {
    uint64_t tick=GetTickCount64()<<16;
    if (g_hcSequence<tick) g_hcSequence=tick;
    else ++g_hcSequence;
    return g_hcSequence;
}
static uint64_t HcSnapshotAge(void) {
    uint64_t now=GetTickCount64();
    return now>=g_hcSnapshotAt ? (now-g_hcSnapshotAt)/1000 : 0;
}
static HWND HcField(int id) { return id>=HC_APP && id<=HC_REFRESH ? g_hcFields[id-HC_APP] : NULL; }
static BOOL HcBusy(void) {
    return g_hcHelper || (g_hcClient.phase!=SC_IO_IDLE && g_hcClient.phase!=SC_IO_DONE);
}
static const ScRow *HcRow(void) {
    int i=(int)SendMessageW(g_hcList,LB_GETCURSEL,0,0);
    return i>=0 && i<g_hcRowCount ? &g_hcView.rows[g_hcRows[i]] : NULL;
}
static void HcShow(int id,BOOL show) { ShowWindow(HcField(id),show ? SW_SHOW : SW_HIDE); }
static void HcEnable(int id,BOOL enable) { EnableWindow(HcField(id),enable); }
static void HcSetNumber(HWND edit,int value) {
    if (GetFocus()==edit) return;
    wchar_t text[32]; _snwprintf(text,32,L"%d",value); SetWindowTextW(edit,text);
}
static int HcNumber(int id,int low,int high,int *value) {
    wchar_t text[24]; int n=GetWindowTextW(HcField(id),text,24); uint32_t v=0;
    if (n<1 || n>10) return 0;
    for (int i=0;i<n;i++) {
        unsigned d=(unsigned)(text[i]-L'0');
        if (d>9 || v>(UINT32_MAX-d)/10) return 0;
        v=v*10+d;
    }
    if (v>(uint32_t)high || v<(uint32_t)low) return 0;
    *value=(int)v; return 1;
}
/* The window class is discovery, never identity. Match the real process image
   against the suite/discovered/repository paths before connecting or UAC. */
static BOOL HcImageAllowed(const wchar_t *image) {
    if (g_hcApp<0 || g_hcApp>3) return FALSE;
    const wchar_t *exe=g_openIdentities[g_hcIdentity[g_hcApp]].exeName;
    wchar_t path[MAX_PATH];
    const wchar_t *known=g_hcApp==0 ? g_dnsDir : g_hcApp==1 ? g_kblDir : g_hcApp==2 ? g_audioSwitcherDir : NULL;
    if (known && known[0]) {
        int n=_snwprintf(path,MAX_PATH,L"%s\\%s",known,exe);
        if (n>0 && n<MAX_PATH && ScFullEqual(path,image)) return TRUE;
    }
    int n=_snwprintf(path,MAX_PATH,L"%s\\%s\\%s",g_suiteDir,g_hcSubdirs[g_hcApp],exe);
    if (n>0 && n<MAX_PATH && ScFullEqual(path,image)) return TRUE;
    const wchar_t *prefix[]={L"",L"\\.."};
    for (int i=0;i<2;i++) {
        n=_snwprintf(path,MAX_PATH,L"%s%s\\%s\\%s",g_exeDir,prefix[i],g_hcRepoDirs[g_hcApp],exe);
        if (n>0 && n<MAX_PATH && ScFullEqual(path,image)) return TRUE;
    }
    return FALSE;
}
static BOOL HcTarget(DWORD *pid,uint64_t *session,wchar_t *image) {
    if (g_hcApp<0 || g_hcApp>3) return FALSE;
    HWND app=FindWindowW(g_openIdentities[g_hcIdentity[g_hcApp]].windowClass,NULL);
    *pid=0; if (!app) return FALSE;
    GetWindowThreadProcessId(app,pid);
    HANDLE process=*pid ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,*pid) : NULL;
    DWORD n=MAX_PATH,code=0;
    BOOL ok=process && GetExitCodeProcess(process,&code) && code==STILL_ACTIVE &&
        QueryFullProcessImageNameW(process,0,image,&n) && n<MAX_PATH && HcImageAllowed(image);
    *session=ok ? ScProcessSession(process) : 0;
    if (process) CloseHandle(process);
    return ok && *session;
}
static void HcUnavailable(void) {
    g_hcLive=FALSE; g_hcRowCount=0;
    SetWindowTextW(g_hcStamp,L"Live snapshot unavailable; no runtime health or saved-state acknowledgment is inferred.");
    SendMessageW(g_hcList,LB_RESETCONTENT,0,0);
    SetWindowTextW(g_hcSummary,L"Live controls unavailable. Open the app explicitly, or update both Hub and its companion using the catalogue. Older builds and unverified processes are not controlled. Refresh never starts an app or changes settings.");
    HcUpdate();
}
static void HcRequest(uint32_t op,int row,int value) {
    if (HcBusy() || g_hcApp>3) return;
    DWORD pid; uint64_t session; wchar_t image[MAX_PATH];
    if (!HcTarget(&pid,&session,image)) { HcUnavailable(); return; }
    if (op!=SC_GET && (!g_hcLive || pid!=g_hcView.pid || session!=g_hcView.session)) {
        HcUnavailable(); HcNotice(L"App restarted or changed. Refresh before making a change."); return;
    }
    ScRequest q; memset(&q,0,sizeof(q));
    q.magic=SC_MAGIC; q.version=SC_VERSION; q.bytes=sizeof(q); q.app=(uint32_t)g_hcApp+1;
    q.pid=pid; q.session=session; q.sequence=HcSequence(); q.op=op; q.row=row; q.value=value; q.expires=1;
    if (op!=SC_GET) {
        q.generation=g_hcView.generation;
        if (ScPolicy(&q,&g_hcView,g_hcApp==0 ? SC_PEER_ADMIN_APP : SC_PEER_HUB)!=SC_OK) {
            HcNotice(L"That control is unavailable for this row. Refresh and select a current row."); return;
        }
    }
    if (g_hcApp==0 && op!=SC_GET) {
        wchar_t args[256];
        _snwprintf(args,256,L"--hub-control %lu %llu %llu %llu %u %d",(unsigned long)q.pid,
            (unsigned long long)q.session,(unsigned long long)q.generation,(unsigned long long)q.sequence,q.op,q.value);
        unsigned serial=g_hcSerial; /* ShellExecute/UAC can pump window messages. */
        SHELLEXECUTEINFOW launch; ZeroMemory(&launch,sizeof(launch)); launch.cbSize=sizeof(launch);
        launch.fMask=SEE_MASK_NOCLOSEPROCESS|SEE_MASK_FLAG_NO_UI; launch.hwnd=g_hcWindow;
        launch.lpVerb=L"runas"; launch.lpFile=image; launch.lpParameters=args; launch.nShow=SW_HIDE;
        if (!ShellExecuteExW(&launch) || !launch.hProcess) {
            if (g_hcSerial!=serial) return;
            HcNotice(GetLastError()==ERROR_CANCELLED ? L"UAC cancelled. No control request sent." : L"Windows could not start the Pilot command helper. No retry was made."); return;
        }
        g_hcHelper=launch.hProcess; g_hcHelperSerial=serial;
        if (g_hcSerial!=serial) return;
        HcNotice(L"Pilot command awaiting acknowledgment. Accepted work may continue in Pilot; no automatic retry.");
    } else {
        g_hcIoSerial=g_hcSerial;
        if (!ScClientBegin(&g_hcClient,&q,image)) {
            HcUnavailable();
            if (op!=SC_GET) HcNotice(g_hcClient.result==SC_IO_UNKNOWN ?
                L"Outcome unknown: Windows did not confirm delivery. Refresh before deciding whether to repeat; no automatic retry." :
                L"App identity or adapter unavailable. No automatic retry was made; use its native window.");
            return;
        }
        if (op!=SC_GET) HcNotice(L"Sending explicit change to the app. Waiting for acknowledgment...");
    }
    g_hcNextPoll=GetTickCount64()+1500; HcUpdate();
}
static void HcAccept(const ScSnapshot *s) {
    const ScRow *old=HcRow(); int selected=old ? old->id : SC_NO_ROW;
    BOOL same=g_hcLive && s->pid==g_hcView.pid && s->session==g_hcView.session && s->generation==g_hcView.generation;
    int top=(int)SendMessageW(g_hcList,LB_GETTOPINDEX,0,0);
    g_hcView=*s; g_hcLive=TRUE; g_hcSnapshotAt=GetTickCount64(); g_hcRowCount=0;
    SendMessageW(g_hcList,WM_SETREDRAW,FALSE,0); SendMessageW(g_hcList,LB_RESETCONTENT,0,0);
    SendMessageW(HcField(HC_EFFECT),CB_RESETCONTENT,0,0);
    wchar_t text[1200]; ScWide(text,1200,s->summary); SetWindowTextW(g_hcSummary,text);
    for (uint32_t i=0;i<s->count;i++) {
        const ScRow *r=&s->rows[i];
        if (r->kind==SC_EFFECT_ROW) {
            ScWide(text,1200,r->label);
            LRESULT item=SendMessageW(HcField(HC_EFFECT),CB_ADDSTRING,0,(LPARAM)text);
            if (item>=0) SendMessageW(HcField(HC_EFFECT),CB_SETITEMDATA,item,r->id);
        } else {
            int item=g_hcRowCount; g_hcRows[g_hcRowCount++]=(int)i;
            ScWide(text,1200,r->label);
            SendMessageW(g_hcList,LB_ADDSTRING,0,(LPARAM)text);
            if (same && r->id==selected) SendMessageW(g_hcList,LB_SETCURSEL,item,0);
        }
    }
    if (same && top>=0) SendMessageW(g_hcList,LB_SETTOPINDEX,top,0);
    SendMessageW(g_hcList,WM_SETREDRAW,TRUE,0); InvalidateRect(g_hcList,NULL,FALSE);
    HcSetNumber(HcField(HC_MASTER),s->value);
    SetWindowTextW(HcField(HC_AUTO),s->value ? L"Turn Auto off (UAC)" : L"Turn Auto on (UAC)");
    int interval=-1;
    for (int i=0;i<6;i++) if (s->value2==g_hcIntervals[i]) interval=i;
    SendMessageW(HcField(HC_INTERVAL),CB_SETCURSEL,interval,0); /* custom saved values are never normalized */
    HcUpdate();
}
static void HubControlsPoll(void) {
    if (g_hcWindow && g_hcLive) {
        wchar_t stamp[160];
        _snwprintf(stamp,160,L"Local app snapshot: %llu seconds ago. Editing pauses refresh; the app revalidates commands.",
            (unsigned long long)HcSnapshotAge());
        SetWindowTextW(g_hcStamp,stamp);
    }
    if (ScClientPoll(&g_hcClient) && g_hcWindow && g_hcIoSerial==g_hcSerial) {
        if (g_hcClient.result==SC_IO_OK) {
            HcAccept(&g_hcClient.reply);
            if (g_hcClient.request.op!=SC_GET) {
                uint32_t status=g_hcClient.reply.status;
                HcNotice(status==SC_OK ? L"Accepted by the app. Saved/pending/live results remain distinct; see its status above." :
                    status==SC_STALE ? L"State changed; command refused. Review the refreshed state before trying again." :
                    L"The app could not fully apply this request. State may have changed; review the returned status.");
            }
        } else {
            HcUnavailable();
            HcNotice(g_hcClient.request.op==SC_GET ? L"Adapter did not return a valid current snapshot. Native controls remain available." :
                L"Outcome unknown: acknowledgment was lost or timed out. Refresh before deciding whether to repeat; Hub will not retry a change.");
        }
        g_hcNextPoll=GetTickCount64()+1500;
    }
    if (g_hcHelper && WaitForSingleObject(g_hcHelper,0)==WAIT_OBJECT_0) {
        DWORD code=10; GetExitCodeProcess(g_hcHelper,&code); CloseHandle(g_hcHelper); g_hcHelper=NULL;
        if (g_hcWindow && g_hcHelperSerial==g_hcSerial) {
            HcNotice(code==SC_OK ? L"Pilot acknowledged the command. A test or DNS change can still be running; refreshed state follows." :
                code==SC_STALE ? L"Pilot changed while UAC was open; command refused. Refresh and review before retrying." :
                code==10 ? L"Pilot outcome unknown. Refresh before deciding whether to repeat; no automatic retry." :
                L"Pilot refused or could not apply the command. Review its current state; no automatic retry.");
            g_hcNextPoll=0; HcUpdate();
        }
    }
    if (!g_hcWindow || g_hcApp>3 || HcBusy() || GetTickCount64()<g_hcNextPoll) return;
    HWND focus=GetFocus();
    if (focus==HcField(HC_VALUE) || focus==HcField(HC_MASTER) || focus==HcField(HC_SPEED) ||
        focus==HcField(HC_EFFECT) || focus==HcField(HC_INTERVAL)) return;
    g_hcNextPoll=GetTickCount64()+1500; HcRequest(SC_GET,SC_NO_ROW,0);
}
static void HcUpdate(void) {
    if (!g_hcWindow) return;
    const ScRow *row=HcRow(); BOOL live=g_hcLive && !HcBusy(), lighting=g_hcApp==1,audio=g_hcApp==2,weather=g_hcApp==3,dns=g_hcApp==0;
    BOOL level=row && (row->kind==SC_LIGHT || row->kind==SC_ENDPOINT || row->kind==SC_SESSION);
    for (int id=HC_VALUE;id<=HC_REFRESH;id++) HcShow(id,FALSE);
    ShowWindow(g_hcValueLabel,level); ShowWindow(g_hcEffectLabel,lighting); ShowWindow(g_hcSpeedLabel,lighting);
    ShowWindow(g_hcMasterLabel,lighting);
    if (dns) {
        int ids[]={HC_AUTO,HC_INTERVAL,HC_INTERVAL_SET,HC_TEST,HC_APPLY};
        for (int i=0;i<5;i++) { HcShow(ids[i],TRUE); HcEnable(ids[i],live); }
        if (g_hcView.flags&SC_BUSY) { HcEnable(HC_TEST,FALSE); HcEnable(HC_APPLY,FALSE); }
    }
    if (lighting) {
        if (g_hcView.flags&SC_PAUSED) live=FALSE;
        int ids[]={HC_MASTER,HC_MASTER_SET,HC_EFFECT,HC_EFFECT_SET,HC_SPEED,HC_SPEED_SET};
        for (int i=0;i<6;i++) { HcShow(ids[i],TRUE); HcEnable(ids[i],live && (i<2 || (row && row->kind==SC_LIGHT))); }
    }
    if (audio || weather) {
        HcShow(HC_REFRESH,TRUE); HcEnable(HC_REFRESH,live);
        SetWindowTextW(HcField(HC_REFRESH),weather ? L"Refresh forecast" : L"Refresh audio");
    }
    if (level) {
        HcShow(HC_VALUE,TRUE); HcShow(HC_SET,TRUE); HcShow(HC_TOGGLE,TRUE);
        HcEnable(HC_VALUE,live && row->value>=0); HcEnable(HC_SET,live && row->value>=0); HcEnable(HC_TOGGLE,live && row->value>=0);
        SetWindowTextW(g_hcValueLabel,lighting ? L"Output brightness (0-100)" : L"Volume (0-1000)");
        HcSetNumber(HcField(HC_VALUE),row->value);
        SetWindowTextW(HcField(HC_TOGGLE),lighting ? ((row->flags&SC_ON) ? L"Turn output off" : L"Turn output on") :
            ((row->flags&SC_ON) ? L"Mute" : L"Unmute"));
        if (lighting) {
            HcSetNumber(HcField(HC_SPEED),row->extra);
            for (int i=0;i<SendMessageW(HcField(HC_EFFECT),CB_GETCOUNT,0,0);i++)
                if (SendMessageW(HcField(HC_EFFECT),CB_GETITEMDATA,i,0)==row->choice)
                    SendMessageW(HcField(HC_EFFECT),CB_SETCURSEL,i,0);
        }
    }
    BOOL select=row && ((audio && row->kind==SC_ENDPOINT) || (weather && row->kind==SC_PLACE));
    HcShow(HC_SELECT,select); HcEnable(HC_SELECT,live && !(row && (row->flags&SC_PAUSED)));
    SetWindowTextW(HcField(HC_SELECT),weather ? L"Use saved place" : L"Make default output");
    wchar_t label[512];
    if (row) {
        wchar_t title[192],detail[256]; ScWide(title,192,row->label); ScWide(detail,256,row->detail);
        _snwprintf(label,512,L"%s\r\n%s",title,detail); label[511]=0;
    } else wcscpy(label,L"Select a current row to view its controls. Advanced settings stay in the native window.");
    SetWindowTextW(g_hcSelected,label);
    HcEnable(HC_GET,!HcBusy() && g_hcApp<4);
    HcEnable(HC_NATIVE,g_hcApp!=5 && g_hcApp<6); /* never relaunch security-blocked Guard */
}
static void HcPage(void) {
    ++g_hcSerial; ScClientCancel(&g_hcClient); g_hcLive=FALSE;
    memset(&g_hcView,0,sizeof(g_hcView)); g_hcRowCount=0;
    SendMessageW(g_hcList,LB_RESETCONTENT,0,0); SendMessageW(HcField(HC_EFFECT),CB_RESETCONTENT,0,0);
    SetWindowTextW(g_hcStamp,L"No live snapshot. Native/private/host boundaries remain in effect.");
    HcNotice(L"Local/private runtime view only. No app is launched by opening or refreshing this page.");
    if (g_hcApp<4) { HcUnavailable(); g_hcNextPoll=0; }
    else {
        const wchar_t *boundary=g_hcApp==4 ? L"Notes stays private in its native composer. It alone owns the durable outbox, transport keys and receipts. Queued is not Saved; Saved is not Read. Hub does not read or write that queue, export notes or retry the blocked hosted service. Use Native window explicitly to compose." :
            g_hcApp==5 ? L"Guard keeps its existing security/privilege boundary. No device-policy adapter is enabled in this build. Hub will not retry a security-blocked Guard launch or move its controller into the Hub. Existing safe native device controls remain separate; no exclusion, bypass or broad elevation." :
            g_hcApp==8 ? L"Spatial HUD remains inside Minecraft/Fabric. Its in-game rendering and settings cannot be acknowledged from Hub. Keep using the catalogue's existing install/version/profile tools and the mod's native controls." :
            L"This independent Orca plugin remains inside Orca's host. Use the catalogue's existing install/version/setup tools and the plugin's supported controls. Automatic processed-current-slice preview remains blocked on a supported final-output handoff; no guessed callback, watcher or mapped-original overwrite.";
        SetWindowTextW(g_hcSummary,boundary); HcUpdate();
    }
}
static HWND HcCreate(const wchar_t *kind,const wchar_t *text,DWORD style,int id) {
    HWND child=CreateWindowExW(0,kind,text,WS_CHILD|WS_VISIBLE|style,0,0,1,1,g_hcWindow,(HMENU)(INT_PTR)id,g_hInst,NULL);
    if (id>=HC_APP && id<=HC_REFRESH) g_hcFields[id-HC_APP]=child;
    return child;
}
static void HcMove(HWND hwnd,int x,int y,int w,int h,int dpi) { MoveWindow(hwnd,S(x,dpi)-g_hcScrollX,S(y,dpi)-g_hcScrollY,S(w,dpi),S(h,dpi),TRUE); }
static void HcFonts(void) {
    int dpi=GetWinDpi(g_hcWindow);
    HFONT old=g_hcFont,oldTitle=g_hcTitleFont;
    g_hcFont=CreateFontW(-S(13,dpi),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
    g_hcTitleFont=CreateFontW(-S(20,dpi),0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
    for (HWND child=GetWindow(g_hcWindow,GW_CHILD);child;child=GetWindow(child,GW_HWNDNEXT))
        SendMessageW(child,WM_SETFONT,(WPARAM)g_hcFont,TRUE);
    SendMessageW(g_hcList,LB_SETITEMHEIGHT,0,S(54,dpi));
    if (old) DeleteObject(old); if (oldTitle) DeleteObject(oldTitle);
}
static void HcLayout(void) {
    if (!g_hcWindow || g_hcLayoutBusy) return;
    g_hcLayoutBusy=TRUE;
    int dpi=GetWinDpi(g_hcWindow),w=784,h=560; RECT r;
    /* A small/high-DPI work area gets native scrolling, never inaccessible
       clipped controls or an out-of-monitor minimum size. */
    for (int pass=0;pass<3;pass++) {
        GetClientRect(g_hcWindow,&r);
        w=max(784,MulDiv(r.right,96,dpi)); h=max(560,MulDiv(r.bottom,96,dpi));
        SCROLLINFO horizontal={sizeof(horizontal),SIF_RANGE|SIF_PAGE|SIF_POS,0,S(w,dpi)-1,(UINT)r.right,g_hcScrollX,0};
        SCROLLINFO vertical={sizeof(vertical),SIF_RANGE|SIF_PAGE|SIF_POS,0,S(h,dpi)-1,(UINT)r.bottom,g_hcScrollY,0};
        SetScrollInfo(g_hcWindow,SB_HORZ,&horizontal,TRUE); SetScrollInfo(g_hcWindow,SB_VERT,&vertical,TRUE);
        g_hcScrollX=GetScrollPos(g_hcWindow,SB_HORZ); g_hcScrollY=GetScrollPos(g_hcWindow,SB_VERT);
    }
    int half=(w-64)/2,x=40+half;
    HcMove(g_hcApps,24,82,248,240,dpi);
    HcMove(HcField(HC_GET),w-304,82,128,32,dpi); HcMove(HcField(HC_NATIVE),w-164,82,140,32,dpi);
    int top=h<600 ? 248 : 272,barY=h<600 ? 208 : 224;
    HcMove(g_hcStamp,24,116,w-48,16,dpi);
    HcMove(g_hcSummary,24,132,w-48,h<600 ? 64 : 76,dpi);
    HcMove(g_hcList,24,top,half,h-top-64,dpi); HcMove(g_hcSelected,x,top,half,44,dpi);
    HcMove(g_hcValueLabel,x,top+54,174,22,dpi);
    HcMove(HcField(HC_VALUE),x,top+80,68,30,dpi); HcMove(HcField(HC_SET),x+76,top+80,94,30,dpi);
    HcMove(HcField(HC_TOGGLE),x,top+122,154,32,dpi); HcMove(HcField(HC_SELECT),x+162,top+122,half-162,32,dpi);
    if (g_hcApp==3) HcMove(HcField(HC_SELECT),x,top+60,180,32,dpi);
    HcMove(g_hcEffectLabel,x,top+164,half,22,dpi); HcMove(HcField(HC_EFFECT),x,top+190,half-110,250,dpi);
    HcMove(HcField(HC_EFFECT_SET),x+half-100,top+190,100,30,dpi);
    HcMove(g_hcSpeedLabel,x+182,top+54,half-182,22,dpi);
    HcMove(HcField(HC_SPEED),x+182,top+80,50,30,dpi); HcMove(HcField(HC_SPEED_SET),x+240,top+80,half-240,30,dpi);
    HcMove(g_hcMasterLabel,24,barY,174,32,dpi); HcMove(HcField(HC_MASTER),202,barY,82,32,dpi); HcMove(HcField(HC_MASTER_SET),296,barY,124,32,dpi);
    HcMove(HcField(HC_REFRESH),24,barY,160,32,dpi);
    HcMove(HcField(HC_AUTO),24,barY,154,32,dpi); HcMove(HcField(HC_INTERVAL),186,barY,126,240,dpi);
    HcMove(HcField(HC_INTERVAL_SET),320,barY,106,32,dpi); HcMove(HcField(HC_TEST),434,barY,120,32,dpi); HcMove(HcField(HC_APPLY),562,barY,190,32,dpi);
    HcMove(g_hcNotice,24,h-48,w-48,40,dpi);
    g_hcLayoutBusy=FALSE;
}
static void HcScroll(int bar,int command) {
    SCROLLINFO info={sizeof(info),SIF_ALL,0,0,0,0,0};
    if (!GetScrollInfo(g_hcWindow,bar,&info)) return;
    int pos=info.nPos,line=S(28,GetWinDpi(g_hcWindow));
    if (command==SB_LINEUP) pos-=line;
    else if (command==SB_LINEDOWN) pos+=line;
    else if (command==SB_PAGEUP) pos-=max(line,(int)info.nPage-line);
    else if (command==SB_PAGEDOWN) pos+=max(line,(int)info.nPage-line);
    else if (command==SB_THUMBTRACK || command==SB_THUMBPOSITION) pos=info.nTrackPos;
    else if (command==SB_TOP) pos=0;
    else if (command==SB_BOTTOM) pos=info.nMax;
    else return;
    info.fMask=SIF_POS; info.nPos=pos; SetScrollInfo(g_hcWindow,bar,&info,TRUE);
    g_hcScrollX=GetScrollPos(g_hcWindow,SB_HORZ); g_hcScrollY=GetScrollPos(g_hcWindow,SB_VERT);
    HcLayout(); InvalidateRect(g_hcWindow,NULL,FALSE);
}
/* IsDialogMessage owns Tab/arrows; bring its newly focused native child into
   the scrollable viewport instead of silently focusing an offscreen control. */
static void HcFocusVisible(void) {
    HWND focus=GetFocus(); RECT child,client;
    if (!g_hcWindow || !focus || !IsChild(g_hcWindow,focus) || !GetWindowRect(focus,&child)) return;
    MapWindowPoints(NULL,g_hcWindow,(POINT *)&child,2); GetClientRect(g_hcWindow,&client);
    int oldX=g_hcScrollX,oldY=g_hcScrollY,x=oldX,y=oldY;
    if (child.left<0) x+=child.left; else if (child.right>client.right) x+=child.right-client.right;
    if (child.top<0) y+=child.top; else if (child.bottom>client.bottom) y+=child.bottom-client.bottom;
    SCROLLINFO horizontal={sizeof(horizontal),SIF_POS,0,0,0,x,0},vertical={sizeof(vertical),SIF_POS,0,0,0,y,0};
    SetScrollInfo(g_hcWindow,SB_HORZ,&horizontal,TRUE); SetScrollInfo(g_hcWindow,SB_VERT,&vertical,TRUE);
    g_hcScrollX=GetScrollPos(g_hcWindow,SB_HORZ); g_hcScrollY=GetScrollPos(g_hcWindow,SB_VERT);
    if (oldX!=g_hcScrollX || oldY!=g_hcScrollY) {
        HcLayout(); InvalidateRect(g_hcWindow,NULL,FALSE);
    }
}
static void HcCommand(int id) {
    const ScRow *row=HcRow(); int value=0;
    if (id==HC_NATIVE) {
        if (g_hcApp==0) HandleActionCommand(g_hcWindow,ID_DNS_OPEN);
        else if (g_hcApp==1) HandleActionCommand(g_hcWindow,ID_KBL_OPEN);
        else if (g_hcApp==2) HandleActionCommand(g_hcWindow,ID_AUDIOSWITCHER_OPEN);
        else if (g_hcApp==4) HandleActionCommand(g_hcWindow,ID_NOTES_OPEN);
        else if (g_hcApp==3) {
            for (int i=BUILTIN_CARD_COUNT;i<g_cardCount;i++) if (!_wcsicmp(g_cards[i].id,L"weatherradar")) { HandleVerb(i,L"open"); break; }
        }
        return;
    }
    if (id==HC_GET) { HcRequest(SC_GET,SC_NO_ROW,0); return; }
    if (id==HC_AUTO) { HcRequest(SC_PRIMARY,SC_NO_ROW,!g_hcView.value); return; }
    if (id==HC_TEST || id==HC_APPLY || id==HC_REFRESH) { HcRequest(id==HC_TEST ? SC_TEST : id==HC_APPLY ? SC_APPLY : SC_REFRESH,SC_NO_ROW,0); return; }
    if (id==HC_INTERVAL_SET) {
        int i=(int)SendMessageW(HcField(HC_INTERVAL),CB_GETCURSEL,0,0);
        if (i>=0 && i<6) HcRequest(SC_SECONDARY,SC_NO_ROW,g_hcIntervals[i]);
        else HcNotice(L"Select a native interval preset. The existing custom interval is preserved until you explicitly change it.");
        return;
    }
    if (id==HC_MASTER_SET) {
        if (HcNumber(HC_MASTER,0,1000,&value)) HcRequest(SC_PRIMARY,SC_NO_ROW,value);
        else HcNotice(L"Enter a whole master level from 0 to 1000. Nothing was changed.");
        return;
    }
    if (!row) { HcNotice(L"Select a current row first."); return; }
    if (id==HC_SET && HcNumber(HC_VALUE,0,g_hcApp==1 ? 100 : 1000,&value)) HcRequest(SC_VALUE,row->id,value);
    else if (id==HC_SPEED_SET && HcNumber(HC_SPEED,1,50,&value)) HcRequest(SC_SPEED,row->id,value);
    else if (id==HC_TOGGLE) HcRequest(g_hcApp==1 ? SC_ENABLE : SC_MUTE,row->id,g_hcApp==1 ? !(row->flags&SC_ON) : !!(row->flags&SC_ON));
    else if (id==HC_SELECT) HcRequest(SC_SELECT,row->id,0);
    else if (id==HC_EFFECT_SET) {
        int i=(int)SendMessageW(HcField(HC_EFFECT),CB_GETCURSEL,0,0);
        if (i>=0) HcRequest(SC_EFFECT,row->id,(int)SendMessageW(HcField(HC_EFFECT),CB_GETITEMDATA,i,0));
        else HcNotice(L"Select a procedural effect. Input-reactive effects stay in native controls.");
    } else HcNotice(L"Enter a whole number in the labelled range. Nothing was changed.");
}
static LRESULT CALLBACK HcWndProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    switch (msg) {
    case WM_NCCREATE: g_hcWindow=hwnd; return DefWindowProcW(hwnd,msg,wp,lp);
    case WM_CREATE: {
        ApplyModernWindowFrame(hwnd); g_hcBrush=CreateSolidBrush(COL_BG); g_hcInput=CreateSolidBrush(COL_CARD_BG);
        ZeroMemory(g_hcFields,sizeof(g_hcFields)); g_hcScrollX=g_hcScrollY=0;
        g_hcApps=HcCreate(L"COMBOBOX",L"",WS_TABSTOP|CBS_DROPDOWNLIST|WS_VSCROLL,HC_APP);
        for (int i=0;i<9;i++) SendMessageW(g_hcApps,CB_ADDSTRING,0,(LPARAM)g_hcNames[i]);
        SendMessageW(g_hcApps,CB_SETCURSEL,g_hcApp,0);
        HcCreate(L"BUTTON",L"Refresh status",WS_TABSTOP|BS_OWNERDRAW,HC_GET);
        HcCreate(L"BUTTON",L"Native window",WS_TABSTOP|BS_OWNERDRAW,HC_NATIVE);
        g_hcStamp=HcCreate(L"STATIC",L"",SS_NOPREFIX|SS_ENDELLIPSIS,0);
        g_hcSummary=HcCreate(L"EDIT",L"",ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL|WS_VSCROLL|WS_TABSTOP,0);
        g_hcList=HcCreate(L"LISTBOX",L"",LBS_NOTIFY|LBS_OWNERDRAWFIXED|LBS_HASSTRINGS|LBS_NOINTEGRALHEIGHT|WS_VSCROLL|WS_TABSTOP,HC_LIST);
        g_hcSelected=HcCreate(L"STATIC",L"",SS_NOPREFIX,0);
        g_hcValueLabel=HcCreate(L"STATIC",L"Volume",0,0); g_hcEffectLabel=HcCreate(L"STATIC",L"Procedural effect",0,0);
        g_hcSpeedLabel=HcCreate(L"STATIC",L"Speed (1-50 = 0.1x-5.0x)",0,0); g_hcMasterLabel=HcCreate(L"STATIC",L"Exact master (0-1000)",SS_CENTERIMAGE,0);
        int edits[]={HC_VALUE,HC_SPEED,HC_MASTER};
        for (int i=0;i<3;i++) { HWND edit=HcCreate(L"EDIT",L"",WS_TABSTOP|ES_AUTOHSCROLL,edits[i]); SendMessageW(edit,EM_SETLIMITTEXT,10,0); }
        HcCreate(L"COMBOBOX",L"",WS_TABSTOP|CBS_DROPDOWNLIST|WS_VSCROLL,HC_EFFECT);
        HcCreate(L"COMBOBOX",L"",WS_TABSTOP|CBS_DROPDOWNLIST|WS_VSCROLL,HC_INTERVAL);
        for (int i=0;i<6;i++) {
            wchar_t text[32]; if (!i) wcscpy(text,L"Auto / live watch"); else _snwprintf(text,32,L"%d minutes",g_hcIntervals[i]);
            SendMessageW(HcField(HC_INTERVAL),CB_ADDSTRING,0,(LPARAM)text);
        }
        const struct { int id; const wchar_t *label; } buttons[]={
            {HC_SET,L"Set level"},{HC_TOGGLE,L"Mute"},{HC_SELECT,L"Select"},{HC_EFFECT_SET,L"Set effect"},
            {HC_SPEED_SET,L"Set speed"},{HC_MASTER_SET,L"Set master"},{HC_AUTO,L"Auto (UAC)"},{HC_INTERVAL_SET,L"Set (UAC)"},
            {HC_TEST,L"Test (UAC)"},{HC_APPLY,L"Apply fastest (UAC)"},{HC_REFRESH,L"Refresh forecast"}};
        for (size_t i=0;i<sizeof(buttons)/sizeof(buttons[0]);i++) HcCreate(L"BUTTON",buttons[i].label,WS_TABSTOP|BS_OWNERDRAW,buttons[i].id);
        g_hcNotice=HcCreate(L"STATIC",L"",SS_NOPREFIX,0);
        HcFonts(); HcLayout(); HcPage(); return 0;
    }
    case WM_HSCROLL: case WM_VSCROLL: HcScroll(msg==WM_HSCROLL ? SB_HORZ : SB_VERT,LOWORD(wp)); return 0;
    case WM_MOUSEWHEEL: {
        int delta=GET_WHEEL_DELTA_WPARAM(wp);
        for (int i=0;i<3*abs(delta/WHEEL_DELTA);i++) HcScroll(SB_VERT,delta>0 ? SB_LINEUP : SB_LINEDOWN);
        return 0;
    }
    case WM_SIZE: HcLayout(); InvalidateRect(hwnd,NULL,FALSE); return 0;
    case WM_DPICHANGED: {
        HcFonts(); const RECT *r=(const RECT *)lp;
        if (r) SetWindowPos(hwnd,NULL,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);
        HcLayout(); return 0;
    }
    case WM_GETMINMAXINFO: {
        MINMAXINFO *m=(MINMAXINFO *)lp; int dpi=GetWinDpi(hwnd);
        MONITORINFO monitor; ZeroMemory(&monitor,sizeof(monitor)); monitor.cbSize=sizeof(monitor);
        RECT work={0,0,S(800,dpi),S(680,dpi)};
        if (GetMonitorInfoW(MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST),&monitor)) work=monitor.rcWork;
        int width=work.right-work.left,height=work.bottom-work.top;
        m->ptMinTrackSize.x=min(S(800,dpi),width); m->ptMinTrackSize.y=min(S(620,dpi),height); return 0;
    }
    case WM_COMMAND:
        if (LOWORD(wp)==IDCANCEL) { DestroyWindow(hwnd); return 0; }
        if (LOWORD(wp)==HC_APP && HIWORD(wp)==CBN_SELCHANGE) {
            g_hcApp=(int)SendMessageW(g_hcApps,CB_GETCURSEL,0,0); HcPage(); HcLayout();
        } else if (LOWORD(wp)==HC_LIST && HIWORD(wp)==LBN_SELCHANGE) HcUpdate();
        else if (HIWORD(wp)==BN_CLICKED) HcCommand(LOWORD(wp));
        return 0;
    case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX: {
        HDC dc=(HDC)wp; BOOL input=(HWND)lp==g_hcList || (HWND)lp==g_hcSummary || msg!=WM_CTLCOLORSTATIC;
        SetTextColor(dc,(HWND)lp==g_hcNotice ? COL_TEXT_SECONDARY : COL_TEXT_PRIMARY); SetBkColor(dc,input ? COL_CARD_BG : COL_BG);
        return (LRESULT)(input ? g_hcInput : g_hcBrush);
    }
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT *d=(DRAWITEMSTRUCT *)lp; if (!d) return FALSE;
        int dpi=GetWinDpi(hwnd); HDC dc=d->hDC; int saved=SaveDC(dc); RECT r=d->rcItem; SetBkMode(dc,TRANSPARENT); SelectObject(dc,g_hcFont);
        if (d->CtlID==HC_LIST) {
            HBRUSH b=CreateSolidBrush((d->itemState&ODS_SELECTED) ? COL_SKY_BG : COL_CARD_BG); FillRect(dc,&r,b); DeleteObject(b);
            if (d->itemID!=(UINT)-1 && (int)d->itemID<g_hcRowCount) {
                const ScRow *row=&g_hcView.rows[g_hcRows[d->itemID]]; wchar_t text[512];
                r.left+=S(10,dpi); r.right-=S(8,dpi); r.top+=S(5,dpi); r.bottom=r.top+S(21,dpi);
                ScWide(text,512,row->label); SetTextColor(dc,COL_TEXT_PRIMARY); DrawTextW(dc,text,-1,&r,DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
                r.top+=S(23,dpi); r.bottom+=S(23,dpi); ScWide(text,512,row->detail); SetTextColor(dc,COL_TEXT_SECONDARY);
                DrawTextW(dc,text,-1,&r,DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
            }
        } else {
            HBRUSH brush=CreateSolidBrush((d->itemState&ODS_SELECTED) ? COL_BTN_HOVER : COL_BTN_BG);
            HPEN pen=CreatePen(PS_SOLID,1,(d->itemState&ODS_FOCUS) ? COL_SKY : COL_BTN_BORDER);
            HGDIOBJ ob=SelectObject(dc,brush),op=SelectObject(dc,pen); RoundRect(dc,r.left,r.top,r.right,r.bottom,S(10,dpi),S(10,dpi));
            SelectObject(dc,ob); SelectObject(dc,op); DeleteObject(brush); DeleteObject(pen);
            wchar_t text[96]; GetWindowTextW(d->hwndItem,text,96); SetTextColor(dc,(d->itemState&ODS_DISABLED) ? COL_TEXT_MUTED : COL_TEXT_PRIMARY);
            DrawTextW(dc,text,-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);
            if (d->itemState&ODS_FOCUS) { InflateRect(&r,-S(4,dpi),-S(4,dpi)); DrawFocusRect(dc,&r); }
        }
        if (saved) RestoreDC(dc,saved);
        return TRUE;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc=BeginPaint(hwnd,&ps); int saved=SaveDC(dc); int dpi=GetWinDpi(hwnd); RECT r; GetClientRect(hwnd,&r); FillRect(dc,&r,g_hcBrush);
        SetViewportOrgEx(dc,-g_hcScrollX,-g_hcScrollY,NULL);
        PaintEmblemBlit(dc,S(24,dpi),S(14,dpi),S(44,dpi)); SetBkMode(dc,TRANSPARENT); SelectObject(dc,g_hcTitleFont); SetTextColor(dc,COL_TEXT_PRIMARY);
        RECT title={S(84,dpi),S(12,dpi),max(r.right,S(784,dpi))-S(24,dpi),S(42,dpi)}; DrawTextW(dc,L"App controls",-1,&title,DT_SINGLELINE|DT_VCENTER);
        SelectObject(dc,g_hcFont); SetTextColor(dc,COL_TEXT_SECONDARY); title.top=S(46,dpi); title.bottom=S(68,dpi);
        DrawTextW(dc,L"One interface. Existing app engines and native fallbacks.",-1,&title,DT_SINGLELINE|DT_END_ELLIPSIS);
        if (saved) RestoreDC(dc,saved);
        EndPaint(hwnd,&ps); return 0;
    }
    case WM_CLOSE: DestroyWindow(hwnd); return 0;
    case WM_DESTROY:
        ++g_hcSerial; ScClientCancel(&g_hcClient); g_hcLive=FALSE; g_hcWindow=NULL;
        memset(&g_hcView,0,sizeof(g_hcView));
        if (g_hcFont) DeleteObject(g_hcFont); if (g_hcTitleFont) DeleteObject(g_hcTitleFont);
        if (g_hcBrush) DeleteObject(g_hcBrush); if (g_hcInput) DeleteObject(g_hcInput);
        g_hcFont=NULL; g_hcTitleFont=NULL; g_hcBrush=NULL; g_hcInput=NULL;
        g_hcStamp=g_hcSummary=g_hcList=g_hcSelected=g_hcNotice=NULL; return 0;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}
static void HubControlsShutdown(void) {
    if (g_hcWindow) DestroyWindow(g_hcWindow);
    ScClientCancel(&g_hcClient); /* static buffers remain owned through process exit */
    if (g_hcHelper) { CloseHandle(g_hcHelper); g_hcHelper=NULL; } /* never terminate admitted work */
}
static void HubControlsOpen(HWND owner) {
    if (g_hcWindow) { ShowWindow(g_hcWindow,SW_RESTORE); SetForegroundWindow(g_hcWindow); return; }
    WNDCLASSEXW wc; ZeroMemory(&wc,sizeof(wc)); wc.cbSize=sizeof(wc); wc.lpfnWndProc=HcWndProc;
    wc.hInstance=g_hInst; wc.hCursor=LoadCursorW(NULL,IDC_ARROW); wc.hIcon=g_appIcon; wc.lpszClassName=L"TestsHubControlsV3";
    RegisterClassExW(&wc); int dpi=GetWinDpi(owner);
    MONITORINFO monitor; ZeroMemory(&monitor,sizeof(monitor)); monitor.cbSize=sizeof(monitor);
    RECT work={0,0,S(980,dpi),S(740,dpi)};
    if (GetMonitorInfoW(MonitorFromWindow(owner,MONITOR_DEFAULTTONEAREST),&monitor)) work=monitor.rcWork;
    int width=min(S(980,dpi),work.right-work.left),height=min(S(740,dpi),work.bottom-work.top);
    HWND window=CreateWindowExW(WS_EX_CONTROLPARENT,wc.lpszClassName,L"App controls - Project Hub",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN|WS_HSCROLL|WS_VSCROLL,
        work.left+(work.right-work.left-width)/2,work.top+(work.bottom-work.top-height)/2,width,height,owner,NULL,g_hInst,NULL);
    if (window) { ShowWindow(window,SW_SHOWNORMAL); SetForegroundWindow(window); }
}
