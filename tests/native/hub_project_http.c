/* Deterministic WinHTTP adapter executes the production HpFeedPath/HpFetch.
   No sockets/network. Each assertion is a runtime result, not compile failure. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <stdarg.h>
typedef int BOOL;
typedef uint32_t DWORD;
typedef uint64_t ULONGLONG;
typedef void *HINTERNET;
#define TRUE 1
#define FALSE 0
#define HP_MAX_BYTES 262144u
#define WINHTTP_ACCESS_TYPE_DEFAULT_PROXY 1
#define WINHTTP_NO_PROXY_NAME NULL
#define WINHTTP_NO_PROXY_BYPASS NULL
#define INTERNET_DEFAULT_HTTPS_PORT 443
#define WINHTTP_NO_REFERER NULL
#define WINHTTP_DEFAULT_ACCEPT_TYPES NULL
#define WINHTTP_FLAG_SECURE 1
#define WINHTTP_OPTION_REDIRECT_POLICY_NEVER 2
#define WINHTTP_OPTION_REDIRECT_POLICY 88
#define WINHTTP_NO_REQUEST_DATA NULL
#define WINHTTP_QUERY_STATUS_CODE 4
#define WINHTTP_QUERY_FLAG_NUMBER 8
#define WINHTTP_HEADER_NAME_BY_INDEX NULL
#define WINHTTP_NO_HEADER_INDEX NULL
#define WAIT_TIMEOUT 258
#define WAIT_FAILED 0xffffffffu
#define REPO_OWNER_W L"example-owner"
#define REPO_NAME_W L"example-repo"
static void *g_hpStop=(void *)(uintptr_t)9;
static const char *scenario;
#define CHECK(c) do { if (!(c)) { fprintf(stderr,"%s line %d: %s\n",scenario,__LINE__,#c); exit(1); } } while (0)
static int mode, closed, reads, policySet, sends;
static size_t total=29, consumed;
static wchar_t seenPath[512];
static ULONGLONG ticks;
static int _snwprintf(wchar_t *out,size_t cap,const wchar_t *format,...) {
    wchar_t converted[1024]; int n=0;
    for (int i=0;format[i];i++) {
        if (format[i]=='%' && format[i+1]=='s') { converted[n++]='%'; converted[n++]='l'; converted[n++]='s'; i++; }
        else if (format[i]=='%' && format[i+1]=='S') { converted[n++]='%'; converted[n++]='s'; i++; }
        else converted[n++]=format[i];
    }
    converted[n]=0; va_list args; va_start(args,format); int result=vswprintf(out,cap,converted,args); va_end(args); return result;
}
static HINTERNET WinHttpOpen(const wchar_t *agent,DWORD access,const wchar_t *proxy,const wchar_t *bypass,DWORD flags) {
    CHECK(!wcscmp(agent,L"Tests-ProjectHub-Checkpoints/1") && access==1 && !proxy && !bypass && !flags);
    return mode==8 ? NULL:(void *)(uintptr_t)1;
}
static BOOL WinHttpSetTimeouts(HINTERNET h,int a,int b,int c,int d) { CHECK(h==(void *)(uintptr_t)1 && a==3000 && b==3000 && c==3000 && d==5000); return mode!=17; }
static HINTERNET WinHttpConnect(HINTERNET h,const wchar_t *host,int port,DWORD reserved) {
    CHECK(h==(void *)(uintptr_t)1 && !wcscmp(host,L"raw.githubusercontent.com") && port==443 && !reserved);
    return mode==9 ? NULL:(void *)(uintptr_t)2;
}
static HINTERNET WinHttpOpenRequest(HINTERNET h,const wchar_t *verb,const wchar_t *path,const wchar_t *version,const wchar_t *ref,void *accept,DWORD flags) {
    CHECK(h==(void *)(uintptr_t)2 && !wcscmp(verb,L"GET") && !version && !ref && !accept && flags==1);
    wcscpy(seenPath,path); return mode==10 ? NULL:(void *)(uintptr_t)3;
}
static BOOL WinHttpSetOption(HINTERNET h,DWORD option,void *value,DWORD size) {
    CHECK(h==(void *)(uintptr_t)3 && option==88 && size==sizeof(DWORD) && *(DWORD *)value==2); policySet++; return mode!=7;
}
static BOOL WinHttpSendRequest(HINTERNET h,const wchar_t *headers,DWORD length,void *body,DWORD a,DWORD b,uintptr_t context) {
    CHECK(h==(void *)(uintptr_t)3 && headers && length==(DWORD)-1 && !body && !a && !b && !context); sends++; return mode!=11;
}
static BOOL WinHttpReceiveResponse(HINTERNET h,void *reserved) { CHECK(h==(void *)(uintptr_t)3 && !reserved); return mode!=12; }
static BOOL WinHttpQueryHeaders(HINTERNET h,DWORD flags,void *name,void *out,DWORD *size,void *index) {
    CHECK(h==(void *)(uintptr_t)3 && flags==(4|8) && !name && *size==sizeof(DWORD) && !index);
    *(DWORD *)out=mode==4 ? 404:mode==5 ? 429:200; return mode!=13;
}
static BOOL WinHttpReadData(HINTERNET h,void *out,DWORD cap,DWORD *read) {
    CHECK(h==(void *)(uintptr_t)3 && cap==8192); reads++;
    if (mode==2 && consumed) { *read=0; return FALSE; }
    size_t n=total-consumed; if (n>cap) n=cap;
    if (mode==1 && n>3) n=3; /* split transfers */
    memset(out,'x',n); consumed+=n; *read=(DWORD)n; return TRUE;
}
static DWORD WaitForSingleObject(void *h,DWORD timeout) { CHECK(h==g_hpStop && timeout==0); return mode==6 ? 0:WAIT_TIMEOUT; }
static ULONGLONG GetTickCount64(void) { ticks+=mode==14 ? 8000:1; return ticks; }
static BOOL WinHttpCloseHandle(HINTERNET h) { CHECK(h); closed++; return TRUE; }
#include "hub_project_http_subject.h"
int main(int argc,char **argv) {
    if (argc!=2) return 2;
    scenario=argv[1]; mode=atoi(argv[1]);
    if (mode==3) total=HP_MAX_BYTES+1;
    if (mode==15) total=HP_MAX_BYTES;
    if (mode==16) total=0;
    size_t length=987;
    const char *branch=mode==18 ? "../outside":mode==19 ? "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa":mode==20 ? "":"arena/a b?x";
    char *bytes=HpFetch(branch,&length);
    BOOL expect=mode==0 || mode==1 || mode==15;
    if (expect) { CHECK(bytes && length==total && bytes[length]==0); for (size_t i=0;i<length;i++) CHECK(bytes[i]=='x'); }
    else CHECK(!bytes && length==0);
    if (mode!=8 && mode!=9 && mode!=17 && mode<18) CHECK(!wcscmp(seenPath,L"/example-owner/example-repo/arena%2Fa%20b%3Fx/project-hub/data/project-feed.tsv"));
    CHECK(closed==((mode==8 || mode>=18) ? 0:(mode==9 || mode==17) ? 1:mode==10 ? 2:3));
    if (mode==7) CHECK(policySet==1 && sends==0);
    if (mode==2) CHECK(reads==2);
    if (mode==4 || mode==5) CHECK(reads==0);
    if (mode==6) CHECK(reads==0);
    if (mode==14) CHECK(reads==1);
    free(bytes); printf("PASS project transport scenario %d\n",mode); return 0;
}
