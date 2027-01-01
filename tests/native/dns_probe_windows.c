/* Real Winsock loopback peer, ephemeral ports only. No public DNS, adapter,
   task, preference, elevation or installed-app operation. Production's fixed
   port 53 is redirected ONLY to this fixture's already-bound loopback port. */
#define WIN32_LEAN_AND_MEAN
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"FAIL DNS loopback L%d: %s (WSA %d)\n",__LINE__,#x,WSAGetLastError()); ExitProcess(1); } } while(0)
static volatile LONG g_exitStop;
static USHORT fixturePort;
static int FixtureConnect(SOCKET s,const struct sockaddr *address,int length){
    struct sockaddr_storage local;
    CHECK(length>0&&length<=(int)sizeof(local));ZeroMemory(&local,sizeof(local));memcpy(&local,address,(size_t)length);
    if(address->sa_family==AF_INET){
        struct sockaddr_in *a=(struct sockaddr_in*)&local;
        CHECK(a->sin_port==htons(53)&&a->sin_addr.s_addr==htonl(INADDR_LOOPBACK));a->sin_port=fixturePort;
    }else{
        struct sockaddr_in6 *a=(struct sockaddr_in6*)&local;
        CHECK(address->sa_family==AF_INET6&&a->sin6_port==htons(53)&&IN6_IS_ADDR_LOOPBACK(&a->sin6_addr));a->sin6_port=fixturePort;
    }
    return connect(s,(const struct sockaddr*)&local,length);
}
#define connect FixtureConnect
#include "dns_probe_subject.h"
#undef connect

enum { NORMAL, SILENT, DRIP, TRUNCATED, BAD_LENGTH, CANCEL };
typedef struct Peer {SOCKET socket;int tcp,mode;}Peer;
static int ReadAll(SOCKET s,BYTE *bytes,int length){
    int got=0;while(got<length){int n=recv(s,(char*)bytes+got,length-got,0);if(n<=0)return 0;got+=n;}return 1;
}
static void SendSplit(SOCKET s,const BYTE *bytes,int length,int delay){
    for(int i=0;i<length;i++){if(send(s,(const char*)bytes+i,1,0)!=1)return;if(delay)Sleep((DWORD)delay);}
}
static DWORD WINAPI PeerThread(LPVOID data){
    Peer *peer=data;SOCKET s=peer->socket;
    fd_set ready;FD_ZERO(&ready);FD_SET(s,&ready);struct timeval wait={4,0};
    if(select(0,&ready,NULL,NULL,&wait)!=1)return 1;
    BYTE query[128];int length=0;struct sockaddr_storage sender;int senderSize=sizeof(sender);
    if(peer->tcp){
        s=accept(peer->socket,NULL,NULL);if(s==INVALID_SOCKET)return 1;
        DWORD timeout=4000;setsockopt(s,SOL_SOCKET,SO_RCVTIMEO,(const char*)&timeout,sizeof(timeout));
        setsockopt(s,SOL_SOCKET,SO_SNDTIMEO,(const char*)&timeout,sizeof(timeout));
        BYTE prefix[2];if(!ReadAll(s,prefix,2)){closesocket(s);return 1;}
        length=((int)prefix[0]<<8)|prefix[1];
        if(length<12||length>(int)sizeof(query)||!ReadAll(s,query,length)){closesocket(s);return 1;}
    }else{
        length=recvfrom(s,(char*)query,sizeof(query),0,(struct sockaddr*)&sender,&senderSize);
        if(length<12)return 1;
    }
    if(peer->mode==SILENT||peer->mode==CANCEL){
        Sleep(peer->mode==CANCEL?1600:240);
    }else{
        BYTE reply[20]={0,18};reply[2]=query[0];reply[3]=query[1];reply[4]=0x81;reply[5]=0x80;
        if(peer->tcp){
            if(peer->mode==BAD_LENGTH){reply[0]=2;reply[1]=1;SendSplit(s,reply,2,2);}
            else if(peer->mode==DRIP){SendSplit(s,reply,2,0);SendSplit(s,reply+2,18,30);}
            else SendSplit(s,reply,peer->mode==TRUNCATED?10:20,2);
        }else if(sendto(s,(const char*)reply+2,18,0,(const struct sockaddr*)&sender,senderSize)!=18)return 1;
    }
    if(peer->tcp)closesocket(s);
    return 0;
}
static DWORD WINAPI CancelThread(LPVOID unused){(void)unused;Sleep(40);InterlockedExchange(&g_exitStop,1);return 0;}
static void Scenario(int tcp,int family,int mode,int expected){
    Peer peer={socket(family==6?AF_INET6:AF_INET,tcp?SOCK_STREAM:SOCK_DGRAM,tcp?IPPROTO_TCP:IPPROTO_UDP),tcp,mode};
    CHECK(peer.socket!=INVALID_SOCKET);struct sockaddr_storage address;ZeroMemory(&address,sizeof(address));int size;
    if(family==6){struct sockaddr_in6*a=(struct sockaddr_in6*)&address;a->sin6_family=AF_INET6;a->sin6_addr=in6addr_loopback;size=sizeof(*a);}
    else {struct sockaddr_in*a=(struct sockaddr_in*)&address;a->sin_family=AF_INET;a->sin_addr.s_addr=htonl(INADDR_LOOPBACK);size=sizeof(*a);}
    CHECK(bind(peer.socket,(const struct sockaddr*)&address,size)==0);
    CHECK(getsockname(peer.socket,(struct sockaddr*)&address,&size)==0);
    fixturePort=family==6?((struct sockaddr_in6*)&address)->sin6_port:((struct sockaddr_in*)&address)->sin_port;
    CHECK(fixturePort!=0);if(tcp)CHECK(listen(peer.socket,1)==0);
    HANDLE thread=CreateThread(NULL,0,PeerThread,&peer,0,NULL);CHECK(thread);
    InterlockedExchange(&g_exitStop,0);HANDLE cancel=NULL;
    if(mode==CANCEL){cancel=CreateThread(NULL,0,CancelThread,NULL,0,NULL);CHECK(cancel);}
    int ms=-1;ULONGLONG started=GetTickCount64();int budget=mode==CANCEL?4000:mode==NORMAL?1500:120;
    int ok=tcp?DnsProbeTcp(family==6?"::1":"127.0.0.1",family,budget,&ms)
              :DnsProbe(family==6?"::1":"127.0.0.1",family,budget,&ms);
    ULONGLONG elapsed=GetTickCount64()-started;
    CHECK(ok==expected&&(expected?ms>=0:ms==-1));
    if(mode==CANCEL)CHECK(elapsed<1000);
    else CHECK(elapsed<2500);
    CHECK(WaitForSingleObject(thread,5000)==WAIT_OBJECT_0);DWORD code=1;CHECK(GetExitCodeThread(thread,&code)&&code==0);CloseHandle(thread);
    if(cancel){CHECK(WaitForSingleObject(cancel,1000)==WAIT_OBJECT_0);CloseHandle(cancel);}
    closesocket(peer.socket);
}
int main(void){
    WSADATA wsa;CHECK(WSAStartup(MAKEWORD(2,2),&wsa)==0);
    Scenario(0,4,NORMAL,1);Scenario(0,6,NORMAL,1);
    Scenario(1,4,NORMAL,1);Scenario(1,6,NORMAL,1);
    Scenario(1,4,SILENT,0);Scenario(0,4,SILENT,0);
    Scenario(1,4,DRIP,0);Scenario(1,4,TRUNCATED,0);Scenario(1,4,BAD_LENGTH,0);Scenario(1,4,CANCEL,0);
    WSACleanup();puts("PASS DNS Pilot loopback: 10 scenarios; no system DNS changes");return 0;
}
