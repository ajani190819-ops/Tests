/* Local Hub v3 transport. Fixed messages, user/session ACL + peer image checks.
   Servers run on their existing UI timer using PIPE_NOWAIT. Clients use owned
   OVERLAPPED buffers and zero-wait polling. No worker-to-UI pointer or UIPI
   filter change, arbitrary path/command, automatic launch, or public data. */
#ifndef TESTS_SUITE_CONTROL_WIN32_H
#define TESTS_SUITE_CONTROL_WIN32_H
#include <windows.h>
#include <sddl.h>
#include <stdio.h>
#include <wchar.h>
#include "../suite_control_model.h"
#ifndef PIPE_REJECT_REMOTE_CLIENTS
#define PIPE_REJECT_REMOTE_CLIENTS 8
#endif
static inline uint64_t ScProcessSession(HANDLE process) {
    FILETIME c,e,k,u;
    if (!GetProcessTimes(process,&c,&e,&k,&u)) return 0;
    return ((uint64_t)c.dwHighDateTime<<32)|c.dwLowDateTime;
}
static inline void ScPipeName(DWORD pid, wchar_t *out, size_t cap) {
    _snwprintf(out,cap-1,L"\\\\.\\pipe\\TestsSuite.Control.v1.%lu",(unsigned long)pid);
    out[cap-1]=0;
}
static inline int ScCurrentImage(wchar_t *out) {
    DWORD n=GetModuleFileNameW(NULL,out,MAX_PATH);
    return n && n<MAX_PATH;
}
static inline int ScFullEqual(const wchar_t *a, const wchar_t *b) {
    wchar_t aa[MAX_PATH],bb[MAX_PATH];
    DWORD na=GetFullPathNameW(a,MAX_PATH,aa,NULL),nb=GetFullPathNameW(b,MAX_PATH,bb,NULL);
    return na && nb && na<MAX_PATH && nb<MAX_PATH && !_wcsicmp(aa,bb);
}
static inline int ScHubImageAllowed(const wchar_t *image) {
    wchar_t local[MAX_PATH],path[MAX_PATH],self[MAX_PATH];
    DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",local,MAX_PATH);
    if (n && n<MAX_PATH) {
        _snwprintf(path,MAX_PATH-1,L"%s\\Programs\\TestsSuite\\ProjectHub.exe",local); path[MAX_PATH-1]=0;
        if (ScFullEqual(path,image)) return 1;
    }
    if (!ScCurrentImage(self)) return 0;
    wchar_t *slash=wcsrchr(self,L'\\'); if (!slash) return 0; *slash=0;
    const wchar_t *relative[3]={L"\\ProjectHub.exe",L"\\..\\ProjectHub.exe",L"\\..\\project-hub\\ProjectHub.exe"};
    for (int i=0;i<3;i++) {
        int count=_snwprintf(path,MAX_PATH,L"%s%s",self,relative[i]);
        if (count>0 && count<MAX_PATH && ScFullEqual(path,image)) return 1;
    }
    return 0;
}
/* No trust in a PID/name supplied in a message: resolve the actual pipe peer,
   keep its process handle, verify same interactive user/session, reject low
   integrity and AppContainer tokens, and inspect the real image path. */
static inline HANDLE ScPeerProcess(HANDLE pipe, int server, DWORD expectedPid,
                                   const wchar_t *expectedImage, uint32_t *role) {
    typedef BOOL (WINAPI *GetPeerPid)(HANDLE,PULONG);
    GetPeerPid fn=(GetPeerPid)(void *)GetProcAddress(GetModuleHandleW(L"kernel32.dll"),
                              server ? "GetNamedPipeClientProcessId" : "GetNamedPipeServerProcessId");
    ULONG pid=0; *role=0;
    if (!fn || !fn(pipe,&pid) || !pid || (expectedPid && pid!=expectedPid)) return NULL;
    HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,pid);
    HANDLE token=NULL,own=NULL; DWORD state=0,n=0,session=0,ownSession=0;
    BYTE user[1024],ownUser[1024],integrity[1024];
    DWORD container=1; TOKEN_ELEVATION elevation;
    wchar_t image[MAX_PATH],self[MAX_PATH]; DWORD chars=MAX_PATH;
    int ok=process && GetExitCodeProcess(process,&state) && state==STILL_ACTIVE &&
        QueryFullProcessImageNameW(process,0,image,&chars) && chars<MAX_PATH &&
        OpenProcessToken(process,TOKEN_QUERY,&token) &&
        OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&own) &&
        GetTokenInformation(token,TokenUser,user,sizeof(user),&n) &&
        GetTokenInformation(own,TokenUser,ownUser,sizeof(ownUser),&n) &&
        EqualSid(((TOKEN_USER *)user)->User.Sid,((TOKEN_USER *)ownUser)->User.Sid) &&
        GetTokenInformation(token,TokenSessionId,&session,sizeof(session),&n) &&
        GetTokenInformation(own,TokenSessionId,&ownSession,sizeof(ownSession),&n) && session==ownSession &&
        GetTokenInformation(token,TokenIntegrityLevel,integrity,sizeof(integrity),&n) &&
        GetTokenInformation(token,TokenIsAppContainer,&container,sizeof(container),&n) && !container;
    if (ok) {
        PSID sid=((TOKEN_MANDATORY_LABEL *)integrity)->Label.Sid;
        UCHAR count=*GetSidSubAuthorityCount(sid);
        ok=count && *GetSidSubAuthority(sid,count-1)>=SECURITY_MANDATORY_MEDIUM_RID;
    }
    if (ok && expectedImage) ok=ScFullEqual(image,expectedImage);
    if (ok && server) {
        if (ScHubImageAllowed(image)) *role|=SC_PEER_HUB;
        if (ScCurrentImage(self) && ScFullEqual(image,self) &&
            GetTokenInformation(token,TokenElevation,&elevation,sizeof(elevation),&n) && elevation.TokenIsElevated)
            *role|=SC_PEER_ADMIN_APP;
        ok=*role!=0;
    }
    if (token) CloseHandle(token);
    if (own) CloseHandle(own);
    if (!ok) { if (process) CloseHandle(process); return NULL; }
    return process;
}
static inline void ScText(char *out, size_t cap, const wchar_t *wide) {
    if (!cap) return;
    out[0]=0;
    if (!wide) return;
    /* Do not cut a multibyte character or claim truncated text is exact. */
    int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,wide,-1,NULL,0,NULL,NULL);
    if (n>0 && (size_t)n<=cap) WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,wide,-1,out,(int)cap,NULL,NULL);
    else snprintf(out,cap,"Text too long; view native window");
}
static inline void ScWide(wchar_t *out, size_t cap, const char *utf8) {
    if (!cap) return;
    out[0]=0;
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,utf8,-1,NULL,0);
    if (n>0 && (size_t)n<=cap) MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,utf8,-1,out,(int)cap);
}
static inline void ScSnapshotInit(ScSnapshot *s, uint32_t app) {
    memset(s,0,sizeof(*s)); s->magic=SC_MAGIC; s->version=SC_VERSION; s->bytes=sizeof(*s);
    s->app=app; s->pid=GetCurrentProcessId(); s->session=ScProcessSession(GetCurrentProcess()); s->generation=1;
}
#ifdef SC_SERVER
/* No outstanding OS buffer references: all server I/O is nonblocking and one
   complete message per connection. A stalled/malformed client is disconnected. */
typedef struct {
    HANDLE pipe;
    uint32_t app;
    uint64_t connectedAt, lastSequence;
    int replied;
    ScRequest request;
    ScSnapshot reply;
} ScServer;
static inline int ScServerOpen(ScServer *s, uint32_t app) {
    memset(s,0,sizeof(*s)); s->app=app; s->pipe=INVALID_HANDLE_VALUE;
    HANDLE token=NULL; BYTE user[1024]; DWORD bytes=0; LPWSTR sid=NULL;
    PSECURITY_DESCRIPTOR sd=NULL; wchar_t acl[512],name[128];
    int ok=OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token) &&
        GetTokenInformation(token,TokenUser,user,sizeof(user),&bytes) &&
        ConvertSidToStringSidW(((TOKEN_USER *)user)->User.Sid,&sid);
    /* An accidentally elevated ordinary companion must not become a new
       privileged broker for Hub. Keep its existing native fallback instead. */
    if (ok && app!=SC_DNS) {
        TOKEN_ELEVATION elevation;
        ok=GetTokenInformation(token,TokenElevation,&elevation,sizeof(elevation),&bytes) && !elevation.TokenIsElevated;
    }
    if (ok) {
        int n=_snwprintf(acl,512,L"D:P(A;;GRGW;;;%s)(A;;GA;;;SY)S:(ML;;NW;;;ME)",sid);
        ok=n>0 && n<512 && ConvertStringSecurityDescriptorToSecurityDescriptorW(acl,SDDL_REVISION_1,&sd,NULL);
    }
    if (ok) {
        SECURITY_ATTRIBUTES sa={sizeof(sa),sd,FALSE}; ScPipeName(GetCurrentProcessId(),name,128);
        s->pipe=CreateNamedPipeW(name,PIPE_ACCESS_DUPLEX|FILE_FLAG_FIRST_PIPE_INSTANCE,
            PIPE_TYPE_MESSAGE|PIPE_READMODE_MESSAGE|PIPE_NOWAIT|PIPE_REJECT_REMOTE_CLIENTS,
            1,131072,8192,SC_TIMEOUT_MS,&sa);
    }
    if (sd) LocalFree(sd);
    if (sid) LocalFree(sid);
    if (token) CloseHandle(token);
    return s->pipe!=INVALID_HANDLE_VALUE;
}
static inline void ScServerDisconnect(ScServer *s) {
    if (s->pipe!=INVALID_HANDLE_VALUE) DisconnectNamedPipe(s->pipe);
    s->connectedAt=0; s->replied=0; memset(&s->request,0,sizeof(s->request)); memset(&s->reply,0,sizeof(s->reply));
}
static inline void ScServerClose(ScServer *s) {
    if (s->pipe!=INVALID_HANDLE_VALUE) { DisconnectNamedPipe(s->pipe); CloseHandle(s->pipe); }
    s->pipe=INVALID_HANDLE_VALUE; s->connectedAt=0;
}
typedef void (*ScReadSnapshot)(ScSnapshot *);
typedef uint32_t (*ScRunCommand)(const ScRequest *);
static inline void ScServerPoll(ScServer *s, ScReadSnapshot read, ScRunCommand run) {
    if (s->pipe==INVALID_HANDLE_VALUE) return;
    uint64_t now=GetTickCount64();
    if (!s->connectedAt) {
        BOOL connected=ConnectNamedPipe(s->pipe,NULL); DWORD e=connected ? ERROR_SUCCESS : GetLastError();
        if (!connected && e==ERROR_PIPE_LISTENING) return;
        if (!connected && e!=ERROR_PIPE_CONNECTED && e!=ERROR_NO_DATA) { ScServerDisconnect(s); return; }
        s->connectedAt=now ? now : 1;
    }
    DWORD available=0,left=0,got=0;
    if (now-s->connectedAt>SC_TIMEOUT_MS || !PeekNamedPipe(s->pipe,NULL,0,NULL,&available,&left)) {
        ScServerDisconnect(s); return;
    }
    if (s->replied) { if (available) ScServerDisconnect(s); return; }
    if (!available) return;
    if (available!=sizeof(s->request) || left!=sizeof(s->request)) { ScServerDisconnect(s); return; }
    uint32_t role=0; HANDLE peer=ScPeerProcess(s->pipe,1,0,NULL,&role);
    if (!peer) { ScServerDisconnect(s); return; }
    if (!ReadFile(s->pipe,&s->request,sizeof(s->request),&got,NULL) || got!=sizeof(s->request)) {
        CloseHandle(peer); ScServerDisconnect(s); return;
    }
    ScSnapshotInit(&s->reply,s->app); read(&s->reply);
    uint32_t status=ScPolicy(&s->request,&s->reply,role);
    if (!ScTimely(&s->request,GetTickCount64())) status=SC_STALE;
    if (status==SC_OK && s->request.op!=SC_GET) {
        if (s->request.sequence<=s->lastSequence) status=SC_STALE;
        if (status==SC_OK) {
            /* Remember before dispatch: a lost reply must never replay a side effect. */
            s->lastSequence=s->request.sequence;
            status=run(&s->request);
        }
    }
    ScSnapshotInit(&s->reply,s->app); read(&s->reply);
    s->reply.status=status; s->reply.sequence=s->request.sequence;
    DWORD wrote=0;
    if (ScReplyValid(&s->reply,&s->request) &&
        WriteFile(s->pipe,&s->reply,sizeof(s->reply),&wrote,NULL) && wrote==sizeof(s->reply))
        s->replied=1; /* keep buffers connected until the client consumes and closes */
    else ScServerDisconnect(s);
    CloseHandle(peer);
}
#endif
#ifdef SC_CLIENT
enum { SC_IO_IDLE, SC_IO_WRITE, SC_IO_READ, SC_IO_CANCEL, SC_IO_DONE };
enum { SC_IO_OK, SC_IO_UNAVAILABLE, SC_IO_INVALID, SC_IO_UNKNOWN };
typedef struct {
    HANDLE pipe,peer,event;
    OVERLAPPED ov;
    ScRequest request;
    ScSnapshot reply;
    uint64_t deadline;
    int phase,result;
} ScClient;
static inline void ScClientFinish(ScClient *c, int result) {
    if (c->pipe && c->pipe!=INVALID_HANDLE_VALUE) CloseHandle(c->pipe);
    if (c->peer) CloseHandle(c->peer);
    if (c->event) CloseHandle(c->event);
    c->pipe=NULL; c->peer=NULL; c->event=NULL; c->phase=SC_IO_DONE; c->result=result;
}
/* Cancel is a state, not immediate permission to reuse OVERLAPPED/buffers. */
static inline void ScClientCancel(ScClient *c) {
    if (c->phase==SC_IO_WRITE || c->phase==SC_IO_READ) {
        CancelIoEx(c->pipe,&c->ov); c->phase=SC_IO_CANCEL; c->result=SC_IO_UNKNOWN;
    }
}
static inline int ScClientBegin(ScClient *c, const ScRequest *request, const wchar_t *image) {
    if (c->phase!=SC_IO_IDLE && c->phase!=SC_IO_DONE) return 0;
    memset(c,0,sizeof(*c)); c->request=*request; c->phase=SC_IO_DONE; c->result=SC_IO_UNAVAILABLE;
    wchar_t name[128]; ScPipeName(request->pid,name,128);
    c->pipe=CreateFileW(name,GENERIC_READ|GENERIC_WRITE,0,NULL,OPEN_EXISTING,
                      FILE_FLAG_OVERLAPPED|SECURITY_SQOS_PRESENT|SECURITY_IDENTIFICATION,NULL);
    if (c->pipe==INVALID_HANDLE_VALUE) { c->pipe=NULL; return 0; }
    uint32_t role=0;
    c->peer=ScPeerProcess(c->pipe,0,request->pid,image,&role);
    if (!c->peer || ScProcessSession(c->peer)!=request->session || GetFileType(c->pipe)!=FILE_TYPE_PIPE) {
        ScClientFinish(c,SC_IO_INVALID); return 0;
    }
    DWORD mode=PIPE_READMODE_MESSAGE;
    if (!SetNamedPipeHandleState(c->pipe,&mode,NULL,NULL) || !(c->event=CreateEventW(NULL,TRUE,FALSE,NULL))) {
        ScClientFinish(c,SC_IO_INVALID); return 0;
    }
    c->ov.hEvent=c->event; c->deadline=GetTickCount64()+SC_TIMEOUT_MS;
    c->request.expires=c->deadline; c->phase=SC_IO_WRITE;
    DWORD wrote=0;
    if (!WriteFile(c->pipe,&c->request,sizeof(c->request),&wrote,&c->ov) && GetLastError()!=ERROR_IO_PENDING) {
        ScClientFinish(c,SC_IO_UNKNOWN); return 0;
    }
    return 1;
}
/* Returns 1 once, with DONE. Only IDLE/DONE clients can begin a new request. */
static inline int ScClientPoll(ScClient *c) {
    if (c->phase==SC_IO_IDLE || c->phase==SC_IO_DONE) return 0;
    if (GetTickCount64()>c->deadline) ScClientCancel(c);
    DWORD got=0; BOOL ok=GetOverlappedResult(c->pipe,&c->ov,&got,FALSE); DWORD e=ok ? 0 : GetLastError();
    if (!ok && e==ERROR_IO_INCOMPLETE) return 0;
    if (c->phase==SC_IO_CANCEL) { ScClientFinish(c,SC_IO_UNKNOWN); return 1; }
    if (!ok) { ScClientFinish(c,SC_IO_UNKNOWN); return 1; }
    if (c->phase==SC_IO_WRITE) {
        if (got!=sizeof(c->request)) { ScClientFinish(c,SC_IO_UNKNOWN); return 1; }
        memset(&c->ov,0,sizeof(c->ov)); c->ov.hEvent=c->event; ResetEvent(c->event); c->phase=SC_IO_READ;
        if (!ReadFile(c->pipe,&c->reply,sizeof(c->reply),&got,&c->ov) && GetLastError()!=ERROR_IO_PENDING) {
            ScClientFinish(c,SC_IO_UNKNOWN); return 1;
        }
        return 0;
    }
    if (got!=sizeof(c->reply) || !ScReplyValid(&c->reply,&c->request)) {
        ScClientFinish(c,SC_IO_INVALID); return 1;
    }
    ScClientFinish(c,SC_IO_OK); return 1;
}
#endif
#endif
