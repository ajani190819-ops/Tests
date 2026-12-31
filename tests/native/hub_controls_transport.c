/* Executes production server/client state machines against deterministic fake
   pipe completions. This is not Windows I/O/authentication/native acceptance. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "../../shared/suite_control_model.h"
typedef void *HANDLE;
typedef uint32_t DWORD;
typedef int BOOL;
typedef struct { HANDLE hEvent; uint64_t marker; } OVERLAPPED;
#define TRUE 1
#define FALSE 0
#define NULL_HANDLE ((HANDLE)(uintptr_t)0)
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define ERROR_SUCCESS 0
#define ERROR_PIPE_LISTENING 536
#define ERROR_PIPE_CONNECTED 535
#define ERROR_NO_DATA 232
#define ERROR_IO_PENDING 997
#define ERROR_IO_INCOMPLETE 996
#define ERROR_OPERATION_ABORTED 995
#define GENERIC_READ 1
#define GENERIC_WRITE 2
#define OPEN_EXISTING 3
#define FILE_FLAG_OVERLAPPED 4
#define SECURITY_SQOS_PRESENT 8
#define SECURITY_IDENTIFICATION 16
#define FILE_TYPE_PIPE 3
#define PIPE_READMODE_MESSAGE 2
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"Hub controls transport L%d: %s\n",__LINE__,#x); return 1; } } while (0)
/* Types are copied verbatim from the production header by the Python runner. */
#include "control_transport_types.h"
static uint64_t now=1000,peerSession=900;
static DWORD lastError,completionBytes;
static BOOL connected=TRUE,peerOk=TRUE,writeOk=TRUE,openOk=TRUE,readOk=TRUE,modeOk=TRUE;
static DWORD available,leftBytes,peerRole=SC_PEER_HUB;
static int closes,cancels,dispatches,disconnects,reads,completion=1,lastWait;
static ScRequest incoming;
static ScSnapshot outgoing;
static void *writeBuffer,*readBuffer;
static OVERLAPPED *operation;
static uint64_t GetTickCount64(void) { return now; }
static DWORD GetCurrentProcessId(void) { return 71; }
static DWORD GetLastError(void) { return lastError; }
static BOOL CloseHandle(HANDLE h) { if (h) closes++; return TRUE; }
static BOOL CancelIoEx(HANDLE pipe,OVERLAPPED *ov) { (void)pipe; (void)ov; cancels++; return TRUE; }
static BOOL DisconnectNamedPipe(HANDLE pipe) { (void)pipe; disconnects++; connected=FALSE; return TRUE; }
static BOOL ConnectNamedPipe(HANDLE pipe,void *ov) { (void)pipe; (void)ov; return connected; }
static BOOL PeekNamedPipe(HANDLE pipe,void *buf,DWORD cap,DWORD *read,DWORD *av,DWORD *left) {
    (void)pipe; (void)buf; (void)cap; (void)read; *av=available; *left=leftBytes; return connected;
}
static HANDLE ScPeerProcess(HANDLE pipe,int server,DWORD pid,const wchar_t *image,uint32_t *role) {
    (void)pipe; (void)server; (void)pid; (void)image; *role=peerRole; return peerOk ? (HANDLE)(uintptr_t)3 : NULL;
}
static void ScPipeName(DWORD pid,wchar_t *out,size_t cap) { (void)pid; (void)cap; wcscpy(out,L"fixture-only"); }
static uint64_t ScProcessSession(HANDLE process) { (void)process; return peerSession; }
static HANDLE CreateFileW(const wchar_t *name,DWORD access,DWORD share,void *sa,DWORD create,DWORD flags,HANDLE template) {
    (void)name; (void)access; (void)share; (void)sa; (void)create; (void)flags; (void)template;
    return openOk ? (HANDLE)(uintptr_t)1 : INVALID_HANDLE_VALUE;
}
static DWORD GetFileType(HANDLE h) { (void)h; return FILE_TYPE_PIPE; }
static BOOL SetNamedPipeHandleState(HANDLE h,DWORD *mode,void *a,void *b) { (void)h; (void)mode; (void)a; (void)b; return modeOk; }
static HANDLE CreateEventW(void *sa,BOOL manual,BOOL initial,const wchar_t *name) { (void)sa; (void)manual; (void)initial; (void)name; return (HANDLE)(uintptr_t)2; }
static BOOL ResetEvent(HANDLE event) { (void)event; return TRUE; }
static BOOL ReadFile(HANDLE pipe,void *data,DWORD n,DWORD *got,OVERLAPPED *ov) {
    (void)pipe; reads++;
    if (ov) { readBuffer=data; operation=ov; *got=0; lastError=ERROR_IO_PENDING; return FALSE; }
    memcpy(data,&incoming,n); *got=readOk ? n : n-1; available=leftBytes=0; return readOk;
}
static BOOL WriteFile(HANDLE pipe,const void *data,DWORD n,DWORD *got,OVERLAPPED *ov) {
    (void)pipe;
    if (ov) { writeBuffer=(void *)data; operation=ov; *got=0; lastError=ERROR_IO_PENDING; return FALSE; }
    memcpy(&outgoing,data,n); *got=writeOk ? n : 0; return writeOk;
}
static BOOL GetOverlappedResult(HANDLE pipe,OVERLAPPED *ov,DWORD *got,BOOL wait) {
    (void)pipe; (void)ov; lastWait=wait; *got=completionBytes;
    lastError=completion==0 ? ERROR_IO_INCOMPLETE : completion<0 ? ERROR_OPERATION_ABORTED : 0;
    return completion>0;
}
#include "control_transport_subject.h"
static void snapshot(ScSnapshot *s) {
    s->magic=SC_MAGIC; s->version=SC_VERSION; s->bytes=sizeof(*s); s->app=SC_LIGHTING;
    s->pid=71; s->session=900; s->generation=8;
}
static void ScSnapshotInit(ScSnapshot *s,uint32_t app) { (void)app; memset(s,0,sizeof(*s)); snapshot(s); }
static uint32_t run(const ScRequest *q) { (void)q; dispatches++; return SC_OK; }
static void request(uint32_t op,uint64_t seq) {
    memset(&incoming,0,sizeof(incoming)); incoming.magic=SC_MAGIC; incoming.version=SC_VERSION;
    incoming.bytes=sizeof(incoming); incoming.app=SC_LIGHTING; incoming.pid=71;
    incoming.session=900; incoming.sequence=seq; incoming.expires=now+2000;
    incoming.generation=op==SC_GET ? 0 : 8; incoming.op=op; incoming.row=SC_NO_ROW;
    incoming.value=op==SC_GET ? 0 : 673; available=leftBytes=sizeof(incoming); connected=TRUE;
}
static void arm(ScServer *s,uint32_t op,uint64_t seq) {
    ScServerDisconnect(s); request(op,seq); peerOk=readOk=writeOk=TRUE; peerRole=SC_PEER_HUB;
}
static int test(const char *name) {
    static ScServer server; static ScClient client; server.pipe=(HANDLE)(uintptr_t)1; server.app=SC_LIGHTING;
    if (!strcmp(name,"replay")) {
        arm(&server,SC_PRIMARY,10); ScServerPoll(&server,snapshot,run); CHECK(dispatches==1 && outgoing.status==SC_OK && server.replied);
        arm(&server,SC_PRIMARY,10); ScServerPoll(&server,snapshot,run); CHECK(dispatches==1 && outgoing.status==SC_STALE);
        for (int i=11;i<=50;i++) { arm(&server,SC_PRIMARY,i); ScServerPoll(&server,snapshot,run); }
        CHECK(dispatches==41);
        arm(&server,SC_PRIMARY,10); ScServerPoll(&server,snapshot,run); CHECK(dispatches==41 && outgoing.status==SC_STALE);
        arm(&server,SC_GET,100); ScServerPoll(&server,snapshot,run); CHECK(dispatches==41 && server.lastSequence==50);
    } else if (!strcmp(name,"lost-reply")) {
        arm(&server,SC_PRIMARY,10); writeOk=FALSE; ScServerPoll(&server,snapshot,run); CHECK(dispatches==1 && server.lastSequence==10 && !server.replied);
        arm(&server,SC_PRIMARY,10); ScServerPoll(&server,snapshot,run); CHECK(dispatches==1 && outgoing.status==SC_STALE);
        arm(&server,SC_PRIMARY,11); ScServerPoll(&server,snapshot,run); CHECK(server.replied && dispatches==2);
        ScServerPoll(&server,snapshot,run); CHECK(dispatches==2 && server.replied);
    } else if (!strcmp(name,"server-failures")) {
        for (int i=0;i<9;i++) {
            arm(&server,SC_PRIMARY,10+i);
            if (i==0) available--;
            if (i==1) leftBytes--;
            if (i==2) peerOk=FALSE;
            if (i==3) peerRole=0;
            if (i==4) readOk=FALSE;
            if (i==5) incoming.session++;
            if (i==6) incoming.generation++;
            if (i==7) incoming.expires=now-1;
            if (i==8) incoming.expires=now+2001;
            ScServerPoll(&server,snapshot,run); CHECK(dispatches==0 && server.lastSequence==0);
        }
    } else if (!strcmp(name,"server-timeout")) {
        arm(&server,SC_PRIMARY,5); available=leftBytes=0; ScServerPoll(&server,snapshot,run); CHECK(server.connectedAt && dispatches==0);
        now+=SC_TIMEOUT_MS+1; ScServerPoll(&server,snapshot,run); CHECK(!server.connectedAt && disconnects>=2 && dispatches==0);
    } else if (!strcmp(name,"cancel")) {
        client.phase=SC_IO_READ; client.pipe=(HANDLE)(uintptr_t)1; client.peer=(HANDLE)(uintptr_t)3; client.event=(HANDLE)(uintptr_t)2; client.deadline=now+2000;
        ScClientCancel(&client); CHECK(client.phase==SC_IO_CANCEL && cancels==1 && closes==0);
        completion=0; CHECK(!ScClientPoll(&client) && client.phase==SC_IO_CANCEL && closes==0);
        request(SC_GET,3); CHECK(!ScClientBegin(&client,&incoming,L"fixture") && client.phase==SC_IO_CANCEL);
        completion=-1; CHECK(ScClientPoll(&client) && client.result==SC_IO_UNKNOWN && client.phase==SC_IO_DONE && closes==3);
        CHECK(!ScClientPoll(&client));
        client.phase=SC_IO_READ; client.pipe=(HANDLE)(uintptr_t)1; client.peer=(HANDLE)(uintptr_t)3; client.event=(HANDLE)(uintptr_t)2;
        ScClientCancel(&client); completion=1; completionBytes=0;
        CHECK(ScClientPoll(&client) && client.result==SC_IO_UNKNOWN && closes==6);
    } else if (!strcmp(name,"client-identity")) {
        request(SC_GET,3); peerOk=FALSE; CHECK(!ScClientBegin(&client,&incoming,L"fixture") && client.result==SC_IO_INVALID && !writeBuffer);
        peerOk=TRUE; peerSession++; CHECK(!ScClientBegin(&client,&incoming,L"fixture") && !writeBuffer);
        peerSession--; modeOk=FALSE; CHECK(!ScClientBegin(&client,&incoming,L"fixture") && !writeBuffer);
        modeOk=TRUE; openOk=FALSE; CHECK(!ScClientBegin(&client,&incoming,L"fixture") && client.result==SC_IO_UNAVAILABLE && !writeBuffer);
    } else if (!strcmp(name,"client-owned")) {
        request(SC_GET,3); CHECK(ScClientBegin(&client,&incoming,L"fixture"));
        CHECK(client.phase==SC_IO_WRITE && writeBuffer==&client.request && operation==&client.ov && client.request.expires==now+SC_TIMEOUT_MS);
        completion=0; CHECK(!ScClientPoll(&client) && client.phase==SC_IO_WRITE && !lastWait);
        completion=1; completionBytes=sizeof(ScRequest); CHECK(!ScClientPoll(&client) && client.phase==SC_IO_READ);
        CHECK(readBuffer==&client.reply && operation==&client.ov && closes==0);
        ScSnapshotInit(&client.reply,SC_LIGHTING); client.reply.sequence=3; completionBytes=sizeof(ScSnapshot);
        CHECK(ScClientPoll(&client) && client.result==SC_IO_OK && closes==3);
    } else if (!strcmp(name,"client-reject")) {
        for (int i=0;i<6;i++) {
            request(SC_GET,3); client.phase=SC_IO_IDLE; CHECK(ScClientBegin(&client,&incoming,L"fixture"));
            client.phase=SC_IO_READ; ScSnapshotInit(&client.reply,SC_LIGHTING); client.reply.sequence=3;
            completion=1; completionBytes=sizeof(ScSnapshot);
            if (i==0) completionBytes--;
            if (i==1) client.reply.session++;
            if (i==2) client.reply.sequence++;
            if (i==3) client.reply.version++;
            if (i==4) client.reply.count=SC_ROWS+1;
            if (i==5) now=client.deadline+1;
            CHECK(ScClientPoll(&client) && client.result==(i==5 ? SC_IO_UNKNOWN : SC_IO_INVALID));
        }
    } else return 2;
    return 0;
}
int main(int argc,char **argv) {
    if (argc!=2) return 2;
    int result=test(argv[1]);
    if (!result) printf("PASS Hub controls transport %s\n",argv[1]);
    return result;
}
