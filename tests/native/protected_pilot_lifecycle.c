/* Execute production install/remove/launch/job bodies with only OS/COM I/O
   substituted. Nothing registers a real task or writes protected/user files. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
typedef int BOOL;
typedef int32_t HRESULT;
typedef int32_t LONG;
typedef uint32_t DWORD;
typedef uint32_t ULONG;
typedef unsigned char BYTE;
typedef void *HANDLE;
typedef void *LPVOID;
typedef wchar_t *BSTR;
typedef struct { int marker; } Object;
typedef Object ITaskService, ITaskFolder, IRegisteredTask, ITaskDefinition, IRunningTask;
typedef struct { unsigned short vt; BSTR bstrVal; } VARIANT;
typedef struct {
    int count; wchar_t sid[192],directory[260],image[260],task[224];
    BYTE userSid[68]; const BYTE *payload; DWORD size;
} PpContext;
typedef struct { HANDLE thread; LONG cancel; ULONG serial; wchar_t source[260]; HRESULT result; } PpLaunchJob;
static PpLaunchJob g_ppJob;
#define TRUE 1
#define FALSE 0
#define WINAPI
#define SUCCEEDED(x) ((HRESULT)(x)>=0)
#define FAILED(x) ((HRESULT)(x)<0)
#define S_OK ((HRESULT)0)
#define E_FAIL ((HRESULT)0x80004005u)
#define E_ACCESSDENIED ((HRESULT)0x80070005u)
#define E_OUTOFMEMORY ((HRESULT)0x8007000eu)
#define HRESULT_FROM_WIN32(x) ((HRESULT)(0x80070000u|(x)))
#define ERROR_FILE_NOT_FOUND 2
#define ERROR_PATH_NOT_FOUND 3
#define ERROR_CANCELLED 1223
#define VT_BSTR 8
#define TASK_CREATE_OR_UPDATE 6
#define TASK_DONT_ADD_PRINCIPAL_ACE 16
#define TASK_IGNORE_REGISTRATION_TRIGGERS 32
#define TASK_LOGON_INTERACTIVE_TOKEN 3
#define OWNER_SECURITY_INFORMATION 1
#define DACL_SECURITY_INFORMATION 4
#define COINIT_MULTITHREADED 0
#define CLSCTX_INPROC_SERVER 1
static const int CLSID_TaskScheduler=1, IID_ITaskService=2;
#define GENERIC_READ 0x80000000u
#define FILE_SHARE_READ 1
#define OPEN_EXISTING 3
#define FILE_FLAG_OPEN_REPARSE_POINT 0x00200000u
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define WAIT_OBJECT_0 0
#define MAX_PATH 260
#define PP_FOLDER L"\\TestsSuiteProtectedPilot"
#define ZeroMemory(p,n) memset(p,0,n)
#define CHECK(x) do { if(!(x)){fprintf(stderr,"FAIL protected lifecycle L%d: %s\n",__LINE__,#x);exit(1);} }while(0)
static int step,failStep,nullStep,allocStep,allocFail,refs,strings,openFiles,locks,registrations,runs,cookies,deletions,writes,coInit,coUninit;
static int threadHandles,refSteps[128],refCount;
static int taskDescriptors,definitionChecks,registrationSuccesses,deleteAttempts;
static BOOL elevated,identityOk,folderMissing,taskMissing,registeredNull,runNull,cancelLaunch,threadDone,threadOk;
static BOOL sourceMatches,definitionSafe,generatedTaskSafe,generatedFolderSafe,registeredDescriptorSafe;
static BOOL taskPresent,failDelete;
static const wchar_t *ownerSid=L"S-1-5-21-111-222-333-1001";
static Object object;
static BYTE payload[4096];
static BOOL Next(void){step++;return step!=failStep;}
static BSTR SysAllocString(const wchar_t *s){size_t bytes=(wcslen(s)+1)*sizeof(wchar_t);allocStep++;if(allocStep==allocFail)return NULL;BSTR out=malloc(bytes);CHECK(out);memcpy(out,s,bytes);strings++;return out;}
static void SysFreeString(BSTR s){if(s){strings--;free(s);}}
static void VariantInit(VARIANT *v){memset(v,0,sizeof(*v));}
static void VariantClear(VARIANT *v){if(v->vt==VT_BSTR)SysFreeString(v->bstrVal);VariantInit(v);}
static HRESULT Ref(void **out){if(!Next())return E_FAIL;CHECK(refCount<128);refSteps[refCount++]=step;
    if(step==nullStep){*out=NULL;return S_OK;}*out=&object;refs++;return S_OK;}
static void Release(void *o){CHECK(o&&refs>0);refs--;}
#define ITaskDefinition_Release Release
#define IRegisteredTask_Release Release
#define ITaskFolder_Release Release
#define ITaskService_Release Release
#define IRunningTask_Release Release
static BOOL PpIsElevated(void){return Next()&&elevated;}
static BOOL PpIdentity(PpContext *p){if(!Next()||!identityOk)return FALSE;wcscpy(p->sid,ownerSid);p->userSid[0]=5;return TRUE;}
static BOOL PpPaths(PpContext *p,BOOL create){(void)create;if(!Next())return FALSE;wcscpy(p->sid,ownerSid);wcscpy(p->directory,L"C:\\Protected");wcscpy(p->image,L"C:\\Protected\\DnsPilot.exe");wcscpy(p->task,L"Pilot-synthetic");p->payload=payload;p->size=sizeof(payload);p->count++;locks++;return TRUE;}
static BOOL PpWritePayload(PpContext *p){CHECK(elevated&&p->count);writes++;if(!Next())return FALSE;p->count++;locks++;return TRUE;}
static void PpClose(PpContext *p){locks-=p->count;p->count=0;CHECK(!locks);}
static BOOL PpLockPayload(PpContext *p,const wchar_t *path){CHECK(!wcscmp(path,p->image));if(!Next())return FALSE;p->count++;locks++;return TRUE;}
static BOOL PpBytesMatch(HANDLE file,const BYTE *bytes,DWORD size){CHECK(file==(HANDLE)(uintptr_t)20&&bytes==payload&&size==sizeof(payload));return Next()&&sourceMatches;}
static BOOL PpTaskSddl(PpContext *p,wchar_t *out){CHECK(!wcscmp(p->sid,ownerSid));if(!Next())return FALSE;wcscpy(out,L"approved SD");return TRUE;}
static BOOL PpTaskDescriptor(BSTR sd,void *user){(void)user;taskDescriptors++;if(!sd||!Next())return FALSE;
    if(!wcscmp(sd,L"approved SD")&&!generatedTaskSafe)return FALSE;
    if(!wcscmp(sd,L"task SD")&&registrationSuccesses&&!registeredDescriptorSafe)return FALSE;
    if(wcsstr(sd,L"O:BAG:BAD:P")&&!generatedFolderSafe){return FALSE;}return TRUE;}
static BOOL PpDefinitionSafe(ITaskDefinition *d,PpContext *p){CHECK(!wcscmp(p->sid,ownerSid));definitionChecks++;return d&&Next()&&definitionSafe;}
static HRESULT CoCreateInstance(const void *clsid,void *outer,DWORD context,const void *iid,void **out){
    CHECK(clsid==&CLSID_TaskScheduler&&!outer&&context==CLSCTX_INPROC_SERVER&&iid==&IID_ITaskService);return Ref(out);}
static HRESULT ITaskService_Connect(ITaskService *s,VARIANT a,VARIANT b,VARIANT c,VARIANT d){
    CHECK(s&&!a.vt&&!b.vt&&!c.vt&&!d.vt);return Next()?S_OK:E_FAIL;}
static HRESULT PpNewDefinition(ITaskService *s,PpContext *p,ITaskDefinition **d){CHECK(s&&p->count);return Ref((void **)d);}
static HRESULT ITaskService_GetFolder(ITaskService *s,BSTR name,ITaskFolder **f){CHECK(s&&name);if(folderMissing&&!wcscmp(name,PP_FOLDER)){if(!Next())return E_FAIL;return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);}return Ref((void **)f);}
static HRESULT ITaskFolder_CreateFolder(ITaskFolder *root,BSTR name,VARIANT security,ITaskFolder **folder){CHECK(root&&!wcscmp(name,PP_FOLDER)&&security.vt==VT_BSTR&&wcsstr(security.bstrVal,L"O:BAG:BAD:P"));return Ref((void **)folder);}
static HRESULT ITaskFolder_GetSecurityDescriptor(ITaskFolder *f,DWORD flags,BSTR *sd){CHECK(f&&flags==(OWNER_SECURITY_INFORMATION|DACL_SECURITY_INFORMATION));if(!Next())return E_FAIL;*sd=SysAllocString(L"folder SD");return S_OK;}
static HRESULT ITaskFolder_GetTask(ITaskFolder *f,BSTR name,IRegisteredTask **task){CHECK(f&&name);if(taskMissing){if(!Next())return E_FAIL;return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);}return Ref((void **)task);}
static HRESULT IRegisteredTask_GetSecurityDescriptor(IRegisteredTask *t,DWORD flags,BSTR *sd){CHECK(t&&flags==(OWNER_SECURITY_INFORMATION|DACL_SECURITY_INFORMATION));if(!Next())return E_FAIL;*sd=SysAllocString(L"task SD");return S_OK;}
static HRESULT IRegisteredTask_get_Definition(IRegisteredTask *task,ITaskDefinition **d){CHECK(task);return Ref((void **)d);}
static HRESULT ITaskFolder_RegisterTaskDefinition(ITaskFolder *folder,BSTR name,ITaskDefinition *definition,DWORD flags,
    VARIANT user,VARIANT password,int logon,VARIANT security,IRegisteredTask **task){
    CHECK(folder&&name&&definition&&flags==(TASK_CREATE_OR_UPDATE|TASK_DONT_ADD_PRINCIPAL_ACE|TASK_IGNORE_REGISTRATION_TRIGGERS));
    CHECK(user.vt==VT_BSTR&&!wcscmp(user.bstrVal,ownerSid)&&!password.vt&&logon==TASK_LOGON_INTERACTIVE_TOKEN);
    CHECK(security.vt==VT_BSTR&&!wcscmp(security.bstrVal,L"approved SD")&&writes==1&&taskDescriptors>=1);
    registrations++;HRESULT hr=registeredNull?S_OK:Ref((void **)task);
    if(SUCCEEDED(hr)){registrationSuccesses++;taskPresent=TRUE;}return hr;
}
static BOOL PpSetCookie(BOOL on){CHECK(on?definitionChecks>=1:(deletions==1||folderMissing||taskMissing));if(!Next())return FALSE;cookies++;return TRUE;}
static HRESULT ITaskFolder_DeleteTask(ITaskFolder *folder,BSTR name,DWORD flags){
    CHECK(folder&&name&&!flags);deleteAttempts++;if(!Next()||failDelete)return E_FAIL;
    deletions++;taskPresent=FALSE;return S_OK;
}
static HRESULT CoInitializeEx(void *reserved,DWORD mode){CHECK(!reserved&&mode==COINIT_MULTITHREADED);if(!Next())return E_FAIL;coInit++;return S_OK;}
static void CoUninitialize(void){coUninit++;}
static HANDLE CreateFileW(const wchar_t *path,DWORD access,DWORD share,void *security,DWORD disposition,DWORD flags,HANDLE templateFile){
    CHECK(path&&!wcscmp(path,L"C:\\Local\\DnsPilot.exe")&&access==GENERIC_READ&&share==FILE_SHARE_READ&&!security&&disposition==OPEN_EXISTING&&flags==FILE_FLAG_OPEN_REPARSE_POINT&&!templateFile);
    if(!Next()) { return INVALID_HANDLE_VALUE; }
    openFiles++;return (HANDLE)(uintptr_t)20;
}
static BOOL CloseHandle(HANDLE f){if(f==(HANDLE)(uintptr_t)20){CHECK(openFiles==1);openFiles--;}else {CHECK(f==(HANDLE)(uintptr_t)80&&threadHandles>0);threadHandles--;}return TRUE;}
static LONG InterlockedCompareExchange(LONG *value,LONG exchange,LONG compare){LONG prior=*value;if(prior==compare)*value=exchange;return prior;}
static LONG InterlockedExchange(LONG *value,LONG exchange){LONG prior=*value;*value=exchange;return prior;}
static HRESULT IRegisteredTask_Run(IRegisteredTask *task,VARIANT empty,IRunningTask **running){
    CHECK(task&&!empty.vt&&definitionChecks==1&&g_ppJob.cancel==0);runs++;if(runNull)return S_OK;return Ref((void **)running);
}
static DWORD WINAPI PpLaunchWorker(LPVOID);
static HANDLE CreateThread(void *security,size_t size,DWORD (*function)(LPVOID),LPVOID argument,DWORD flags,DWORD *id){
    CHECK(!security&&!size&&function==PpLaunchWorker&&argument==&g_ppJob&&!flags&&!id);
    if(!threadOk){return NULL;}
    threadHandles++;return (HANDLE)(uintptr_t)80;
}
static DWORD WaitForSingleObject(HANDLE handle,DWORD wait){CHECK(handle==(HANDLE)(uintptr_t)80&&!wait);return threadDone?WAIT_OBJECT_0:258;}
/* POSIX wide printf uses %ls, whereas the Windows production body uses %s. */
static int _snwprintf(wchar_t *out,size_t cap,const wchar_t *format,const wchar_t *value){CHECK(!wcscmp(format,L"Pilot-%s"));return swprintf(out,cap,L"Pilot-%ls",value);}
#include "protected_pilot_lifecycle_subject.h"
static void Reset(void){
    CHECK(!refs&&!strings&&!locks&&!openFiles&&!threadHandles);step=failStep=nullStep=allocStep=allocFail=refCount=registrations=runs=cookies=deletions=writes=coInit=coUninit=0;
    taskDescriptors=definitionChecks=registrationSuccesses=deleteAttempts=0;
    sourceMatches=definitionSafe=generatedTaskSafe=generatedFolderSafe=registeredDescriptorSafe=elevated=identityOk=threadOk=TRUE;
    folderMissing=taskMissing=registeredNull=runNull=cancelLaunch=threadDone=taskPresent=failDelete=FALSE;
    memset(&g_ppJob,0,sizeof(g_ppJob));wcscpy(g_ppJob.source,L"C:\\Local\\DnsPilot.exe");
}
static void Clean(void){CHECK(!refs&&!strings&&!locks&&!openFiles&&!threadHandles&&coInit==coUninit);}
static void RejectedInstallClean(void){
    CHECK(!cookies&&!runs);
    if(registrationSuccesses){CHECK(deleteAttempts==1&&deletions==1&&!taskPresent);}
    else CHECK(!deleteAttempts);
    Clean();
}
int main(void){
    Reset();CHECK(SUCCEEDED(PpInstall(ownerSid,FALSE)));int count=step,allocations=allocStep;
    int nulls[128],nullCount=refCount;memcpy(nulls,refSteps,sizeof(nulls));
    CHECK(registrations==1&&registrationSuccesses==1&&cookies==1&&!runs&&taskPresent&&!deleteAttempts);Clean();
    for(int i=0;i<nullCount;i++){Reset();nullStep=nulls[i];CHECK(FAILED(PpInstall(ownerSid,FALSE)));RejectedInstallClean();}
    for(int i=1;i<=allocations;i++){Reset();allocFail=i;CHECK(FAILED(PpInstall(ownerSid,FALSE)));RejectedInstallClean();}
    for(int fail=1;fail<=count;fail++){Reset();failStep=fail;CHECK(FAILED(PpInstall(ownerSid,FALSE))&&registrations<=1);RejectedInstallClean();}
    Reset();elevated=FALSE;CHECK(FAILED(PpInstall(ownerSid,FALSE))&&!writes&&!registrations);Clean();
    Reset();identityOk=FALSE;CHECK(FAILED(PpInstall(ownerSid,FALSE))&&!writes&&!registrations);Clean();
    Reset();CHECK(FAILED(PpInstall(L"S-1-5-18",FALSE))&&!writes&&!registrations);Clean();
    Reset();CHECK(FAILED(PpInstall(NULL,FALSE))&&!writes&&!registrations);Clean();
    Reset();generatedTaskSafe=FALSE;CHECK(FAILED(PpInstall(ownerSid,FALSE))&&!registrations&&!cookies);Clean();
    Reset();folderMissing=TRUE;generatedFolderSafe=FALSE;
    CHECK(FAILED(PpInstall(ownerSid,FALSE))&&!registrations&&!cookies);Clean();
    Reset();registeredNull=TRUE;CHECK(FAILED(PpInstall(ownerSid,FALSE))&&registrationSuccesses==1);RejectedInstallClean();
    Reset();registeredDescriptorSafe=FALSE;CHECK(PpInstall(ownerSid,FALSE)==E_ACCESSDENIED&&registrationSuccesses==1&&!definitionChecks);RejectedInstallClean();
    Reset();definitionSafe=FALSE;CHECK(PpInstall(ownerSid,FALSE)==E_ACCESSDENIED&&registrationSuccesses==1);RejectedInstallClean();
    Reset();definitionSafe=FALSE;failDelete=TRUE;
    CHECK(PpInstall(ownerSid,FALSE)==E_ACCESSDENIED&&registrationSuccesses==1&&deleteAttempts==1&&!deletions&&taskPresent&&!cookies&&!runs);Clean();
    Reset();registeredNull=failDelete=TRUE;
    CHECK(PpInstall(ownerSid,FALSE)==E_FAIL&&registrationSuccesses==1&&deleteAttempts==1&&!deletions&&taskPresent&&!cookies&&!runs);Clean();
    Reset();folderMissing=taskMissing=TRUE;CHECK(SUCCEEDED(PpInstall(ownerSid,FALSE))&&cookies==1&&registrations==1);Clean();
    Reset();CHECK(SUCCEEDED(PpInstall(ownerSid,TRUE))&&deletions==1&&cookies==1&&!writes&&!registrations&&!runs);int removals=step;Clean();
    for(int fail=1;fail<=removals;fail++){Reset();failStep=fail;CHECK(FAILED(PpInstall(ownerSid,TRUE)));CHECK(!cookies&&!writes&&!registrations&&!runs);Clean();}
    Reset();folderMissing=TRUE;CHECK(SUCCEEDED(PpInstall(ownerSid,TRUE))&&cookies==1&&!deletions&&!writes);Clean();
    Reset();taskMissing=TRUE;CHECK(SUCCEEDED(PpInstall(ownerSid,TRUE))&&cookies==1&&!deletions&&!writes);Clean();
    Reset();PpLaunchWorker(&g_ppJob);count=step;allocations=allocStep;nullCount=refCount;memcpy(nulls,refSteps,sizeof(nulls));
    CHECK(SUCCEEDED(g_ppJob.result)&&runs==1&&!registrations&&!cookies&&!writes);Clean();
    for(int i=0;i<nullCount;i++){Reset();nullStep=nulls[i];PpLaunchWorker(&g_ppJob);CHECK(FAILED(g_ppJob.result)&&runs<=1);Clean();}
    for(int i=1;i<=allocations;i++){Reset();allocFail=i;PpLaunchWorker(&g_ppJob);CHECK(FAILED(g_ppJob.result)&&!runs);Clean();}
    for(int fail=1;fail<=count;fail++){Reset();failStep=fail;PpLaunchWorker(&g_ppJob);CHECK(FAILED(g_ppJob.result)&&runs<=1&&!registrations&&!cookies&&!writes);Clean();}
    Reset();sourceMatches=FALSE;PpLaunchWorker(&g_ppJob);CHECK(FAILED(g_ppJob.result)&&!runs);Clean();
    Reset();definitionSafe=FALSE;PpLaunchWorker(&g_ppJob);CHECK(FAILED(g_ppJob.result)&&!runs);Clean();
    Reset();g_ppJob.cancel=1;PpLaunchWorker(&g_ppJob);CHECK(FAILED(g_ppJob.result)&&!runs);Clean();
    Reset();runNull=TRUE;PpLaunchWorker(&g_ppJob);CHECK(FAILED(g_ppJob.result)&&runs==1);Clean();
    Reset();CHECK(PpStartLaunch(L"C:\\Local\\DnsPilot.exe",11));CHECK(g_ppJob.thread&&g_ppJob.serial==11&&!g_ppJob.cancel);
    CHECK(!PpStartLaunch(L"C:\\Local\\DnsPilot.exe",12)&&g_ppJob.serial==11);
    CHECK(PpRetargetLaunch(11,13)&&g_ppJob.serial==13);CHECK(!PpRetargetLaunch(11,14));
    BOOL started=FALSE;DWORD error=0;
    CHECK(!PpPollLaunch(13,&started,&error));PpLaunchWorker(&g_ppJob);threadDone=TRUE;
    CHECK(!PpPollLaunch(12,&started,&error));CHECK(PpPollLaunch(13,&started,&error)&&started&&!error&&!g_ppJob.thread);Clean();
    Reset();PpCancelLaunch();CHECK(g_ppJob.cancel==1);threadOk=FALSE;CHECK(!PpStartLaunch(L"C:\\Local\\DnsPilot.exe",1));Clean();
    Reset();CHECK(!PpStartLaunch(NULL,1));wchar_t longPath[261];for(int i=0;i<260;i++)longPath[i]=L'x';longPath[260]=0;
    CHECK(!PpStartLaunch(longPath,1));Clean();
    Reset();CHECK(PpStartLaunch(L"C:\\Local\\DnsPilot.exe",1));threadDone=TRUE;
    CHECK(PpStartLaunch(L"C:\\Local\\DnsPilot.exe",2)&&g_ppJob.serial==2);PpCancelLaunch();CHECK(g_ppJob.cancel==1);PpLaunchWorker(&g_ppJob);
    CHECK(PpPollLaunch(2,&started,&error)&&!started&&!g_ppJob.thread);Clean();
    puts("PASS protected Pilot install/remove/launch/lifetime scenarios");return 0;
}
