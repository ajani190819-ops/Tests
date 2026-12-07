/* Explicit, memory-only metadata query. Never initializes/captures an audio
   stream and never grants sensor consent. COM belongs to the worker thread. */
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <devicetopology.h>
#include <ks.h>
#include "microphone_probe_model.h"

static const GUID kMicEnumeratorClass={0xbcde0395,0xe52f,0x467c,{0x8e,0x3d,0xc4,0x57,0x92,0x91,0x69,0x2e}};
static const GUID kMicEnumeratorIid={0xa95664d2,0x9614,0x4f35,{0xa7,0x46,0xde,0x8d,0xb6,0x36,0x17,0xe6}};
static const GUID kMicAudioClientIid={0x1cb9ad4c,0xdbfa,0x4c32,{0xb1,0x78,0xc2,0xf5,0x68,0xa7,0x03,0xb2}};
static const GUID kMicTopologyIid={0x2a07407e,0x6497,0x4a18,{0x97,0x87,0x32,0xf7,0x9b,0xd0,0xd9,0x8f}};
static const GUID kMicPartIid={0xae2de0e4,0x5bca,0x4f2d,{0xaa,0x46,0x5d,0x13,0xf8,0xfd,0xb3,0xa9}};
static const GUID kMicKsIid={0x28f54685,0x06fd,0x11d2,{0xb2,0x7a,0x00,0xa0,0xc9,0x22,0x31,0x96}};
static const GUID kMicAudioProperties={0x45ffaaa0,0x6e1b,0x11d0,{0xbc,0xf2,0x44,0x45,0x53,0x54,0x00,0x00}};
static const PROPERTYKEY kMicFriendlyName={{0xa45c254e,0xdf1c,0x4efd,{0x80,0x20,0x67,0xd1,0x46,0xa8,0x50,0xe0}},14};

typedef struct { volatile LONG cancel; ULONGLONG began; HANDLE thread; MicReport report; } MicProbeJob;
static MicProbeJob *g_micProbe;
static BOOL g_micProbeOpen;

/* platform acquisition begin: exercised with synthetic COM objects in tests */
static int MicProbeStopped(MicProbeJob *job) {
    return InterlockedCompareExchange(&job->cancel,0,0)!=0 || GetTickCount64()-job->began>=10000;
}
#define MIC_RELEASE(p) do { if(p) (p)->lpVtbl->Release(p); } while(0)
#define MIC_STEP(call) do { if(MicProbeStopped(job) || FAILED(call)) goto done; } while(0)

typedef struct { IKsControl *control; KSP_PIN pin; MicProbeJob *job; } MicKsQuery;
static int MicProbeProperty(void *context,unsigned char *bytes,unsigned long size,unsigned long *got) {
    MicKsQuery *q=(MicKsQuery *)context;
    if(MicProbeStopped(q->job)) return 0;
    HRESULT hr=q->control->lpVtbl->KsProperty(q->control,(PKSPROPERTY)&q->pin,sizeof(q->pin),bytes,size,got);
    if(MicProbeStopped(q->job)) return 0;
    return SUCCEEDED(hr) || (!bytes && (hr==HRESULT_FROM_WIN32(ERROR_MORE_DATA) || hr==HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER)));
}

/* Endpoint -> connected input jack -> topology IMMDevice -> IKsControl pin.
   GET only. A driver declining any step means unknown, never single-mic. */
static int MicProbeGeometry(IMMDeviceEnumerator *en,IMMDevice *device,MicProbeJob *job,MicGeometry *geometry) {
    IDeviceTopology *endpoint=NULL,*topology=NULL;
    IConnector *plug=NULL,*jack=NULL;IPart *part=NULL;IMMDevice *adapter=NULL;IKsControl *ks=NULL;
    LPWSTR id=NULL;UINT local=0;int valid=0;
    MIC_STEP(device->lpVtbl->Activate(device,&kMicTopologyIid,CLSCTX_INPROC_SERVER,NULL,(void **)&endpoint));
    if(!endpoint) goto done;
    MIC_STEP(endpoint->lpVtbl->GetConnector(endpoint,0,&plug));if(!plug) goto done;
    MIC_STEP(plug->lpVtbl->GetConnectedTo(plug,&jack));if(!jack) goto done;
    MIC_STEP(jack->lpVtbl->QueryInterface(jack,&kMicPartIid,(void **)&part));if(!part) goto done;
    MIC_STEP(part->lpVtbl->GetLocalId(part,&local));
#if defined(__MINGW32__)
    /* MinGW's header spells this COM slot GetTopologyObjects. Same SDK slot. */
    MIC_STEP(part->lpVtbl->GetTopologyObjects(part,&topology));
#else
    MIC_STEP(part->lpVtbl->GetTopologyObject(part,&topology));
#endif
    if(!topology) goto done;
    MIC_STEP(topology->lpVtbl->GetDeviceId(topology,&id));if(!id) goto done;
    MIC_STEP(en->lpVtbl->GetDevice(en,id,&adapter));if(!adapter) goto done;
    MIC_STEP(adapter->lpVtbl->Activate(adapter,&kMicKsIid,CLSCTX_INPROC_SERVER,NULL,(void **)&ks));if(!ks) goto done;
    MicKsQuery query;memset(&query,0,sizeof(query));query.control=ks;query.job=job;
    query.pin.Property.Set=kMicAudioProperties;
    query.pin.Property.Id=51; /* KSPROPERTY_AUDIO_MIC_ARRAY_GEOMETRY (SDK enum) */
    query.pin.Property.Flags=KSPROPERTY_TYPE_GET;
    query.pin.PinId=local & 0xffffu; /* PARTID_MASK: remove connector identity bits */
    valid=MicGeometryFetch(MicProbeProperty,&query,geometry);
done:
    if(id) CoTaskMemFree(id);
    MIC_RELEASE(ks);MIC_RELEASE(adapter);MIC_RELEASE(topology);MIC_RELEASE(part);
    MIC_RELEASE(jack);MIC_RELEASE(plug);MIC_RELEASE(endpoint);
    return valid && !MicProbeStopped(job);
}

static void MicProbeEndpoint(IMMDeviceEnumerator *en,IMMDevice *device,MicProbeJob *job,unsigned index,const wchar_t *defaultId) {
    IPropertyStore *properties=NULL;IAudioClient *client=NULL;WAVEFORMATEX *format=NULL;
    PROPVARIANT name;memset(&name,0,sizeof(name));LPWSTR id=NULL;
    wchar_t label[128]=L"Unnamed capture endpoint";unsigned channels=0,rate=0;
    MicGeometry geometry;int valid=0,isDefault=0;
    if(!MicProbeStopped(job) && SUCCEEDED(device->lpVtbl->OpenPropertyStore(device,STGM_READ,&properties)) && properties &&
       SUCCEEDED(properties->lpVtbl->GetValue(properties,&kMicFriendlyName,&name)) && name.vt==VT_LPWSTR) MicCleanName(label,name.pwszVal);
    if(MicProbeStopped(job)) goto done;
    if(SUCCEEDED(device->lpVtbl->GetId(device,&id)) && id && defaultId) isDefault=wcscmp(id,defaultId)==0;
    if(MicProbeStopped(job)) goto done;
    if(SUCCEEDED(device->lpVtbl->Activate(device,&kMicAudioClientIid,CLSCTX_INPROC_SERVER,NULL,(void **)&client)) && client &&
       !MicProbeStopped(job) && SUCCEEDED(client->lpVtbl->GetMixFormat(client,&format)) && format) {
        channels=format->nChannels;rate=format->nSamplesPerSec;
    }
    if(MicProbeStopped(job)) goto done;
    valid=MicProbeGeometry(en,device,job,&geometry);
    if(!MicProbeStopped(job)) MicReportEndpoint(&job->report,index,label,isDefault,channels,rate,valid?&geometry:NULL);
done:
    if(format) CoTaskMemFree(format);
    if(id) CoTaskMemFree(id);
    PropVariantClear(&name);MIC_RELEASE(client);MIC_RELEASE(properties);
}

static DWORD WINAPI MicProbeWork(void *context) {
    MicProbeJob *job=(MicProbeJob *)context;
    IMMDeviceEnumerator *en=NULL;IMMDeviceCollection *devices=NULL;IMMDevice *def=NULL;LPWSTR defaultId=NULL;
    HRESULT init=CoInitializeEx(NULL,COINIT_MULTITHREADED);UINT count=0;int discovered=0;
    MicReportBegin(&job->report);
    if(FAILED(init)) {MicReportAdd(&job->report,L"Windows metadata initialization failed. Capabilities unknown.\r\n");return 0;}
    MIC_STEP(CoCreateInstance(&kMicEnumeratorClass,NULL,CLSCTX_INPROC_SERVER,&kMicEnumeratorIid,(void **)&en));if(!en) goto done;
    /* This is the SAME eCapture/eConsole role as AudioCap.GetDefaultInput. */
    if(!MicProbeStopped(job) && SUCCEEDED(en->lpVtbl->GetDefaultAudioEndpoint(en,eCapture,eConsole,&def)) && def && !MicProbeStopped(job)) {
        if(FAILED(def->lpVtbl->GetId(def,&defaultId))) {if(defaultId) CoTaskMemFree(defaultId);defaultId=NULL;}
    }
    if(!defaultId) MicReportAdd(&job->report,L"Default-input identity unavailable for this snapshot.\r\n\r\n");
    MIC_STEP(en->lpVtbl->EnumAudioEndpoints(en,eCapture,DEVICE_STATE_ACTIVE,&devices));if(!devices) goto done;
    MIC_STEP(devices->lpVtbl->GetCount(devices,&count));discovered=1;
    if(!count) MicReportAdd(&job->report,L"No active capture endpoints reported. Disabled/unplugged devices are not tested; physical microphone count is unknown.\r\n");
    for(UINT i=0;i<count && i<MIC_ENDPOINT_LIMIT && !job->report.full && !MicProbeStopped(job);i++) {
        IMMDevice *device=NULL;
        if(SUCCEEDED(devices->lpVtbl->Item(devices,i,&device)) && device && !MicProbeStopped(job)) MicProbeEndpoint(en,device,job,i,defaultId);
        else if(!MicProbeStopped(job)) MicReportAdd(&job->report,L"%u. Capture endpoint unavailable; capabilities unknown.\r\n\r\n",i+1);
        MIC_RELEASE(device);
    }
    if(count>MIC_ENDPOINT_LIMIT) MicReportAdd(&job->report,L"Only the first %u active capture endpoints were checked; others remain unknown.\r\n",MIC_ENDPOINT_LIMIT);
done:
    if(!discovered) MicReportAdd(&job->report,L"Capture endpoint discovery unavailable. Capabilities unknown.\r\n");
    if(defaultId) CoTaskMemFree(defaultId);
    MIC_RELEASE(def);MIC_RELEASE(devices);MIC_RELEASE(en);CoUninitialize();
    if(MicProbeStopped(job)) {
        MicReportBegin(&job->report);
        MicReportAdd(&job->report,L"Check canceled or time budget exceeded. Partial results discarded; capabilities unknown.\r\n");
    }
    return 0;
}
#undef MIC_STEP
#undef MIC_RELEASE
/* platform acquisition end */

/* The UI only polls a kernel thread handle: no device calls, joins, worker HWND
   posts, stack-owned jobs or cross-thread report reads. Close cannot cancel a
   blocked driver COM call immediately; no replacement worker overlaps it. */
static BOOL MicProbeFinished(void) {
    return g_micProbe && WaitForSingleObject(g_micProbe->thread,0)==WAIT_OBJECT_0;
}
static void ReapMicrophoneProbe(void) {
    if(!g_micProbeOpen && MicProbeFinished()) {CloseHandle(g_micProbe->thread);free(g_micProbe);g_micProbe=NULL;}
}
static void CancelMicrophoneProbe(void) {if(g_micProbe) InterlockedExchange(&g_micProbe->cancel,1);ReapMicrophoneProbe();}
static void StartMicrophoneProbe(void) {
    if(g_micProbe && !MicProbeFinished()) return;
    if(g_micProbe) {CloseHandle(g_micProbe->thread);free(g_micProbe);g_micProbe=NULL;}
    MicProbeJob *job=(MicProbeJob *)calloc(1,sizeof(*job));if(!job) return;
    job->began=GetTickCount64();job->thread=CreateThread(NULL,0,MicProbeWork,job,0,NULL);
    if(!job->thread) {free(job);return;}
    g_micProbe=job;
}

enum { MIC_PROBE_TEXT=1501,MIC_PROBE_STATUS,MIC_PROBE_RETRY };
typedef struct {HBRUSH brush;BOOL displayed;} MicProbeDialog;
static INT_PTR CALLBACK MicProbeDialogProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    MicProbeDialog *ctx=(MicProbeDialog *)GetWindowLongPtrW(hwnd,DWLP_USER);
    if(msg==WM_INITDIALOG) {
        ctx=(MicProbeDialog *)lp;SetWindowLongPtrW(hwnd,DWLP_USER,lp);ctx->brush=CreateSolidBrush(COL_BG);ApplyModernWindowFrame(hwnd);
        SetWindowTextW(hwnd,L"Prism - microphone direction capability (no capture)");
        ColourChild(hwnd,L"EDIT",L"Checking Windows microphone metadata...",WS_VSCROLL|ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL|WS_TABSTOP,MIC_PROBE_TEXT,10,10,420,215);
        ColourChild(hwnd,L"STATIC",L"Metadata only; no direction mode is enabled.",0,MIC_PROBE_STATUS,10,232,420,30);
        ColourChild(hwnd,L"BUTTON",L"Check again",WS_TABSTOP|BS_OWNERDRAW,MIC_PROBE_RETRY,258,270,82,22);
        ColourChild(hwnd,L"BUTTON",L"Close",WS_TABSTOP|BS_OWNERDRAW,IDCANCEL,348,270,82,22);
        g_micProbeOpen=TRUE;StartMicrophoneProbe();SetTimer(hwnd,1,100,NULL);return TRUE;
    }
    if(!ctx) return FALSE;
    switch(msg) {
    case WM_TIMER: {
        BOOL finished=MicProbeFinished();
        EnableWindow(GetDlgItem(hwnd,MIC_PROBE_RETRY),!g_micProbe || finished);
        if(g_micProbe && !finished) {
            SetDlgItemTextW(hwnd,MIC_PROBE_STATUS,MicProbeStopped(g_micProbe)?
                L"Waiting for a driver query to return. Close is safe; another check will not overlap it.":L"Reading metadata in the background. Lighting stays unchanged.");
        } else if(!ctx->displayed) {
            SetDlgItemTextW(hwnd,MIC_PROBE_TEXT,g_micProbe?g_micProbe->report.text:L"Could not start the check. Capabilities unknown; lighting is unchanged.");
            SetDlgItemTextW(hwnd,MIC_PROBE_STATUS,g_micProbe && g_micProbe->report.full?
                L"Report limit reached; remaining endpoints are unknown. No direction mode enabled.":L"Metadata check finished. Direction and independent raw capture remain unverified.");
            ctx->displayed=TRUE;
        }
        return TRUE;
    }
    case WM_COMMAND:
        if(LOWORD(wp)==IDCANCEL) {EndDialog(hwnd,IDCANCEL);return TRUE;}
        if(LOWORD(wp)==MIC_PROBE_RETRY) {
            if(g_micProbe && !MicProbeFinished()) return TRUE;
            ctx->displayed=FALSE;SetDlgItemTextW(hwnd,MIC_PROBE_TEXT,L"Checking Windows microphone metadata...");StartMicrophoneProbe();return TRUE;
        }
        break;
    case WM_DRAWITEM: {
        const DRAWITEMSTRUCT *draw=(const DRAWITEMSTRUCT *)lp;
        if(draw->CtlType!=ODT_BUTTON || (draw->CtlID!=MIC_PROBE_RETRY && draw->CtlID!=IDCANCEL)) return FALSE;
        /* Existing Soft Slate button branch; never library-specific controls. */
        ColourDialogDraw(hwnd,NULL,draw);return TRUE;
    }
    case WM_CTLCOLORDLG:case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:
        SetTextColor((HDC)wp,COL_TEXT);SetBkColor((HDC)wp,COL_BG);return (INT_PTR)ctx->brush;
    case WM_CLOSE:EndDialog(hwnd,IDCANCEL);return TRUE;
    case WM_DESTROY:
        KillTimer(hwnd,1);g_micProbeOpen=FALSE;CancelMicrophoneProbe();
        if(ctx->brush) {DeleteObject(ctx->brush);ctx->brush=NULL;}return TRUE;
    }
    return FALSE;
}

static void OpenMicrophoneProbe(HWND hwnd) {
    union {DLGTEMPLATE align;BYTE bytes[128];} buffer;memset(&buffer,0,sizeof(buffer));
    DLGTEMPLATE *dialog=(DLGTEMPLATE *)buffer.bytes;
    dialog->style=WS_POPUP|WS_CAPTION|WS_SYSMENU|DS_MODALFRAME|DS_CENTER|DS_SETFONT;dialog->cx=440;dialog->cy=302;
    WORD *tail=(WORD *)(buffer.bytes+18);*tail++=0;*tail++=0;*tail++=0;*tail++=9;
    static const wchar_t face[]=L"Segoe UI";memcpy(tail,face,sizeof(face));
    MicProbeDialog ctx;memset(&ctx,0,sizeof(ctx));ReapMicrophoneProbe();
    if(DialogBoxIndirectParamW(GetModuleHandleW(NULL),dialog,hwnd,MicProbeDialogProc,(LPARAM)&ctx)==-1)
        MessageBoxW(hwnd,L"Could not open the microphone capability check. Lighting is unchanged.",L"Microphone capability",MB_OK|MB_ICONWARNING);
}
