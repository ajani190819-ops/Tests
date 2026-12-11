/* Unchanged production path/storage bodies, with deterministic Win32 I/O.
   No actual filesystem, registry, task, elevation or executable is touched. */
#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
typedef int BOOL;
typedef uint32_t DWORD;
typedef unsigned char BYTE;
typedef void *HANDLE;
typedef void *PSECURITY_DESCRIPTOR;
typedef struct { DWORD nLength; void *lpSecurityDescriptor; BOOL bInheritHandle; } SECURITY_ATTRIBUTES;
typedef struct {
    HANDLE locks[20]; int count;
    wchar_t sid[192],directory[260],image[260],task[224];
    BYTE userSid[68]; const BYTE *payload; DWORD size;
} PpContext;
#define TRUE 1
#define FALSE 0
#define MAX_PATH 260
#define PP_MAX_LOCKS 20
#define PP_ROOT L"TestsSuiteProtectedPilot"
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define FILE_LIST_DIRECTORY 1
#define READ_CONTROL 0x20000u
#define GENERIC_READ 0x80000000u
#define GENERIC_WRITE 0x40000000u
#define FILE_SHARE_READ 1
#define FILE_SHARE_WRITE 2
#define FILE_FLAG_BACKUP_SEMANTICS 0x02000000u
#define FILE_FLAG_OPEN_REPARSE_POINT 0x00200000u
#define FILE_FLAG_SEQUENTIAL_SCAN 0x08000000u
#define FILE_ATTRIBUTE_NORMAL 128
#define OPEN_EXISTING 3
#define CREATE_NEW 1
#define ERROR_SUCCESS 0
#define ERROR_ACCESS_DENIED 5
#define ERROR_FILE_EXISTS 80
#define ERROR_ALREADY_EXISTS 183
#define DRIVE_FIXED 3
#define CSIDL_PROGRAM_FILES 38
#define SHGFP_TYPE_CURRENT 0
#define FAILED(x) ((x)<0)
#define CHECK(x) do { if(!(x)){fprintf(stderr,"FAIL protected storage L%d: %s\n",__LINE__,#x);exit(1);} }while(0)
static int step,failStep,openHandles,allocations,opens,creates,writes,deletes,flushed,checks;
static DWORD lastError;
static BOOL existing,shortWrite,unsafeDirectory,unsafeFile,bytesMatch;
static const wchar_t *programFiles=L"C:\\Program Files";
static const wchar_t *sid=L"S-1-5-21-111-222-333-1001";
static wchar_t paths[64][260];
static BOOL live[64];
static BYTE bytes[4096];
static BOOL Next(void){step++;return step!=failStep;}
static int _snwprintf(wchar_t *out,size_t cap,const wchar_t *format,...){
    wchar_t converted[512];size_t j=0;
    for(size_t i=0;format[i];i++){
        if(format[i]==L'%'&&format[i+1]==L's'){converted[j++]=L'%';converted[j++]=L'l';converted[j++]=L's';i++;}
        else converted[j++]=format[i];
    }
    converted[j]=0;va_list args;va_start(args,format);int n=vswprintf(out,cap,converted,args);va_end(args);return n;
}
static BOOL PpIdentity(PpContext *p){if(!Next())return FALSE;wcscpy(p->sid,sid);return TRUE;}
static BOOL PpPayload(PpContext *p){if(!Next())return FALSE;p->payload=bytes;p->size=sizeof(bytes);return TRUE;}
static BOOL PpDigest(PpContext *p,wchar_t out[65]){CHECK(p->payload==bytes);if(!Next())return FALSE;for(int i=0;i<64;i++)out[i]=L'a';out[64]=0;return TRUE;}
static int SHGetFolderPathW(void *owner,int folder,void *token,int kind,wchar_t *out){
    CHECK(!owner&&folder==CSIDL_PROGRAM_FILES&&!token&&kind==SHGFP_TYPE_CURRENT);
    if(!Next()){return -1;}
    wcscpy(out,programFiles);return 0;
}
static DWORD GetDriveTypeW(const wchar_t *drive){CHECK(wcslen(drive)==3&&drive[1]==L':'&&drive[2]==L'\\');return Next()?DRIVE_FIXED:0;}
static BOOL PpFileSecurity(PSECURITY_DESCRIPTOR *sd){if(!Next())return FALSE;*sd=malloc(1);CHECK(*sd);allocations++;return TRUE;}
static void LocalFree(void *p){CHECK(p&&allocations>0);allocations--;free(p);}
static BOOL CreateDirectoryW(const wchar_t *path,SECURITY_ATTRIBUTES *security){
    CHECK(path&&security&&security->nLength==sizeof(*security)&&security->lpSecurityDescriptor&&!security->bInheritHandle);
    creates++;if(!Next()){lastError=ERROR_ACCESS_DENIED;return FALSE;}
    if(existing){lastError=ERROR_ALREADY_EXISTS;return FALSE;}return TRUE;
}
static DWORD GetLastError(void){return lastError;}
static HANDLE CreateFileW(const wchar_t *path,DWORD access,DWORD share,SECURITY_ATTRIBUTES *security,
    DWORD disposition,DWORD flags,HANDLE templateFile){
    CHECK(path&&!templateFile);opens++;CHECK(opens<64);wcscpy(paths[opens],path);
    if(disposition==CREATE_NEW){
        CHECK(access==(GENERIC_WRITE|READ_CONTROL)&&share==FILE_SHARE_READ&&security&&
              security->lpSecurityDescriptor&&!security->bInheritHandle&&flags==FILE_ATTRIBUTE_NORMAL);
    }else{
        CHECK(disposition==OPEN_EXISTING&&!security);
        if(flags&FILE_FLAG_BACKUP_SEMANTICS){
            CHECK(access==(FILE_LIST_DIRECTORY|READ_CONTROL)&&share==(FILE_SHARE_READ|FILE_SHARE_WRITE)&&
                  flags==(FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT));
        }else{
            CHECK(access==(GENERIC_READ|READ_CONTROL)&&share==FILE_SHARE_READ&&
                  flags==(FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN));
        }
    }
    if(!Next()){lastError=ERROR_ACCESS_DENIED;return INVALID_HANDLE_VALUE;}
    if(disposition==CREATE_NEW&&existing){lastError=ERROR_FILE_EXISTS;return INVALID_HANDLE_VALUE;}
    live[opens]=TRUE;openHandles++;return (HANDLE)(uintptr_t)opens;
}
static void Valid(HANDLE handle){uintptr_t i=(uintptr_t)handle;CHECK(i>0&&i<64&&live[i]);}
static BOOL CloseHandle(HANDLE h){Valid(h);live[(uintptr_t)h]=FALSE;openHandles--;return TRUE;}
static BOOL PpHandleSafe(HANDLE h,BOOL directory,BOOL ancestor){
    Valid(h);checks++;if(!directory)CHECK(!ancestor);
    return Next()&&!(directory?unsafeDirectory:unsafeFile);
}
static BOOL PpBytesMatch(HANDLE h,const BYTE *payload,DWORD size){Valid(h);CHECK(payload==bytes&&size==sizeof(bytes));return Next()&&bytesMatch;}
static BOOL WriteFile(HANDLE h,const BYTE *payload,DWORD size,DWORD *written,void *overlap){
    Valid(h);CHECK(payload==bytes&&size==sizeof(bytes)&&!overlap);writes++;*written=size-(shortWrite?1:0);return Next();
}
static BOOL FlushFileBuffers(HANDLE h){Valid(h);flushed++;return Next();}
static BOOL DeleteFileW(const wchar_t *path){CHECK(path&&writes<=1);deletes++;return TRUE;}
#include "protected_pilot_storage_subject.h"
static void Reset(void){
    CHECK(!openHandles&&!allocations);step=failStep=opens=creates=writes=deletes=flushed=checks=0;lastError=0;
    existing=shortWrite=unsafeDirectory=unsafeFile=FALSE;bytesMatch=TRUE;programFiles=L"C:\\Program Files";
    memset(live,0,sizeof(live));memset(paths,0,sizeof(paths));
}
static void Clean(PpContext *p){PpClose(p);CHECK(!openHandles&&!allocations&&!p->count);}
int main(void){
    PpContext p={0};Reset();CHECK(PpPaths(&p,TRUE));
    CHECK(p.count==5&&creates==3&&opens==5&&!writes&&!deletes);
    CHECK(!wcscmp(paths[1],L"C:\\")&&!wcscmp(paths[2],programFiles));
    CHECK(wcsstr(paths[3],L"\\TestsSuiteProtectedPilot")&&wcsstr(paths[4],sid));
    CHECK(wcsstr(p.directory,L"\\aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"));
    CHECK(wcsstr(p.image,L"\\DnsPilot.exe")&&!wcscmp(p.task,L"Pilot-S-1-5-21-111-222-333-1001"));
    CHECK(PpWritePayload(&p)&&p.count==6&&writes==1&&flushed==1&&!deletes);
    int count=step;Clean(&p);
    for(int fail=1;fail<=count;fail++){
        Reset();memset(&p,0,sizeof(p));failStep=fail;
        BOOL ok=PpPaths(&p,TRUE);if(ok)ok=PpWritePayload(&p);
        CHECK(!ok);Clean(&p);
    }
    Reset();memset(&p,0,sizeof(p));CHECK(PpPaths(&p,FALSE)&&!creates&&!writes);Clean(&p);
    Reset();existing=TRUE;memset(&p,0,sizeof(p));CHECK(PpPaths(&p,TRUE)&&PpWritePayload(&p)&&!writes&&!deletes);Clean(&p);
    Reset();existing=TRUE;bytesMatch=FALSE;memset(&p,0,sizeof(p));CHECK(PpPaths(&p,TRUE)&&!PpWritePayload(&p)&&!writes&&!deletes);Clean(&p);
    Reset();shortWrite=TRUE;memset(&p,0,sizeof(p));CHECK(PpPaths(&p,TRUE)&&!PpWritePayload(&p)&&writes==1&&deletes==1&&!flushed);Clean(&p);
    Reset();unsafeDirectory=TRUE;memset(&p,0,sizeof(p));CHECK(!PpPaths(&p,TRUE)&&!writes);Clean(&p);
    Reset();unsafeFile=TRUE;memset(&p,0,sizeof(p));CHECK(PpPaths(&p,TRUE)&&!PpWritePayload(&p)&&deletes==1&&!writes);Clean(&p);
    const wchar_t *bad[]={L"C:\\",L"relative",L"\\\\server\\share",L"C:/Program Files",
        L"C:\\This directory is deliberately far longer than the accepted sixty character base length"};
    for(size_t i=0;i<sizeof(bad)/sizeof(bad[0]);i++){
        Reset();programFiles=bad[i];memset(&p,0,sizeof(p));CHECK(!PpPaths(&p,TRUE)&&!creates&&!writes);Clean(&p);
    }
    Reset();programFiles=L"C:\\Protected\\Applications";memset(&p,0,sizeof(p));CHECK(PpPaths(&p,FALSE)&&p.count==6);
    CHECK(!wcscmp(paths[2],L"C:\\Protected")&&!wcscmp(paths[3],programFiles));Clean(&p);
    Reset();memset(&p,0,sizeof(p));p.count=PP_MAX_LOCKS;
    CHECK(!PpLockDirectory(&p,L"C:\\ignored",TRUE,FALSE)&&!opens&&!creates);p.count=0;Clean(&p);
    Reset();memset(&p,0,sizeof(p));p.count=PP_MAX_LOCKS;
    CHECK(!PpLockPayload(&p,L"C:\\ignored")&&!opens);p.count=0;Clean(&p);
    puts("PASS protected Pilot production path/storage/pinning policies");return 0;
}
