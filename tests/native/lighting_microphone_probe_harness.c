/* Real metadata acquisition and worker/job functions, synthetic COM only.
   No Windows devices, owner profile, audio capture, UI, file or network I/O. */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <wchar.h>
#include "microphone_probe_model.h"
static const char *scenario;
#define CHECK(c) do {if(!(c)){fprintf(stderr,"Mic probe %s line %d: %s\n",scenario,__LINE__,#c);exit(1);}}while(0)
static void word(unsigned char *p,int n) {p[0]=(unsigned char)n;p[1]=(unsigned char)((unsigned)n>>8);}
static void wire(unsigned char *b,unsigned count) {
    memset(b,0,MIC_GEOMETRY_BYTES);word(b,0x100);word(b+2,0);word(b+12,100);word(b+14,12000);word(b+16,(int)count);
    for(unsigned i=0;i<count && i<MIC_GEOMETRY_LIMIT;i++) {word(b+18+i*12+2,-20);word(b+18+i*12+4,(int)i*40-20);word(b+18+i*12+6,-5);}
}

typedef int BOOL;typedef int32_t HRESULT;typedef int32_t LONG;typedef uint64_t ULONGLONG;
typedef uint32_t UINT;typedef uint32_t DWORD;typedef wchar_t *LPWSTR;typedef void *HANDLE;
typedef struct {uint32_t Data1;uint16_t Data2,Data3;unsigned char Data4[8];} GUID;
typedef struct {GUID fmtid;unsigned long pid;} PROPERTYKEY;
typedef struct {unsigned short vt;wchar_t *pwszVal;} PROPVARIANT;
typedef struct {unsigned short wFormatTag,nChannels;unsigned nSamplesPerSec;} WAVEFORMATEX;
typedef struct {GUID Set;unsigned long Id,Flags;} KSPROPERTY,*PKSPROPERTY;
typedef struct {KSPROPERTY Property;unsigned long PinId,Reserved;} KSP_PIN;
#define TRUE 1
#define FALSE 0
#define WINAPI
#define COINIT_MULTITHREADED 0
#define CLSCTX_INPROC_SERVER 1
#define DEVICE_STATE_ACTIVE 1
#define eCapture 1
#define eConsole 0
#define STGM_READ 0
#define VT_LPWSTR 31
#define KSPROPERTY_TYPE_GET 1
#define ERROR_MORE_DATA 234
#define ERROR_INSUFFICIENT_BUFFER 122
#define HRESULT_FROM_WIN32(n) ((HRESULT)(0x80070000u|(n)))
#define FAILED(h) ((h)<0)
#define SUCCEEDED(h) ((h)>=0)
#define WAIT_OBJECT_0 0
#define WAIT_TIMEOUT 258

typedef struct Object Object;
typedef Object IMMDeviceEnumerator;typedef Object IMMDeviceCollection;typedef Object IMMDevice;
typedef Object IDeviceTopology;typedef Object IConnector;typedef Object IPart;typedef Object IKsControl;
typedef Object IPropertyStore;typedef Object IAudioClient;
typedef struct {
    HRESULT (*QueryInterface)(Object *,const GUID *,void **);
    unsigned long (*Release)(Object *);
    HRESULT (*Activate)(Object *,const GUID *,unsigned,void *,void **);
    HRESULT (*GetConnector)(Object *,unsigned,Object **);
    HRESULT (*GetConnectedTo)(Object *,Object **);
    HRESULT (*GetLocalId)(Object *,UINT *);
    HRESULT (*GetTopologyObject)(Object *,Object **);
    HRESULT (*GetTopologyObjects)(Object *,Object **);
    HRESULT (*GetDeviceId)(Object *,LPWSTR *);
    HRESULT (*GetDevice)(Object *,const wchar_t *,Object **);
    HRESULT (*OpenPropertyStore)(Object *,unsigned,Object **);
    HRESULT (*GetValue)(Object *,const PROPERTYKEY *,PROPVARIANT *);
    HRESULT (*GetId)(Object *,LPWSTR *);
    HRESULT (*GetMixFormat)(Object *,WAVEFORMATEX **);
    HRESULT (*GetDefaultAudioEndpoint)(Object *,int,int,Object **);
    HRESULT (*EnumAudioEndpoints)(Object *,int,int,Object **);
    HRESULT (*GetCount)(Object *,UINT *);
    HRESULT (*Item)(Object *,UINT,Object **);
    HRESULT (*KsProperty)(Object *,PKSPROPERTY,unsigned,void *,unsigned long,unsigned long *);
} VTable;
struct Object {const VTable *lpVtbl;int kind,which,refs;};
enum {ENUMERATOR,COLLECTION,DEVICE,TOPOLOGY,PLUG,JACK,PART,ADAPTER,KS,PROPERTIES,CLIENT,OBJECT_KINDS};
static Object objects[OBJECT_KINDS][2];
static int calls,failAt,cancelAt,allocations,initializes,uninitializes,propertyCalls,endpointCount=2;
static int geometryFailure,mixFailure,sizeError=ERROR_MORE_DATA,shortPayload,oversizedPayload;
static int geometryPhase,geometrySteps[1024];
static LONG *cancelFlag;
static ULONGLONG tick=100;
static LONG InterlockedCompareExchange(volatile LONG *p,LONG value,LONG expected) {LONG old=*p;if(old==expected)*p=value;return old;}
static LONG InterlockedExchange(volatile LONG *p,LONG value) {LONG old=*p;*p=value;return old;}
static ULONGLONG GetTickCount64(void) {return tick;}
static HRESULT step(void) {calls++;CHECK(calls<1024);geometrySteps[calls]=geometryPhase;if(cancelAt==calls && cancelFlag)*cancelFlag=1;return calls==failAt?-1:0;}
static void *task(size_t n) {void *p=calloc(1,n);CHECK(p);allocations++;return p;}
static wchar_t *string(const wchar_t *s) {size_t n=(wcslen(s)+1)*sizeof(wchar_t);wchar_t *p=task(n);memcpy(p,s,n);return p;}
static void CoTaskMemFree(void *p) {if(p){allocations--;free(p);}}
static void PropVariantClear(PROPVARIANT *p) {if(p->pwszVal)CoTaskMemFree(p->pwszVal);p->pwszVal=NULL;}
static unsigned long release(Object *o) {CHECK(o && o->refs>0);o->refs--;if(o->kind==TOPOLOGY && !o->refs)geometryPhase=0;return (unsigned long)o->refs;}
static HRESULT output(Object **p,int kind,int which) {HRESULT h=step();*p=&objects[kind][which];(*p)->refs++;return h;} /* even a failing call may have acquired */
static HRESULT qi(Object *o,const GUID *iid,void **p) {CHECK(o->kind==JACK && iid->Data1==0xae2de0e4);return output((Object **)p,PART,o->which);}
static HRESULT activate(Object *o,const GUID *iid,unsigned ctx,void *params,void **p) {
    CHECK(ctx==CLSCTX_INPROC_SERVER && !params);
    if(iid->Data1==0x2a07407e){geometryPhase=o->which==0;CHECK(o->kind==DEVICE);return output((Object **)p,TOPOLOGY,o->which);}
    if(iid->Data1==0x1cb9ad4c){CHECK(o->kind==DEVICE);return output((Object **)p,CLIENT,o->which);}
    CHECK(iid->Data1==0x28f54685 && o->kind==ADAPTER);return output((Object **)p,KS,o->which);
}
static HRESULT connector(Object *o,unsigned n,Object **p) {CHECK(o->kind==TOPOLOGY && n==0);return output(p,PLUG,o->which);}
static HRESULT connected(Object *o,Object **p) {CHECK(o->kind==PLUG);return output(p,JACK,o->which);}
static HRESULT localId(Object *o,UINT *id) {CHECK(o->kind==PART);*id=0xabcd1234;return step();}
static HRESULT topology(Object *o,Object **p) {CHECK(o->kind==PART);return output(p,TOPOLOGY,o->which);}
static HRESULT topologyId(Object *o,LPWSTR *id) {CHECK(o->kind==TOPOLOGY);*id=string(o->which?L"adapter1":L"adapter0");return step();}
static HRESULT getDevice(Object *o,const wchar_t *id,Object **p) {CHECK(o->kind==ENUMERATOR);CHECK(!wcscmp(id,L"adapter0")||!wcscmp(id,L"adapter1"));return output(p,ADAPTER,id[7]==L'1');}
static HRESULT store(Object *o,unsigned access,Object **p) {CHECK(o->kind==DEVICE && access==STGM_READ);return output(p,PROPERTIES,o->which);}
static HRESULT value(Object *o,const PROPERTYKEY *key,PROPVARIANT *p) {
    CHECK(o->kind==PROPERTIES && key->fmtid.Data1==0xa45c254e && key->pid==14);
    p->vt=VT_LPWSTR;p->pwszVal=string(o->which?L"Microphone Array (name is not evidence)":L"Internal input");return step();
}
static HRESULT deviceId(Object *o,LPWSTR *id) {CHECK(o->kind==DEVICE);*id=string(o->which?L"device1":L"device0");return step();}
static HRESULT mix(Object *o,WAVEFORMATEX **p) {CHECK(o->kind==CLIENT);*p=task(sizeof(**p));(*p)->nChannels=o->which?2:1;(*p)->nSamplesPerSec=48000;HRESULT h=step();return mixFailure?-1:h;}
static HRESULT defaultEndpoint(Object *o,int flow,int role,Object **p) {CHECK(o->kind==ENUMERATOR && flow==eCapture && role==eConsole);return output(p,DEVICE,1);}
static HRESULT enumerate(Object *o,int flow,int state,Object **p) {CHECK(o->kind==ENUMERATOR && flow==eCapture && state==DEVICE_STATE_ACTIVE);return output(p,COLLECTION,0);}
static HRESULT count(Object *o,UINT *p) {CHECK(o->kind==COLLECTION);*p=(UINT)endpointCount;return step();}
static HRESULT item(Object *o,UINT n,Object **p) {CHECK(o->kind==COLLECTION && n<MIC_ENDPOINT_LIMIT);return output(p,DEVICE,n==1);}
static HRESULT property(Object *o,PKSPROPERTY property,unsigned bytes,void *out,unsigned long size,unsigned long *got) {
    KSP_PIN *pin=(KSP_PIN *)property;CHECK(o->kind==KS && bytes==sizeof(*pin));propertyCalls++;
    CHECK(pin->Property.Set.Data1==0x45ffaaa0 && pin->Property.Id==51 && pin->Property.Flags==KSPROPERTY_TYPE_GET);
    CHECK(pin->PinId==0x1234 && pin->Reserved==0);
    HRESULT h=step();if(FAILED(h))return h;
    if(o->which || geometryFailure)return -1;
    unsigned char b[MIC_GEOMETRY_BYTES];wire(b,2);*got=42;
    if(!out){CHECK(size==0);return sizeError?HRESULT_FROM_WIN32(sizeError):0;}
    CHECK(size==42);memcpy(out,b,42);if(shortPayload)*got=41;if(oversizedPayload)*got=43;return 0;
}
static const VTable table={qi,release,activate,connector,connected,localId,topology,topology,topologyId,getDevice,store,value,deviceId,mix,defaultEndpoint,enumerate,count,item,property};
static HRESULT CoInitializeEx(void *p,int mode) {CHECK(!p && mode==COINIT_MULTITHREADED);initializes++;return step();}
static void CoUninitialize(void) {uninitializes++;}
static HRESULT CoCreateInstance(const GUID *cls,void *outer,unsigned ctx,const GUID *iid,void **p) {
    CHECK(cls->Data1==0xbcde0395 && iid->Data1==0xa95664d2 && !outer && ctx==CLSCTX_INPROC_SERVER);return output((Object **)p,ENUMERATOR,0);
}

typedef struct {int done;DWORD (*entry)(void *);void *arg;} Thread;
static int threads,closed,jobs,createFailure,callocFailure;
static HANDLE CreateThread(void *security,size_t stack,DWORD (*entry)(void *),void *arg,DWORD flags,void *id) {
    CHECK(!security && !stack && !flags && !id);if(createFailure)return NULL;
    Thread *t=calloc(1,sizeof(*t));CHECK(t);t->entry=entry;t->arg=arg;threads++;return t;
}
static DWORD WaitForSingleObject(HANDLE h,DWORD timeout) {CHECK(h && timeout==0);return ((Thread *)h)->done?WAIT_OBJECT_0:WAIT_TIMEOUT;}
static BOOL CloseHandle(HANDLE h) {CHECK(h && ((Thread *)h)->done);closed++;free(h);return TRUE;}
static void *jobCalloc(size_t count,size_t size) {if(callocFailure)return NULL;void *p=calloc(count,size);if(p)jobs++;return p;}
static void jobFree(void *p) {CHECK(p && jobs>0);jobs--;free(p);}
#define calloc jobCalloc
#define free jobFree
#include "lighting_microphone_probe_subject.h"
#undef calloc
#undef free

static void reset(void) {
    for(int k=0;k<OBJECT_KINDS;k++)for(int i=0;i<2;i++){CHECK(objects[k][i].refs==0);objects[k][i]=(Object){&table,k,i,0};}
    CHECK(allocations==0);geometryPhase=0;memset(geometrySteps,0,sizeof(geometrySteps));calls=failAt=cancelAt=initializes=uninitializes=propertyCalls=0;
    geometryFailure=mixFailure=shortPayload=oversizedPayload=0;sizeError=ERROR_MORE_DATA;endpointCount=2;tick=100;cancelFlag=NULL;
}
static void clean(void) {CHECK(allocations==0);for(int k=0;k<OBJECT_KINDS;k++)for(int i=0;i<2;i++)CHECK(objects[k][i].refs==0);CHECK(uninitializes==(failAt==1?0:initializes));}
static void run(MicProbeJob *job) {memset(job,0,sizeof(*job));job->began=tick;cancelFlag=(LONG *)&job->cancel;MicProbeWork(job);clean();}
static void finish(void) {CHECK(g_micProbe);Thread *t=g_micProbe->thread;cancelFlag=(LONG *)&g_micProbe->cancel;t->entry(t->arg);t->done=1;clean();}
static int queryCalls,queryFailure;static unsigned long required=42,returned=42;
static int query(void *ctx,unsigned char *b,unsigned long n,unsigned long *got) {
    CHECK(ctx==&required);queryCalls++;
    if(!b){CHECK(n==0);*got=required;return queryCalls!=queryFailure;}
    CHECK(n==required && n<=MIC_GEOMETRY_BYTES);unsigned char source[MIC_GEOMETRY_BYTES];wire(source,2);memcpy(b,source,n);*got=returned;return queryCalls!=queryFailure;
}

int main(int argc,char **argv) {
    CHECK(argc==2);scenario=argv[1];reset();
    if(!strcmp(scenario,"geometry")) {
        unsigned char b[MIC_GEOMETRY_BYTES];MicGeometry g;wire(b,2);CHECK(MicGeometryParse(b,42,&g));
        CHECK(g.count==2 && g.type==0 && g.distinct && g.xyz[0][0]==-20 && g.xyz[0][1]==-20 && g.xyz[1][1]==20 && g.xyz[0][2]==-5);
        wire(b,1);CHECK(MicGeometryParse(b,30,&g) && g.count==1 && !g.distinct);
        wire(b,64);word(b+2,2);word(b+18+63*12+2,-32768);word(b+18+63*12+4,32767);
        CHECK(MicGeometryParse(b,sizeof(b),&g) && g.count==64 && g.type==2 && g.xyz[63][0]==-32768 && g.xyz[63][1]==32767);
        word(b+18,0x12ff);CHECK(MicGeometryParse(b,sizeof(b),&g));
    } else if(!strcmp(scenario,"invalid")) {
        unsigned char b[MIC_GEOMETRY_BYTES];wire(b,2);MicGeometry old;memset(&old,0xa5,sizeof(old));MicGeometry g=old;
        for(size_t n=0;n<42;n++){CHECK(!MicGeometryParse(b,n,&g));CHECK(!memcmp(&g,&old,sizeof(g)));}
        CHECK(!MicGeometryParse(NULL,42,&g));CHECK(!MicGeometryParse(b,42,NULL));CHECK(!MicGeometryParse(b,sizeof(b)+1,&g));
        const unsigned positions[]={0,2,4,6,8,10,12,16,16,18,26,28};
        const int values[]={0x101,3,31417,-31417,31417,-31417,12001,0,65,6,15709,31417};
        for(unsigned i=0;i<sizeof(positions)/sizeof(*positions);i++){wire(b,2);word(b+positions[i],values[i]);g=old;CHECK(!MicGeometryParse(b,42,&g));CHECK(!memcmp(&g,&old,sizeof(g)));}
    } else if(!strcmp(scenario,"query")) {
        MicGeometry g;CHECK(MicGeometryFetch(query,&required,&g) && queryCalls==2 && g.count==2);
        for(int failed=1;failed<=2;failed++){queryCalls=0;queryFailure=failed;CHECK(!MicGeometryFetch(query,&required,&g));CHECK(queryCalls==failed);}
        queryFailure=0;required=MIC_GEOMETRY_BYTES+1;queryCalls=0;CHECK(!MicGeometryFetch(query,&required,&g) && queryCalls==1);
        required=17;queryCalls=0;CHECK(!MicGeometryFetch(query,&required,&g) && queryCalls==1);
        required=42;returned=43;queryCalls=0;CHECK(!MicGeometryFetch(query,&required,&g));
        returned=41;queryCalls=0;CHECK(!MicGeometryFetch(query,&required,&g));
        CHECK(!MicGeometryFetch(NULL,&required,&g));CHECK(!MicGeometryFetch(query,&required,NULL));
    } else if(!strcmp(scenario,"report")) {
        MicReport r;MicReportBegin(&r);MicReportEndpoint(&r,0,L"Microphone Array\r\n\x202e injected",1,2,48000,NULL);
        CHECK(wcsstr(r.text,L"Physical elements: unknown") && wcsstr(r.text,L"does not prove a single microphone"));
        CHECK(wcsstr(r.text,L"Microphone Array??? injected [default input]") && wcsstr(r.text,L"2 channel(s), 48000 Hz"));
        CHECK(wcsstr(r.text,L"Independent synchronized raw channels: NOT VERIFIED") && wcsstr(r.text,L"Live source direction / driver bearing: NOT VERIFIED") && wcsstr(r.text,L"No Sound Tracking is enabled"));
        unsigned char b[MIC_GEOMETRY_BYTES];MicGeometry g;wire(b,2);CHECK(MicGeometryParse(b,42,&g));
        MicReportEndpoint(&r,1,L"Internal",0,1,48000,&g);CHECK(wcsstr(r.text,L"Physical elements: 2 (driver-reported geometry, linear)"));
        CHECK(wcsstr(r.text,L"Element 2: X=-20, Y=20, Z=-5 mm") && wcsstr(r.text,L"1 channel(s)"));
        MicReportEndpoint(&r,2,NULL,0,0,0,NULL);CHECK(wcsstr(r.text,L"Unnamed capture endpoint") && wcsstr(r.text,L"format: unknown / unavailable"));
        MicReportBegin(&r);for(unsigned i=0;i<10000;i++)MicReportAdd(&r,L"012345678901234567890123456789");
        CHECK(r.full && r.used<MIC_REPORT_CAP && r.text[r.used]==0);size_t n=r.used;MicReportAdd(&r,L"late");CHECK(r.used==n);
    } else if(!strcmp(scenario,"platform")) {
        MicProbeJob job;run(&job);CHECK(propertyCalls==3 && wcsstr(job.report.text,L"Internal input\r\n"));
        CHECK(wcsstr(job.report.text,L"Physical elements: 2") && wcsstr(job.report.text,L"1 channel(s), 48000 Hz"));
        CHECK(wcsstr(job.report.text,L"name is not evidence) [default input]") && wcsstr(job.report.text,L"Physical elements: unknown"));
        int total=calls,geometryPath[1024];memcpy(geometryPath,geometrySteps,sizeof(geometryPath));
        for(int n=1;n<=total;n++){reset();failAt=n;run(&job);if(geometryPath[n])CHECK(!wcsstr(job.report.text,L"Physical elements: 2"));}
        reset();failAt=4;run(&job);CHECK(wcsstr(job.report.text,L"Default-input identity unavailable") && !wcsstr(job.report.text,L"[default input]"));
        reset();sizeError=ERROR_INSUFFICIENT_BUFFER;run(&job);CHECK(wcsstr(job.report.text,L"Physical elements: 2"));
        reset();sizeError=5;run(&job);CHECK(!wcsstr(job.report.text,L"Physical elements: 2"));
        reset();shortPayload=1;run(&job);CHECK(!wcsstr(job.report.text,L"Physical elements: 2"));
        reset();oversizedPayload=1;run(&job);CHECK(!wcsstr(job.report.text,L"Physical elements: 2"));
        reset();mixFailure=1;run(&job);CHECK(wcsstr(job.report.text,L"format: unknown / unavailable") && wcsstr(job.report.text,L"Physical elements: 2"));
        reset();endpointCount=0;run(&job);CHECK(wcsstr(job.report.text,L"No active capture endpoints") && !propertyCalls);
        reset();endpointCount=40;run(&job);CHECK(wcsstr(job.report.text,L"first 32 active capture endpoints"));
    } else if(!strcmp(scenario,"cancellation")) {
        MicProbeJob job;run(&job);int total=calls;
        for(int n=1;n<=total;n++){reset();cancelAt=n;run(&job);CHECK(!wcsstr(job.report.text,L"Physical elements: 2"));CHECK(wcsstr(job.report.text,L"Partial results discarded"));}
        reset();memset(&job,0,sizeof(job));job.began=100;tick=10100;cancelFlag=(LONG *)&job.cancel;MicProbeWork(&job);clean();
        CHECK(!propertyCalls && wcsstr(job.report.text,L"time budget exceeded"));
    } else if(!strcmp(scenario,"lifecycle")) {
        StartMicrophoneProbe();CHECK(g_micProbe && threads==1 && jobs==1 && !MicProbeFinished());
        MicProbeJob *old=g_micProbe;StartMicrophoneProbe();CHECK(g_micProbe==old && threads==1);
        CancelMicrophoneProbe();CHECK(g_micProbe==old && old->cancel && closed==0);StartMicrophoneProbe();CHECK(threads==1);
        finish();CHECK(MicProbeFinished());g_micProbeOpen=TRUE;ReapMicrophoneProbe();CHECK(g_micProbe==old);
        g_micProbeOpen=FALSE;ReapMicrophoneProbe();CHECK(!g_micProbe && jobs==0 && closed==1);
        reset();StartMicrophoneProbe();finish();CHECK(wcsstr(g_micProbe->report.text,L"Physical elements: 2"));
        reset();StartMicrophoneProbe();CHECK(jobs==1 && threads==3 && closed==2 && !g_micProbe->report.used && !g_micProbe->cancel);
        finish();CancelMicrophoneProbe();CHECK(!g_micProbe && jobs==0 && closed==3);
        createFailure=1;StartMicrophoneProbe();CHECK(!g_micProbe && jobs==0);createFailure=0;callocFailure=1;StartMicrophoneProbe();CHECK(!g_micProbe && jobs==0);
    } else CHECK(0);
    printf("Lighting microphone probe %s passed\n",scenario);return 0;
}
