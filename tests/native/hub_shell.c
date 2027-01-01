/* Production shell routing/geometry with substituted Win32 presentation.
   Not native Windows execution, device, receiver or installed-app acceptance. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
typedef int HWND;
typedef int BOOL;
typedef uintptr_t WPARAM;
typedef intptr_t LPARAM;
typedef struct { HWND hwnd; unsigned message; WPARAM wParam; LPARAM lParam; } MSG;
#define TRUE 1
#define FALSE 0
#undef NULL
#define NULL 0
#define GA_ROOT 2
#define WM_KEYDOWN 256
#define WM_SYSKEYDOWN 260
#define VK_TAB 9
#define VK_SHIFT 16
#define VK_CONTROL 17
#define VK_MENU 18
#define VK_ESCAPE 27
#define VK_HOME 36
#define VK_F6 117
#define VK_F7 118
#define CB_GETDROPPEDSTATE 343
#define SW_HIDE 0
#define SW_SHOWNOACTIVATE 4
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"Hub shell L%d: %s\n",__LINE__,#x); return 1; } } while (0)
enum { HS_HOME, HS_PROJECTS, HS_APPS, HS_SETTINGS, HS_PAGE_COUNT };
typedef struct { int x,y; HWND focus; } HsPageState;
static HWND g_hsRoot=100,g_hsTabs=101,g_hsViewport=102;
static HWND g_hpWindow,g_hcWindow,g_setHwnd,focus=100;
static HsPageState g_hsPages[HS_PAGE_COUNT];
static int g_hsPage,g_hpPage,g_hoverId=43;
static struct { BOOL armed; } g_hpDrag;
static int rootEnabled=1,rootVisible=1,initOk=1,createOk=1,controls[3],visible[5],tab,invalidated,canceled,layouts;
static int openControls,openProject,requestedPage,controlKey,shiftKey,altKey,combo,dropped;
static int _wcsicmp(const wchar_t *a,const wchar_t *b) { return wcscmp(a,b); }
static int S(int value,int dpi) { return value*dpi/96; }
static HWND GetAncestor(HWND window,int kind) { (void)kind; return window>=100 && window<500 ? g_hsRoot : 0; }
static BOOL IsChild(HWND parent,HWND child) {
    if (parent==100) return child>100 && child<500;
    return parent>0 && child==parent+1;
}
static BOOL IsWindow(HWND window) { return window>=100 && window<500; }
static BOOL IsWindowEnabled(HWND window) { return IsWindow(window) && rootEnabled; }
static BOOL IsWindowVisible(HWND window) { return rootVisible && visible[window/100]; }
static HWND GetFocus(void) { return focus; }
static void SetFocus(HWND window) { focus=window; }
static HWND GetNextDlgTabItem(HWND parent,HWND previous,BOOL backward) { (void)previous; (void)backward; return parent+1; }
static BOOL HubShellInit(HWND owner) { return initOk && owner==g_hsRoot; }
static void HubProjectEnsure(HWND parent,int page) { (void)parent; controls[0]++; if (createOk) { g_hpWindow=200; g_hpPage=page; } }
static void HubControlsEnsure(HWND parent) { (void)parent; if (!g_hcWindow) { controls[1]++; if (createOk) g_hcWindow=300; } }
static void HubSettingsEnsure(HWND parent) { (void)parent; if (!g_setHwnd) { controls[2]++; if (createOk) g_setHwnd=400; } }
static void ShowWindow(HWND window,int show) { visible[window/100]=show!=SW_HIDE; }
static void TabCtrl_SetCurSel(HWND tabs,int page) { (void)tabs; tab=page; }
static void HubShellLayout(HWND owner) { (void)owner; layouts++; }
static void HsFocusVisible(void) {}
static void InvalidateRect(HWND owner,const void *r,BOOL erase) { (void)owner; (void)r; (void)erase; invalidated++; }
static void HsCloseDropdowns(HWND page) { (void)page; }
static void HpCancelDrag(void) { g_hpDrag.armed=0; canceled++; }
static int GetKeyState(int key) { return (key==VK_CONTROL ? controlKey : key==VK_SHIFT ? shiftKey : key==VK_MENU ? altKey : 0) ? 0x8000 : 0; }
static int GetClassNameW(HWND window,wchar_t *name,int cap) { (void)window; wcsncpy(name,combo ? L"ComboBox" : L"Edit",(size_t)cap); return 4; }
static int SendMessageW(HWND window,unsigned msg,WPARAM wp,LPARAM lp) { (void)window; (void)msg; (void)wp; (void)lp; return dropped; }
static void HubControlsOpen(HWND owner);
static void HubProjectOpen(HWND owner,int page);
#include "hub_shell_subject.h"
static void HubControlsOpen(HWND owner) { openControls++; HubShellSelect(owner,HS_APPS); }
static void HubProjectOpen(HWND owner,int page) { openProject++; requestedPage=page; HubShellSelect(owner,HS_PROJECTS); }
static int test(const char *name) {
    if (!strcmp(name,"clamp")) {
        CHECK(HsClampOffset(-1,820,720)==0 && HsClampOffset(99,820,720)==99 && HsClampOffset(101,820,720)==100);
        CHECK(HsClampOffset(100,640,800)==0 && HsClampOffset(0,640,640)==0);
        CHECK(HsClampOffset(10000,1640,1000)==640);
    } else if (!strcmp(name,"reveal")) {
        CHECK(HsRevealOffset(100,110,180,820,300)==100);
        CHECK(HsRevealOffset(100,50,80,820,300)==50);
        CHECK(HsRevealOffset(100,370,470,820,300)==170);
        CHECK(HsRevealOffset(0,20,520,820,300)==20);
        CHECK(HsRevealOffset(0,700,900,820,300)==520);
        CHECK(HsRevealOffset(100,5,20,640,800)==0);
    } else if (!strcmp(name,"dpi")) {
        const int scale[]={96,120,144,192,240};
        for (int i=0;i<5;i++) {
            int width=-1,height=-1; HsMinimum(HS_PROJECTS,scale[i],&width,&height);
            CHECK(width==S(820,scale[i]) && height==S(560,scale[i]));
            HsMinimum(HS_SETTINGS,scale[i],&width,&height); CHECK(width==S(640,scale[i]) && height==S(772,scale[i]));
            HsMinimum(HS_APPS,scale[i],&width,&height); CHECK(!width && !height);
        }
    } else if (!strcmp(name,"root")) {
        CHECK(HubDialogOwner(201)==g_hsRoot && HubDialogOwner(100)==g_hsRoot && HubDialogOwner(7)==7);
    } else if (!strcmp(name,"navigate")) {
        CHECK(HubShellSelect(g_hsRoot,HS_PROJECTS)); g_hsPages[HS_PROJECTS].x=31; g_hsPages[HS_PROJECTS].y=84; g_hpPage=2;
        CHECK(g_hpWindow==200 && focus==201 && tab==HS_PROJECTS && !g_hoverId && controls[0]==1);
        g_hpDrag.armed=1; CHECK(HubShellSelect(201,HS_SETTINGS) && !g_hpDrag.armed && g_hsPages[HS_PROJECTS].focus==201 && !visible[2] && visible[4]);
        CHECK(HubShellSelect(401,HS_PROJECTS) && focus==201 && controls[0]==1 && g_hpPage==2 && !visible[4] && visible[2]);
        CHECK(g_hsPages[HS_PROJECTS].x==31 && g_hsPages[HS_PROJECTS].y==84);
        CHECK(HubShellSelect(201,HS_HOME) && !visible[1] && !visible[2] && focus==g_hsTabs && g_hpWindow==200 && g_setHwnd==400);
        CHECK(layouts==4 && invalidated==4 && canceled==4);
    } else if (!strcmp(name,"focus")) {
        CHECK(HubShellSelect(g_hsRoot,HS_APPS) && focus==301); focus=301;
        CHECK(HubShellSelect(g_hsRoot,HS_SETTINGS) && g_hsPages[HS_APPS].focus==301);
        g_hsPages[HS_APPS].focus=999; CHECK(HubShellSelect(g_hsRoot,HS_APPS) && focus==301);
        CHECK(HubShellSelect(g_hsRoot,HS_SETTINGS)); g_hsPages[HS_APPS].focus=g_hsTabs; CHECK(HubShellSelect(g_hsRoot,HS_APPS) && focus==301);
        int before=canceled; focus=301; CHECK(HubShellSelect(g_hsRoot,HS_APPS) && focus==301 && canceled==before && controls[1]==1);
    } else if (!strcmp(name,"refuse")) {
        CHECK(!HubShellSelect(g_hsRoot,-1) && !HubShellSelect(g_hsRoot,HS_PAGE_COUNT) && !controls[0] && !layouts);
        rootEnabled=0; CHECK(!HubShellSelect(g_hsRoot,HS_PROJECTS) && !controls[0] && !g_hpWindow);
        rootEnabled=1; initOk=0; CHECK(!HubShellSelect(g_hsRoot,HS_SETTINGS) && !controls[2]);
        initOk=1; createOk=0; CHECK(!HubShellSelect(g_hsRoot,HS_PROJECTS) && g_hsPage==HS_HOME && tab==HS_HOME && !layouts);
    } else if (!strcmp(name,"keys")) {
        MSG msg={100,WM_KEYDOWN,VK_TAB,0}; controlKey=1;
        CHECK(HubShellKey(&msg) && g_hsPage==HS_PROJECTS); CHECK(HubShellKey(&msg) && g_hsPage==HS_APPS);
        shiftKey=1; CHECK(HubShellKey(&msg) && g_hsPage==HS_PROJECTS); CHECK(HubShellKey(&msg) && g_hsPage==HS_HOME);
        CHECK(HubShellKey(&msg) && g_hsPage==HS_SETTINGS); controlKey=shiftKey=0;
        altKey=1; msg.message=WM_SYSKEYDOWN; msg.wParam=VK_HOME; CHECK(HubShellKey(&msg) && g_hsPage==HS_HOME); altKey=0;
        msg.message=WM_KEYDOWN; msg.wParam=VK_F7; msg.hwnd=401; CHECK(HubShellKey(&msg) && openControls==1 && g_hsPage==HS_APPS);
        msg.wParam=VK_F6; CHECK(HubShellKey(&msg) && openProject==1 && requestedPage==2);
        controlKey=1; msg.wParam='U'; CHECK(HubShellKey(&msg) && requestedPage==0);
        msg.wParam='P'; CHECK(HubShellKey(&msg) && requestedPage==1);
    } else if (!strcmp(name,"escape")) {
        CHECK(HubShellSelect(g_hsRoot,HS_PROJECTS)); MSG msg={201,WM_KEYDOWN,VK_ESCAPE,0}; g_hpDrag.armed=1;
        CHECK(HubShellKey(&msg) && !g_hpDrag.armed && g_hsPage==HS_PROJECTS);
        combo=dropped=1; CHECK(!HubShellKey(&msg) && g_hsPage==HS_PROJECTS);
        dropped=0; CHECK(HubShellKey(&msg) && g_hsPage==HS_HOME && g_hpWindow==200);
    } else if (!strcmp(name,"key-admission")) {
        MSG msg={100,WM_KEYDOWN,VK_F7,0}; rootEnabled=0;
        CHECK(!HubShellKey(&msg) && !openControls); rootEnabled=1;
        msg.hwnd=701; CHECK(!HubShellKey(&msg) && !openControls);
        msg.hwnd=100; msg.message=514; CHECK(!HubShellKey(&msg));
        msg.message=WM_KEYDOWN; msg.wParam='Q'; CHECK(!HubShellKey(&msg));
        g_hsRoot=0; msg.wParam=VK_F7; CHECK(!HubShellKey(&msg));
    } else return 2;
    return 0;
}
int main(int argc,char **argv) {
    if (argc!=2) return 2;
    int result=test(argv[1]); if (!result) printf("PASS Hub shell %s\n",argv[1]); return result;
}
