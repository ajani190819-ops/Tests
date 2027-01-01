/* Real local message pipe and child FIXTURE process, not a worker. No UAC,
   tasks, protected installation, app/device/sensor/capture actions. Test-only
   pipe creation is NOT production transport/ACL/deadline implementation. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "../../shared/win32/protected_worker_peer.h"
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"FAIL native peer L%d: %s (Windows %lu)\n",__LINE__,#x,(unsigned long)GetLastError());return 1; } } while(0)
static int Empty(const void *v,size_t n) { const BYTE *p=v;for(size_t i=0;i<n;++i)if(p[i])return 0;return 1; }
/* A pending OVERLAPPED/buffer must never outlive its storage. Failed bounded
   cancellation ends THIS TEST process; no production worker is launched. */
static BOOL Finish(HANDLE pipe,OVERLAPPED *op,DWORD *done) {
    if(WaitForSingleObject(op->hEvent,5000)==WAIT_OBJECT_0)return GetOverlappedResult(pipe,op,done,FALSE);
    CancelIoEx(pipe,op);
    if(WaitForSingleObject(op->hEvent,5000)!=WAIT_OBJECT_0)ExitProcess(90);
    (void)GetOverlappedResult(pipe,op,done,FALSE);return FALSE;
}
static BOOL Transfer(HANDLE pipe,BOOL write,BYTE data[24]) {
    OVERLAPPED op;memset(&op,0,sizeof(op));op.hEvent=CreateEventW(NULL,TRUE,FALSE,NULL);
    if(!op.hEvent)return FALSE;
    DWORD count=0;BOOL ok=write?WriteFile(pipe,data,24,&count,&op):ReadFile(pipe,data,24,&count,&op);
    if(!ok&&GetLastError()==ERROR_IO_PENDING)ok=Finish(pipe,&op,&count);
    BOOL closed=CloseHandle(op.hEvent);return ok&&count==24&&closed;
}
static int Child(const char *name,const char *pid_text) {
    wchar_t pipe_name[240];CHECK(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,name,-1,pipe_name,240));
    DWORD parent=(DWORD)strtoul(pid_text,NULL,10);CHECK(parent);
    HANDLE pipe=CreateFileW(pipe_name,GENERIC_READ|GENERIC_WRITE,0,NULL,OPEN_EXISTING,
        FILE_FLAG_OVERLAPPED|SECURITY_SQOS_PRESENT|SECURITY_IDENTIFICATION|SECURITY_EFFECTIVE_ONLY,NULL);
    CHECK(pipe!=INVALID_HANDLE_VALUE);
    SuiteWorkerPipePeer peer;CHECK(SuiteWorkerReadPipePeer(pipe,SUITE_WORKER_SERVER_PEER,&peer));
    CHECK(peer.process_id==parent&&peer.role==SUITE_WORKER_SERVER_PEER&&peer.token.token_type==TokenPrimary);
    CHECK(GetProcessId(peer.process)==parent&&WaitForSingleObject(peer.process,0)==WAIT_TIMEOUT);
    SuiteWorkerIdentityAnchor local;CHECK(SuiteWorkerReadCurrentIdentityAnchor(&local));
    CHECK(EqualSid((PSID)local.self.user,(PSID)peer.token.user)&&local.self.session==peer.token.session);
    uint32_t evidence=UINT32_MAX;
    (void)SuiteWorkerMatchTokenIdentity(&local,&peer.token,SUITE_WORKER_SERVER_PEER,&evidence);
    CHECK(!(evidence&(SUITE_WORKER_LOCAL_PIPE|SUITE_WORKER_EXPECTED_IMAGE|SUITE_WORKER_PINNED_BYTES)));
    CHECK(!SuiteWorkerPeerEvidenceComplete(evidence,SUITE_WORKER_SERVER_PEER));
    CHECK(SuiteWorkerClosePipePeer(&peer)&&Empty(&peer,sizeof(peer)));
    memset(&peer,0x55,sizeof(peer));CHECK(!SuiteWorkerReadPipePeer(pipe,SUITE_WORKER_CLIENT_PEER,&peer)&&Empty(&peer,sizeof(peer)));
    BYTE message[24]={ 'T','S','D','W',1,0,24,0,24,0,0,0,1,0,1,0,1,0,0,0,0,0,0,0 };
    CHECK(Transfer(pipe,TRUE,message));memset(message,0,24);CHECK(Transfer(pipe,FALSE,message));CHECK(message[0]=='R');
    CHECK(CloseHandle(pipe));return 0; /* No child stdout contaminating parent marker. */
}
static int Connected(void) {
    wchar_t name[240],exe[MAX_PATH],command[1024];
    int n=_snwprintf(name,240,L"\\\\.\\pipe\\TestsWorkerPeerFixture-%lu-%llu",(unsigned long)GetCurrentProcessId(),(unsigned long long)GetTickCount64());
    CHECK(n>0&&n<240);
    HANDLE pipe=CreateNamedPipeW(name,PIPE_ACCESS_DUPLEX|FILE_FLAG_OVERLAPPED|FILE_FLAG_FIRST_PIPE_INSTANCE,
        PIPE_TYPE_MESSAGE|PIPE_READMODE_MESSAGE|PIPE_WAIT|PIPE_REJECT_REMOTE_CLIENTS,1,256,256,5000,NULL);
    CHECK(pipe!=INVALID_HANDLE_VALUE);
    OVERLAPPED connect;memset(&connect,0,sizeof(connect));connect.hEvent=CreateEventW(NULL,TRUE,FALSE,NULL);CHECK(connect.hEvent);
    BOOL connected=ConnectNamedPipe(pipe,&connect);DWORD connect_error=connected?ERROR_SUCCESS:GetLastError();
    CHECK(connected||connect_error==ERROR_IO_PENDING||connect_error==ERROR_PIPE_CONNECTED);
    DWORD length=GetModuleFileNameW(NULL,exe,MAX_PATH);CHECK(length&&length<MAX_PATH);
    n=_snwprintf(command,1024,L"\"%s\" --child \"%s\" %lu",exe,name,(unsigned long)GetCurrentProcessId());CHECK(n>0&&n<1024);
    STARTUPINFOW start;PROCESS_INFORMATION child;memset(&start,0,sizeof(start));memset(&child,0,sizeof(child));start.cb=sizeof(start);
    CHECK(CreateProcessW(exe,command,NULL,NULL,FALSE,CREATE_NO_WINDOW,NULL,NULL,&start,&child));CHECK(CloseHandle(child.hThread));
    if(!connected&&connect_error==ERROR_IO_PENDING){DWORD unused=0;CHECK(Finish(pipe,&connect,&unused));}
    CHECK(CloseHandle(connect.hEvent));
    BYTE message[24];CHECK(Transfer(pipe,FALSE,message)&&message[0]=='T');
    SuiteWorkerPipePeer peer;CHECK(SuiteWorkerReadPipePeer(pipe,SUITE_WORKER_CLIENT_PEER,&peer));
    CHECK(peer.process_id==child.dwProcessId&&peer.role==SUITE_WORKER_CLIENT_PEER);
    CHECK(peer.token.token_type==TokenImpersonation&&peer.token.impersonation_level==SecurityIdentification);
    CHECK(peer.pipe_session==peer.token.session&&GetProcessId(peer.process)==child.dwProcessId);
    CHECK(SuiteWorkerClosePipePeer(&peer)&&Empty(&peer,sizeof(peer)));
    /* Confirm ordinary success restored the original non-impersonating thread. */
    HANDLE token=NULL;CHECK(!OpenThreadToken(GetCurrentThread(),TOKEN_QUERY,TRUE,&token)&&GetLastError()==ERROR_NO_TOKEN);
    CHECK(ImpersonateSelf(SecurityIdentification));HANDLE before=NULL,after=NULL;
    CHECK(OpenThreadToken(GetCurrentThread(),TOKEN_QUERY,TRUE,&before));
    CHECK(!SuiteWorkerReadPipePeer(pipe,SUITE_WORKER_CLIENT_PEER,&peer)&&Empty(&peer,sizeof(peer)));
    CHECK(OpenThreadToken(GetCurrentThread(),TOKEN_QUERY,TRUE,&after));
    TOKEN_STATISTICS a,b;DWORD used=0;
    CHECK(GetTokenInformation(before,TokenStatistics,&a,sizeof(a),&used));CHECK(GetTokenInformation(after,TokenStatistics,&b,sizeof(b),&used));
    CHECK(a.TokenId.LowPart==b.TokenId.LowPart&&a.TokenId.HighPart==b.TokenId.HighPart);
    CHECK(RevertToSelf());CHECK(CloseHandle(before)&&CloseHandle(after));
    CHECK(!SuiteWorkerReadPipePeer(pipe,SUITE_WORKER_SERVER_PEER,&peer)&&Empty(&peer,sizeof(peer)));
    memset(message,0,24);message[0]='R';CHECK(Transfer(pipe,TRUE,message));
    CHECK(WaitForSingleObject(child.hProcess,10000)==WAIT_OBJECT_0);DWORD exit_code=99;
    CHECK(GetExitCodeProcess(child.hProcess,&exit_code)&&exit_code==0);
    /* A departed endpoint cannot leave usable cached peer output. */
    memset(&peer,0x55,sizeof(peer));CHECK(!SuiteWorkerReadPipePeer(pipe,SUITE_WORKER_CLIENT_PEER,&peer)&&Empty(&peer,sizeof(peer)));
    CHECK(CloseHandle(child.hProcess)&&CloseHandle(pipe));return 0;
}
static int Invalid(void) {
    SuiteWorkerPipePeer peer;
    for(int r=-1;r<=2;++r){memset(&peer,0x55,sizeof(peer));CHECK(!SuiteWorkerReadPipePeer(NULL,r,&peer)&&Empty(&peer,sizeof(peer)));
        memset(&peer,0x55,sizeof(peer));CHECK(!SuiteWorkerReadPipePeer(INVALID_HANDLE_VALUE,r,&peer)&&Empty(&peer,sizeof(peer)));}
    CHECK(!SuiteWorkerReadPipePeer(NULL,0,NULL));CHECK(!SuiteWorkerClosePipePeer(NULL));
    memset(&peer,0,sizeof(peer));CHECK(SuiteWorkerClosePipePeer(&peer));return 0;
}
int main(int argc,char **argv) {
    if(argc==4&&!strcmp(argv[1],"--child"))return Child(argv[2],argv[3]);
    if(argc!=2)return 2;
    int result=2;
    if(!strcmp(argv[1],"connected-pipe"))result=Connected();else if(!strcmp(argv[1],"invalid-handles"))result=Invalid();
    if(!result)printf("PASS native worker peer %s\n",argv[1]);
    return result;
}
