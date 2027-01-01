/* Deterministic interleavings of extracted production publication/worker/lifetime
   functions. OS/network/resource boundaries are fakes; no sockets or threads.
   This is runtime source coverage, not native WinHTTP or concurrency proof. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "../../project-hub/src/parts/project_model.h"
typedef int BOOL;
typedef uint32_t DWORD;
typedef int32_t LONG;
typedef void *HANDLE;
typedef void *LPVOID;
typedef void *HRSRC;
typedef void *HGLOBAL;
typedef unsigned char BYTE;
#define TRUE 1
#define FALSE 0
#define WINAPI
#define MAX_PATH 260
#define WAIT_OBJECT_0 0u
#define WAIT_TIMEOUT 258u
#define WAIT_FAILED 0xffffffffu
#define WM_HUB_PROJECT 0x802cu
#define HP_RESOURCE 91
#define MAKEINTRESOURCEW(n) ((const wchar_t *)(uintptr_t)(n))
#define RT_RCDATA MAKEINTRESOURCEW(10)
#define HP_CHECK(c) do { if (!(c)) { fprintf(stderr,"Project worker fixture line %d: %s\n",__LINE__,#c); return 1; } } while (0)
#define SHIM_CHECK(c) do { if (!(c)) { fprintf(stderr,"Project OS shim line %d: %s\n",__LINE__,#c); exit(3); } } while (0)
static HpFeed *g_hpFeed;
static char g_hpBranch[64];
static LONG g_hpGeneration;
static BOOL g_hpOnline;
static int g_hpSource;
static wchar_t g_hpNotice[128], g_activeBranch[128];
static HANDLE g_hpThread, g_hpStop, g_hpWake;
static volatile LONG g_hpClosing;
static int g_cs, lockDepth;
static void *g_hwnd=(void *)(uintptr_t)100, *g_hInst=(void *)(uintptr_t)101;
static int scenario, notifications, cacheWrites, fetches, polls, resourceReads;
static int eventCalls, threadCalls, closedCount, stopSignals, waitCalls;
static int failEvent, failThread, stopSignaled, absentResource, absentCache;
static DWORD threadWait=WAIT_OBJECT_0;
static HANDLE closed[4];
static char *original, *newer, *other;
static size_t originalSize, newerSize, otherSize;
static char branchA[64], branchB[64];
static uint64_t now;
static void HubProjectPoll(void);
static uint64_t HpNow(void) { return now; }
static LONG InterlockedCompareExchange(volatile LONG *p,LONG replacement,LONG compare) { LONG old=*p; if (old==compare) *p=replacement; return old; }
static LONG InterlockedExchange(volatile LONG *p,LONG replacement) { LONG old=*p; *p=replacement; return old; }
static void EnterCriticalSection(int *p) { SHIM_CHECK(p==&g_cs && !lockDepth); lockDepth=1; }
static void LeaveCriticalSection(int *p) { SHIM_CHECK(p==&g_cs && lockDepth==1); lockDepth=0; }
static BOOL PostMessageW(void *hwnd,unsigned msg,uintptr_t wp,intptr_t lp) {
    SHIM_CHECK(!lockDepth && hwnd==g_hwnd && msg==WM_HUB_PROJECT && !wp && !lp); notifications++; return TRUE;
}
static BOOL HpNarrow(const wchar_t *in,char *out,int cap) {
    size_t n=wcslen(in); if (n>=(size_t)cap) return FALSE;
    for (size_t i=0;i<=n;i++) { if (in[i]>127) return FALSE; out[i]=(char)in[i]; } return TRUE;
}
static void SelectBranch(const char *branch) { for (size_t i=0;i<=strlen(branch);i++) g_activeBranch[i]=(unsigned char)branch[i]; }
static void EnsureActiveBranch(wchar_t *out,int cap) { wcsncpy(out,g_activeBranch,(size_t)cap-1); out[cap-1]=0; }
static BOOL SetEvent(HANDLE event) {
    SHIM_CHECK(event && !lockDepth);
    if (event==g_hpStop) { stopSignaled=1; stopSignals++; }
    else { SHIM_CHECK(event==g_hpWake); }
    return TRUE;
}
static HANDLE CreateEventW(void *security,BOOL manual,BOOL signaled,const wchar_t *name) {
    SHIM_CHECK(!security && !signaled && !name && (manual==TRUE || manual==FALSE));
    eventCalls++; if (eventCalls==failEvent) return NULL; return (HANDLE)(uintptr_t)eventCalls;
}
static HANDLE CreateThread(void *security,size_t stack,DWORD (*fn)(LPVOID),LPVOID data,DWORD flags,DWORD *id) {
    SHIM_CHECK(!security && !stack && fn && !data && !flags && !id); threadCalls++;
    return failThread ? NULL:(HANDLE)(uintptr_t)3;
}
static BOOL CloseHandle(HANDLE handle) {
    SHIM_CHECK(handle && !lockDepth && closedCount<4);
    for (int i=0;i<closedCount;i++) SHIM_CHECK(closed[i]!=handle);
    closed[closedCount++]=handle; return TRUE;
}
static DWORD WaitForSingleObject(HANDLE handle,DWORD budget) {
    SHIM_CHECK(handle && !lockDepth);
    if (handle==g_hpThread && budget==20000) { SHIM_CHECK(stopSignaled); waitCalls++; return threadWait; }
    SHIM_CHECK(handle==g_hpStop && !budget);
    return stopSignaled ? WAIT_OBJECT_0:WAIT_TIMEOUT;
}
static DWORD WaitForMultipleObjects(DWORD count,const HANDLE *events,BOOL all,DWORD budget) {
    SHIM_CHECK(count==2 && events[0]==g_hpStop && events[1]==g_hpWake && !all && budget==60000 && !lockDepth);
    polls++;
    if (scenario==6 && polls==1) return WAIT_OBJECT_0+1;
    return scenario==15 ? WAIT_FAILED:WAIT_OBJECT_0;
}
static HRSRC FindResourceW(void *instance,const wchar_t *id,const wchar_t *type) {
    SHIM_CHECK(instance==g_hInst && id==MAKEINTRESOURCEW(HP_RESOURCE) && type==RT_RCDATA && !lockDepth);
    resourceReads++; return absentResource ? NULL:(HRSRC)original;
}
static HGLOBAL LoadResource(void *instance,HRSRC resource) { SHIM_CHECK(instance==g_hInst); return resource; }
static void *LockResource(HGLOBAL data) { return data; }
static DWORD SizeofResource(void *instance,HRSRC resource) { SHIM_CHECK(instance==g_hInst && resource==(HRSRC)original); return (DWORD)originalSize; }
static char *CopyBody(const char *body,size_t n,size_t *length) {
    char *result=(char *)malloc(n+1); SHIM_CHECK(result); memcpy(result,body,n); result[n]=0; *length=n; return result;
}
static BOOL HpWinPath(const char *branch,const wchar_t *kind,wchar_t *path) {
    SHIM_CHECK(!lockDepth && !wcscmp(kind,L"cache"));
    size_t i=0; for (;branch[i];i++) path[i]=(unsigned char)branch[i]; path[i]=0; return TRUE;
}
static char *HpWinRead(const wchar_t *path,size_t *length) {
    char branch[64]; SHIM_CHECK(HpNarrow(path,branch,64)); *length=0;
    if (absentCache || strcmp(branch,branchA)) return NULL;
    return CopyBody(newer,newerSize,length);
}
static BOOL WriteBinaryFileAtomic(const wchar_t *path,const BYTE *bytes,DWORD size) {
    char branch[64]; SHIM_CHECK(!lockDepth && HpNarrow(path,branch,64));
    SHIM_CHECK(!strcmp(branch,scenario==6 ? branchB:branchA));
    SHIM_CHECK(size==(scenario==6 ? otherSize:newerSize) && !memcmp(bytes,scenario==6 ? other:newer,size));
    cacheWrites++; return TRUE;
}
static char *HpFetch(const char *branch,size_t *length) {
    SHIM_CHECK(!lockDepth); fetches++; *length=0;
    if (scenario==6 && fetches==1) {
        SHIM_CHECK(!strcmp(branch,branchA)); SelectBranch(branchB); HubProjectPoll();
        return CopyBody(original,originalSize,length);
    }
    if (scenario==6) { SHIM_CHECK(!strcmp(branch,branchB)); return CopyBody(other,otherSize,length); }
    SHIM_CHECK(!strcmp(branch,branchA));
    if (scenario==3 || scenario==14 || scenario==15) return NULL;
    if (scenario==4) return CopyBody("truncated",9,length);
    if (scenario==5) return CopyBody(original,originalSize,length);
    return CopyBody(newer,newerSize,length);
}
#include "hub_project_worker_subject.h"
static char *ReadBody(const char *name,size_t *size) {
    FILE *file=fopen(name,"rb"); if (!file) return NULL;
    if (fseek(file,0,SEEK_END) || ftell(file)<=0) { fclose(file); return NULL; }
    long n=ftell(file); if (n>(long)HP_MAX_BYTES || fseek(file,0,SEEK_SET)) { fclose(file); return NULL; }
    char *data=(char *)malloc((size_t)n+1); if (!data) { fclose(file); return NULL; }
    if (fread(data,1,(size_t)n,file)!=(size_t)n) { free(data); fclose(file); return NULL; }
    fclose(file); data[n]=0; *size=(size_t)n; return data;
}
int main(int argc,char **argv) {
    HP_CHECK(argc==5); scenario=atoi(argv[1]); HP_CHECK(scenario>=0 && scenario<=15);
    original=ReadBody(argv[2],&originalSize); newer=ReadBody(argv[3],&newerSize); other=ReadBody(argv[4],&otherSize);
    HP_CHECK(original && newer && other);
    const char *a=strchr(original,'\t'); HP_CHECK(a); a=strchr(a+1,'\t'); HP_CHECK(a);
    const char *end=strchr(a+1,'\t'); HP_CHECK(end && end-a-1<64);
    memcpy(branchA,a+1,(size_t)(end-a-1)); strcpy(branchB,"arena/worker-other");
    HpFeed *parsed=(HpFeed *)malloc(sizeof(*parsed)); HP_CHECK(parsed && HpParse(original,originalSize,branchA,parsed));
    now=parsed->published+1; free(parsed); SelectBranch(branchA); strcpy(g_hpBranch,branchA); g_hpGeneration=7;
    g_hpStop=(HANDLE)(uintptr_t)1; g_hpWake=(HANDLE)(uintptr_t)2;
    if (scenario==0) {
        HP_CHECK(HpParsePublish(original,originalSize,branchA,7,1)); HP_CHECK(g_hpSource==1 && !g_hpOnline);
        uint64_t revision=g_hpFeed->revision;
        HP_CHECK(HpParsePublish(newer,newerSize,branchA,7,2)); HP_CHECK(g_hpFeed->revision>revision && g_hpSource==2 && !g_hpOnline);
        HP_CHECK(HpParsePublish(newer,newerSize,branchA,7,3)); HP_CHECK(g_hpSource==3 && g_hpOnline);
        HP_CHECK(!HpParsePublish(original,originalSize,branchA,7,3)); HP_CHECK(g_hpSource==3 && g_hpOnline && notifications==3);
    } else if (scenario==1) {
        HP_CHECK(!HpParsePublish(original,originalSize,branchA,6,3)); HP_CHECK(!g_hpFeed && !notifications);
        HP_CHECK(!HpParsePublish(other,otherSize,branchB,7,3)); HP_CHECK(!g_hpFeed && !notifications);
        g_hpClosing=1; HP_CHECK(!HpParsePublish(original,originalSize,branchA,7,3)); HP_CHECK(!g_hpFeed && !notifications);
    } else if ((scenario>=2 && scenario<=6) || scenario==14 || scenario==15) {
        absentCache=scenario==14; absentResource=scenario==15;
        HP_CHECK(HpWorker(NULL)==0 && !lockDepth);
        HP_CHECK(fetches==(scenario==6 ? 2:1) && polls==fetches && resourceReads==fetches);
        if (scenario==2 || scenario==6) {
            HP_CHECK(g_hpFeed && g_hpSource==3 && g_hpOnline && cacheWrites==1);
            HP_CHECK(!strcmp(g_hpFeed->branch,scenario==6 ? branchB:branchA));
            HP_CHECK(g_hpGeneration==(scenario==6 ? 8:7));
        } else {
            HP_CHECK(g_hpFeed && g_hpSource==(scenario==14 ? 1:2) && !g_hpOnline && !cacheWrites);
            HP_CHECK(wcsstr(g_hpNotice,(scenario==4 || scenario==5) ? L"Invalid":L"Offline"));
        }
    } else if (scenario==7) {
        HP_CHECK(HpParsePublish(original,originalSize,branchA,7,3));
        HubProjectRefresh(); HP_CHECK(g_hpFeed && g_hpGeneration==7 && g_hpOnline);
        SelectBranch(branchB); HubProjectPoll(); HP_CHECK(!g_hpFeed && g_hpGeneration==8 && !g_hpOnline && g_hpSource==0 && !strcmp(g_hpBranch,branchB));
        HubProjectPoll(); HP_CHECK(g_hpGeneration==8);
        for (int i=0;i<63;i++) g_activeBranch[i]=0x00e9;
        g_activeBranch[63]=0;
        HubProjectPoll(); HP_CHECK(!g_hpBranch[0] && !g_hpFeed && g_hpGeneration==9);
        HP_CHECK(wcsstr(g_hpNotice,L"too long"));
    } else if (scenario>=8 && scenario<=10) {
        g_hpStop=NULL; g_hpWake=NULL; failEvent=scenario==8 ? 1:scenario==9 ? 2:0; failThread=scenario==10;
        HubProjectStart(); HP_CHECK(!g_hpThread && !g_hpStop && !g_hpWake);
        HP_CHECK(eventCalls==2 && threadCalls==(scenario==10 ? 1:0));
        HP_CHECK(closedCount==(scenario==10 ? 2:1)); HP_CHECK(wcsstr(g_hpNotice,L"unavailable"));
    } else if (scenario>=11 && scenario<=13) {
        g_hpStop=NULL; g_hpWake=NULL; HubProjectStart(); HP_CHECK(g_hpThread && g_hpStop && g_hpWake && threadCalls==1);
        HP_CHECK(HpParsePublish(original,originalSize,branchA,7,1));
        if (scenario!=11) {
            threadWait=scenario==12 ? WAIT_TIMEOUT:WAIT_FAILED;
            HP_CHECK(!HubProjectStop()); HP_CHECK(g_hpFeed && g_hpThread && g_hpStop && g_hpWake && !closedCount && g_hpClosing);
            threadWait=WAIT_OBJECT_0;
        }
        HP_CHECK(HubProjectStop()); HP_CHECK(!g_hpFeed && !g_hpThread && !g_hpStop && !g_hpWake && closedCount==3);
        HP_CHECK(stopSignals==(scenario==11 ? 1:2) && waitCalls==stopSignals);
        HP_CHECK(closed[0]==(HANDLE)(uintptr_t)3 && closed[1]==(HANDLE)(uintptr_t)1 && closed[2]==(HANDLE)(uintptr_t)2);
    }
    free(g_hpFeed); free(original); free(newer); free(other);
    printf("PASS project worker scenario %d\n",scenario); return 0;
}
