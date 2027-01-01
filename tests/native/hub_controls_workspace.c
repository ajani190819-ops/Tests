/* Production Hub command composition/validation, with OS launch/discovery and
   UI I/O substituted. Never elevation, installed app or native acceptance. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
#include "../../shared/suite_control_model.h"
typedef void *HWND;
typedef void *HANDLE;
typedef uint32_t DWORD;
typedef int BOOL;
#define TRUE 1
#define FALSE 0
#define MAX_PATH 260
#define ZeroMemory(p,n) memset(p,0,n)
#define SEE_MASK_NOCLOSEPROCESS 1
#define SEE_MASK_FLAG_NO_UI 2
#define SW_HIDE 0
#define ERROR_CANCELLED 1223
#define SC_IO_UNKNOWN 3
#define HC_VALUE 3105
#define HC_MASTER 3113
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"Hub workspace L%d: %s\n",__LINE__,#x); return 1; } } while (0)
typedef struct {
    size_t cbSize; int fMask; HWND hwnd;
    const wchar_t *lpVerb,*lpFile,*lpParameters; int nShow; HANDLE hProcess;
} SHELLEXECUTEINFOW;
typedef struct { ScRequest request; int result; } ScClient;
static ScClient g_hcClient;
static ScSnapshot g_hcView;
static HANDLE g_hcHelper;
static HWND g_hcWindow=(HWND)(uintptr_t)100;
static int g_hcApp,g_hcLive=1,unavailable,notices,updates,starts,launches;
static int busy,targetOk=1,beginOk=1,launchOk=1,reenter,beginResult;
static unsigned g_hcSerial=7,g_hcIoSerial,g_hcHelperSerial;
static uint64_t g_hcSequence,g_hcNextPoll,g_hcSnapshotAt,now=1000,targetSession=900;
static DWORD targetPid=71,lastError;
static wchar_t notice[1024],edit[64];
static uint64_t launched[6];
static HWND HubDialogOwner(HWND owner) { return owner; }
static BOOL HcBusy(void) { return busy; }
static uint64_t GetTickCount64(void) { return now; }
static DWORD GetLastError(void) { return lastError; }
static void HcNotice(const wchar_t *text) { notices++; wcsncpy(notice,text,1023); }
static void HcUpdate(void) { updates++; }
static void HcUnavailable(void) { unavailable++; g_hcLive=0; }
static BOOL HcTarget(DWORD *pid,uint64_t *session,wchar_t *image) { *pid=targetPid; *session=targetSession; wcscpy(image,L"C:\\Fixture\\App.exe"); return targetOk; }
static BOOL ScClientBegin(ScClient *client,const ScRequest *q,const wchar_t *image) { (void)image; starts++; client->request=*q; client->result=beginResult; return beginOk; }
static HWND HcField(int id) { return (HWND)(uintptr_t)id; }
static int GetWindowTextW(HWND window,wchar_t *out,int cap) { (void)window; wcsncpy(out,edit,(size_t)cap-1); out[cap-1]=0; return (int)wcslen(out); }
/* Replace only the formatting I/O, not the command's argument expressions. */
#include <stdarg.h>
static int FormatHelper(wchar_t *out,size_t cap,const wchar_t *format,...) {
    if (wcscmp(format,L"--hub-control %lu %llu %llu %llu %u %d")) abort();
    va_list args; va_start(args,format);
    launched[0]=va_arg(args,unsigned long); launched[1]=va_arg(args,unsigned long long);
    launched[2]=va_arg(args,unsigned long long); launched[3]=va_arg(args,unsigned long long);
    launched[4]=va_arg(args,unsigned int); launched[5]=(uint64_t)va_arg(args,int);
    va_end(args); wcsncpy(out,L"fixed numeric helper",cap); return 20;
}
#undef _snwprintf
#define _snwprintf FormatHelper
static BOOL ShellExecuteExW(SHELLEXECUTEINFOW *launch) {
    launches++;
    if (wcscmp(launch->lpVerb,L"runas") || wcscmp(launch->lpFile,L"C:\\Fixture\\App.exe") ||
        launch->fMask!=(SEE_MASK_NOCLOSEPROCESS|SEE_MASK_FLAG_NO_UI) || launch->nShow!=SW_HIDE) abort();
    if (reenter) { g_hcSerial++; g_hcApp=2; g_hcWindow=(HWND)(uintptr_t)101; }
    launch->hProcess=launchOk ? (HANDLE)(uintptr_t)8 : NULL;
    return launchOk;
}
#include "control_workspace_subject.h"
static void init(int app) {
    g_hcApp=app; g_hcView.magic=SC_MAGIC; g_hcView.version=SC_VERSION; g_hcView.bytes=sizeof(g_hcView);
    g_hcView.app=(uint32_t)app+1; g_hcView.pid=71; g_hcView.session=900; g_hcView.generation=8;
}
static int test(const char *name) {
    if (!strcmp(name,"dns-helper")) {
        init(0); HcRequest(SC_PRIMARY,SC_NO_ROW,1);
        CHECK(!starts && launches==1 && g_hcHelper && g_hcHelperSerial==7 && notices==1 && updates==1);
        CHECK(launched[0]==71 && launched[1]==900 && launched[2]==8 && launched[3]==g_hcSequence && launched[4]==SC_PRIMARY && launched[5]==1);
    } else if (!strcmp(name,"uac-cancel")) {
        init(0); launchOk=0; lastError=ERROR_CANCELLED; HcRequest(SC_PRIMARY,SC_NO_ROW,1);
        CHECK(!starts && launches==1 && !g_hcHelper && wcsstr(notice,L"cancelled") && !updates);
    } else if (!strcmp(name,"uac-reentry")) {
        init(0); reenter=1; HcRequest(SC_PRIMARY,SC_NO_ROW,1);
        CHECK(!starts && launches==1 && g_hcHelper && g_hcSerial==8 && g_hcHelperSerial==7);
        CHECK(!notices && !updates && !g_hcNextPoll && g_hcApp==2);
    } else if (!strcmp(name,"command")) {
        init(1); HcRequest(SC_PRIMARY,SC_NO_ROW,673);
        CHECK(starts==1 && !launches && g_hcIoSerial==7 && g_hcNextPoll==2500 && updates==1);
        CHECK(g_hcClient.request.value==673 && g_hcClient.request.generation==8 && g_hcClient.request.pid==71);
        CHECK(wcsstr(notice,L"Waiting for acknowledgment"));
    } else if (!strcmp(name,"no-start")) {
        init(1); targetOk=0; HcRequest(SC_GET,SC_NO_ROW,0); CHECK(!starts && !launches && unavailable==1);
        targetOk=1; busy=1; HcRequest(SC_PRIMARY,SC_NO_ROW,600); CHECK(!starts && !launches && unavailable==1);
        busy=0; g_hcLive=1; targetSession++; HcRequest(SC_PRIMARY,SC_NO_ROW,600); CHECK(!starts && !launches && unavailable==2 && wcsstr(notice,L"restarted"));
        g_hcLive=1; targetSession=900; targetPid++; HcRequest(SC_PRIMARY,SC_NO_ROW,600);
        CHECK(!starts && !launches && unavailable==3 && wcsstr(notice,L"restarted"));
    } else if (!strcmp(name,"reject-intent")) {
        init(1); HcRequest(SC_PRIMARY,SC_NO_ROW,1001); CHECK(!starts && !launches && notices==1);
        g_hcView.generation=0; HcRequest(SC_PRIMARY,SC_NO_ROW,673); CHECK(!starts && !launches && notices==2);
    } else if (!strcmp(name,"lost-delivery")) {
        init(1); beginOk=0; beginResult=SC_IO_UNKNOWN; HcRequest(SC_PRIMARY,SC_NO_ROW,673);
        CHECK(starts==1 && !launches && unavailable==1 && wcsstr(notice,L"Outcome unknown") && !updates);
    } else if (!strcmp(name,"snapshot-age")) {
        now=6100; g_hcSnapshotAt=1000; CHECK(HcSnapshotAge()==5);
        g_hcSnapshotAt=now+1; CHECK(HcSnapshotAge()==0);
    } else if (!strcmp(name,"numbers")) {
        int value=0; wcscpy(edit,L"673"); CHECK(HcNumber(HC_MASTER,0,1000,&value) && value==673);
        const wchar_t *bad[]={L"",L"-1",L"+1",L" 1",L"1 ",L"1.0",L"1e2",L"1001",L"4294967296",L"99999999999999999"};
        for (int i=0;i<10;i++) { wcscpy(edit,bad[i]); CHECK(!HcNumber(HC_MASTER,0,1000,&value)); }
        wcscpy(edit,L"0"); CHECK(HcNumber(HC_MASTER,0,1000,&value) && !value);
        wcscpy(edit,L"1000"); CHECK(HcNumber(HC_MASTER,0,1000,&value) && value==1000);
        uint64_t first=HcSequence(); CHECK(first==now*65536 && HcSequence()==first+1);
        now--; CHECK(HcSequence()==first+2); now+=2; CHECK(HcSequence()==now*65536);
    } else return 2;
    return 0;
}
int main(int argc,char **argv) {
    if (argc!=2) return 2;
    int result=test(argv[1]);
    if (!result) printf("PASS Hub controls workspace %s\n",argv[1]);
    return result;
}
