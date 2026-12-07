/* Native CI only: actual Win32 disk/INI/DPAPI operations beneath a disposable
   synthetic root. No UI is opened and no network function is ever called. */
#define UNICODE 1
#define _UNICODE 1
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <shellapi.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#define COL_CARD_BG RGB(34,39,52)
#define COL_TEXT_PRIMARY RGB(236,239,246)
static wchar_t g_localApp[MAX_PATH];
static HINSTANCE g_hInst;
static HFONT g_fontTitle;
static HWND g_setHwnd,g_setHold[3],g_setBalance,g_setSmooth;
static int answer=IDNO,questions;
static wchar_t statusText[1024];
#define CHECK(x) do {if(!(x)){fprintf(stderr,"Native vault line %d: %s\n",__LINE__,#x);exit(1);}} while(0)
static int WINAPI FixtureQuestion(HWND window,LPCWSTR text,LPCWSTR title,UINT flags) {
    (void)window;(void)text;(void)title;CHECK(flags&MB_DEFBUTTON2);questions++;return answer;
}
static BOOL WINAPI FixtureText(HWND window,LPCWSTR text) {
    (void)window;wcsncpy(statusText,text,1023);statusText[1023]=0;return TRUE;
}
#define MessageBoxW FixtureQuestion
#define SetWindowTextW FixtureText
static const char *kSetModes[3]={"tap","latch","burst"};
static BOOL FileExistsW(const wchar_t *path) {DWORD a=GetFileAttributesW(path);return a!=INVALID_FILE_ATTRIBUTES&&!(a&FILE_ATTRIBUTE_DIRECTORY);}
static void BranchCfgPath(wchar_t *out,size_t cap) {_snwprintf(out,cap,L"%ls\\ProjectHub\\config.ini",g_localApp);}
static void SetKblPath(wchar_t *out,int cap,const wchar_t *leaf) {_snwprintf(out,cap,L"%ls\\KeyboardLighting\\%ls",g_localApp,leaf);}
static int SetScale(int value,int dpi) {return MulDiv(value,dpi,96);}
static int GetWinDpi(HWND hwnd) {(void)hwnd;return 96;}
static void ApplyModernWindowFrame(HWND hwnd) {(void)hwnd;}
static void SetSettingsFont(HWND hwnd,HFONT font) {(void)hwnd;(void)font;}
static HWND SetCtl(DWORD style,const wchar_t *cls,const wchar_t *text,int x,int y,int w,int h,int id,HWND parent,int dpi) {
    (void)style;(void)cls;(void)text;(void)x;(void)y;(void)w;(void)h;(void)id;(void)parent;(void)dpi;return NULL;
}
#include "vault_windows_subject.h"
#include "vault_local.c"
static int Current(int index) {
    HvPlan plan;CHECK(HvReadSettingsFiles(&plan));HvSettings s=HvSettingsFromPlan(&plan);HvFreePlan(&plan);
    return index==0?s.hold:index==1?s.balance:s.smooth;
}
static int HoldModeCurrent(void) {return Current(0);}
static int BalanceCurrent(void) {return Current(1);}
static int SmoothCurrent(void) {return Current(2);}
static int networkOpens;
static HINTERNET WINAPI ForbiddenHttp(LPCWSTR agent,DWORD access,LPCWSTR proxy,LPCWSTR bypass,DWORD flags) {
    (void)agent;(void)access;(void)proxy;(void)bypass;(void)flags;networkOpens++;return NULL;
}
#define WinHttpOpen ForbiddenHttp
#include "vault_window.c"
static void put(const wchar_t *leaf,const char *text) {
    wchar_t path[MAX_PATH];SetKblPath(path,MAX_PATH,leaf);CHECK(HvNewFile(path,text,(DWORD)strlen(text)));
}
static int countFiles(const wchar_t *pattern) {
    WIN32_FIND_DATAW data;HANDLE find=FindFirstFileW(pattern,&data);if(find==INVALID_HANDLE_VALUE)return 0;
    int n=0;do{if(!(data.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY))n++;}while(FindNextFileW(find,&data));FindClose(find);return n;
}
static void matches(const wchar_t *leaf,const char *expected) {
    wchar_t path[MAX_PATH];SetKblPath(path,MAX_PATH,leaf);HvFile f;CHECK(HvRead(&f,path,HV_BYTES));
    CHECK(f.existed&&f.beforeLen==strlen(expected)&&!strcmp(f.before,expected));free(f.before);
}
int wmain(int argc,wchar_t **argv) {
    CHECK(argc==2&&wcslen(argv[1])+100<MAX_PATH);wcscpy(g_localApp,argv[1]);
    wchar_t dir[MAX_PATH];_snwprintf(dir,MAX_PATH,L"%ls\\ProjectHub",g_localApp);EnsureDirTree(dir);
    g_hvStatus=(HWND)(UINT_PTR)1;CHECK(!HvEnabledOnDisk());
    HvEnableCloud(FALSE);CHECK(questions==1&&!g_hvThread&&!g_hvEnabled); /* default No */
    const char *panel="{\"Camera\":true,\"Mic\":false,\"HeadTracking\":true,\"Kbd\":{\"Equalise\":false,\"WhiteRed\":77},\"Bar\":{\"Map\":[3,2,1]},\"Smooth\":false,\"Future\":42}";
    const char *theme="{\"Kbd\":{\"Equalise\":false},\"Smooth\":false,\"Bar\":{\"WhiteBlue\":80}}";
    put(L"hold_mode.txt","burst");put(L"panel.json",panel);put(L"theme.json",theme);
    char snapshot[HV_BYTES+1],id[33];CHECK(HvCapture(HV_SETTINGS,snapshot));
    CHECK(!strcmp(snapshot,"HUBSET1\nhold=2\nbalance=0\nsmooth=0\n"));CHECK(HvSaveLocal(snapshot,HV_SETTINGS,id));
    wchar_t existing[MAX_PATH];CHECK(HvSnapshotPath(existing,id,HV_SETTINGS));CHECK(!HvNewFile(existing,"bad",3));
    ColourLibrary colours;ZeroMemory(&colours,sizeof(colours));SavedColour *colour=&colours.entry[0];wcscpy(colour->name,L"Synthetic \x00e9");colour->count=1;colour->colours[0]=RGB(20,30,40);colour->widths[0]=1.25;
    char *library=FormatColourLibrary(&colours);CHECK(library);put(L"colour-library.txt",library);CHECK(HvSaveLocal(library,HV_COLOURS,id));free(library);
    HvVersion history[HV_VERSIONS];CHECK(HvLocalHistory(history)==2);int seenSettings=0,seenColours=0;
    for(int i=0;i<2;i++) {CHECK(HvReadLocal(&history[i],snapshot));if(history[i].kind==HV_SETTINGS)seenSettings++;else seenColours++;}
    CHECK(seenSettings==1&&seenColours==1);
    const char *desired="HUBSET1\nhold=1\nbalance=1\nsmooth=1\n";
    HvPreviewRestore(desired,HV_SETTINGS);CHECK(questions==2);matches(L"panel.json",panel);matches(L"theme.json",theme);matches(L"hold_mode.txt","burst");
    answer=IDYES;HvPreviewRestore(desired,HV_SETTINGS);CHECK(questions==3);CHECK(Current(0)==1&&Current(1)==1&&Current(2)==1);
    HvPlan plan;CHECK(HvReadSettingsFiles(&plan));CHECK(strstr(plan.files[1].before,"\"WhiteRed\":77"));CHECK(strstr(plan.files[1].before,"\"Camera\":true"));CHECK(strstr(plan.files[1].before,"\"HeadTracking\":true"));CHECK(strstr(plan.files[1].before,"\"Future\":42"));HvFreePlan(&plan);
    HvSettings wanted={0,0,0};CHECK(HvPrepareSettings(&plan,&wanted));
    // A genuine Windows sharing lock forces the last atomic replacement to
    // fail, exercising actual rollback of the first two files.
    HANDLE lock=CreateFileW(plan.files[2].path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);CHECK(lock!=INVALID_HANDLE_VALUE);
    CHECK(HvCommit(&plan,3,HvDiskSame,HvDiskWrite)==HV_IO);CloseHandle(lock);HvFreePlan(&plan);
    CHECK(Current(0)==1&&Current(1)==1&&Current(2)==1);
    CHECK(HvPrepareSettings(&plan,&wanted));CHECK(HvReplace(plan.files[0].path,"tap",3));CHECK(HvCommit(&plan,3,HvDiskSame,HvDiskWrite)==HV_CONFLICT);HvFreePlan(&plan);CHECK(Current(1)==1);
    char key[67]="v_",loaded[67];memset(key+2,'a',64);key[66]=0;CHECK(HvStoreKey(key,FALSE));CHECK(HvLoadKey(loaded)&&!strcmp(key,loaded));
    CHECK(!HvStoreKey(key,FALSE));key[2]='b';CHECK(HvStoreKey(key,TRUE));CHECK(HvLoadKey(loaded)&&!strcmp(key,loaded));
    wchar_t pattern[MAX_PATH];CHECK(HvPath(pattern,L"Keys\\*.dpapi"));CHECK(countFiles(pattern)==1);
    CHECK(HvKeyPath(existing));CHECK(HvReplace(existing,"corrupt preserved key",21));CHECK(!HvLoadKey(loaded));
    HvEnableCloud(FALSE);CHECK(!g_hvThread&&!g_hvEnabled);HvFile bad;CHECK(HvRead(&bad,existing,4096));CHECK(!strcmp(bad.before,"corrupt preserved key"));free(bad.before);
    CHECK(HvCapture(HV_SETTINGS,snapshot));CHECK(!strstr(snapshot,key)&&!strstr(snapshot,"Camera")&&!strstr(snapshot,"WhiteRed"));
    CHECK(!HvEnabledOnDisk()&&!g_hvThread&&!networkOpens);
    printf("PASS native vault files/restore/DPAPI\n");return 0;
}
