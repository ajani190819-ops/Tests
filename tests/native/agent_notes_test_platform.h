/* Synthetic Win32/WinHTTP boundary for the ACTUAL Notes storage, transport,
   delivery, composer, worker and single-instance functions. This is not a
   second implementation of their policy. No real files/network/desktop I/O. */
#ifndef AGENT_NOTES_TEST_PLATFORM_H
#define AGENT_NOTES_TEST_PLATFORM_H
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <wchar.h>

typedef uint32_t DWORD;
typedef int32_t LONG;
typedef uint64_t ULONGLONG;
typedef uintptr_t WPARAM;
typedef intptr_t LPARAM;
typedef uintptr_t DWORD_PTR;
typedef intptr_t INT_PTR;
typedef int BOOL;
typedef void *HANDLE;
typedef void *HWND;
typedef void *LPVOID;
typedef unsigned short INTERNET_PORT;
#define WINAPI
#define TRUE 1
#define FALSE 0
#define MAX_PATH 260
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define INVALID_FILE_ATTRIBUTES 0xffffffffu
#define FILE_ATTRIBUTE_DIRECTORY 0x10u
#define FILE_ATTRIBUTE_NORMAL 0x80u
#define GENERIC_READ 1u
#define GENERIC_WRITE 2u
#define FILE_SHARE_READ 1u
#define CREATE_ALWAYS 2u
#define CREATE_NEW 1u
#define OPEN_EXISTING 3u
#define MOVEFILE_REPLACE_EXISTING 1u
#define MOVEFILE_WRITE_THROUGH 8u
#define CP_UTF8 65001u
#define MB_ERR_INVALID_CHARS 8u
#define WC_ERR_INVALID_CHARS 0x80u
#define BCRYPT_USE_SYSTEM_PREFERRED_RNG 2u
#define WAIT_OBJECT_0 0u
#define WAIT_TIMEOUT 258u
#define ERROR_ALREADY_EXISTS 183u
#define ERROR_FILE_NOT_FOUND 2u
#define EVENT_MODIFY_STATE 2u
#define WM_NOTES_STATUS 0x801eu
#define WM_COMMAND 0x111u
#define WM_NULL 0u
#define ID_TRAY_OPEN 201
#define SMTO_ABORTIFHUNG 2u
#define SMTO_BLOCK 1u
#define MB_OK 0u
#define MB_ICONERROR 16u
#define MB_ICONINFORMATION 64u
#define SW_SHOWNORMAL 1
#define MUTEX_NAME L"Local\\Tests_AgentNotes_SingleInstance_v1"
#define SHOW_EVENT L"Local\\Tests_AgentNotes_Show_v1"
#define APP_TITLE_W L"Agent Notes"
#define NOTES_FALLBACK_URL L"https://docs.google.com/document/d/1XRzQ4yhq2slvH1E2r2t9c7uK-vGcI1EBAxQOmSZArN8/edit"
#define HIST_MAX 20
#define COL_TXT 1
#define COL_MUTED 2
#define HINT_TEXT L"placeholder"
#define ZeroMemory(p,n) memset((p),0,(n))
#define MAKEWPARAM(lo,hi) ((WPARAM)((unsigned)(lo)|((unsigned)(hi)<<16)))

static const char *scenario = "arguments";
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "Notes reliability %s line %d: %s\n", scenario, __LINE__, #c); exit(1); } } while (0)
static int phaseWorker;
static DWORD lastError;
static ULONGLONG tick = 1000;
static unsigned creates, writes, flushes, moves, deletes, posts, getCalls, postCalls, notifications;
static unsigned discoveryCalls, healthCalls, statusCalls, receiptCalls;
static unsigned windowsInvalidated, shownAlerts, configWrites, relayWrites, tips, focusCalls;
static int failAllocation;
static void *NotesTestMalloc(size_t n) { if (failAllocation) return NULL; return malloc(n); }
static void *NotesTestCalloc(size_t n, size_t sz) { if (failAllocation) return NULL; return calloc(n, sz); }
#define malloc NotesTestMalloc
#define calloc NotesTestCalloc

static int _snwprintf(wchar_t *out, size_t cap, const wchar_t *format, ...) {
    /* Windows' legacy wide printf treats %s as wide and %hs as narrow. */
    wchar_t portable[1024]; size_t used=0;
    for(size_t i=0;format[i];i++){
        CHECK(used+4<1024);
        if(format[i]==L'%'&&format[i+1]==L's'){
            portable[used++]=L'%';portable[used++]=L'l';portable[used++]=L's';i++;
        }else if(format[i]==L'%'&&format[i+1]==L'h'&&format[i+2]==L's'){
            portable[used++]=L'%';portable[used++]=L's';i+=2;
        }else portable[used++]=format[i];
    }
    portable[used]=0;
    va_list args; va_start(args, format); int n = vswprintf(out, cap, portable, args); va_end(args); return n;
}
#define _snprintf snprintf

static ULONGLONG GetTickCount64(void) { return tick; }
static DWORD GetTickCount(void) { return (DWORD)tick; }
static DWORD GetCurrentProcessId(void) { return 12345; }
static LONG InterlockedIncrement(LONG *p) { return ++*p; }
static DWORD GetLastError(void) { return lastError; }
static int BCryptGenRandom(void *a, unsigned char *bytes, DWORD length, DWORD flags) {
    CHECK(!a && flags == BCRYPT_USE_SYSTEM_PREFERRED_RNG); memset(bytes, 0x72, length); return 0;
}

typedef struct { wchar_t cFileName[MAX_PATH]; DWORD dwFileAttributes; } WIN32_FIND_DATAW;
typedef struct { unsigned short wYear,wMonth,wDayOfWeek,wDay,wHour,wMinute,wSecond,wMilliseconds; } SYSTEMTIME;
static void GetLocalTime(SYSTEMTIME *st) { memset(st,0,sizeof(*st));st->wYear=2026;st->wMonth=11;st->wDay=16;st->wHour=20;st->wMinute=31; }

enum Fault { F_NONE, F_CREATE, F_WRITE, F_SHORT_WRITE, F_FLUSH, F_CLOSE, F_MOVE, F_READ, F_SHORT_READ, F_DELETE };
static enum Fault fault;
static wchar_t faultPath[512];
static int faultRemaining;
static void setFault(enum Fault f, const wchar_t *path, int count) {
    fault=f;faultRemaining=count;wcsncpy(faultPath,path?path:L"",511);faultPath[511]=0;
}
static int faultAt(enum Fault f, const wchar_t *path) {
    if(fault!=f || !faultRemaining || (faultPath[0] && !wcsstr(path,faultPath)))return 0;
    if(faultRemaining>0)faultRemaining--;
    return 1;
}

#define FILES 1024
#define HANDLES 4096
typedef struct {int exists,dir,durable;wchar_t path[512];unsigned char *bytes;DWORD size;} FakeFile;
typedef struct {
    int kind,closed,index,position;
    int found[FILES],count,cursor;
    int signaled,exited;
    DWORD (WINAPI *entry)(LPVOID);
    LPVOID parameter;
} FakeHandle;
static FakeFile files[FILES];
static FakeHandle handles[HANDLES];
static int handleCount, openFiles, searches;
static FakeHandle *newHandle(int kind) {
    CHECK(handleCount<HANDLES);FakeHandle *h=&handles[handleCount++];memset(h,0,sizeof(*h));h->kind=kind;return h;
}
static int fileIndex(const wchar_t *path) {
    for(int i=0;i<FILES;i++)if(files[i].exists && !wcscmp(files[i].path,path))return i;
    return -1;
}
static int addFile(const wchar_t *path,const void *bytes,DWORD length,int dir,int durable) {
    int i=fileIndex(path);
    if(i<0)for(i=0;i<FILES && files[i].exists;i++);
    CHECK(i<FILES);free(files[i].bytes);memset(&files[i],0,sizeof(files[i]));
    files[i].exists=1;files[i].dir=dir;files[i].durable=durable;
    CHECK(wcslen(path)<512);wcscpy(files[i].path,path);
    if(length){files[i].bytes=malloc(length);CHECK(files[i].bytes);memcpy(files[i].bytes,bytes,length);}
    files[i].size=length;return i;
}
static DWORD GetFileAttributesW(const wchar_t *path) {
    int i=fileIndex(path);if(i<0){lastError=ERROR_FILE_NOT_FOUND;return INVALID_FILE_ATTRIBUTES;}return files[i].dir?FILE_ATTRIBUTE_DIRECTORY:FILE_ATTRIBUTE_NORMAL;
}
static BOOL CreateDirectoryW(const wchar_t *path,void *sa) {
    CHECK(!sa);int i=fileIndex(path);
    if(i>=0){lastError=ERROR_ALREADY_EXISTS;return 0;}
    if(faultAt(F_CREATE,path))return 0;
    addFile(path,NULL,0,1,1);return 1;
}
static HANDLE CreateFileW(const wchar_t *path,DWORD access,DWORD share,void *sa,DWORD action,DWORD attrs,HANDLE templateFile) {
    (void)share;CHECK(!sa&&!templateFile&&attrs==FILE_ATTRIBUTE_NORMAL);
    creates++;if(access==GENERIC_WRITE && faultAt(F_CREATE,path))return INVALID_HANDLE_VALUE;
    int i=fileIndex(path);
    if(action==CREATE_NEW && i>=0)return INVALID_HANDLE_VALUE;
    if(action==OPEN_EXISTING && (i<0||files[i].dir))return INVALID_HANDLE_VALUE;
    if(action==CREATE_ALWAYS||action==CREATE_NEW)i=addFile(path,NULL,0,0,0);
    CHECK(i>=0 && (access==GENERIC_READ||access==GENERIC_WRITE));
    FakeHandle *h=newHandle(1);h->index=i;openFiles++;return h;
}
static DWORD GetFileSize(HANDLE handle,DWORD *high) {
    FakeHandle *h=handle;CHECK(h&&h->kind==1&&!h->closed&&!high);return files[h->index].size;
}
static BOOL WriteFile(HANDLE handle,const void *bytes,DWORD length,DWORD *wrote,void *overlap) {
    FakeHandle *h=handle;CHECK(h&&h->kind==1&&!h->closed&&!overlap);FakeFile *f=&files[h->index];
    writes++;*wrote=0;if(faultAt(F_WRITE,f->path))return 0;
    DWORD actual=faultAt(F_SHORT_WRITE,f->path)&&length?length-1:length;
    free(f->bytes);f->bytes=actual?malloc(actual):NULL;CHECK(!actual||f->bytes);
    if(actual)memcpy(f->bytes,bytes,actual);
    f->size=actual;f->durable=0;*wrote=actual;return 1;
}
static BOOL ReadFile(HANDLE handle,void *bytes,DWORD length,DWORD *read,void *overlap) {
    FakeHandle *h=handle;CHECK(h&&h->kind==1&&!h->closed&&!overlap);FakeFile *f=&files[h->index];
    *read=0;if(faultAt(F_READ,f->path))return 0;
    if(length>f->size)length=f->size;
    if(faultAt(F_SHORT_READ,f->path)&&length)length--;
    if(length)memcpy(bytes,f->bytes,length);
    *read=length;return 1;
}
static BOOL FlushFileBuffers(HANDLE handle) {
    FakeHandle *h=handle;CHECK(h&&h->kind==1&&!h->closed);flushes++;
    if(faultAt(F_FLUSH,files[h->index].path))return 0;
    files[h->index].durable=1;return 1;
}
static BOOL CloseHandle(HANDLE handle) {
    FakeHandle *h=handle;CHECK(h&&h!=INVALID_HANDLE_VALUE&&!h->closed);h->closed=1;
    if(h->kind==1){openFiles--;return !faultAt(F_CLOSE,files[h->index].path);}
    if(h->kind==2){searches--;return 1;}
    if(h->kind==3)CHECK(h->exited);
    return 1;
}
static BOOL MoveFileExW(const wchar_t *from,const wchar_t *to,DWORD flags) {
    moves++;CHECK(flags&MOVEFILE_WRITE_THROUGH);if(faultAt(F_MOVE,to))return 0;
    int i=fileIndex(from),old=fileIndex(to);CHECK(i>=0);
    if(old>=0 && !(flags&MOVEFILE_REPLACE_EXISTING))return 0;
    if(old>=0 && old!=i){free(files[old].bytes);memset(&files[old],0,sizeof(files[old]));}
    wcscpy(files[i].path,to);return 1;
}
static BOOL DeleteFileW(const wchar_t *path) {
    deletes++;if(faultAt(F_DELETE,path))return 0;
    int i=fileIndex(path);if(i<0||files[i].dir)return 0;
    free(files[i].bytes);memset(&files[i],0,sizeof(files[i]));return 1;
}
static void findData(FakeHandle *h,WIN32_FIND_DATAW *fd) {
    FakeFile *f=&files[h->found[h->cursor]];const wchar_t *name=wcsrchr(f->path,L'\\');
    wcscpy(fd->cFileName,name?name+1:f->path);fd->dwFileAttributes=f->dir?FILE_ATTRIBUTE_DIRECTORY:FILE_ATTRIBUTE_NORMAL;
}
static HANDLE FindFirstFileW(const wchar_t *pattern,WIN32_FIND_DATAW *fd) {
    CHECK(wcslen(pattern)>5&&!wcscmp(pattern+wcslen(pattern)-5,L"*.txt"));
    size_t prefix=wcslen(pattern)-5;FakeHandle *h=newHandle(2);
    for(int i=0;i<FILES;i++){
        if(!files[i].exists||wcsncmp(files[i].path,pattern,prefix))continue;
        const wchar_t *tail=files[i].path+prefix;size_t n=wcslen(tail);
        if(n>=4&&!wcschr(tail,L'\\')&&!wcscmp(tail+n-4,L".txt"))h->found[h->count++]=i;
    }
    if(!h->count){h->closed=1;return INVALID_HANDLE_VALUE;}
    searches++;findData(h,fd);return h;
}
static BOOL FindNextFileW(HANDLE handle,WIN32_FIND_DATAW *fd) {
    FakeHandle *h=handle;CHECK(h&&h->kind==2&&!h->closed);
    while(++h->cursor<h->count){if(files[h->found[h->cursor]].exists){findData(h,fd);return 1;}}
    return 0;
}
static BOOL FindClose(HANDLE h) {return CloseHandle(h);}

/* Strict UTF-8 conversion at the API seam, including deliberately invalid
   old queue files. Windows' UTF-16 pair handling is separately cross-built. */
static int WideCharToMultiByte(unsigned cp,DWORD flags,const wchar_t *in,int count,char *out,int cap,void *a,void *b) {
    CHECK(cp==CP_UTF8&&!a&&!b&&(flags==0||flags==WC_ERR_INVALID_CHARS));
    int used=0,limit=count<0?(int)wcslen(in)+1:count;
    for(int i=0;i<limit;i++){
        uint32_t c=(uint32_t)in[i];
        if(c>=0xd800&&c<=0xdbff){if(i+1>=limit||in[i+1]<0xdc00||in[i+1]>0xdfff)return 0;c=0x10000+((c-0xd800)<<10)+(in[++i]-0xdc00);}
        if((c>=0xdc00&&c<=0xdfff)||c>0x10ffff)return 0;
        unsigned char bytes[4];int n;
        if(c<0x80){bytes[0]=(unsigned char)c;n=1;}
        else if(c<0x800){bytes[0]=(unsigned char)(0xc0|(c>>6));bytes[1]=(unsigned char)(0x80|(c&63));n=2;}
        else if(c<0x10000){bytes[0]=(unsigned char)(0xe0|(c>>12));bytes[1]=(unsigned char)(0x80|((c>>6)&63));bytes[2]=(unsigned char)(0x80|(c&63));n=3;}
        else{bytes[0]=(unsigned char)(0xf0|(c>>18));bytes[1]=(unsigned char)(0x80|((c>>12)&63));bytes[2]=(unsigned char)(0x80|((c>>6)&63));bytes[3]=(unsigned char)(0x80|(c&63));n=4;}
        if(out){if(used+n>cap)return 0;memcpy(out+used,bytes,(size_t)n);}used+=n;
    }
    return used;
}
static int MultiByteToWideChar(unsigned cp,DWORD flags,const char *in,int count,wchar_t *out,int cap) {
    CHECK(cp==CP_UTF8&&(flags==0||flags==MB_ERR_INVALID_CHARS));
    int used=0,limit=count<0?(int)strlen(in)+1:count;
    for(int i=0;i<limit;){
        unsigned char first=(unsigned char)in[i++];uint32_t c;int tail;uint32_t min;
        if(first<0x80){c=first;tail=0;min=0;}
        else if(first>=0xc2&&first<=0xdf){c=first&31;tail=1;min=0x80;}
        else if(first>=0xe0&&first<=0xef){c=first&15;tail=2;min=0x800;}
        else if(first>=0xf0&&first<=0xf4){c=first&7;tail=3;min=0x10000;}
        else return 0;
        if(i+tail>limit)return 0;
        for(int j=0;j<tail;j++){unsigned char v=(unsigned char)in[i++];if((v&0xc0)!=0x80)return 0;c=(c<<6)|(v&63);}
        if(c<min||c>0x10ffff||(c>=0xd800&&c<=0xdfff))return 0;
        if(out){if(used>=cap)return 0;out[used]=(wchar_t)c;}used++;
    }
    return used;
}

static wchar_t localAppData[300]=L"C:\\Users\\Synthetic\\AppData\\Local";
static wchar_t selectedBranch[64]=L"arena/synthetic-tests";
static wchar_t configuredLink[256]=L"https://old.e2b.app";
static int configuredSound;
static wchar_t configuredWait[80];
static DWORD GetEnvironmentVariableW(const wchar_t *key,wchar_t *out,DWORD cap) {
    CHECK(!wcscmp(key,L"LOCALAPPDATA"));size_t n=wcslen(localAppData);
    if(!n)return 0;if(n>=cap)return (DWORD)n+1;wcscpy(out,localAppData);return (DWORD)n;
}
static DWORD GetPrivateProfileStringW(const wchar_t *section,const wchar_t *key,const wchar_t *fallback,wchar_t *out,DWORD cap,const wchar_t *path) {
    const wchar_t *value=fallback;wchar_t expected[512];
    CHECK(!phaseWorker);
    if(!wcscmp(key,L"Branch")){
        _snwprintf(expected,512,L"%ls\\ProjectHub\\config.ini",localAppData);
        CHECK(!wcscmp(section,L"Update")&&!wcscmp(path,expected));value=selectedBranch;
    }else{
        _snwprintf(expected,512,L"%ls\\AgentNotes\\config.ini",localAppData);
        CHECK(!wcscmp(section,L"AgentNotes")&&!wcscmp(path,expected));
        if(!wcscmp(key,L"Link"))value=configuredLink;
        else if(!wcscmp(key,L"SeenWait"))value=configuredWait;
    }
    wcsncpy(out,value,cap-1);out[cap-1]=0;return (DWORD)wcslen(out);
}
static unsigned GetPrivateProfileIntW(const wchar_t *s,const wchar_t *k,int fallback,const wchar_t *p) {
    (void)s;(void)k;(void)fallback;(void)p;CHECK(!phaseWorker);return (unsigned)configuredSound;
}
static BOOL WritePrivateProfileStringW(const wchar_t *s,const wchar_t *k,const wchar_t *value,const wchar_t *path) {
    (void)s;CHECK(!phaseWorker&&path[0]);configWrites++;
    if(!wcscmp(k,L"Link"))wcscpy(configuredLink,value);
    else if(!wcscmp(k,L"WaitSound"))configuredSound=!wcscmp(value,L"1");
    else if(!wcscmp(k,L"SeenWait"))wcscpy(configuredWait,value);
    return 1;
}

static HWND g_hwnd=(HWND)(intptr_t)1,g_hNote=(HWND)(intptr_t)2;
static wchar_t g_deviceKey[80];
static wchar_t g_link[256],g_cfgDir[MAX_PATH],g_cfgPath[MAX_PATH],g_histPath[MAX_PATH],g_outboxDir[MAX_PATH],g_receiptDir[MAX_PATH];
static wchar_t g_status[256],g_seenWait[80],g_activeWait[80];
static int g_storageReady,g_sessionOnline,g_lastOk=-1,g_sending,g_noteHint,g_quitting,g_waitSound;
static HANDLE g_showEvent;
#define NOTES_TEST_EDITOR_CAP 66000
static wchar_t editor[NOTES_TEST_EDITOR_CAP];
static int editorColor;
static int GetWindowTextLengthW(HWND h){CHECK(!phaseWorker&&h==g_hNote);return (int)wcslen(editor);}
static int GetWindowTextW(HWND h,wchar_t *out,int cap){CHECK(!phaseWorker&&h==g_hNote);wcsncpy(out,editor,(size_t)cap-1);out[cap-1]=0;return (int)wcslen(out);}
static BOOL SetWindowTextW(HWND h,const wchar_t *value){CHECK(!phaseWorker&&h==g_hNote);CHECK(wcslen(value)<66000);wcscpy(editor,value);return 1;}
static void RichTextColor(HWND h,int color){CHECK(!phaseWorker&&h==g_hNote);editorColor=color;}
static HWND SetFocus(HWND h){CHECK(!phaseWorker&&h==g_hNote);focusCalls++;return h;}
static BOOL InvalidateRect(HWND h,void *r,BOOL erase){(void)erase;CHECK(!phaseWorker&&h==g_hwnd&&!r);windowsInvalidated++;return 1;}
static void ShowAgentWaitingAlert(void){CHECK(!phaseWorker);shownAlerts++;}
static wchar_t lastRelay[80];
static void PublishHubWaitRelay(const wchar_t *id){CHECK(!phaseWorker);wcscpy(lastRelay,id);relayWrites++;}
static void UpdateAgentNotesTrayTip(void){CHECK(!phaseWorker);tips++;}
static int browserFails;
static void *ShellExecuteW(HWND h,const wchar_t *verb,const wchar_t *url,void *args,void *dir,int show){
    CHECK(!phaseWorker&&h==g_hwnd&&!wcscmp(verb,L"open")&&!wcscmp(url,NOTES_FALLBACK_URL)&&!args&&!dir&&show==SW_SHOWNORMAL);
    return (void *)(intptr_t)(browserFails?31:33);
}

static FakeHandle *threadHandle;
static int failThread,failEvent,mutexExists,failMutex,hasOtherWindow=1,otherResponds=1;
static unsigned threadStarts,foregroundGrants,windowNudges,dialogs;
static HANDLE CreateThread(void *sa,size_t stack,DWORD (WINAPI *entry)(LPVOID),LPVOID parameter,DWORD flags,void *tid){
    CHECK(!phaseWorker&&!sa&&!stack&&!flags&&!tid);if(failThread)return NULL;
    CHECK(!threadHandle||threadHandle->closed);threadHandle=newHandle(3);threadHandle->entry=entry;threadHandle->parameter=parameter;threadStarts++;return threadHandle;
}
static DWORD WaitForSingleObject(HANDLE handle,DWORD timeout){
    CHECK(handle&&timeout==0);FakeHandle *h=handle;CHECK(!h->closed);
    if(h->kind==3)return h->exited?WAIT_OBJECT_0:WAIT_TIMEOUT;
    CHECK(h->kind==4||h->kind==5);return h->signaled?WAIT_OBJECT_0:WAIT_TIMEOUT;
}
static HANDLE CreateEventW(void *sa,BOOL manual,BOOL initial,const wchar_t *name){
    (void)manual;CHECK(!phaseWorker&&!sa&&!initial);if(failEvent)return NULL;
    FakeHandle *h=newHandle(4);if(name)CHECK(!wcscmp(name,SHOW_EVENT));return h;
}
static BOOL SetEvent(HANDLE handle){FakeHandle *h=handle;CHECK(h&&h->kind==4&&!h->closed);h->signaled=1;return 1;}
static HANDLE OpenEventW(DWORD access,BOOL inherit,const wchar_t *name){
    CHECK(!phaseWorker&&access==EVENT_MODIFY_STATE&&!inherit&&!wcscmp(name,SHOW_EVENT));return newHandle(4);
}
static HANDLE CreateMutexW(void *sa,BOOL owner,const wchar_t *name){
    CHECK(!phaseWorker&&!sa&&owner&&!wcscmp(name,MUTEX_NAME));lastError=mutexExists?ERROR_ALREADY_EXISTS:0;
    return failMutex?NULL:newHandle(5);
}
static HWND FindWindowW(const wchar_t *name,const wchar_t *title){CHECK(!phaseWorker&&!wcscmp(name,L"AgentNotesWnd")&&!title);return hasOtherWindow?(HWND)(intptr_t)9:NULL;}
static DWORD GetWindowThreadProcessId(HWND h,DWORD *pid){CHECK(!phaseWorker&&h==(HWND)(intptr_t)9);*pid=77;return 88;}
static BOOL AllowSetForegroundWindow(DWORD pid){CHECK(!phaseWorker&&pid==77);foregroundGrants++;return 1;}
static BOOL SendMessageTimeoutW(HWND h,unsigned msg,WPARAM wp,LPARAM lp,unsigned flags,unsigned timeout,DWORD_PTR *reply){
    CHECK(!phaseWorker&&h==(HWND)(intptr_t)9&&msg==WM_NULL&&!wp&&!lp&&flags==(SMTO_ABORTIFHUNG|SMTO_BLOCK)&&timeout==400&&reply);return otherResponds;
}
static int MessageBoxW(HWND h,const wchar_t *text,const wchar_t *title,unsigned flags){(void)flags;CHECK(!phaseWorker&&!h&&text[0]&&!wcscmp(title,APP_TITLE_W));dialogs++;return 1;}
static BOOL PostMessageW(HWND h,unsigned message,WPARAM wp,LPARAM lp){
    if(message==WM_NOTES_STATUS){CHECK(phaseWorker&&h==g_hwnd&&!wp&&!lp);notifications++;return 0; /* exercise lost wake-up */}
    CHECK(!phaseWorker&&h==(HWND)(intptr_t)9&&message==WM_COMMAND&&wp==ID_TRAY_OPEN&&!lp);windowNudges++;return 1;
}

/* Actual transport talks to this deterministic receiver. Stable keys retain
   a single saved body/receipt even after a failed reply or local write. */
#define WINHTTP_ACCESS_TYPE_DEFAULT_PROXY 0
#define WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY 4
#define WINHTTP_NO_PROXY_NAME NULL
#define WINHTTP_NO_PROXY_BYPASS NULL
#define WINHTTP_NO_REFERER NULL
#define WINHTTP_DEFAULT_ACCEPT_TYPES NULL
#define WINHTTP_FLAG_SECURE 0x800000u
#define INTERNET_SCHEME_HTTPS 2
#define WINHTTP_HEADER_NAME_BY_INDEX NULL
#define WINHTTP_NO_HEADER_INDEX NULL
#define WINHTTP_QUERY_STATUS_CODE 19u
#define WINHTTP_QUERY_FLAG_NUMBER 0x20000000u
#define WINHTTP_OPTION_REDIRECT_POLICY 88u
#define WINHTTP_OPTION_REDIRECT_POLICY_NEVER 0u
typedef struct {DWORD dwStructSize;wchar_t *lpszHostName;DWORD dwHostNameLength;wchar_t *lpszUrlPath;DWORD dwUrlPathLength;INTERNET_PORT nPort;int nScheme;} URL_COMPONENTS;
typedef struct {wchar_t key[80];char *body;DWORD length;char receipt[80];int read;} RemoteNote;
static RemoteNote remoteNotes[256];static int remoteCount;
typedef struct {int kind,closed;wchar_t host[128],path[384],method[8];unsigned code;char reply[1024];size_t length,offset;} FakeHttp;
typedef FakeHttp *HINTERNET;
static FakeHttp http[4096];static unsigned httpCount,httpOpen;
static int failOpen,failTimeouts,failConnect,failRequest;
static int failSend,failReceive,failQuery,failRead,failRedirect,forcedPostCode,appendNulTail;
static int forcedDiscoveryCode,forcedHealthCode,forcedStatusCode;
static unsigned transportError=12029;
static wchar_t failHttpPath[384];
static int readChunk=7,readFailAfter=-1;
static ULONGLONG requestAdvance;
static char postReplyOverride[1024],statusReply[256]="{\"waiting\":false,\"wait_id\":\"\"}",healthReply[64]="ok";
static char discoveryReply[512]="https://live.e2b.app\n";
static wchar_t lastPostKey[80];
static wchar_t lastUrl[384];
static unsigned deviceHeaders,redirectBlocks;
static wchar_t lastDeviceHeader[128],lastRequestPath[384];
static BOOL transportFailed(void){lastError=transportError;return FALSE;}
static HINTERNET newHttp(int kind){CHECK(httpCount<4096);HINTERNET h=&http[httpCount++];memset(h,0,sizeof(*h));h->kind=kind;httpOpen++;return h;}
static BOOL WinHttpCrackUrl(const wchar_t *url,DWORD length,DWORD flags,URL_COMPONENTS *uc){
    CHECK(phaseWorker&&!length&&!flags&&uc->dwStructSize==sizeof(*uc));
    const wchar_t *host=wcsstr(url,L"://");if(!host){lastError=12005;return 0;}host+=3;const wchar_t *slash=wcschr(host,L'/');
    size_t n=slash?(size_t)(slash-host):wcslen(host);if(!n||n>=uc->dwHostNameLength){lastError=12005;return 0;}
    wcsncpy(uc->lpszHostName,host,n);uc->lpszHostName[n]=0;
    /* WinHTTP retains query text in UrlPath when ExtraInfoLength is zero. */
    const wchar_t *path=slash?slash:L"/";if(wcslen(path)>=uc->dwUrlPathLength){lastError=12005;return 0;}
    wcscpy(uc->lpszUrlPath,path);uc->nScheme=!wcsncmp(url,L"https://",8)?INTERNET_SCHEME_HTTPS:1;uc->nPort=uc->nScheme==INTERNET_SCHEME_HTTPS?443:80;
    wcscpy(lastUrl,url);return 1;
}
static HINTERNET WinHttpOpen(const wchar_t *agent,DWORD access,void *proxy,void *bypass,DWORD flags){
    CHECK(phaseWorker&&agent[0]&&access==WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY&&!proxy&&!bypass&&!flags);
    if(failOpen){transportFailed();return NULL;}return newHttp(1);
}
static BOOL WinHttpSetTimeouts(HINTERNET h,int resolve,int connect,int send,int receive){
    CHECK(h&&resolve==4000&&connect==4000&&send==6000&&receive==6000);
    return failTimeouts?transportFailed():TRUE;
}
static HINTERNET WinHttpConnect(HINTERNET s,const wchar_t *host,INTERNET_PORT port,DWORD reserved){
    CHECK(s&&!s->closed&&s->kind==1&&port&&!reserved);if(failConnect){transportFailed();return NULL;}
    HINTERNET h=newHttp(2);wcscpy(h->host,host);return h;
}
static HINTERNET WinHttpOpenRequest(HINTERNET c,const wchar_t *method,const wchar_t *path,void *version,void *ref,void *accept,DWORD flags){
    CHECK(c&&!c->closed&&c->kind==2&&!version&&!ref&&!accept&&(flags==0||flags==WINHTTP_FLAG_SECURE));
    if(failRequest){transportFailed();return NULL;}
    HINTERNET h=newHttp(3);wcscpy(h->host,c->host);wcscpy(h->path,path);wcscpy(h->method,method);return h;
}
static BOOL WinHttpSetOption(HINTERNET h,DWORD option,void *value,DWORD sz){
    CHECK(h&&!h->closed&&option==WINHTTP_OPTION_REDIRECT_POLICY&&sz==sizeof(DWORD)&&*(DWORD*)value==WINHTTP_OPTION_REDIRECT_POLICY_NEVER);
    redirectBlocks++;return failRedirect?transportFailed():TRUE;
}
static BOOL WinHttpSendRequest(HINTERNET h,const wchar_t *headers,DWORD headerLength,LPVOID body,DWORD length,DWORD total,uintptr_t context){
    CHECK(phaseWorker&&h&&!h->closed&&h->kind==3&&!context);tick+=requestAdvance;h->code=200;
    wcscpy(lastRequestPath,h->path);lastDeviceHeader[0]=0;
    const wchar_t *device=headers?wcsstr(headers,L"X-Agent-Device-Key: "):NULL;
    if(device){deviceHeaders++;wcscpy(lastDeviceHeader,device+20);CHECK(!wcscmp(h->host,L"ckwxwjorkqlrkiwmfkcp.supabase.co"));if(!wcscmp(h->method,L"POST"))CHECK(!wcscmp(h->path,L"/functions/v1/agent-notes/note"));}
    const wchar_t *route=h->path;
    const wchar_t *mount=L"/functions/v1/agent-notes";
    if(!wcsncmp(route,mount,wcslen(mount)))route+=wcslen(mount);
    if(!wcscmp(h->method,L"POST")){
        postCalls++;CHECK(headers&&headerLength==(DWORD)-1L&&length==total&&body&&length<=64000);
        const wchar_t *keyStart=wcsstr(headers,L"X-Agent-Note-Key: ");CHECK(keyStart);keyStart+=18;
        wchar_t key[80];size_t keyLength=wcscspn(keyStart,L"\r\n");CHECK(keyLength<80);wcsncpy(key,keyStart,keyLength);key[keyLength]=0;wcscpy(lastPostKey,key);
        if(failSend&&(!failHttpPath[0]||wcsstr(h->path,failHttpPath)))return transportFailed();
        if(forcedPostCode){h->code=(unsigned)forcedPostCode;strcpy(h->reply,"{\"error\":\"synthetic rejection\"}");}
        else{
            int i;for(i=0;i<remoteCount;i++)if(!wcscmp(remoteNotes[i].key,key))break;
            if(i==remoteCount){CHECK(remoteCount<256);RemoteNote *n=&remoteNotes[remoteCount++];wcscpy(n->key,key);n->body=malloc(length);CHECK(n->body);memcpy(n->body,body,length);n->length=length;snprintf(n->receipt,sizeof(n->receipt),"r_%020d",i+1);posts++;}
            snprintf(h->reply,sizeof(h->reply),"{\"receipt_id\":\"%s\",\"state\":\"saved\"}",remoteNotes[i].receipt);
            if(postReplyOverride[0])strcpy(h->reply,postReplyOverride);
        }
    }else{
        getCalls++;CHECK(((!headers&&!headerLength)||(device&&headerLength==(DWORD)-1L))&&!body&&!length&&!total);
        if(failSend&&(!failHttpPath[0]||wcsstr(h->path,failHttpPath)))return transportFailed();
        if(!wcscmp(route,L"/health")){healthCalls++;strcpy(h->reply,healthReply);if(forcedHealthCode)h->code=(unsigned)forcedHealthCode;}
        else if(!wcscmp(route,L"/status")){statusCalls++;strcpy(h->reply,statusReply);if(forcedStatusCode)h->code=(unsigned)forcedStatusCode;}
        else if(!wcsncmp(route,L"/receipt/",9)){
            receiptCalls++;
            char id[80];CHECK(WideCharToMultiByte(CP_UTF8,0,route+9,-1,id,sizeof(id),NULL,NULL)>0);
            int i;for(i=0;i<remoteCount;i++)if(!strcmp(remoteNotes[i].receipt,id))break;
            if(i==remoteCount){h->code=404;strcpy(h->reply,"{\"error\":\"not found\"}");}
            else snprintf(h->reply,sizeof(h->reply),"{\"receipt_id\":\"%s\",\"state\":\"%s\",\"read_at\":null}",id,remoteNotes[i].read?"read":"saved");
        }else if(wcsstr(h->path,L".agent/AGENT_LINK.txt")){discoveryCalls++;strcpy(h->reply,discoveryReply);if(forcedDiscoveryCode)h->code=(unsigned)forcedDiscoveryCode;}
        else{h->code=404;strcpy(h->reply,"{\"error\":\"not found\"}");}
    }
    h->length=strlen(h->reply);
    if(appendNulTail&&!wcscmp(h->method,L"POST")){memcpy(h->reply+h->length,"\0tail",5);h->length+=5;}
    return 1;
}
static BOOL WinHttpReceiveResponse(HINTERNET h,void *reserved){CHECK(h&&!h->closed&&!reserved);return failReceive?transportFailed():TRUE;}
static BOOL WinHttpQueryHeaders(HINTERNET h,DWORD query,void *name,void *out,DWORD *sz,void *index){
    CHECK(h&&!h->closed&&query==(WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER)&&!name&&*sz==sizeof(DWORD)&&!index);
    if(failQuery)return transportFailed();*(DWORD*)out=h->code;return 1;
}
static BOOL WinHttpReadData(HINTERNET h,void *out,DWORD cap,DWORD *read){
    CHECK(phaseWorker&&h&&!h->closed&&cap);*read=0;
    if(failRead||(readFailAfter>=0&&h->offset>=(size_t)readFailAfter))return transportFailed();
    size_t n=h->length-h->offset;if(n>cap)n=cap;if(n>(size_t)readChunk)n=(size_t)readChunk;
    if(n)memcpy(out,h->reply+h->offset,n);h->offset+=n;*read=(DWORD)n;return 1;
}
static BOOL WinHttpCloseHandle(HINTERNET h){
    CHECK(h&&!h->closed);h->closed=1;httpOpen--;
    lastError=9999; /* A later cleanup must not replace the captured failure. */
    return 1;
}
#endif
