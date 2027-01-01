/* Production adapter functions, with owning-controller/OS I/O replaced only.
   Not COM/HID/provider/device/native acceptance. */
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
#include <math.h>
#include <stdarg.h>
#include "../../shared/suite_control_model.h"
typedef int BOOL;
typedef int HRESULT;
typedef uint32_t DWORD;
typedef int LONG;
typedef uint64_t ULONGLONG;
#define TRUE 1
#define FALSE 0
#define SC_CHOSEN 4
#define SUCCEEDED(x) ((x)>=0)
#define FAILED(x) ((x)<0)
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"Hub control owner L%d: %s\n",__LINE__,#x); return 1; } } while (0)
static int _snwprintf(wchar_t *out,size_t cap,const wchar_t *format,...) {
    wchar_t fmt[2048]; size_t j=0;
    for (size_t i=0;format[i] && j<2040;i++) {
        if (format[i]==L'%' && format[i+1]==L's') { fmt[j++]=L'%'; fmt[j++]=L'l'; fmt[j++]=L's'; i++; }
        else fmt[j++]=format[i];
    }
    fmt[j]=0; va_list args; va_start(args,format); int n=vswprintf(out,cap,fmt,args); va_end(args); return n;
}
static void ScText(char *out,size_t cap,const wchar_t *text) {
    size_t n=wcstombs(out,text,cap); if (n>=cap) out[0]=0;
}
static void init(ScSnapshot *s,int app) { memset(s,0,sizeof(*s)); s->magic=SC_MAGIC; s->version=SC_VERSION; s->bytes=sizeof(*s); s->app=app; s->pid=1; s->session=1; s->generation=1; }
static ScRequest q;
static ScSnapshot s;
static int calls,saveCalls,refreshes;
#ifdef TEST_LIGHTING
#define HIT_NONE 0
static int g_hwnd=1,g_dragKind,g_tab,enabled=1,syncExternal,liveFail,flushFail,flushCalls;
static int g_brightnessWritePending,g_panelSaveFailed,g_applyPending,g_brightnessCfgSaveAt,g_wantOff;
typedef struct { int on,effectIdx,speed,brightness,white[3]; } GroupCfg;
static struct { GroupCfg kbd,bar; struct { int camera,microphone,playback,automatic; } inputs; int link,privateInputSentinel; } g_cfg;
static struct { int level; } g_brightness;
static const struct { const char *token,*label,*hint; } kEffects[]={
    {"gradient","Gradient","procedural"},{"rainbow","Rainbow","procedural"},
    {"alive","Alive","input"},{"facetrack","Face","input"},{"ambient","Screen","input"},
    {"spectrum","Music","input"},{"vumeter","Level","input"},{"beat","Beat","input"},{"pulsebass","Bass","input"}};
#define EFFECT_COUNT 9
static BOOL IsEngineAlive(void) { return TRUE; }
static BOOL IsWindowEnabled(int hwnd) { (void)hwnd; return enabled; }
static void InvalidateRect(int hwnd,void *r,BOOL erase) { (void)hwnd; (void)r; (void)erase; }
static void SyncMasterBrightness(void) { }
static void SyncExternalPanelCfg(void) { if (syncExternal) { syncExternal=0; g_cfg.kbd.speed++; } }
static void SetMasterBrightnessLevel(int level) { calls++; g_brightness.level=level; g_brightnessWritePending=liveFail; }
static void SyncLinkedZone(void) {
    if (g_cfg.link) { if (g_tab) g_cfg.kbd=g_cfg.bar; else g_cfg.bar=g_cfg.kbd; }
}
static void FlushLiveApply(void) { flushCalls++; saveCalls++; g_panelSaveFailed=flushFail; }
#include "control_owner_subject.h"
static void command(int op,int row,int value) {
    memset(&q,0,sizeof(q)); q.generation=ControlGeneration(); q.op=op; q.row=row; q.value=value;
}
static int test(const char *name) {
    g_cfg.kbd.on=g_cfg.bar.on=1; g_cfg.kbd.brightness=g_cfg.bar.brightness=100;
    g_cfg.kbd.speed=g_cfg.bar.speed=10; g_cfg.privateInputSentinel=2381; g_brightness.level=1000;
    if (!strcmp(name,"master")) {
        command(SC_PRIMARY,SC_NO_ROW,673); CHECK(ControlRun(&q)==SC_OK && calls==1 && g_brightness.level==673 && flushCalls==0);
        init(&s,SC_LIGHTING); ControlRead(&s); CHECK(s.value==673 && s.rows[0].value==100 && s.rows[1].value==100);
        CHECK(g_cfg.privateInputSentinel==2381 && s.count==4);
        liveFail=1; command(SC_PRIMARY,SC_NO_ROW,681); CHECK(ControlRun(&q)==SC_FAILED && g_brightness.level==681 && g_brightnessWritePending);
    } else if (!strcmp(name,"groups")) {
        command(SC_VALUE,1,17); CHECK(ControlRun(&q)==SC_OK && g_cfg.bar.brightness==17 && g_cfg.kbd.brightness==100 && g_tab==0 && saveCalls==1);
        command(SC_SPEED,0,23); CHECK(ControlRun(&q)==SC_OK && g_cfg.kbd.speed==23 && g_cfg.bar.speed==10);
        command(SC_ENABLE,1,0); CHECK(ControlRun(&q)==SC_OK && !g_cfg.bar.on && g_cfg.kbd.on);
        command(SC_EFFECT,1,101); CHECK(ControlRun(&q)==SC_OK && g_cfg.bar.effectIdx==1 && g_cfg.kbd.effectIdx==0);
        for (int i=2;i<EFFECT_COUNT;i++) { command(SC_EFFECT,1,100+i); CHECK(ControlRun(&q)==SC_INVALID && g_cfg.bar.effectIdx==1); }
        CHECK(g_cfg.privateInputSentinel==2381 && calls==0);
        g_cfg.link=1; command(SC_VALUE,1,32); CHECK(ControlRun(&q)==SC_OK && g_cfg.kbd.brightness==32 && g_tab==0);
    } else if (!strcmp(name,"inputs-native-only")) {
        for (int i=0;i<11;i++) {
            memset(&g_cfg.inputs,0,sizeof(g_cfg.inputs)); g_cfg.kbd.effectIdx=0;
            if (i<7) g_cfg.kbd.effectIdx=i+2;
            if (i==7) g_cfg.inputs.camera=1;
            if (i==8) g_cfg.inputs.microphone=1;
            if (i==9) g_cfg.inputs.playback=1;
            if (i==10) g_cfg.inputs.automatic=1;
            command(SC_PRIMARY,SC_NO_ROW,1000); CHECK(ControlRun(&q)==SC_DENIED && !calls && !flushCalls);
            command(SC_ENABLE,1,1); CHECK(ControlRun(&q)==SC_DENIED && !calls && !flushCalls);
            init(&s,SC_LIGHTING); ControlRead(&s); CHECK((s.flags&SC_PAUSED) && strstr(s.summary,"native-only"));
            CHECK(g_cfg.privateInputSentinel==2381);
        }
    } else if (!strcmp(name,"stale-pending")) {
        command(SC_PRIMARY,SC_NO_ROW,1); syncExternal=1; CHECK(ControlRun(&q)==SC_STALE && !calls);
        command(SC_PRIMARY,SC_NO_ROW,1); g_dragKind=1; CHECK(ControlRun(&q)==SC_STALE && !calls); g_dragKind=0;
        command(SC_PRIMARY,SC_NO_ROW,1); enabled=0; CHECK(ControlRun(&q)==SC_STALE && !calls); enabled=1;
        command(SC_VALUE,0,13); flushFail=1; CHECK(ControlRun(&q)==SC_FAILED && g_cfg.kbd.brightness==13 && g_panelSaveFailed);
        init(&s,SC_LIGHTING); ControlRead(&s); CHECK(s.flags&SC_PENDING);
    } else return 2;
    return 0;
}
#endif
#ifdef TEST_DNS
static int g_auto,g_intervalMin=30,g_ifIndex=4,g_best4=-1,g_best6=-1,g_testing,g_testQueued,g_quitting,g_elevated=1,g_dnsApplyPaused,g_rowCount;
static ULONGLONG g_lastTestAt=33;
static wchar_t g_adName[128]=L"Adapter",g_status[512]=L"ready";
static char g_curV4[64]="1.1.1.1",g_curV6[64]="";
static const struct { const char *name; } SERVERS[]={{"Example"}};
typedef struct { int srv,family,isBackup,tested,ok,med,usedTcp,rank; const char *ip; } Row;
static Row g_rows[128];
static int busy;
static LONG InterlockedCompareExchange(int *p,int value,int compare) { int old=*p; if (old==compare) *p=value; return old; }
static int DnsBackgroundBusy(void) { return busy; }
static void SetPilotAuto(int value) { calls++; g_auto=value; saveCalls++; }
static void SetPilotInterval(int value) { calls++; g_intervalMin=value; saveCalls++; }
static void StartTest(int automatic) { (void)automatic; calls++; g_testing=1; }
static void DoApplyFastest(int announce) { (void)announce; calls++; busy=1; }
#include "control_owner_subject.h"
static int test(const char *name) {
    memset(&q,0,sizeof(q)); q.op=SC_PRIMARY; q.value=1;
    if (!strcmp(name,"settings")) {
        CHECK(ControlRun(&q)==SC_OK && g_auto==1 && calls==1 && saveCalls==1);
        q.op=SC_SECONDARY; q.value=120; CHECK(ControlRun(&q)==SC_OK && g_intervalMin==120 && calls==2 && saveCalls==2);
        init(&s,SC_DNS); ControlRead(&s); CHECK(s.value==1 && s.value2==120 && s.flags&SC_ON && strstr(s.summary,"not an OS query"));
        g_elevated=0; q.value=0; CHECK(ControlRun(&q)==SC_DENIED && calls==2);
        g_elevated=1; g_quitting=1; CHECK(ControlRun(&q)==SC_DENIED && calls==2);
    } else if (!strcmp(name,"work")) {
        q.op=SC_TEST; CHECK(ControlRun(&q)==SC_OK && calls==1 && g_testing);
        CHECK(ControlRun(&q)==SC_FAILED && calls==1); g_testing=0;
        busy=1; CHECK(ControlRun(&q)==SC_FAILED && calls==1); busy=0;
        q.op=SC_APPLY; CHECK(ControlRun(&q)==SC_FAILED && calls==1);
        g_best4=0; CHECK(ControlRun(&q)==SC_OK && calls==2 && busy);
        CHECK(ControlRun(&q)==SC_FAILED && calls==2);
        q.op=SC_NOTE; CHECK(ControlRun(&q)==SC_INVALID && calls==2);
    } else return 2;
    return 0;
}
#endif
#ifdef TEST_AUDIO
#define CALL_VTBL1(ptr,method,arg) method(ptr,arg)
static int writeFail,getFail;
typedef struct { float level; BOOL muted; } FakeVolume;
typedef struct { wchar_t id[512],name[256]; BOOL is_default,id_exact; FakeVolume *vol; } AudioEndpoint;
typedef struct { wchar_t instance_id[1024],name[256],key[256]; FakeVolume *svol; float volume; BOOL mute,on_other_device; DWORD process_id; } AudioSession;
static AudioEndpoint g_endpoints[32]; static AudioSession g_sessions[128];
static int g_endpoint_count=2,g_session_count=2; static uint64_t g_audioControlEpoch=1;
static HRESULT g_sessions_hr;
static FakeVolume endpoints[2]={{0.2f,0},{0.8f,1}},sessions[2]={{0.37f,1},{0.91f,0}};
static wchar_t savedKey[256]; static float savedLevel; static BOOL savedMute;
static HRESULT GetMasterVolume(FakeVolume *v,float *out) { *out=v->level; return getFail ? -1 : 0; }
static HRESULT GetMasterVolumeLevelScalar(FakeVolume *v,float *out) { return GetMasterVolume(v,out); }
static HRESULT GetMute(FakeVolume *v,BOOL *out) { *out=v->muted; return getFail ? -1 : 0; }
static HRESULT endpoints_refresh(void) { refreshes++; return 0; }
static void sessions_refresh(void) { refreshes++; }
static void refresh_ui(void) { }
static HRESULT endpoint_make_default(int i) { calls++; if (!writeFail) g_endpoints[i].is_default=1; return writeFail ? -1 : 0; }
static BOOL endpoint_set_volume(int i,float level) { calls++; if (writeFail) return 0; endpoints[i].level=level; return 1; }
static BOOL endpoint_set_mute(int i,BOOL muted) { calls++; if (writeFail) return 0; endpoints[i].muted=muted; return 1; }
static BOOL session_set_volume(int i,float level) { calls++; if (writeFail) return 0; g_sessions[i].svol->level=g_sessions[i].volume=level; return 1; }
static BOOL session_set_mute(int i,BOOL muted) { calls++; if (writeFail) return 0; g_sessions[i].svol->muted=g_sessions[i].mute=muted; return 1; }
static void levels_remember(const wchar_t *key,float level,BOOL muted) { saveCalls++; wcscpy(savedKey,key); savedLevel=level; savedMute=muted; }
#include "control_owner_subject.h"
static void command(int op,int row,int value) { memset(&q,0,sizeof(q)); q.op=op; q.row=row; q.value=value; q.generation=AudioControlGeneration(); }
static int test(const char *name) {
    for (int i=0;i<2;i++) {
        _snwprintf(g_endpoints[i].id,512,L"endpoint%d",i); wcscpy(g_endpoints[i].name,L"Same output name"); g_endpoints[i].vol=&endpoints[i]; g_endpoints[i].id_exact=1;
        _snwprintf(g_sessions[i].instance_id,1024,L"unique instance %d",i); wcscpy(g_sessions[i].name,L"Same app"); wcscpy(g_sessions[i].key,L"app.exe"); g_sessions[i].process_id=71;
        g_sessions[i].svol=&sessions[i];
    }
    if (!strcmp(name,"identity")) {
        command(SC_VALUE,1000,500); uint64_t generation=q.generation;
        sessions_refresh(); CHECK(AudioControlGeneration()==generation); /* same real instances, not pointer identity */
        AudioSession temp=g_sessions[0]; g_sessions[0]=g_sessions[1]; g_sessions[1]=temp;
        CHECK(ControlRun(&q)==SC_STALE && !calls && !saveCalls);
        command(SC_VALUE,0,500); wcscpy(g_endpoints[0].id,L"replacement endpoint"); CHECK(ControlRun(&q)==SC_STALE && !calls);
        command(SC_VALUE,0,500); /* same ordered strings, different endpoint/session boundary */
        g_sessions[2]=g_sessions[1]; g_sessions[1]=g_sessions[0];
        wcscpy(g_sessions[0].instance_id,g_endpoints[1].id); g_endpoint_count=1; g_session_count=3;
        CHECK(ControlRun(&q)==SC_STALE && !calls);
    } else if (!strcmp(name,"levels")) {
        command(SC_VALUE,1000,673); CHECK(ControlRun(&q)==SC_OK && calls==1 && saveCalls==1 && fabsf(savedLevel-0.673f)<0.0001f && savedMute && !wcscmp(savedKey,L"app.exe"));
        command(SC_MUTE,1001,1); CHECK(ControlRun(&q)==SC_OK && saveCalls==2 && fabsf(savedLevel-0.91f)<0.0001f && savedMute);
        writeFail=1; command(SC_VALUE,1001,500); CHECK(ControlRun(&q)==SC_FAILED && saveCalls==2);
        writeFail=0; getFail=1; int before=calls; command(SC_VALUE,1000,500); CHECK(ControlRun(&q)==SC_FAILED && calls==before && saveCalls==2);
        getFail=0; g_sessions[0].instance_id[0]=0; command(SC_VALUE,1000,100); CHECK(ControlRun(&q)==SC_FAILED && calls==before);
    } else if (!strcmp(name,"outputs")) {
        command(SC_VALUE,1,287); CHECK(ControlRun(&q)==SC_OK && fabsf(endpoints[1].level-0.287f)<0.0001f && !saveCalls);
        command(SC_MUTE,0,1); CHECK(ControlRun(&q)==SC_OK && endpoints[0].muted);
        writeFail=1; command(SC_SELECT,0,0); CHECK(ControlRun(&q)==SC_FAILED && refreshes==2); /* partial role result must refresh */
        writeFail=0; command(SC_REFRESH,SC_NO_ROW,0); CHECK(ControlRun(&q)==SC_OK && refreshes==4);
        init(&s,SC_AUDIO); ControlRead(&s); CHECK(s.count==4 && s.total==4 && s.rows[1].value==287 && s.rows[2].value==370);
        getFail=1; init(&s,SC_AUDIO); ControlRead(&s); CHECK(s.rows[0].value==-1 && s.rows[2].value==-1);
        getFail=0; g_endpoints[0].id_exact=0; int before=calls; command(SC_SELECT,0,0);
        CHECK(ControlRun(&q)==SC_FAILED && calls==before);
        init(&s,SC_AUDIO); ControlRead(&s); CHECK(s.rows[0].value==-1 && (s.rows[0].flags&SC_PAUSED));
    } else return 2;
    return 0;
}
#endif
#ifdef TEST_WEATHER
#define MAX_PLACES 8
#define FC_DAYS 5
static int g_placeN=2,g_placeSel=0; static DWORD g_placeTicket=13;
typedef struct { wchar_t name[96],region[96]; double lat,lon; int fromWindows; } Place;
static Place g_places[MAX_PLACES];
static struct { int have,nowIdx,dayN; wchar_t fetched[24]; struct { wchar_t label[16]; double maxF,minF,regionalPoP; } days[FC_DAYS]; } g_fc;
static struct { int have; } g_ens;
static wchar_t g_status[320]=L"Forecast ready";
static double EnsWindowProb(const void *e,int start,int hours) { (void)e; (void)start; (void)hours; return g_ens.have ? 0.471 : NAN; }
static double PoPWindowMax(const void *f,int start,int hours) { (void)f; (void)start; (void)hours; return 93.3; }
static double PlannerPointRainChance(const void *f,const void *e,const void *day) { (void)f; (void)e; (void)day; return g_ens.have ? 0.35 : NAN; }
static const Place *CurrentPlace(void) { return g_placeSel>=0 && g_placeSel<g_placeN ? &g_places[g_placeSel] : NULL; }
static void OnPickSavedRow(int i) { calls++; g_placeSel=i; g_placeTicket++; saveCalls++; }
static void StatusSet(const wchar_t *text,int kind) { (void)kind; wcsncpy(g_status,text,319); }
static void RequestPlaceData(const Place *p) { (void)p; refreshes++; }
#include "control_owner_subject.h"
static void command(int op,int row) { memset(&q,0,sizeof(q)); q.op=op; q.row=row; q.generation=ControlGeneration(); }
static int test(const char *name) {
    wcscpy(g_places[0].name,L"Home"); wcscpy(g_places[1].name,L"Second place"); g_places[0].lat=30.0;
    g_fc.have=1; g_fc.dayN=1; g_fc.nowIdx=3; wcscpy(g_fc.fetched,L"13:05"); wcscpy(g_fc.days[0].label,L"Monday"); g_fc.days[0].regionalPoP=93.3;
    if (!strcmp(name,"places")) {
        command(SC_SELECT,1); CHECK(ControlRun(&q)==SC_OK && g_placeSel==1 && calls==1 && saveCalls==1);
        command(SC_REFRESH,SC_NO_ROW); CHECK(ControlRun(&q)==SC_OK && refreshes==1);
        command(SC_SELECT,0); g_places[0].lon=3; CHECK(ControlRun(&q)==SC_STALE && calls==1);
        g_placeSel=-1; command(SC_REFRESH,SC_NO_ROW); CHECK(ControlRun(&q)==SC_FAILED && refreshes==1);
        CHECK(g_places[0].lat==30.0);
    } else if (!strcmp(name,"odds")) {
        g_ens.have=1; init(&s,SC_WEATHER); ControlRead(&s);
        CHECK(s.value==471 && s.value2==933 && s.rows[2].kind==SC_FORECAST && s.rows[2].value==350);
        CHECK(strstr(s.summary,"Exact-point rain") && strstr(s.summary,"secondary") && !refreshes && !calls);
        g_ens.have=0; init(&s,SC_WEATHER); ControlRead(&s); CHECK(s.value==-1 && s.value2==933 && s.rows[2].value==-1);
    } else return 2;
    return 0;
}
#endif
int main(int argc,char **argv) {
    if (argc!=2) return 2;
    int result=test(argv[1]);
    if (!result) printf("PASS Hub control owner %s\n",argv[1]);
    return result;
}
