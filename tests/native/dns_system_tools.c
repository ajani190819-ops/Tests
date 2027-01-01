/* Production DNS action and startup-task functions; Win32/domain I/O mocked.
   No network, task, registry, elevation or actual process launch. */
#include <arpa/inet.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
typedef int BOOL;
typedef long LONG;
typedef unsigned long DWORD;
typedef unsigned UINT;
typedef const unsigned char *LPBYTE;
typedef void *HANDLE;
typedef void *HKEY;
typedef struct { DWORD cb; } STARTUPINFOW;
typedef struct { HANDLE hProcess, hThread; } PROCESS_INFORMATION;
#define TRUE 1
#define FALSE 0
#define MAX_PATH 260
#define CREATE_NO_WINDOW 0x08000000
#define WAIT_OBJECT_0 0
#define ERROR_SUCCESS 0
#define HKEY_CURRENT_USER ((HKEY)(uintptr_t)10)
#define KEY_SET_VALUE 2
#define ZeroMemory(p,n) memset(p,0,n)
#define InetPtonA inet_pton
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL DNS tools L%d: %s\n", __LINE__, #x); exit(1); } } while (0)
static UINT systemLength;
static int processOk, calls, closes, waits, exitQueries, queryOk, deleteCalls, keyCloses;
static DWORD waitResult, exitCode;
static wchar_t application[260], arguments[1024], working[260];
static char g_curV4[64], g_curV6[64], g_lastV4[64], g_lastV6[64];
static int failCall,workerDone;
static DWORD (*workerFunction)(void *);
static void *workerData;
static wchar_t g_status[512];
static void *g_hwnd;
static LONG InterlockedExchange(volatile LONG *value, LONG next) { LONG previous=*value; *value=next; return previous; }
static int InvalidateRect(void *hwnd, void *rect, BOOL erase) { CHECK(hwnd==g_hwnd && !rect && !erase); return 1; }
static const wchar_t *systemDirectory = L"C:\\Windows\\System32";
static UINT GetSystemDirectoryW(wchar_t *out, UINT cap) {
    CHECK(cap == 260); wcscpy(out, systemDirectory); return systemLength;
}
/* Windows wide printf's %s is a wide string; POSIX spells that %ls. */
static int _snwprintf(wchar_t *out, size_t cap, const wchar_t *format, ...) {
    wchar_t translated[1024]; size_t j=0;
    for (size_t i=0; format[i]; i++) {
        if (format[i] == L'%' && format[i+1] == L's') { translated[j++]=L'%'; translated[j++]=L'l'; translated[j++]=L's'; i++; }
        else translated[j++]=format[i];
    }
    translated[j]=0;
    va_list args; va_start(args,format); int n=vswprintf(out,cap,translated,args); va_end(args); return n;
}
static void Widen(const char *text, wchar_t *out, int cap) {
    CHECK(mbstowcs(out,text,(size_t)cap) < (size_t)cap);
}
static BOOL CreateProcessW(const wchar_t *app, wchar_t *command, void *ps, void *ts, BOOL inherit,
                           DWORD flags, void *environment, const wchar_t *cwd, STARTUPINFOW *si, PROCESS_INFORMATION *pi) {
    CHECK(app && command && !ps && !ts && !inherit && flags == CREATE_NO_WINDOW && !environment && cwd && si && si->cb);
    CHECK(wcsncmp(app, L"C:\\Windows\\System32\\", 20) == 0);
    CHECK(wcscmp(cwd, systemDirectory) == 0 && command[0] == L'"');
    wcscpy(application,app); wcscpy(arguments,command); wcscpy(working,cwd);
    calls++; pi->hProcess=(HANDLE)(uintptr_t)20; pi->hThread=(HANDLE)(uintptr_t)21;
    return processOk && calls != failCall;
}
static DWORD WaitForSingleObject(HANDLE process, DWORD timeout) {
    if(process==(HANDLE)(uintptr_t)22){CHECK(timeout==0);return workerDone?WAIT_OBJECT_0:258;}
    CHECK(process==(HANDLE)(uintptr_t)20 && timeout == 10000); waits++; return waitResult;
}
static BOOL GetExitCodeProcess(HANDLE process, DWORD *code) {
    CHECK(process==(HANDLE)(uintptr_t)20); exitQueries++; *code=exitCode; return queryOk;
}
static BOOL CloseHandle(HANDLE h) { CHECK(h==(HANDLE)(uintptr_t)20 || h==(HANDLE)(uintptr_t)21 || (h==(HANDLE)(uintptr_t)22&&workerDone)); closes++; return TRUE; }
static DWORD GetModuleFileNameW(HANDLE module, wchar_t *out, DWORD cap) {
    CHECK(!module && cap==MAX_PATH); wcscpy(out,L"C:\\Program Files\\Protected\\DnsPilot.exe"); return (DWORD)wcslen(out);
}
static int RegCreateKeyExW(HKEY root, const wchar_t *path, DWORD reserved, void *klass, DWORD options,
                          DWORD access, void *security, HKEY *key, void *disposition) {
    CHECK(root==HKEY_CURRENT_USER && wcsstr(path,L"CurrentVersion\\Run") && !reserved && !klass && !options &&
          access==KEY_SET_VALUE && !security && !disposition); *key=(HKEY)(uintptr_t)40; return ERROR_SUCCESS;
}
static int RegDeleteValueW(HKEY key, const wchar_t *name) {
    CHECK(key==(HKEY)(uintptr_t)40 && !wcscmp(name,L"TestsSuite-DnsPilot"));
    CHECK(calls && waits && exitQueries && !exitCode && queryOk && waitResult==WAIT_OBJECT_0); deleteCalls++; return 0;
}
static int RegCloseKey(HKEY key) { CHECK(key==(HKEY)(uintptr_t)40); keyCloses++; return 0; }
#include "../../dns-pilot/src/parts/apply_dns.c"
#include "dns_startup_task_subject.h"
/* Exercise the real UI/watch callers too; a failed command must not save a
   winner, advance the switch/revert state, or announce a completed action. */
typedef uint64_t ULONGLONG;
typedef int CRITICAL_SECTION;
typedef void *LPVOID;
#define WINAPI
static int saved,probes,consents;
static ULONGLONG now=100000;
static volatile LONG g_exitStop;
static int g_elevated=1,g_best4=0,g_best6=-1,g_rowCount=1,g_testing,g_testQueued,g_testComplete=1,g_auto=1;
static DWORD g_ifIndex=4;
typedef struct { const char *name,*v4a,*v4b,*v6a,*v6b; } DnsServer;
typedef struct { const char *ip; int family,srv,ok,isBackup,rank; } Row;
static const DnsServer SERVERS[]={{"synthetic","1.1.1.1","1.0.0.1","::1","::2"}};
#define SERVER_COUNT 1
static Row g_rows[4]={{"1.1.1.1",4,0,1,0,1}};
static LONG InterlockedCompareExchange(volatile LONG *value,LONG next,LONG compare){LONG prior=*value;if(prior==compare)*value=next;return prior;}
static void SaveConfig(void){saved++;}
static void WCpy(wchar_t *out,int cap,const wchar_t *text){wcsncpy(out,text,(size_t)cap-1);out[cap-1]=0;}
static HANDLE CreateThread(void *security,size_t stack,DWORD (*function)(LPVOID),LPVOID data,DWORD flags,DWORD *id){
    CHECK(!security&&!stack&&function&&data&&!flags&&!id);workerFunction=function;workerData=data;workerDone=0;return (HANDLE)(uintptr_t)22;
}
static void RelaunchElevated(const wchar_t *args){CHECK(args&&wcsstr(args,L"-ApplyNow"));consents++;}
static void EnterCriticalSection(CRITICAL_SECTION *lock){CHECK(lock);}
static void LeaveCriticalSection(CRITICAL_SECTION *lock){CHECK(lock);}
static ULONGLONG GetTickCount64(void){return now;}
static int DnsProbe(const char *ip,int family,int timeout,int *ms){CHECK(ip&&(family==4||family==6)&&timeout==900&&ms);probes++;return 0;}
#include "../../dns-pilot/src/parts/auto_watch.c"
#include "dns_apply_ui_subject.h"
static void RunQueued(void){CHECK(g_watchThread&&workerFunction);workerFunction(workerData);workerDone=1;CHECK(PollWatch());}
static void PublishDirect(void){g_watchThread=(HANDLE)(uintptr_t)22;workerDone=1;CHECK(PollWatch());}

static void Reset(void) {
    systemLength=(UINT)wcslen(systemDirectory); processOk=queryOk=TRUE;
    calls=closes=waits=exitQueries=deleteCalls=keyCloses=failCall=0;
    g_dnsApplyPaused=0; g_status[0]=0; g_hwnd=(void *)(uintptr_t)30;
    saved=probes=consents=0;g_exitStop=0;g_elevated=1;g_best4=0;g_best6=-1;
    g_testing=g_testQueued=0;g_auto=g_testComplete=1;g_watchThread=NULL;g_watchDirty=1;
    workerDone=0;workerFunction=NULL;workerData=NULL;
    memset(&g_watchState,0,sizeof(g_watchState));memset(&g_watchJob,0,sizeof(g_watchJob));
    waitResult=WAIT_OBJECT_0; exitCode=0;
    application[0]=arguments[0]=working[0]=0;
    strcpy(g_curV4,"old4"); strcpy(g_curV6,"old6"); strcpy(g_lastV4,"last4"); strcpy(g_lastV6,"last6");
}
int main(void) {
    Reset(); CHECK(RunDnsSystemTool(L"ipconfig.exe",L"/flushdns"));
    CHECK(calls==1 && closes==2 && waits==1 && exitQueries==1);
    CHECK(!wcscmp(application,L"C:\\Windows\\System32\\ipconfig.exe"));
    CHECK(!wcscmp(arguments,L"\"C:\\Windows\\System32\\ipconfig.exe\" /flushdns"));
    const wchar_t *badTools[]={NULL,L"",L"cmd.exe",L"netsh",L"..\\netsh.exe",L"powershell.exe",L"Netsh.exe"};
    for(size_t i=0;i<sizeof(badTools)/sizeof(badTools[0]);i++) {
        Reset(); CHECK(!RunDnsSystemTool(badTools[i],L"ignored") && !calls);
    }
    Reset(); CHECK(!RunDnsSystemTool(L"netsh.exe",NULL) && !calls);
    Reset(); systemLength=0; CHECK(!RunDnsSystemTool(L"netsh.exe",L"x") && !calls);
    Reset(); systemLength=MAX_PATH; CHECK(!RunDnsSystemTool(L"netsh.exe",L"x") && !calls);
    Reset(); processOk=FALSE; CHECK(!RunDnsSystemTool(L"netsh.exe",L"x") && !closes && !waits);
    Reset(); waitResult=258; CHECK(!RunDnsSystemTool(L"netsh.exe",L"x") && closes==2 && !exitQueries);
    Reset(); queryOk=FALSE; CHECK(!RunDnsSystemTool(L"netsh.exe",L"x") && closes==2);
    Reset(); exitCode=5; CHECK(!RunDnsSystemTool(L"netsh.exe",L"x") && closes==2);
    wchar_t overlong[1100]; for(int i=0;i<1099;i++) overlong[i]=L'x'; overlong[1099]=0;
    Reset(); CHECK(!RunDnsSystemTool(L"netsh.exe",overlong) && !calls);
    Reset(); CHECK(ApplyDns(4,"1.1.1.1","8.8.8.8","2606:4700:4700::1111","2001:4860:4860::8888"));
    CHECK(!g_dnsApplyPaused);
    CHECK(calls==5 && closes==10 && !strcmp(g_curV4,"1.1.1.1") && !strcmp(g_curV6,"2606:4700:4700::1111"));
    CHECK(!strcmp(g_lastV4,g_curV4) && !strcmp(g_lastV6,g_curV6));
    const char *bad[]={"1.1.1.1 /x"," 1.1.1.1","1.1.1.1&x","example.com","--help","1.2.3.256","::1", "1.1.1.1\n"};
    for(size_t i=0;i<sizeof(bad)/sizeof(bad[0]);i++) for(int field=0;field<4;field++) {
        Reset();
        const char *address[4]={"1.1.1.1","8.8.8.8","::1","::2"}; address[field]=bad[i];
        if (field>=2 && !strcmp(bad[i],"::1")) continue;
        CHECK(!ApplyDns(4,address[0],address[1],address[2],address[3]) && g_dnsApplyPaused);
        CHECK(!calls && !strcmp(g_curV4,"old4") && !strcmp(g_curV6,"old6"));
    }
    Reset(); ApplyDns(0,"1.1.1.1","",NULL,NULL); CHECK(!calls);
    Reset(); ApplyDns(-2,"1.1.1.1","",NULL,NULL); CHECK(!calls);
    Reset(); ApplyDns(4,NULL,"8.8.8.8",NULL,NULL); CHECK(!calls);
    Reset(); ApplyDns(4,NULL,NULL,NULL,"::2"); CHECK(!calls);
    Reset(); CHECK(!ApplyDns(4,NULL,"8.8.8.8","::1",NULL)&&!calls);
    Reset(); CHECK(!ApplyDns(4,"1.1.1.1",NULL,NULL,"::2")&&!calls);
    for(int fail=1;fail<=5;fail++) {
        Reset(); failCall=fail;
        CHECK(!ApplyDns(4,"1.1.1.1","8.8.8.8","::1","::2") && g_dnsApplyPaused);
        CHECK(wcsstr(g_status,L"some settings may have changed") && wcsstr(g_status,L"paused"));
        CHECK(calls==fail && !strcmp(g_curV4,"old4") && !strcmp(g_curV6,"old6"));
    }
    Reset(); CHECK(!ApplyDns(4,NULL,NULL,NULL,NULL) && !calls && g_dnsApplyPaused);
    failCall=0; CHECK(ApplyDns(4,"1.1.1.1",NULL,NULL,NULL) && !g_dnsApplyPaused);
    Reset(); EnsureAutostart(); CHECK(calls==1 && deleteCalls==1 && keyCloses==1);
    CHECK(!wcscmp(application,L"C:\\Windows\\System32\\schtasks.exe"));
    CHECK(wcsstr(arguments,L"/RL HIGHEST") && wcsstr(arguments,L" -Silent"));
    Reset(); processOk=FALSE; EnsureAutostart(); CHECK(!deleteCalls && !keyCloses);
    Reset(); exitCode=1; EnsureAutostart(); CHECK(!deleteCalls && !keyCloses);
    Reset(); waitResult=258; EnsureAutostart(); CHECK(!deleteCalls && !keyCloses);
    Reset();failCall=1;DoApplyFastest(1);CHECK(!calls&&!saved&&!consents);RunQueued();CHECK(!saved&&!consents&&g_dnsApplyPaused&&!wcsstr(g_status,L"Applied:"));
    Reset();DoApplyFastest(1);CHECK(!calls&&!saved);RunQueued();CHECK(saved==1&&!consents&&!g_dnsApplyPaused&&wcsstr(g_status,L"Applied:"));
    Reset();g_best4=-1;DoApplyFastest(1);CHECK(!calls&&!saved&&wcsstr(g_status,L"nothing to apply"));
    Reset();g_elevated=0;DoApplyFastest(1);CHECK(consents==1&&!calls&&!saved);
    for(int failing=0;failing<2;failing++){
        Reset();failCall=failing?1:0;g_watchJob.kind=DNS_JOB_WATCH;g_watchJob.change.ifIndex=4;
        strcpy(g_watchJob.current4,"1.1.1.1");
        WatchSwitch(&g_watchJob,4,"1.1.1.1",0,10,90);
        CHECK(!saved); /* worker state is not UI publication */
        if(failing)CHECK(!g_watchJob.state.lastSwitchAt&&!g_watchJob.state.switchFam);
        else CHECK(g_watchJob.state.lastSwitchAt==now&&g_watchJob.state.switchFam==4);
        PublishDirect();
        if(failing)CHECK(!saved&&g_dnsApplyPaused&&!g_watchState.lastSwitchAt&&!wcsstr(g_status,L"switched IPv"));
        else CHECK(saved==1&&g_watchState.lastSwitchAt==now&&g_watchState.switchFam==4&&wcsstr(g_status,L"switched IPv4"));
    }
    Reset();g_dnsApplyPaused=1;g_watchJob.kind=DNS_JOB_WATCH;g_watchJob.state.count=1;
    strcpy(g_watchJob.state.candidates[0].ip,"1.1.1.1");g_watchJob.state.candidates[0].family=4;g_watchJob.state.candidates[0].isPrimary=1;
    StartWatch();CHECK(!g_watchThread);CancelAutomaticWork();
    WatchThread(&g_watchJob);CHECK(!probes&&!saved&&!calls);
    for(int failing=0;failing<2;failing++){
        Reset();g_watchJob.kind=DNS_JOB_WATCH;g_watchJob.change.ifIndex=4;g_watchJob.state.count=1;
        WatchCand *c=&g_watchJob.state.candidates[0];strcpy(c->ip,"1.1.1.1");c->family=4;c->isPrimary=1;c->misses=2;
        strcpy(g_watchJob.state.prevV4,"8.8.8.8");g_watchJob.state.switchFam=4;g_watchJob.state.switchedAt=now-1000;
        g_watchState=g_watchJob.state;failCall=failing?1:0;
        WatchThread(&g_watchJob);CHECK(probes==1&&!saved);
        CHECK(g_watchJob.state.switchFam==(failing?4:0));
        PublishDirect();
        if(failing){CHECK(!saved&&g_watchState.switchFam==4&&g_dnsApplyPaused&&!wcsstr(g_status,L"reverted"));}
        else {CHECK(saved==1&&!g_watchState.switchFam&&!g_dnsApplyPaused&&wcsstr(g_status,L"reverted"));}
    }
    puts("PASS DNS system-tool/address/startup policies");
    return 0;
}
