/* Actual peer adapter, deterministic Windows faults. The token reader is a
   stub here; its actual C is tested separately and in the native pipe fixture.
   No pipe, process, impersonation or termination occurs in this portable test. */
#include <setjmp.h>
#include <stdio.h>
#include <string.h>
#include "../../shared/win32/protected_worker_peer.h"
#define PIPE ((HANDLE)(uintptr_t)10)
#define PROCESS ((HANDLE)(uintptr_t)20)
#define TOKEN ((HANDLE)(uintptr_t)30)
#define SELF ((HANDLE)(uintptr_t)40)
#define THREAD ((HANDLE)(uintptr_t)50)
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"FAIL peer L%d: %s\n",__LINE__,#x); return 1; } } while (0)
static int fault, role, pid_reads, session_reads, process_reads, waits, opens, token_opens;
static int reads, thread_opens, attempts, reverts, closes, process_closes, token_closes, terminated, exited, prior;
static DWORD error_code, flags, file_type, token_session;
static int active, reader_serial;
static jmp_buf fatal_jump;
static char order[128]; static size_t order_length;
static void Event(char c) { if (order_length + 1 < sizeof(order)) { order[order_length++] = c; order[order_length] = 0; } }
static void Reset(int which, int peer_role) {
    fault=which;role=peer_role;pid_reads=session_reads=process_reads=waits=opens=token_opens=0;
    reads=thread_opens=attempts=reverts=closes=process_closes=token_closes=terminated=exited=prior=active=reader_serial=0;
    error_code=0;flags=PIPE_TYPE_MESSAGE | (role==SUITE_WORKER_CLIENT_PEER ? PIPE_SERVER_END:0);
    file_type=FILE_TYPE_PIPE;token_session=7;order_length=0;memset(order,0,sizeof(order));
}
static int Empty(const void *v,size_t n) { const BYTE *p=v;for(size_t i=0;i<n;++i)if(p[i])return 0;return 1; }
DWORD GetFileType(HANDLE h) { Event('F'); return h==PIPE ? file_type:0; }
BOOL GetNamedPipeInfo(HANDLE h,DWORD *f,DWORD *a,DWORD *b,DWORD *c) { (void)a;(void)b;(void)c;Event('I');*f=flags;return h==PIPE&&fault!=1; }
static BOOL Pid(DWORD *out,int requested) { Event('P');++pid_reads;*out=fault==3?0:pid_reads==2&&fault==18?88:77;return requested==role&&fault!=2&&!(pid_reads==2&&fault==20); }
static BOOL Session(DWORD *out,int requested) { Event('S');++session_reads;*out=session_reads==2&&fault==19?9:7;return requested==role&&fault!=4; }
BOOL GetNamedPipeClientProcessId(HANDLE h,DWORD *out) { return h==PIPE&&Pid(out,SUITE_WORKER_CLIENT_PEER); }
BOOL GetNamedPipeClientSessionId(HANDLE h,DWORD *out) { return h==PIPE&&Session(out,SUITE_WORKER_CLIENT_PEER); }
BOOL GetNamedPipeServerProcessId(HANDLE h,DWORD *out) { return h==PIPE&&Pid(out,SUITE_WORKER_SERVER_PEER); }
BOOL GetNamedPipeServerSessionId(HANDLE h,DWORD *out) { return h==PIPE&&Session(out,SUITE_WORKER_SERVER_PEER); }
HANDLE OpenProcess(DWORD access,BOOL inherit,DWORD pid) { Event('O');++opens;if(access!=(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE)||inherit||pid!=77||fault==5)return NULL;return fault==6?INVALID_HANDLE_VALUE:PROCESS; }
DWORD GetProcessId(HANDLE h) { Event('G');++process_reads;return h==PROCESS&&fault!=7&&!(process_reads==2&&fault==22)?77:91; }
DWORD WaitForSingleObject(HANDLE h,DWORD timeout) { Event('W');++waits;return h==PROCESS&&timeout==0&&fault!=8&&!(waits==2&&fault==21)?WAIT_TIMEOUT:0; }
BOOL OpenProcessToken(HANDLE h,DWORD access,HANDLE *out) { Event('p');++token_opens;*out=fault==9?NULL:TOKEN;return h==PROCESS&&access==TOKEN_QUERY&&fault!=9; }
HANDLE GetCurrentProcess(void) { return SELF; }
HANDLE GetCurrentThread(void) { return THREAD; }
DWORD GetLastError(void) { return error_code; }
BOOL OpenThreadToken(HANDLE h,DWORD access,BOOL self,HANDLE *out) {
    Event('t');++thread_opens;
    if(h!=THREAD||access!=TOKEN_QUERY||!self)return FALSE;
    if(!active) {
        if(fault==23){*out=TOKEN;prior=1;return TRUE;}
        *out=fault==25?TOKEN:NULL;error_code=fault==24?5:ERROR_NO_TOKEN;return FALSE;
    }
    *out=fault==12?NULL:TOKEN;return fault!=12;
}
BOOL ImpersonateNamedPipeClient(HANDLE h) { Event('A');++attempts;active=fault!=11;return h==PIPE&&fault!=11; }
BOOL RevertToSelf(void) { Event('R');++reverts;if(fault==26)return FALSE;active=0;return TRUE; }
BOOL SuiteWorkerReadTokenIdentity(HANDLE h,SuiteWorkerTokenIdentity *out) {
    Event('Q');++reads;memset(out,0,sizeof(*out));
    if(h!=TOKEN||fault==13)return FALSE;
    out->session=token_session;out->user_bytes=(DWORD)++reader_serial;
    out->token_type=role==SUITE_WORKER_CLIENT_PEER?TokenImpersonation:TokenPrimary;
    out->impersonation_level=SecurityIdentification;
    if(fault==14)out->session++;
    if(fault==15)out->token_type=role==SUITE_WORKER_CLIENT_PEER?TokenPrimary:TokenImpersonation;
    if(fault==16)out->impersonation_level=SecurityImpersonation;
    if(role==SUITE_WORKER_CLIENT_PEER&&!active)return FALSE;
    return TRUE;
}
BOOL CloseHandle(HANDLE h) { Event(h==TOKEN?'c':'C');++closes;if(h==TOKEN)++token_closes;else if(h==PROCESS)++process_closes;else return FALSE;
    if(active)return FALSE;
    return !(fault==17&&h==TOKEN)&&!(fault==27&&h==PROCESS); }
BOOL TerminateProcess(HANDLE h,unsigned code) { Event('K');if(h==SELF&&code==ERROR_CANNOT_IMPERSONATE)++terminated;return FALSE; }
_Noreturn void ExitProcess(unsigned code) { Event('X');if(code==ERROR_CANNOT_IMPERSONATE)++exited;longjmp(fatal_jump,1); }
static int Reject(int which,int peer_role) {
    Reset(which,peer_role);SuiteWorkerPipePeer p;memset(&p,0x55,sizeof(p));
    CHECK(!SuiteWorkerReadPipePeer(PIPE,peer_role,&p));CHECK(Empty(&p,sizeof(p)));
    CHECK(!active);CHECK(!terminated&&!exited);
    return 0;
}
static int Client(void) {
    Reset(0,SUITE_WORKER_CLIENT_PEER);SuiteWorkerPipePeer p;
    CHECK(SuiteWorkerReadPipePeer(PIPE,role,&p));CHECK(p.process==PROCESS&&p.process_id==77&&p.pipe_session==7&&p.role==role);
    CHECK(p.token.token_type==TokenImpersonation&&p.token.impersonation_level==SecurityIdentification&&p.token.user_bytes==1);
    CHECK(attempts==1&&reverts==1&&thread_opens==2&&reads==1&&!active);
    CHECK(pid_reads==2&&session_reads==2&&process_reads==2&&waits==2&&opens==1);
    CHECK(strstr(order,"A t")==NULL&&strstr(order,"AtQRc")!=NULL&&process_closes==0&&token_closes==1);
    CHECK(SuiteWorkerClosePipePeer(&p)&&Empty(&p,sizeof(p))&&process_closes==1);
    CHECK(SuiteWorkerClosePipePeer(&p)&&process_closes==1);CHECK(!SuiteWorkerClosePipePeer(NULL));
    return 0;
}
static int Server(void) {
    Reset(0,SUITE_WORKER_SERVER_PEER);SuiteWorkerPipePeer p;
    CHECK(SuiteWorkerReadPipePeer(PIPE,role,&p));CHECK(p.token.token_type==TokenPrimary&&p.process==PROCESS&&p.role==role);
    CHECK(!attempts&&!reverts&&!thread_opens&&token_opens==1&&token_closes==1);
    CHECK(pid_reads==2&&session_reads==2&&opens==1&&waits==2);
    CHECK(SuiteWorkerClosePipePeer(&p)&&Empty(&p,sizeof(p)));
    CHECK(!Reject(9,SUITE_WORKER_SERVER_PEER));CHECK(!Reject(15,SUITE_WORKER_SERVER_PEER));
    return 0;
}
static int Arguments(void) {
    SuiteWorkerPipePeer p;
    for(int r=-1;r<=2;++r)for(int h=0;h<3;++h){Reset(0,r);HANDLE pipe=h==0?NULL:h==1?INVALID_HANDLE_VALUE:PIPE;
        if(h==2&&(r==0||r==1))continue;
        memset(&p,0x55,sizeof(p));CHECK(!SuiteWorkerReadPipePeer(pipe,r,&p)&&Empty(&p,sizeof(p)));CHECK(!opens&&!attempts);}
    Reset(0,0);CHECK(!SuiteWorkerReadPipePeer(PIPE,0,NULL)&&!order_length);
    for(int i=0;i<3;++i){Reset(0,0);if(i==0)file_type=FILE_TYPE_DISK;else if(i==1)flags=PIPE_SERVER_END;else flags=PIPE_TYPE_MESSAGE;
        memset(&p,0x55,sizeof(p));CHECK(!SuiteWorkerReadPipePeer(PIPE,0,&p)&&Empty(&p,sizeof(p))&&!opens);}
    return 0;
}
static int EndpointFailures(void) {
    const int faults[]={1,2,3,4,5,6,7,8,13,14,15,18,19,20,21,22};
    for(unsigned r=0;r<2;++r)for(size_t i=0;i<sizeof(faults)/sizeof(faults[0]);++i){CHECK(!Reject(faults[i],(int)r));
        if(opens&&faults[i]!=5&&faults[i]!=6)CHECK(process_closes==1);}
    return 0;
}
static int ThreadBoundary(void) {
    for(int f=23;f<=25;++f){CHECK(!Reject(f,0));CHECK(!attempts&&!reverts&&process_closes==1);
        CHECK(token_closes==(f==24?0:1));CHECK(prior==(f==23));}
    CHECK(!Reject(16,0));CHECK(attempts==1&&reverts==1&&token_closes==1);
    return 0;
}
static int AlwaysRevert(void) {
    const int faults[]={11,12,13,14,15,16,17};
    for(size_t i=0;i<sizeof(faults)/sizeof(faults[0]);++i){CHECK(!Reject(faults[i],0));CHECK(attempts==1&&reverts==1&&process_closes==1);
        CHECK(strchr(order,'R')<strchr(order,'C'));if(token_closes)CHECK(strchr(order,'R')<strchr(order,'c'));}
    return 0;
}
static int CleanupFatal(void) {
    CHECK(!Reject(17,1));CHECK(token_closes==1&&process_closes==1);
    Reset(0,1);static SuiteWorkerPipePeer p;CHECK(SuiteWorkerReadPipePeer(PIPE,1,&p));fault=27;
    CHECK(!SuiteWorkerClosePipePeer(&p)&&Empty(&p,sizeof(p))&&process_closes==1);
    /* A close-failure stub proves the attempt/refusal, not actual OS release. */
    Reset(26,0);memset(&p,0x55,sizeof(p));
    if(!setjmp(fatal_jump)){(void)SuiteWorkerReadPipePeer(PIPE,0,&p);CHECK(0);}
    CHECK(terminated==1&&exited==1&&reverts==1&&!closes&&active);
    CHECK(Empty(&p,sizeof(p)));return 0;
}
static int FreshMessage(void) {
    Reset(0,0);SuiteWorkerPipePeer first,second;
    CHECK(SuiteWorkerReadPipePeer(PIPE,0,&first));CHECK(SuiteWorkerClosePipePeer(&first));
    /* A new read, not a cached sender identity, is required for another call. */
    token_session=9;CHECK(!SuiteWorkerReadPipePeer(PIPE,0,&second));CHECK(Empty(&second,sizeof(second)));
    CHECK(reads==2&&attempts==2&&reverts==2&&process_closes==2);
    return 0;
}
int main(int argc,char **argv) {
    if(argc!=2)return 2;
    int result=2;
    if(!strcmp(argv[1],"connected-client"))result=Client();else if(!strcmp(argv[1],"connected-server"))result=Server();
    else if(!strcmp(argv[1],"arguments-and-ends"))result=Arguments();else if(!strcmp(argv[1],"endpoint-failures"))result=EndpointFailures();
    else if(!strcmp(argv[1],"thread-boundary"))result=ThreadBoundary();else if(!strcmp(argv[1],"always-revert"))result=AlwaysRevert();
    else if(!strcmp(argv[1],"cleanup-and-fatal"))result=CleanupFatal();else if(!strcmp(argv[1],"fresh-message"))result=FreshMessage();
    if(!result)printf("PASS protected worker peer %s\n",argv[1]);
    return result;
}
