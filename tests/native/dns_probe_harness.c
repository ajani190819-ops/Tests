/* Actual DNS probe bodies against deterministic Winsock/clock adapters.
   The fake peer can split or drip replies, reject setup, stall or quit. */
#include "dns_runtime_support.h"
#include <arpa/inet.h>
#include <sys/select.h>
typedef int SOCKET;
typedef unsigned long u_long;
#define INVALID_SOCKET (-1)
#define SOCKET_ERROR (-1)
#define FIONBIO 1
#define WSAEWOULDBLOCK 10035
static ULONGLONG now=1000;
static int socketCalls,closes,modeCalls,connectCalls,selectCalls,sends,receives;
static int failSocket,failMode,failConnect,failGetError,socketError,shortError;
static int nonblocking,kind,lastError,pending,stall,selectError,exceptionReady,quitOnSelect;
static int sendLimit,recvLimit,sendBlock,recvBlock,sendFail,recvEof,ioMs,connectMs;
static int badId,badQr,badLength,shortReply;
static BYTE sentBytes[128],replyBytes[514];
static int sentCount,replyCount,replyOffset;
static DWORD GetTickCount(void) { return 0x1234; }
static ULONGLONG GetTickCount64(void) { return now; }
static int QueryPerformanceFrequency(LARGE_INTEGER *v) { v->QuadPart=1000; return 1; }
static int QueryPerformanceCounter(LARGE_INTEGER *v) { v->QuadPart=(long long)now; return 1; }
static int FakeSocket(int family,int type,int protocol) {
    CHECK((family==AF_INET||family==AF_INET6) &&
          ((type==SOCK_DGRAM&&protocol==IPPROTO_UDP)||(type==SOCK_STREAM&&protocol==IPPROTO_TCP)));
    kind=type; socketCalls++; return failSocket?INVALID_SOCKET:4;
}
static int ioctlsocket(SOCKET s,long command,u_long *value) {
    CHECK(s==4&&command==FIONBIO&&value&&*value==1); modeCalls++;
    if(failMode)return SOCKET_ERROR;
    nonblocking=1;return 0;
}
static int FakeConnect(SOCKET s,const struct sockaddr *address,int size) {
    CHECK(s==4&&nonblocking&&address&&size>0);connectCalls++;now+=(ULONGLONG)connectMs;
    if(address->sa_family==AF_INET)CHECK(ntohs(((const struct sockaddr_in*)address)->sin_port)==53);
    else CHECK(ntohs(((const struct sockaddr_in6*)address)->sin6_port)==53);
    if(failConnect||pending){lastError=failConnect?10051:WSAEWOULDBLOCK;return SOCKET_ERROR;}
    return 0;
}
static int FakeGetSockOpt(SOCKET s,int level,int option,char *value,int *length) {
    CHECK(s==4&&level==SOL_SOCKET&&option==SO_ERROR&&length&&*length==(int)sizeof(int));
    if(failGetError)return SOCKET_ERROR;
    *(int*)value=socketError;if(shortError)*length=1;return 0;
}
static int WSAGetLastError(void) { return lastError; }
static int FakeSelect(int n,fd_set *readSet,fd_set *writeSet,fd_set *errors,struct timeval *timeout) {
    CHECK(n==0&&(readSet||writeSet)&&errors&&timeout&&timeout->tv_sec==0&&timeout->tv_usec>0&&timeout->tv_usec<=50000);
    CHECK(++selectCalls<5000);if(quitOnSelect)g_exitStop=1;
    if(selectError)return SOCKET_ERROR;
    FD_ZERO(errors);
    if(exceptionReady){FD_SET(4,errors);return 1;}
    if(stall){now+=(ULONGLONG)timeout->tv_usec/1000;if(readSet)FD_ZERO(readSet);if(writeSet)FD_ZERO(writeSet);return 0;}
    return 1;
}
static int FakeSend(SOCKET s,const char *bytes,int count,int flags) {
    CHECK(s==4&&nonblocking&&bytes&&count>0&&!flags);sends++;
    if(sendFail){lastError=10054;return SOCKET_ERROR;}
    if(sendBlock){sendBlock--;lastError=WSAEWOULDBLOCK;return SOCKET_ERROR;}
    if(sendLimit&&count>sendLimit)count=sendLimit;
    CHECK(sentCount+count<=(int)sizeof(sentBytes));memcpy(sentBytes+sentCount,bytes,(size_t)count);sentCount+=count;
    now+=(ULONGLONG)ioMs;return count;
}
static void PrepareReply(void) {
    if(replyCount)return;
    int offset=kind==SOCK_STREAM?2:0;
    CHECK(sentCount>=offset+12);
    memset(replyBytes,0,sizeof(replyBytes));
    replyBytes[offset]=sentBytes[offset];replyBytes[offset+1]=sentBytes[offset+1];
    replyBytes[offset+2]=0x81;replyBytes[offset+3]=0x80;
    if(badId)replyBytes[offset]^=1;
    if(badQr)replyBytes[offset+2]&=0x7f;
    if(offset){int length=badLength?badLength:18;replyBytes[0]=(BYTE)(length>>8);replyBytes[1]=(BYTE)length;}
    replyCount=offset+(shortReply?8:18);
}
static int FakeRecv(SOCKET s,char *bytes,int count,int flags) {
    CHECK(s==4&&nonblocking&&bytes&&count>0&&!flags);receives++;
    if(recvBlock){recvBlock--;lastError=WSAEWOULDBLOCK;return SOCKET_ERROR;}
    if(recvEof){now++;return 0;}
    CHECK(!(kind==SOCK_STREAM&&badLength>512&&replyOffset>=2));
    PrepareReply();
    if(replyOffset==replyCount)return 0;
    if(count>replyCount-replyOffset)count=replyCount-replyOffset;
    if(recvLimit&&count>recvLimit)count=recvLimit;
    memcpy(bytes,replyBytes+replyOffset,(size_t)count);replyOffset+=count;now+=(ULONGLONG)ioMs;return count;
}
static int closesocket(SOCKET s) { CHECK(s==4);closes++;return 0; }
#define socket FakeSocket
#define connect FakeConnect
#define getsockopt FakeGetSockOpt
#define select FakeSelect
#define send FakeSend
#define recv FakeRecv
#include "../../dns-pilot/src/parts/dns_probe.c"

int main(int argc,char **argv) {
    CHECK(argc==2);const char *scenario=argv[1];
    int tcp=1,family=4,expected=1,timeout=100;
    if(!strcmp(scenario,"udp4"))tcp=0;
    else if(!strcmp(scenario,"udp6")){tcp=0;family=6;}
    else if(!strcmp(scenario,"tcp4")){}
    else if(!strcmp(scenario,"tcp6"))family=6;
    else if(!strcmp(scenario,"partial")){sendLimit=3;recvLimit=1;}
    else if(!strcmp(scenario,"would-block")){sendBlock=recvBlock=1;pending=1;}
    else if(!strcmp(scenario,"udp-would-block")){tcp=0;sendBlock=recvBlock=1;}
    else if(!strcmp(scenario,"drip")){recvLimit=1;ioMs=25;expected=0;}
    else if(!strcmp(scenario,"shared-deadline")){connectMs=70;ioMs=20;pending=1;expected=0;}
    else if(!strcmp(scenario,"udp-late")){tcp=0;ioMs=60;expected=0;}
    else if(!strcmp(scenario,"udp-timeout")){tcp=0;stall=1;expected=0;}
    else if(!strcmp(scenario,"tcp-timeout")){pending=1;stall=1;expected=0;}
    else if(!strcmp(scenario,"quit")){quitOnSelect=1;expected=0;}
    else if(!strcmp(scenario,"socket-failure")){failSocket=1;expected=0;}
    else if(!strcmp(scenario,"mode-failure")){failMode=1;expected=0;}
    else if(!strcmp(scenario,"connect-failure")){failConnect=1;expected=0;}
    else if(!strcmp(scenario,"get-error-failure")){failGetError=1;expected=0;}
    else if(!strcmp(scenario,"short-error")){shortError=1;expected=0;}
    else if(!strcmp(scenario,"socket-error")){socketError=10061;expected=0;}
    else if(!strcmp(scenario,"select-error")){selectError=1;expected=0;}
    else if(!strcmp(scenario,"exception")){exceptionReady=1;expected=0;}
    else if(!strcmp(scenario,"send-failure")){sendFail=1;expected=0;}
    else if(!strcmp(scenario,"datagram-short-send")){tcp=0;sendLimit=2;expected=0;}
    else if(!strcmp(scenario,"eof")){recvEof=1;expected=0;}
    else if(!strcmp(scenario,"bad-id")){badId=1;expected=0;}
    else if(!strcmp(scenario,"not-response")){badQr=1;expected=0;}
    else if(!strcmp(scenario,"short-udp")){tcp=0;shortReply=1;expected=0;}
    else if(!strcmp(scenario,"short-tcp")){shortReply=1;expected=0;}
    else if(!strcmp(scenario,"short-length")){badLength=11;expected=0;}
    else if(!strcmp(scenario,"long-length")){badLength=513;expected=0;}
    else if(!strcmp(scenario,"invalid-inputs")){
        int ms=-5;
        CHECK(!DnsProbe(NULL,4,100,&ms)&&!DnsProbe("invalid",4,100,&ms));
        CHECK(!DnsProbe("1.1.1.1",3,100,&ms)&&!DnsProbe("1.1.1.1",4,0,&ms));
        CHECK(!DnsProbeTcp("::bad::",6,100,&ms)&&!DnsProbeTcp("::1",6,-1,&ms));
        CHECK(!DnsProbeTcp("1.1.1.1",4,100,NULL)&&!socketCalls&&ms==-5);
        puts("PASS DNS probe invalid-inputs");return 0;
    }else CHECK(0);
    const char *ip=family==6?"2606:4700:4700::1111":"1.1.1.1";
    int ms=-5;
    int result=tcp?DnsProbeTcp(ip,family,timeout,&ms):DnsProbe(ip,family,timeout,&ms);
    CHECK(result==expected&&socketCalls==1&&closes==!failSocket);
    CHECK(expected?ms>=0:ms==-5);
    if(failMode)CHECK(!connectCalls&&!sends&&!receives);
    if(stall)CHECK(now<=1100&&selectCalls<=2);
    if(!strcmp(scenario,"drip")||!strcmp(scenario,"shared-deadline"))CHECK(now<=1120&&receives<8);
    if(quitOnSelect)CHECK(!sends&&!receives);
    if(recvEof)CHECK(receives==1);
    if(!strcmp(scenario,"partial"))CHECK(sends>2&&receives>2);
    printf("PASS DNS probe %s\n",scenario);return 0;
}
