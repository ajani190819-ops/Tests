/* Public project metadata has its own bounded worker/session. It never calls
   the install queue, RELEASED, Notes, Arena, ShellExecute or device operations. */
#include "project_model.h"
#define WM_HUB_PROJECT (WM_APP + 44)
#define HP_RESOURCE 91

static HpFeed *g_hpFeed;
static char g_hpBranch[64];
static LONG g_hpGeneration;
static BOOL g_hpOnline;
static int g_hpSource; /* 0 absent, 1 embedded, 2 disk cache, 3 online */
static wchar_t g_hpNotice[128] = L"Waiting for the selected branch's project snapshot";
static HANDLE g_hpThread, g_hpStop, g_hpWake;
static volatile LONG g_hpClosing;
static HWND g_hpWindow;
static void HubProjectOpen(HWND owner, int page);
static void HubProjectWindowRefresh(void);

static uint64_t HpNow(void) {
    FILETIME ft; GetSystemTimeAsFileTime(&ft);
    ULARGE_INTEGER n; n.LowPart=ft.dwLowDateTime; n.HighPart=ft.dwHighDateTime;
    return n.QuadPart/10000000ULL-11644473600ULL;
}
static void HpWide(const char *text, wchar_t *out, int cap) {
    if (!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text,-1,out,cap)) out[0]=0;
}
static BOOL HpNarrow(const wchar_t *text, char *out, int cap) {
    return WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,text,-1,out,cap,NULL,NULL)>0;
}
static BOOL HpWinPath(const char *branch, const wchar_t *kind, wchar_t *out) {
    /* Hash is only a filename disambiguator, never authentication. The file's
       full branch field is checked independently before any publication. */
    size_t base=0; while (base<MAX_PATH && g_hubCfgDir[base]) base++;
    if (!base || base>MAX_PATH-80) { out[0]=0; return FALSE; }
    uint64_t hash=14695981039346656037ULL;
    for (const unsigned char *p=(const unsigned char *)branch; *p; p++) { hash^=*p; hash*=1099511628211ULL; }
    int n=_snwprintf(out,MAX_PATH,L"%s\\project-%s-%016llx.tsv",g_hubCfgDir,kind,(unsigned long long)hash);
    if (n<0 || n>=MAX_PATH-5) { out[0]=0; return FALSE; }
    return TRUE;
}
static char *HpWinRead(const wchar_t *path, size_t *length) {
    *length=0;
    HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if (file==INVALID_HANDLE_VALUE) return NULL;
    LARGE_INTEGER size; char *bytes=NULL;
    if (GetFileSizeEx(file,&size) && size.QuadPart>0 && size.QuadPart<=HP_MAX_BYTES) {
        bytes=(char *)malloc((size_t)size.QuadPart+1);
        DWORD read=0;
        if (bytes && ReadFile(file,bytes,(DWORD)size.QuadPart,&read,NULL) && read==(DWORD)size.QuadPart) {
            bytes[read]=0; *length=read;
        } else { free(bytes); bytes=NULL; }
    }
    CloseHandle(file); return bytes;
}
static void HpNotify(void) {
    if (!InterlockedCompareExchange(&g_hpClosing,0,0) && g_hwnd) PostMessageW(g_hwnd,WM_HUB_PROJECT,0,0);
}
static BOOL HpPublish(HpFeed *candidate, const char *branch, LONG generation, int source) {
    BOOL accepted=FALSE;
    EnterCriticalSection(&g_cs);
    if (!InterlockedCompareExchange(&g_hpClosing,0,0) &&
        generation==g_hpGeneration && !strcmp(branch,g_hpBranch) &&
        HpCanAccept(g_hpFeed,candidate,branch,HpNow())) {
        HpFeed *old=g_hpFeed; g_hpFeed=candidate; free(old);
        g_hpSource=source; g_hpOnline=source==3;
        wcscpy(g_hpNotice,source==3 ? L"Public checkpoint snapshot" : source==2 ? L"Cached snapshot - checking for newer checkpoints" : L"Included release snapshot - checking for newer checkpoints");
        accepted=TRUE;
    }
    LeaveCriticalSection(&g_cs);
    if (accepted) HpNotify();
    return accepted;
}
static BOOL HpParsePublish(const char *bytes, size_t size, const char *branch, LONG generation, int source) {
    HpFeed *candidate=(HpFeed *)calloc(1,sizeof(*candidate));
    if (!candidate) return FALSE;
    if (HpParse(bytes,size,branch,candidate) && HpPublish(candidate,branch,generation,source)) return TRUE;
    free(candidate); return FALSE;
}
static BOOL HpFeedPath(const char *branch, wchar_t *path, size_t cap) {
    /* Encode every non-unreserved byte, including '/' in branch names. No feed
       text can choose a host, repository, path, redirect or executable. */
    if (!branch || !*branch || strlen(branch)>=64 || strstr(branch,"..") || branch[0]=='/' || strstr(branch,"//") || branch[strlen(branch)-1]=='/') return FALSE;
    char encoded[192]; size_t at=0;
    static const char hex[]="0123456789ABCDEF";
    for (const unsigned char *p=(const unsigned char *)branch; *p; p++) {
        unsigned c=*p;
        if ((c>='A'&&c<='Z') || (c>='a'&&c<='z') || (c>='0'&&c<='9') || c=='-' || c=='_' || c=='.' || c=='~') encoded[at++]=(char)c;
        else { encoded[at++]='%'; encoded[at++]=hex[c>>4]; encoded[at++]=hex[c&15]; }
        if (at>sizeof(encoded)-4) return FALSE;
    }
    encoded[at]=0;
    int n=_snwprintf(path,cap,L"/%s/%s/%S/project-hub/data/project-feed.tsv",REPO_OWNER_W,REPO_NAME_W,encoded);
    return n>0 && (size_t)n<cap;
}
static char *HpFetch(const char *branch, size_t *length) {
    *length=0; wchar_t path[512];
    if (!HpFeedPath(branch,path,512)) return NULL;
    HINTERNET session=WinHttpOpen(L"Tests-ProjectHub-Checkpoints/1",WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0);
    if (!session) return NULL;
    if (!WinHttpSetTimeouts(session,3000,3000,3000,5000)) { WinHttpCloseHandle(session); return NULL; }
    HINTERNET connection=WinHttpConnect(session,L"raw.githubusercontent.com",INTERNET_DEFAULT_HTTPS_PORT,0);
    HINTERNET request=connection ? WinHttpOpenRequest(connection,L"GET",path,NULL,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE):NULL;
    char *bytes=NULL; size_t used=0; BOOL ok=FALSE;
    ULONGLONG started=GetTickCount64();
    if (request) {
        DWORD redirects=WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
        BOOL policy=WinHttpSetOption(request,WINHTTP_OPTION_REDIRECT_POLICY,&redirects,sizeof(redirects));
        DWORD status=0, size=sizeof(status);
        if (policy && WinHttpSendRequest(request,L"Cache-Control: no-cache\r\n",(DWORD)-1L,WINHTTP_NO_REQUEST_DATA,0,0,0) &&
            WinHttpReceiveResponse(request,NULL) &&
            WinHttpQueryHeaders(request,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&status,&size,WINHTTP_NO_HEADER_INDEX) && status==200) {
            bytes=(char *)malloc(HP_MAX_BYTES+1);
            if (bytes) for (;;) {
                if (WaitForSingleObject(g_hpStop,0)!=WAIT_TIMEOUT || GetTickCount64()-started>15000) break;
                char chunk[8192]; DWORD read=0;
                if (!WinHttpReadData(request,chunk,sizeof(chunk),&read)) break;
                if (!read) { ok=TRUE; break; } /* only clean EOF completes a body */
                if (used+read>HP_MAX_BYTES) break;
                memcpy(bytes+used,chunk,read); used+=read;
            }
        }
    }
    if (request) WinHttpCloseHandle(request);
    if (connection) WinHttpCloseHandle(connection);
    WinHttpCloseHandle(session);
    if (!ok || !used) { free(bytes); return NULL; }
    bytes[used]=0; *length=used; return bytes;
}
static DWORD WINAPI HpWorker(LPVOID ignored) {
    (void)ignored; LONG loadedGeneration=-1;
    HANDLE events[2]={g_hpStop,g_hpWake};
    while (WaitForSingleObject(g_hpStop,0)==WAIT_TIMEOUT) {
        char branch[64]; LONG generation;
        EnterCriticalSection(&g_cs); memcpy(branch,g_hpBranch,sizeof(branch)); generation=g_hpGeneration; LeaveCriticalSection(&g_cs);
        if (branch[0]) {
            if (loadedGeneration!=generation) {
                HRSRC resource=FindResourceW(g_hInst,MAKEINTRESOURCEW(HP_RESOURCE),RT_RCDATA);
                HGLOBAL data=resource ? LoadResource(g_hInst,resource):NULL;
                const char *bytes=data ? (const char *)LockResource(data):NULL;
                if (bytes) HpParsePublish(bytes,SizeofResource(g_hInst,resource),branch,generation,1);
                wchar_t cache[MAX_PATH]; size_t size=0;
                char *cached=HpWinPath(branch,L"cache",cache) ? HpWinRead(cache,&size):NULL;
                if (cached) HpParsePublish(cached,size,branch,generation,2);
                free(cached); loadedGeneration=generation;
            }
            size_t size=0; char *bytes=HpFetch(branch,&size);
            BOOL valid=bytes && HpParsePublish(bytes,size,branch,generation,3);
            if (valid) {
                wchar_t cache[MAX_PATH];
                /* A stale in-flight branch result may only touch its own
                   branch-keyed cache, never the newly selected branch. */
                if (HpWinPath(branch,L"cache",cache)) WriteBinaryFileAtomic(cache,(const BYTE *)bytes,(DWORD)size);
            } else {
                EnterCriticalSection(&g_cs);
                if (generation==g_hpGeneration) {
                    g_hpOnline=FALSE;
                    wcscpy(g_hpNotice,bytes ? L"Invalid, old or clock-mismatched feed - last snapshot kept" : L"Offline or feed unavailable - last snapshot kept");
                }
                LeaveCriticalSection(&g_cs); HpNotify();
            }
            free(bytes);
        }
        DWORD wait=WaitForMultipleObjects(2,events,FALSE,60000);
        if (wait==WAIT_OBJECT_0 || wait==WAIT_FAILED) break;
    }
    return 0;
}
static void HubProjectPoll(void) {
    wchar_t selected[64]; char branch[64];
    EnsureActiveBranch(selected,64);
    BOOL supported=HpNarrow(selected,branch,sizeof(branch));
    if (!supported) branch[0]=0;
    EnterCriticalSection(&g_cs);
    BOOL changed=strcmp(branch,g_hpBranch)!=0;
    if (changed) {
        memcpy(g_hpBranch,branch,strlen(branch)+1); g_hpGeneration++;
        free(g_hpFeed); g_hpFeed=NULL; g_hpOnline=FALSE; g_hpSource=0;
        wcscpy(g_hpNotice,supported ? L"Loading the selected branch's project snapshot":L"Branch name is too long for the project feed; app updates are unchanged");
    }
    LeaveCriticalSection(&g_cs);
    if (changed) { if (g_hpWake) SetEvent(g_hpWake); HpNotify(); }
}
static void HubProjectRefresh(void) { HubProjectPoll(); if (g_hpWake) SetEvent(g_hpWake); }
static void HubProjectStart(void) {
    HubProjectPoll();
    g_hpStop=CreateEventW(NULL,TRUE,FALSE,NULL);
    g_hpWake=CreateEventW(NULL,FALSE,FALSE,NULL);
    if (g_hpStop && g_hpWake) g_hpThread=CreateThread(NULL,0,HpWorker,NULL,0,NULL);
    if (!g_hpThread) {
        if (g_hpStop) { CloseHandle(g_hpStop); g_hpStop=NULL; }
        if (g_hpWake) { CloseHandle(g_hpWake); g_hpWake=NULL; }
        wcscpy(g_hpNotice,L"Project feed worker unavailable - restart Hub to retry");
    }
}
static BOOL HubProjectStop(void) {
    InterlockedExchange(&g_hpClosing,1);
    if (g_hpStop) SetEvent(g_hpStop);
    /* Outside the UI loop. Never close the live worker's handles or delete its
       critical section based merely on a timeout. Process teardown owns them. */
    if (g_hpThread && WaitForSingleObject(g_hpThread,20000)!=WAIT_OBJECT_0) return FALSE;
    if (g_hpThread) { CloseHandle(g_hpThread); g_hpThread=NULL; }
    if (g_hpStop) { CloseHandle(g_hpStop); g_hpStop=NULL; }
    if (g_hpWake) { CloseHandle(g_hpWake); g_hpWake=NULL; }
    free(g_hpFeed); g_hpFeed=NULL; return TRUE;
}
static BOOL HpLocalLoad(const char *branch, HpLocal *out) {
    memset(out,0,sizeof(*out));
    if (!HpCopy(out->branch,sizeof(out->branch),branch)) return FALSE;
    wchar_t path[MAX_PATH]; size_t size;
    if (!HpWinPath(branch,L"local",path)) return FALSE;
    char *bytes=HpWinRead(path,&size);
    if (!bytes) {
        DWORD attributes=GetFileAttributesW(path), error=GetLastError();
        /* An unreadable/empty/unsupported existing file is not an empty plan. */
        return attributes==INVALID_FILE_ATTRIBUTES && (error==ERROR_FILE_NOT_FOUND || error==ERROR_PATH_NOT_FOUND);
    }
    BOOL ok=HpLocalParse(bytes,size,branch,out); free(bytes); return ok;
}
static BOOL HpLocalSave(const HpLocal *value) {
    char *bytes=(char *)malloc(65536); wchar_t path[MAX_PATH];
    if (!bytes) return FALSE;
    size_t size=HpLocalFormat(value,bytes,65536);
    BOOL ok=size && HpWinPath(value->branch,L"local",path) && WriteBinaryFileAtomic(path,(const BYTE *)bytes,(DWORD)size);
    free(bytes); return ok;
}
