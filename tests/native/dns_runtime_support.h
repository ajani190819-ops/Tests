/* Portable fixture types only. No real network, DNS, tasks or elevation. */
#ifndef TEST_DNS_RUNTIME_SUPPORT_H
#define TEST_DNS_RUNTIME_SUPPORT_H
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <stdarg.h>
typedef uint8_t BYTE;
typedef uint16_t WORD;
typedef uint32_t DWORD;
typedef int32_t LONG;
typedef uint64_t ULONGLONG;
typedef int BOOL;
typedef void *HANDLE;
typedef void *LPVOID;
typedef struct { long long QuadPart; } LARGE_INTEGER;
#define WINAPI
#define TRUE 1
#define FALSE 0
#define WAIT_OBJECT_0 0
#define WAIT_TIMEOUT 258
#define WAIT_FAILED 0xffffffffu
#define ZeroMemory(p,n) memset((p),0,(n))
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"FAIL DNS runtime L%d: %s\n",__LINE__,#x); exit(1); } } while (0)
static LONG InterlockedExchange(volatile LONG *p,LONG v) { LONG old=*p; *p=v; return old; }
static LONG InterlockedCompareExchange(volatile LONG *p,LONG v,LONG expected) { LONG old=*p; if (old==expected)*p=v; return old; }
static LONG InterlockedIncrement(volatile LONG *p) { return ++*p; }
static void WCpy(wchar_t *out,int cap,const wchar_t *s) { wcsncpy(out,s,(size_t)cap-1); out[cap-1]=0; }
static int _snwprintf(wchar_t *out,size_t cap,const wchar_t *format,...) {
    wchar_t translated[1024]; size_t j=0;
    for (size_t i=0;format[i];i++) {
        if (format[i]==L'%' && format[i+1]==L's') { translated[j++]=L'%'; translated[j++]=L'l'; translated[j++]=L's'; i++; }
        else translated[j++]=format[i];
    }
    translated[j]=0;
    va_list args; va_start(args,format); int n=vswprintf(out,cap,translated,args); va_end(args); return n;
}
static void Widen(const char *text,wchar_t *out,int cap) { CHECK(mbstowcs(out,text,(size_t)cap)<(size_t)cap); }
typedef struct DnsServer { const char *name,*v4a,*v4b,*v6a,*v6b; } DnsServer;
typedef struct Row { int srv,family; const char *ip; int isBackup,tested,ok,usedTcp,ms[3],med,rank; } Row;
static const DnsServer SERVERS[]={
    {"one","1.1.1.1","1.0.0.1","2606:4700:4700::1111","2606:4700:4700::1001"},
    {"two","8.8.8.8","8.8.4.4","2001:4860:4860::8888","2001:4860:4860::8844"}
};
#define SERVER_COUNT 2
static Row g_rows[128];
static int g_rowCount;
static volatile LONG g_exitStop;
#endif
