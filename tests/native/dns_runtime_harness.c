/* Deterministic schedules for the actual test/watch/UI controllers. Thread,
   clock, network, preferences and elevation I/O are fixtures, NOT a PC test. */
#include "dns_runtime_support.h"
typedef int CRITICAL_SECTION;
static int g_testing,g_testedCount,g_autoRun,g_testComplete;
static int g_best4=-1,g_best6=-1,g_hasGlobalV6=1,g_auto=1,g_intervalMin=30,g_elevated=1,g_quitting;
static ULONGLONG g_lastTestAt,now=100000;
static DWORD g_ifIndex=4;
static void *g_hwnd=(void *)(uintptr_t)30;
static wchar_t g_status[512],g_hubTogglePath[32]=L"toggle";
static char g_curV4[64]="1.1.1.1",g_curV6[64]="",g_lastV4[64]="1.1.1.1",g_lastV6[64]="";
static volatile LONG g_dnsApplyPaused;
static int saved,consents,probes,tcpProbes,commands,invalidates,lockDepth,networkDepth;
static int failThreads,onlyFirst,created,closed,probeMode,probeCost,actionOk=1,waitFailure,interleaved;
static int latencyOne=80,latencyTwo=10,seenIndex;
static char seenV4[64],seenV6[64];
static wchar_t consentArgs[384];
static void (*interleave)(void);
static ULONGLONG GetTickCount64(void){return now;}
static int InvalidateRect(void *hwnd,const void *rect,BOOL erase){CHECK(hwnd==g_hwnd&&!erase);(void)rect;invalidates++;return 1;}
static void EnterCriticalSection(CRITICAL_SECTION *lock){CHECK(lock&&networkDepth==0);lockDepth++;}
static void LeaveCriticalSection(CRITICAL_SECTION *lock){CHECK(lock&&lockDepth==1);lockDepth--;}
static void SaveConfig(void){saved++;}
static void RelaunchElevated(const wchar_t *args){CHECK(args&&wcsstr(args,L"-ApplyNow"));consents++;WCpy(consentArgs,384,args);}
typedef struct FakeThread{DWORD(*function)(LPVOID);LPVOID data;int done,closed;}FakeThread;
static FakeThread threads[128];
static HANDLE CreateThread(void *security,size_t stack,DWORD(*function)(LPVOID),LPVOID data,DWORD flags,DWORD *id){
    CHECK(!security&&!stack&&function&&data&&!flags&&!id&&created<128);
    int index=created++;
    if(failThreads||(onlyFirst&&index>0))return NULL;
    threads[index].function=function;threads[index].data=data;return &threads[index];
}
static DWORD WaitForSingleObject(HANDLE handle,DWORD timeout){
    CHECK(handle&&timeout==0);FakeThread*t=handle;CHECK(!t->closed);
    if(waitFailure&&t==&threads[0])return WAIT_FAILED;
    return t->done?WAIT_OBJECT_0:WAIT_TIMEOUT;
}
static int CloseHandle(HANDLE handle){FakeThread*t=handle;CHECK(t&&t->done&&!t->closed);t->closed=1;closed++;return 1;}
static void RunThreads(void){
    for(int i=0;i<created;i++)if(threads[i].function&&!threads[i].done){
        threads[i].function(threads[i].data);threads[i].done=1;
    }
}
static void Interleave(void){if(interleave&&!interleaved){interleaved=1;interleave();}}
static int DnsProbe(const char *ip,int family,int timeout,int *ms){
    CHECK(ip&&(family==4||family==6)&&timeout>0&&timeout<=900&&ms&&!lockDepth);
    probes++;networkDepth++;Interleave();networkDepth--;
    if(probeCost)now+=(ULONGLONG)timeout;
    if(probeMode==1||probeMode==2)return 0;
    *ms=!strcmp(ip,"1.1.1.1")||!strcmp(ip,"2606:4700:4700::1111")?latencyOne:latencyTwo;return 1;
}
static int DnsProbeTcp(const char *ip,int family,int timeout,int *ms){
    CHECK(ip&&(family==4||family==6)&&timeout>0&&timeout<=700&&ms&&!lockDepth);
    tcpProbes++;if(probeCost)now+=(ULONGLONG)timeout;
    if(probeMode!=2)return 0;
    *ms=55;return 1;
}
#include "dns_runtime_median.h"
#include "../../dns-pilot/src/parts/benchmark.c"
static int RunDnsApplyCommands(int index,const char *a,const char *b,const char *c,const char *d){
    CHECK(index>0&&a&&b&&c&&d&&!lockDepth);commands++;seenIndex=index;strcpy(seenV4,a);strcpy(seenV6,c);
    networkDepth++;Interleave();networkDepth--;return actionOk;
}
static int PublishDnsApply(int ok,const char *a,const char *c){
    if(!ok){g_dnsApplyPaused=1;WCpy(g_status,512,L"DNS change did not finish; some settings may have changed. Auto-Pilot is paused.");return 0;}
    if(a&&a[0])strcpy(g_curV4,a);
    if(c&&c[0])strcpy(g_curV6,c);
    strcpy(g_lastV4,g_curV4);strcpy(g_lastV6,g_curV6);g_dnsApplyPaused=0;return 1;
}
#include "../../dns-pilot/src/parts/auto_watch.c"
#define INVALID_FILE_ATTRIBUTES 0xffffffffu
#define FILE_ATTRIBUTE_DIRECTORY 16
static int toggleFile,deleted,trays;
static DWORD GetFileAttributesW(const wchar_t *path){CHECK(path==g_hubTogglePath);return toggleFile?0:INVALID_FILE_ATTRIBUTES;}
static int DeleteFileW(const wchar_t *path){CHECK(path==g_hubTogglePath);deleted++;toggleFile=0;return 1;}
#include "dns_runtime_ui.h"
static int g_rcEmblem;
static void DnsTraySync(void){trays++;}
static BOOL ApplyHubExit(void){return FALSE;}
#include "dns_runtime_timer.h"

static void SetupRows(void){
    g_rowCount=4;
    g_rows[0]=(Row){.srv=0,.family=4,.ip=SERVERS[0].v4a};
    g_rows[1]=(Row){.srv=1,.family=4,.ip=SERVERS[1].v4a};
    g_rows[2]=(Row){.srv=0,.family=6,.ip=SERVERS[0].v6a};
    g_rows[3]=(Row){.srv=1,.family=6,.ip=SERVERS[1].v6a};
}
static void FinishTest(void){RunThreads();PollPilotWork();}
static void DisableAuto(void){SetPilotAuto(0);}
static void ChangeInterval(void){CyclePilotInterval();}
static void CheckUnpublished(void){
    CHECK(g_testing&&!g_rows[0].tested&&!g_rows[0].ok&&!g_test.ready[0]);
    CHECK(!PollTest()&&!g_rows[0].tested&&!g_testedCount&&g_best4<0);
}
static void PrepareWatch(void){
    g_testComplete=1;g_rows[0].ok=g_rows[1].ok=1;g_rows[0].rank=2;g_rows[1].rank=1;
    g_rows[2].ok=g_rows[3].ok=0;g_lastTestAt=now;g_intervalMin=0;
}
static void RoundWatch(void){now+=10000;StartWatch();CHECK(DnsBackgroundBusy());RunThreads();CHECK(PollWatch());}
int main(int argc,char **argv){
    CHECK(argc==2);const char*s=argv[1];SetupRows();g_auto=0;
    if(!strcmp(s,"zero-workers")){
        failThreads=1;StartTest(1);CHECK(!g_testing&&!g_autoRun&&!commands&&!closed&&created==4);
        CHECK(wcsstr(g_status,L"Could not start"));failThreads=0;StartTest(0);FinishTest();CHECK(!g_testing&&g_testedCount==4&&closed==4);
    }else if(!strcmp(s,"partial-workers")){
        onlyFirst=1;StartTest(0);CHECK(g_testing&&created==4&&!closed);FinishTest();CHECK(!g_testing&&closed==1&&g_testedCount==4&&g_best4==1&&g_best6==3);
    }else if(!strcmp(s,"ownership")){
        StartTest(0);StartTest(1);CHECK(created==4&&!PollTest()&&!closed);
        RunThreads();waitFailure=1;CHECK(!PollTest()&&g_testing&&closed==3);
        StartTest(0);CHECK(created==4);waitFailure=0;CHECK(PollTest()==1&&!g_testing&&closed==4);
        CHECK(!PollTest()&&closed==4);
    }else if(!strcmp(s,"late-poll")){
        StartTest(0);RunThreads();CHECK(!g_test.expired);now=g_test.deadline+1000;
        CHECK(PollTest()==1&&!g_testing&&g_testComplete&&g_testedCount==4&&g_best4==1&&g_best6==3);
    }else if(!strcmp(s,"publication")){
        interleave=CheckUnpublished;StartTest(0);
        threads[0].function(threads[0].data);threads[0].done=1;
        CHECK(!PollTest()&&g_testing&&g_rows[0].tested&&g_testedCount==4&&g_best4<0);
        FinishTest();CHECK(!g_testing&&g_best4==1&&g_best6==3);
    }else if(!strcmp(s,"deadline")){
        probeMode=1;probeCost=1;g_rowCount=128;for(int i=0;i<128;i++)g_rows[i]=(Row){.family=4,.ip="1.1.1.1"};
        StartTest(1);ULONGLONG end=g_test.deadline;RunThreads();CHECK(now<=end&&g_test.expired);
        PollPilotWork();CHECK(!g_testing&&!g_autoRun&&!g_testComplete&&g_testedCount<128&&!commands&&closed==8&&wcsstr(g_status,L"Partial ranks"));
        g_auto=1;g_intervalMin=0;now+=10000;PilotTimer(1);CHECK(!DnsBackgroundBusy()&&!commands&&!g_testing);
        StartWatch();CHECK(!DnsBackgroundBusy());
    }else if(!strcmp(s,"deadline-ownership")){
        StartTest(1);now=g_test.deadline;CHECK(!PollTest()&&g_testing&&!g_autoRun&&!closed);
        CHECK(g_test.stop);StartTest(0);CHECK(created==4);RunThreads();CHECK(PollTest()==-1&&!g_testing&&closed==4);
    }else if(!strcmp(s,"rank-reset")){
        probeMode=2;StartTest(0);FinishTest();CHECK(g_rows[0].usedTcp&&g_rows[0].med==55&&tcpProbes>0);
        probeMode=0;StartTest(0);for(int i=0;i<4;i++)CHECK(!g_rows[i].tested&&!g_rows[i].usedTcp&&!g_rows[i].ok&&g_rows[i].med==-1&&g_rows[i].ms[0]==-1&&!g_rows[i].rank);
        FinishTest();CHECK(!g_rows[0].usedTcp&&g_rows[0].med==80&&g_best4==1&&g_rows[0].rank==2&&g_rows[1].rank==1);
        int values[3]={8,2,5};CHECK(Median3(values)==5);
    }else if(!strcmp(s,"v6-skip")){
        g_rowCount=1;g_rows[0]=g_rows[2];g_hasGlobalV6=0;StartTest(0);FinishTest();
        CHECK(!g_testing&&g_testedCount==1&&!g_rows[0].tested&&!probes&&!tcpProbes&&g_best6<0&&wcsstr(g_status,L"no global IPv6"));
    }else if(!strcmp(s,"no-answers")){
        probeMode=1;StartTest(0);FinishTest();CHECK(!g_testing&&g_testedCount==4&&g_best4<0&&g_best6<0&&!commands);
        CHECK(probes==8&&tcpProbes==8&&g_rows[0].med==-1&&g_rows[0].ms[2]==-1);
    }else if(!strcmp(s,"auto-off-test")){
        g_auto=1;StartTest(1);SetPilotAuto(0);FinishTest();CHECK(!g_auto&&!g_testing&&!DnsBackgroundBusy()&&!commands&&!g_autoRun);
    }else if(!strcmp(s,"auto-on-test")){
        StartTest(0);SetPilotAuto(1);CHECK(g_testing&&g_autoRun&&created==4);FinishTest();
        CHECK(!g_testing&&DnsBackgroundBusy()&&!commands&&g_watchJob.kind==DNS_JOB_AUTO_APPLY);
        RunThreads();CHECK(!strcmp(g_curV4,"1.1.1.1"));PollPilotWork();CHECK(commands==1&&!DnsBackgroundBusy()&&!strcmp(g_curV4,"8.8.8.8"));
    }else if(!strcmp(s,"auto-off-completion")){
        g_auto=1;StartTest(1);RunThreads();g_auto=0;PollPilotWork();CHECK(!DnsBackgroundBusy()&&!commands);
    }else if(!strcmp(s,"completion-admission")){
        g_auto=1;StartTest(1);RunThreads();g_elevated=0;PollPilotWork();CHECK(!DnsBackgroundBusy()&&!commands&&!consents);
        g_elevated=1;StartTest(1);RunThreads();g_dnsApplyPaused=1;PollPilotWork();CHECK(!DnsBackgroundBusy()&&!commands);
    }else if(!strcmp(s,"interval-test")){
        g_auto=1;g_intervalMin=300;StartTest(0);CyclePilotInterval();CHECK(g_intervalMin==0&&g_autoRun&&g_testing);
        FinishTest();CHECK(DnsBackgroundBusy()&&g_watchJob.kind==DNS_JOB_WATCH&&!commands);
        CyclePilotInterval();CHECK(g_intervalMin==15&&g_testQueued&&g_watchJob.cancel);RunThreads();PollPilotWork();
        CHECK(g_testing&&!DnsBackgroundBusy());FinishTest();CHECK(DnsBackgroundBusy()&&g_watchJob.kind==DNS_JOB_AUTO_APPLY);
    }else if(!strcmp(s,"interval-values")){
        int expected[]={60,120,300,0,15,30};for(int i=0;i<6;i++){CyclePilotInterval();CHECK(g_intervalMin==expected[i]&&!g_testing&&!DnsBackgroundBusy());}
        CHECK(saved==6);g_intervalMin=17;CyclePilotInterval();CHECK(g_intervalMin==60);
    }else if(!strcmp(s,"queued-test")){
        g_auto=1;PrepareWatch();StartWatch();CHECK(DnsBackgroundBusy()&&created==1);StartTest(1);StartTest(0);StartTest(1);
        CHECK(g_testQueued&&!g_testQueuedAuto&&!g_testing&&created==1&&g_watchJob.cancel);
        CHECK(!PollWatch()&&DnsBackgroundBusy());RunThreads();PollPilotWork();CHECK(!DnsBackgroundBusy()&&g_testing&&created==5);
        FinishTest();CHECK(!g_testing&&!commands&&!DnsBackgroundBusy());
    }else if(!strcmp(s,"cancel-queued-auto")){
        g_auto=1;PrepareWatch();StartWatch();StartTest(1);SetPilotAuto(0);CHECK(!g_testQueued);RunThreads();PollPilotWork();CHECK(!g_testing&&!DnsBackgroundBusy()&&!commands);
    }else if(!strcmp(s,"action-admission")){
        g_auto=1;g_testComplete=1;g_elevated=0;CHECK(!StartDnsChange("8.8.8.8","","","",0,L"no"));
        g_elevated=1;g_dnsApplyPaused=1;CHECK(!StartDnsChange("8.8.8.8","","","",0,L"no"));
        g_dnsApplyPaused=0;g_testComplete=0;CHECK(!StartDnsChange("8.8.8.8","","","",0,L"no"));
        CHECK(!DnsBackgroundBusy()&&!commands&&!created);
    }else if(!strcmp(s,"watch-ownership")){
        g_auto=1;PrepareWatch();StartWatch();CHECK(created==1&&!PollWatch()&&!closed);
        StartWatch();CHECK(created==1);RunThreads();waitFailure=1;CHECK(!PollWatch()&&DnsBackgroundBusy()&&!closed);
        waitFailure=0;CHECK(PollWatch()&&!DnsBackgroundBusy()&&closed==1);CHECK(!PollWatch()&&closed==1);
    }else if(!strcmp(s,"watch-admission")){
        PrepareWatch();StartWatch();CHECK(!DnsBackgroundBusy());g_auto=1;g_elevated=0;StartWatch();CHECK(!DnsBackgroundBusy());
        g_elevated=1;g_dnsApplyPaused=1;StartWatch();CHECK(!DnsBackgroundBusy());g_dnsApplyPaused=0;
        g_testing=1;StartWatch();CHECK(!DnsBackgroundBusy());g_testing=0;g_testQueued=1;StartWatch();CHECK(!DnsBackgroundBusy());
        g_testQueued=0;g_exitStop=1;StartWatch();CHECK(!DnsBackgroundBusy());g_exitStop=0;
        CHECK(!created);StartWatch();CHECK(created==1);RunThreads();PollWatch();
    }else if(!strcmp(s,"v6-only")){
        g_auto=1;g_rowCount=2;g_rows[0]=g_rows[2];g_rows[1]=g_rows[3];StartTest(1);FinishTest();
        CHECK(g_best4<0&&g_best6==1&&DnsBackgroundBusy()&&g_watchJob.kind==DNS_JOB_AUTO_APPLY);
        RunThreads();PollWatch();CHECK(!strcmp(seenV6,"2001:4860:4860::8888")&&!strcmp(g_curV6,seenV6));
    }else if(!strcmp(s,"empty-rows")){
        g_rowCount=0;StartTest(1);CHECK(!g_testing&&!g_autoRun&&!created&&!commands&&wcsstr(g_status,L"Could not start"));
    }else if(!strcmp(s,"watch-start-failure")){
        g_auto=1;PrepareWatch();failThreads=1;StartWatch();CHECK(!DnsBackgroundBusy()&&!commands&&wcsstr(g_status,L"Could not start"));
        failThreads=0;StartWatch();CHECK(DnsBackgroundBusy());RunThreads();PollWatch();CHECK(!DnsBackgroundBusy());
    }else if(!strcmp(s,"watch-cancel")){
        g_auto=1;PrepareWatch();interleave=DisableAuto;StartWatch();RunThreads();CHECK(!g_auto&&g_watchJob.cancel&&probes==1&&!commands&&!lockDepth);PollWatch();CHECK(!DnsBackgroundBusy()&&!commands&&g_watchDirty&&g_watchState.candidates[0].ewma==-1);
    }else if(!strcmp(s,"watch-interval")){
        g_auto=1;PrepareWatch();interleave=ChangeInterval;StartWatch();RunThreads();CHECK(g_intervalMin==15&&g_watchJob.cancel&&g_testQueued&&!commands);PollPilotWork();CHECK(g_testing);
    }else if(!strcmp(s,"watch-streak")){
        g_auto=1;PrepareWatch();RoundWatch();RoundWatch();CHECK(!commands);RoundWatch();
        CHECK(commands==1&&saved==1&&!strcmp(g_curV4,"8.8.8.8")&&g_watchState.switchFam==4&&!strcmp(g_watchState.prevV4,"1.1.1.1"));
        CHECK(g_watchDirty);RebuildWatch();CHECK(g_watchState.candidates[0].isPrimary&&!strcmp(g_watchState.candidates[0].ip,"8.8.8.8"));
    }else if(!strcmp(s,"watch-margin")||!strcmp(s,"watch-ratio")||!strcmp(s,"watch-cooldown")){
        g_auto=1;PrepareWatch();
        if(!strcmp(s,"watch-margin")){latencyOne=30;latencyTwo=15;}
        if(!strcmp(s,"watch-ratio")){latencyOne=200;latencyTwo=175;}
        if(!strcmp(s,"watch-cooldown"))g_watchState.lastSwitchAt=now;
        for(int i=0;i<4;i++)RoundWatch();
        CHECK(!commands);
        if(!strcmp(s,"watch-cooldown")){now+=WATCH_COOLDOWN_MS;RoundWatch();CHECK(commands==1);}
    }else if(!strcmp(s,"watch-revert")||!strcmp(s,"watch-revert-failure")){
        g_auto=1;PrepareWatch();RoundWatch();RoundWatch();RoundWatch();CHECK(commands==1);
        RebuildWatch();g_watchState.candidates[0].misses=2;probeMode=1;actionOk=strcmp(s,"watch-revert-failure")!=0;
        RoundWatch();CHECK(commands==2);
        if(actionOk)CHECK(!g_watchState.switchFam&&!strcmp(g_curV4,"1.1.1.1")&&saved==2&&wcsstr(g_status,L"reverted"));
        else CHECK(g_watchState.switchFam==4&&!strcmp(g_curV4,"8.8.8.8")&&saved==1&&g_dnsApplyPaused&&!wcsstr(g_status,L"reverted"));
    }else if(!strcmp(s,"watch-failure")){
        g_auto=1;PrepareWatch();actionOk=0;RoundWatch();RoundWatch();RoundWatch();CHECK(commands==1&&!saved&&g_dnsApplyPaused&&!g_watchState.switchFam);
        StartWatch();CHECK(!DnsBackgroundBusy()&&commands==1);
    }else if(!strcmp(s,"manual-async")){
        g_best4=1;actionOk=0;DoApplyFastest(1);CHECK(DnsBackgroundBusy()&&!commands&&!saved);
        RunThreads();CHECK(!saved&&!g_dnsApplyPaused);PollWatch();CHECK(g_dnsApplyPaused&&!saved&&!strcmp(g_curV4,"1.1.1.1"));
        actionOk=1;DoApplyFastest(1);SetPilotAuto(0);CHECK(!g_watchJob.cancel);RunThreads();PollWatch();CHECK(!g_dnsApplyPaused&&saved==2&&!strcmp(g_curV4,"8.8.8.8")&&wcsstr(g_status,L"Applied:"));
    }else if(!strcmp(s,"action-inputs")){
        g_best4=1;DoApplyFastest(1);g_ifIndex=99;g_rows[1].ip="9.9.9.9";RunThreads();CHECK(seenIndex==4&&!strcmp(seenV4,"8.8.8.8"));PollWatch();CHECK(!strcmp(g_curV4,"8.8.8.8"));
    }else if(!strcmp(s,"auto-inflight")){
        g_auto=1;g_testComplete=1;g_best4=1;DoApplyFastest(0);interleave=DisableAuto;RunThreads();CHECK(!g_auto&&g_watchJob.cancel&&commands==1);PollWatch();CHECK(!strcmp(g_curV4,"8.8.8.8")&&saved==2&&!DnsBackgroundBusy());
        CHECK(!StartDnsChange("1.1.1.1","","","",0,L"no")&&!DnsBackgroundBusy());
    }else if(!strcmp(s,"backup-primary")){
        g_best4=0;g_best6=2;g_rows[0].ip=SERVERS[0].v4b;g_rows[2].ip=SERVERS[0].v6b;
        DoApplyFastest(1);CHECK(DnsBackgroundBusy());
        CHECK(!strcmp(g_watchJob.change.v4a,SERVERS[0].v4b)&&!strcmp(g_watchJob.change.v4b,SERVERS[0].v4a));
        CHECK(!strcmp(g_watchJob.change.v6a,SERVERS[0].v6b)&&!strcmp(g_watchJob.change.v6b,SERVERS[0].v6a));
        CHECK(!ResolverSecondary(-1,4,"1.1.1.1")[0]);RunThreads();PollWatch();CHECK(!strcmp(g_curV4,SERVERS[0].v4b));
    }else if(!strcmp(s,"backup-consent")){
        g_elevated=0;g_best4=0;g_best6=2;g_rows[0].ip=SERVERS[0].v4b;g_rows[2].ip=SERVERS[0].v6b;
        DoApplyFastest(1);CHECK(consents==1&&!commands&&!DnsBackgroundBusy());
        CHECK(wcsstr(consentArgs,L"1.0.0.1 1.1.1.1")&&wcsstr(consentArgs,L"2606:4700:4700::1001 2606:4700:4700::1111"));
    }else if(!strcmp(s,"manual-privilege")){
        g_best4=1;g_elevated=0;DoApplyFastest(1);CHECK(consents==1&&!commands&&!DnsBackgroundBusy());
        g_best4=-1;DoApplyFastest(1);CHECK(consents==1&&wcsstr(g_status,L"nothing to apply"));
    }else if(!strcmp(s,"hub-toggle")){
        toggleFile=1;ApplyHubAutoToggle();CHECK(g_auto&&g_testing&&deleted==1&&saved==1);
        toggleFile=1;ApplyHubAutoToggle();CHECK(!g_auto&&!g_autoRun&&deleted==2);FinishTest();CHECK(!DnsBackgroundBusy()&&!commands);
    }else if(!strcmp(s,"timer-fallback")){
        StartTest(0);RunThreads();CHECK(g_testing);PilotTimer(3);CHECK(!g_testing&&trays==1&&!commands);
    }else if(!strcmp(s,"quit")){
        g_auto=1;PrepareWatch();StartWatch();g_exitStop=1;RunThreads();PollWatch();CHECK(!commands&&!probes&&!DnsBackgroundBusy());
        g_exitStop=0;StartTest(1);g_exitStop=1;FinishTest();CHECK(!g_testing&&!g_autoRun&&!commands);
    }else CHECK(0);
    CHECK(!lockDepth&&!networkDepth);
    printf("PASS DNS controller %s\n",s);return 0;
}
