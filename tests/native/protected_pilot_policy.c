/* The production security/definition/file bodies are extracted unchanged.
   This fixture substitutes OS/COM I/O and never invokes Windows or a task. */
#include <stdio.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
typedef int BOOL;
typedef int32_t HRESULT;
typedef int32_t LONG;
typedef uint32_t DWORD;
typedef uint16_t WORD;
typedef unsigned char BYTE;
typedef WORD SECURITY_DESCRIPTOR_CONTROL;
typedef wchar_t *BSTR;
typedef void *PSID;
#define TRUE 1
#define FALSE 0
#define SUCCEEDED(x) ((HRESULT)(x)>=0)
#define FAILED(x) ((HRESULT)(x)<0)
#define E_FAIL ((HRESULT)0x80004005u)
#define E_ACCESSDENIED ((HRESULT)0x80070005u)
#define E_OUTOFMEMORY ((HRESULT)0x8007000eu)
#define SECURITY_MAX_SID_SIZE 68
#define SID_MAX_SUB_AUTHORITIES 15
#define WinBuiltinAdministratorsSid 1
#define WinLocalSystemSid 2
#define SE_DACL_PROTECTED 0x1000
#define ACCESS_ALLOWED_ACE_TYPE 0
#define INHERIT_ONLY_ACE 8
#define GENERIC_READ 0x80000000u
#define GENERIC_WRITE 0x40000000u
#define GENERIC_EXECUTE 0x20000000u
#define GENERIC_ALL 0x10000000u
#define DELETE 0x00010000u
#define READ_CONTROL 0x00020000u
#define WRITE_DAC 0x00040000u
#define WRITE_OWNER 0x00080000u
#define SYNCHRONIZE 0x00100000u
#define FILE_WRITE_DATA 2
#define FILE_APPEND_DATA 4
#define FILE_WRITE_EA 16
#define FILE_WRITE_ATTRIBUTES 256
#define FILE_DELETE_CHILD 64
#define FILE_GENERIC_READ (READ_CONTROL|SYNCHRONIZE|1|8|128)
#define FILE_GENERIC_EXECUTE (READ_CONTROL|SYNCHRONIZE|32|128)
#define FILE_ATTRIBUTE_DIRECTORY 16
#define FILE_ATTRIBUTE_REPARSE_POINT 1024
#define SE_FILE_OBJECT 1
#define OWNER_SECURITY_INFORMATION 1
#define DACL_SECURITY_INFORMATION 4
#define ERROR_SUCCESS 0
#define FILE_BEGIN 0
#define TASK_LOGON_NONE 0
#define TASK_LOGON_INTERACTIVE_TOKEN 3
#define TASK_RUNLEVEL_LUA 0
#define TASK_RUNLEVEL_HIGHEST 1
#define TASK_ACTION_EXEC 0
#define TASK_ACTION_COM_HANDLER 5
#define TASK_INSTANCES_PARALLEL 0
#define TASK_INSTANCES_IGNORE_NEW 2
#define VARIANT_FALSE 0
#define VARIANT_TRUE (-1)
#define PP_ARGUMENTS L"-ProtectedLaunch -Silent"
#define _wcsicmp wcscmp
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"FAIL protected policy L%d: %s\n",__LINE__,#x); exit(1); } } while(0)
typedef struct { BYTE AceType, AceFlags; WORD AceSize; } ACE_HEADER;
typedef struct { ACE_HEADER Header; DWORD Mask, SidStart, extra; } ACCESS_ALLOWED_ACE;
typedef struct { WORD AceCount; ACCESS_ALLOWED_ACE ace[8]; } ACL, *PACL;
typedef struct { BOOL valid, present, validAcl, ownerOk, controlOk, daclOk; DWORD owner; WORD control; ACL acl; } Security, *PSECURITY_DESCRIPTOR;
typedef struct { DWORD dwFileAttributes; } BY_HANDLE_FILE_INFORMATION;
typedef struct { int64_t QuadPart; } LARGE_INTEGER;
typedef struct { const BYTE *bytes; DWORD size, position, attributes; Security sd; BOOL infoOk, securityOk, sizeOk, seekOk, readOk, shortRead; } File;
typedef File *HANDLE;
typedef int TASK_LOGON_TYPE;
typedef int TASK_RUNLEVEL_TYPE;
typedef int TASK_ACTION_TYPE;
typedef int TASK_INSTANCES_POLICY;
typedef int VARIANT_BOOL;
static int allocations, refs, step, failedStep, nullStep, allocCalls, allocFailure;
static DWORD adminId=1, systemId=2, userId=5;
static PSID aceSid;
static DWORD aceSidBytes;
static int shortSidReads;
static BOOL IsValidSecurityDescriptor(PSECURITY_DESCRIPTOR s) { return s && s->valid; }
static BOOL CreateWellKnownSid(int kind, void *domain, BYTE *out, DWORD *size) {
    CHECK(!domain && *size>=8); memset(out,0,*size); memcpy(out,&kind,sizeof(kind)); *size=8; return TRUE;
}
static BOOL GetSecurityDescriptorOwner(PSECURITY_DESCRIPTOR s, PSID *owner, BOOL *inherited) {
    *owner=&s->owner; *inherited=FALSE; return s->ownerOk;
}
static BOOL GetSecurityDescriptorControl(PSECURITY_DESCRIPTOR s, WORD *control, DWORD *revision) {
    *control=s->control; *revision=1; return s->controlOk;
}
static BOOL GetSecurityDescriptorDacl(PSECURITY_DESCRIPTOR s, BOOL *present, PACL *acl, BOOL *inherited) {
    *present=s->present; *inherited=FALSE; *acl=s->validAcl ? &s->acl : NULL; return s->daclOk;
}
static BOOL IsValidAcl(PACL acl) { return acl && acl->AceCount<=8; }
static BOOL EqualSid(PSID a, PSID b) { return a && b && !memcmp(a,b,sizeof(DWORD)); }
static BOOL ConvertStringSidToSidW(const wchar_t *text, PSID *sid) {
    CHECK(wcsstr(text,L"S-1-5-80-")); DWORD *v=malloc(sizeof(DWORD)); CHECK(v); *v=3; *sid=v; allocations++; return TRUE;
}
static void LocalFree(void *p) { if(p) { allocations--; free(p); } }
static BOOL IsValidSid(PSID sid) {
    if(sid&&sid==aceSid&&(aceSidBytes<8||((BYTE *)sid)[1]>SID_MAX_SUB_AUTHORITIES||8u+4u*((BYTE *)sid)[1]>aceSidBytes))shortSidReads++;
    DWORD id=0;if(sid)memcpy(&id,sid,sizeof(id));return id>0&&id<100;
}
static DWORD GetLengthSid(PSID sid) { CHECK(sid); DWORD id;memcpy(&id,sid,sizeof(id));return id==7?12:8; }
static BOOL GetAce(PACL acl,DWORD index,void **ace) {
    CHECK(index<acl->AceCount);*ace=&acl->ace[index];aceSid=&acl->ace[index].SidStart;
    aceSidBytes=acl->ace[index].Header.AceSize>=8?acl->ace[index].Header.AceSize-8:0;return TRUE;
}
static BOOL GetFileInformationByHandle(HANDLE file, BY_HANDLE_FILE_INFORMATION *info) { info->dwFileAttributes=file->attributes; return file->infoOk; }
static DWORD GetSecurityInfo(HANDLE file,int type,DWORD flags,void *a,void *b,void *c,void *d,PSECURITY_DESCRIPTOR *sd) {
    CHECK(type==SE_FILE_OBJECT && flags==(OWNER_SECURITY_INFORMATION|DACL_SECURITY_INFORMATION) && !a&&!b&&!c&&!d);
    if(!file->securityOk) return 5;
    *sd=malloc(sizeof(Security)); CHECK(*sd); **sd=file->sd; allocations++; return ERROR_SUCCESS;
}
static BOOL GetFileSizeEx(HANDLE f,LARGE_INTEGER *size) { size->QuadPart=f->size; return f->sizeOk; }
static BOOL SetFilePointerEx(HANDLE f,LARGE_INTEGER zero,void *position,int origin) {
    CHECK(!zero.QuadPart && !position && origin==FILE_BEGIN); f->position=0; return f->seekOk;
}
static BOOL ReadFile(HANDLE f,void *out,DWORD size,DWORD *read,void *overlapped) {
    CHECK(!overlapped && f->position+size<=f->size); *read=size-(f->shortRead&&size?1:0);
    memcpy(out,f->bytes+f->position,*read); f->position+=*read; return f->readOk;
}

typedef struct Definition {
    const wchar_t *user,*group,*path,*args,*cwd,*limit;
    int logon, level, triggerCount, actionCount, actionType, instances, enabled, demand;
} ITaskDefinition, IPrincipal, ITaskSettings, ITriggerCollection, IActionCollection, IAction, IExecAction, ITaskService;
static const int IID_IExecAction=7;
typedef struct { wchar_t sid[192], image[260], directory[260]; } PpContext;
static BOOL Next(void) { step++; return step!=failedStep; }
static HRESULT Object(ITaskDefinition *d, void **out) { if(!Next())return -1;
    if(step==nullStep){*out=NULL;return 0;}*out=d; refs++; return 0; }
static HRESULT String(const wchar_t *s,BSTR *out) {
    if(!Next())return -1;
    if(!s) { *out=NULL; return 0; }
    size_t size=(wcslen(s)+1)*sizeof(wchar_t); *out=malloc(size); CHECK(*out); memcpy(*out,s,size); allocations++; return 0;
}
static HRESULT Number(int n,int *out) { if(!Next())return -1; *out=n; return 0; }
static void SysFreeString(BSTR p) { LocalFree(p); }
static void Release(void *p) { CHECK(p && refs>0); refs--; }
#define ITaskDefinition_get_Principal(d,o) Object(d,(void **)(o))
#define ITaskDefinition_get_Triggers(d,o) Object(d,(void **)(o))
#define ITaskDefinition_get_Actions(d,o) Object(d,(void **)(o))
#define ITaskDefinition_get_Settings(d,o) Object(d,(void **)(o))
#define IPrincipal_get_UserId(d,o) String((d)->user,o)
#define IPrincipal_get_GroupId(d,o) String((d)->group,o)
#define IPrincipal_get_LogonType(d,o) Number((d)->logon,o)
#define IPrincipal_get_RunLevel(d,o) Number((d)->level,o)
#define ITriggerCollection_get_Count(d,o) Number((d)->triggerCount,(int *)(o))
#define IActionCollection_get_Count(d,o) Number((d)->actionCount,(int *)(o))
#define IAction_get_Type(d,o) Number((d)->actionType,o)
#define IExecAction_get_Path(d,o) String((d)->path,o)
#define IExecAction_get_Arguments(d,o) String((d)->args,o)
#define IExecAction_get_WorkingDirectory(d,o) String((d)->cwd,o)
#define ITaskSettings_get_Enabled(d,o) Number((d)->enabled,o)
#define ITaskSettings_get_AllowDemandStart(d,o) Number((d)->demand,o)
#define ITaskSettings_get_MultipleInstances(d,o) Number((d)->instances,o)
#define ITaskSettings_get_ExecutionTimeLimit(d,o) String((d)->limit,o)
#define IExecAction_Release Release
#define IAction_Release Release
#define ITaskSettings_Release Release
#define ITriggerCollection_Release Release
#define IActionCollection_Release Release
#define IPrincipal_Release Release
static HRESULT IActionCollection_get_Item(IActionCollection *d,int index,IAction **out) { CHECK(index==1); return Object(d,(void **)out); }
static HRESULT IAction_QueryInterface(IAction *d,const void *iid,void **out) { CHECK(iid==&IID_IExecAction); return Object(d,out); }
static BSTR SysAllocString(const wchar_t *text) {
    allocCalls++;if(allocCalls==allocFailure)return NULL;
    size_t bytes=(wcslen(text)+1)*sizeof(wchar_t);BSTR out=malloc(bytes);CHECK(out);memcpy(out,text,bytes);allocations++;return out;
}
static HRESULT ITaskService_NewTask(ITaskService *service,DWORD flags,ITaskDefinition **out) {
    CHECK(service&&!flags);return Object(service,(void **)out);
}
static HRESULT SetString(const wchar_t *expected,BSTR text) {CHECK(text&&expected&&!wcscmp(text,expected));return Next()?0:-1;}
static HRESULT SetNumber(int expected,int actual) {CHECK(expected==actual);return Next()?0:-1;}
#define IPrincipal_put_UserId(d,s) SetString((d)->user,s)
#define IPrincipal_put_LogonType(d,n) SetNumber((d)->logon,n)
#define IPrincipal_put_RunLevel(d,n) SetNumber((d)->level,n)
#define ITaskSettings_put_Enabled(d,n) SetNumber((d)->enabled,n)
#define ITaskSettings_put_AllowDemandStart(d,n) SetNumber((d)->demand,n)
#define ITaskSettings_put_DisallowStartIfOnBatteries(d,n) SetNumber(0,n)
#define ITaskSettings_put_StopIfGoingOnBatteries(d,n) SetNumber(0,n)
#define ITaskSettings_put_ExecutionTimeLimit(d,s) SetString((d)->limit,s)
#define ITaskSettings_put_MultipleInstances(d,n) SetNumber((d)->instances,n)
#define IExecAction_put_Path(d,s) SetString((d)->path,s)
#define IExecAction_put_Arguments(d,s) SetString((d)->args,s)
#define IExecAction_put_WorkingDirectory(d,s) SetString((d)->cwd,s)
static HRESULT IActionCollection_Create(IActionCollection *d,int type,IAction **out) {CHECK(type==TASK_ACTION_EXEC);return Object(d,(void **)out);}
#define ITaskDefinition_Release Release
#include "protected_pilot_subject.h"

static Security GoodSecurity(BOOL task) {
    Security s={0}; s.valid=s.present=s.validAcl=s.ownerOk=s.controlOk=s.daclOk=TRUE;
    s.owner=1; s.control=SE_DACL_PROTECTED; s.acl.AceCount=3;
    s.acl.ace[0]=(ACCESS_ALLOWED_ACE){{0,0,16},GENERIC_ALL,1,0};
    s.acl.ace[1]=(ACCESS_ALLOWED_ACE){{0,0,16},GENERIC_ALL,2,0};
    s.acl.ace[2]=(ACCESS_ALLOWED_ACE){{0,0,16},FILE_GENERIC_READ|FILE_GENERIC_EXECUTE,task?5:4,0};
    return s;
}
static ITaskDefinition GoodDefinition(const PpContext *p) {
    ITaskDefinition d={p->sid,NULL,p->image,PP_ARGUMENTS,p->directory,L"PT0S",3,1,0,1,0,2,-1,-1}; return d;
}
int main(void) {
    Security original=GoodSecurity(FALSE), s=original;
    CHECK(PpDescriptorSafe(&s,NULL,FALSE,FALSE));
    CHECK(!PpDescriptorSafe(NULL,NULL,FALSE,FALSE));
    for(int field=0;field<10;field++) {
        s=original;
        switch(field) {
        case 0:s.valid=FALSE;break; case 1:s.present=FALSE;break; case 2:s.validAcl=FALSE;break;
        case 3:s.ownerOk=FALSE;break; case 4:s.controlOk=FALSE;break; case 5:s.daclOk=FALSE;break;
        case 6:s.owner=5;break; case 7:s.control=0;break; case 8:s.acl.AceCount=0;break;
        case 9:s.acl.ace[0].SidStart=4;break;
        }
        CHECK(!PpDescriptorSafe(&s,NULL,FALSE,FALSE)); CHECK(!allocations);
    }
    s=original;s.acl.ace[1].SidStart=4;CHECK(!PpDescriptorSafe(&s,NULL,FALSE,FALSE));
    const DWORD unsafe[]={WRITE_DAC,WRITE_OWNER,DELETE,GENERIC_ALL,GENERIC_WRITE,FILE_DELETE_CHILD,
        FILE_WRITE_DATA,FILE_APPEND_DATA,FILE_WRITE_EA,FILE_WRITE_ATTRIBUTES,0x02000000u,0x04000000u};
    for(size_t i=0;i<sizeof(unsafe)/sizeof(unsafe[0]);i++) {
        s=original;s.acl.ace[2].Mask=unsafe[i];CHECK(!PpDescriptorSafe(&s,NULL,FALSE,FALSE));
    }
    for(int field=0;field<8;field++) {
        s=original;
        switch(field) {case 0:s.acl.ace[2].Header.AceType=5;break;case 1:s.acl.ace[2].Header.AceSize=8;break;
            case 2:s.acl.ace[2].Header.AceSize=12;break;case 3:s.acl.ace[2].SidStart=0;break;
            case 4:s.acl.ace[2].Header.AceFlags=INHERIT_ONLY_ACE;break;
            case 5:s.acl.ace[2].SidStart=7;break;
            case 6:((BYTE *)&s.acl.ace[2].SidStart)[1]=1;break;
            case 7:((BYTE *)&s.acl.ace[2].SidStart)[1]=16;s.acl.ace[2].Header.AceSize=128;break;}
        CHECK(!PpDescriptorSafe(&s,NULL,FALSE,FALSE));CHECK(!shortSidReads);
    }
    s=GoodSecurity(TRUE);CHECK(PpDescriptorSafe(&s,&userId,FALSE,TRUE));
    s.acl.ace[2].SidStart=4;CHECK(!PpDescriptorSafe(&s,&userId,FALSE,TRUE));
    CHECK(!PpDescriptorSafe(&s,NULL,FALSE,TRUE));
    for(size_t i=0;i<sizeof(unsafe)/sizeof(unsafe[0]);i++) {
        if(unsafe[i]==FILE_APPEND_DATA) continue;
        s=original;s.acl.ace[2].Mask=unsafe[i];CHECK(!PpDescriptorSafe(&s,NULL,TRUE,FALSE));CHECK(!allocations);
    }
    s=original;s.control=0;s.acl.ace[2].Mask=FILE_APPEND_DATA;
    CHECK(PpDescriptorSafe(&s,NULL,TRUE,FALSE));CHECK(!allocations);
    s.owner=3;CHECK(PpDescriptorSafe(&s,NULL,TRUE,FALSE));CHECK(!PpDescriptorSafe(&s,NULL,FALSE,FALSE));
    s.acl.AceCount=4;s.acl.ace[3]=(ACCESS_ALLOWED_ACE){{0,0,16},GENERIC_ALL,3,0};
    CHECK(PpDescriptorSafe(&s,NULL,TRUE,FALSE));CHECK(!allocations);

    s=original;s.acl.ace[2].Header.AceFlags=INHERIT_ONLY_ACE;s.acl.ace[2].Mask=GENERIC_ALL;
    CHECK(PpDescriptorSafe(&s,NULL,TRUE,FALSE));CHECK(!allocations);
    s.acl.ace[2].Header.AceFlags=0;CHECK(!PpDescriptorSafe(&s,NULL,TRUE,FALSE));
    BYTE content[40001];for(size_t i=0;i<sizeof(content);i++)content[i]=(BYTE)(i*17);
    File f={content,sizeof(content),0,FILE_ATTRIBUTE_DIRECTORY,original,TRUE,TRUE,TRUE,TRUE,TRUE,FALSE};
    CHECK(PpHandleSafe(&f,TRUE,FALSE));CHECK(!PpHandleSafe(&f,FALSE,FALSE));
    f.attributes=0;CHECK(PpHandleSafe(&f,FALSE,FALSE));
    f.attributes=FILE_ATTRIBUTE_REPARSE_POINT;CHECK(!PpHandleSafe(&f,FALSE,FALSE));
    f.attributes=FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT;CHECK(!PpHandleSafe(&f,TRUE,FALSE));
    f.attributes=0;f.infoOk=FALSE;CHECK(!PpHandleSafe(&f,FALSE,FALSE));f.infoOk=TRUE;
    f.securityOk=FALSE;CHECK(!PpHandleSafe(&f,FALSE,FALSE));f.securityOk=TRUE;
    CHECK(PpBytesMatch(&f,content,sizeof(content)));
    CHECK(!PpBytesMatch(&f,content,sizeof(content)-1));
    BYTE altered[sizeof(content)];memcpy(altered,content,sizeof(content));altered[20000]^=1;
    CHECK(!PpBytesMatch(&f,altered,sizeof(altered)));
    f.sizeOk=FALSE;CHECK(!PpBytesMatch(&f,content,sizeof(content)));f.sizeOk=TRUE;
    f.seekOk=FALSE;CHECK(!PpBytesMatch(&f,content,sizeof(content)));f.seekOk=TRUE;
    f.readOk=FALSE;CHECK(!PpBytesMatch(&f,content,sizeof(content)));f.readOk=TRUE;
    f.shortRead=TRUE;CHECK(!PpBytesMatch(&f,content,sizeof(content)));f.shortRead=FALSE;
    CHECK(PpBytesMatch(&f,content,sizeof(content)));
    PpContext p={0};wcscpy(p.sid,L"S-1-5-21-111-222-333-1001");wcscpy(p.directory,L"C:\\Protected");wcscpy(p.image,L"C:\\Protected\\DnsPilot.exe");
    ITaskDefinition good=GoodDefinition(&p), d=good;
    step=0;CHECK(PpDefinitionSafe(&d,&p));int total=step;CHECK(!refs&&!allocations);
    for(int fail=1;fail<=total;fail++){step=0;failedStep=fail;CHECK(!PpDefinitionSafe(&d,&p));CHECK(!refs&&!allocations);}failedStep=0;
    for(int variant=0;variant<22;variant++) {
        d=good;
        switch(variant) {
        case 0:d.user=NULL;break;case 1:d.user=L"S-1-5-18";break;case 2:d.group=L"Users";break;
        case 3:d.logon=2;break;case 4:d.level=0;break;case 5:d.triggerCount=1;break;
        case 6:d.actionCount=0;break;case 7:d.actionCount=2;break;case 8:d.actionType=5;break;
        case 9:d.path=NULL;break;case 10:d.path=L"C:\\Writable\\DnsPilot.exe";break;
        case 11:d.args=NULL;break;case 12:d.args=L"-ApplyNow 7 1.1.1.1";break;
        case 13:d.cwd=NULL;break;case 14:d.cwd=L"C:\\Writable";break;
        case 15:d.enabled=0;break;case 16:d.demand=0;break;case 17:d.instances=0;break;
        case 18:d.limit=NULL;break;case 19:d.limit=L"PT1H";break;case 20:d.user=L"";break;
        case 21:d.args=L"-ProtectedLaunch -Silent extra";break;
        }
        step=0;CHECK(!PpDefinitionSafe(&d,&p));CHECK(!refs&&!allocations);
    }
    d=good;d.group=L"";CHECK(PpDefinitionSafe(&d,&p));CHECK(!refs&&!allocations);
    d=good;ITaskDefinition *created=NULL;step=0;allocCalls=0;
    CHECK(SUCCEEDED(PpNewDefinition(&d,&p,&created))&&created==&d);int newSteps=step,newAllocations=allocCalls;
    ITaskDefinition_Release(created);CHECK(!refs&&!allocations);
    for(int fail=1;fail<=newSteps;fail++){
        step=allocCalls=0;failedStep=fail;created=NULL;
        CHECK(FAILED(PpNewDefinition(&d,&p,&created)));if(created)ITaskDefinition_Release(created);CHECK(!refs&&!allocations);
    }
    failedStep=0;
    for(int fail=1;fail<=newSteps;fail++){
        step=allocCalls=0;nullStep=fail;created=NULL;
        HRESULT result=PpNewDefinition(&d,&p,&created);
        if(SUCCEEDED(result)){CHECK(created==&d);}if(created){ITaskDefinition_Release(created);}CHECK(!refs&&!allocations);
    }
    nullStep=0;
    for(int fail=1;fail<=newAllocations;fail++){
        step=allocCalls=0;allocFailure=fail;created=NULL;
        CHECK(FAILED(PpNewDefinition(&d,&p,&created)));if(created)ITaskDefinition_Release(created);CHECK(!refs&&!allocations);
    }
    allocFailure=0;
    CHECK(adminId==1 && systemId==2);
    puts("PASS protected Pilot production policies");
    return 0;
}
