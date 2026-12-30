/* Production project-window reorder/drag functions with deterministic fake OS
   boundaries. Not native Windows, painting/accessibility or owner acceptance. */
#include "../../project-hub/src/parts/project_model.h"
#include <wchar.h>
#include <limits.h>

typedef intptr_t HWND;
typedef intptr_t HDC;
typedef intptr_t HGDIOBJ;
typedef intptr_t HPEN;
typedef uintptr_t WPARAM;
typedef intptr_t LPARAM;
typedef intptr_t LRESULT;
typedef unsigned UINT;
typedef uintptr_t UINT_PTR;
typedef uintptr_t DWORD_PTR;
typedef int BOOL;
typedef struct { int x,y; } POINT;
typedef struct { int left,top,right,bottom; } RECT;
#define CALLBACK
#define TRUE 1
#define FALSE 0
#define NULL_PEN 8
#define PS_SOLID 0
#define COL_SKY 0x00f8bd38
#define VK_ESCAPE 27
#define MK_LBUTTON 1
#define HP_LIST 4107
#define HP_DRAG_TIMER 0x4850
#define LBN_SELCHANGE 1
#define LB_ERR (-1)
#define WM_LBUTTONDOWN 1
#define WM_LBUTTONUP 2
#define WM_MOUSEMOVE 3
#define WM_TIMER 4
#define WM_PAINT 5
#define WM_PRINTCLIENT 6
#define WM_SETCURSOR 7
#define WM_KEYDOWN 8
#define WM_MOUSEWHEEL 9
#define WM_VSCROLL 10
#define WM_CANCELMODE 11
#define WM_CAPTURECHANGED 12
#define WM_KILLFOCUS 13
#define WM_CONTEXTMENU 14
#define WM_NCDESTROY 15
#define WM_COMMAND 16
#define LB_GETCURSEL 20
#define LB_GETTOPINDEX 21
#define LB_GETITEMHEIGHT 22
#define LB_SETTOPINDEX 23
#define LB_ITEMFROMPOINT 24
#define LB_SETCURSEL 25
#define LB_GETITEMRECT 26
#define IDC_SIZENS 1
#define IDC_NO 2
#define IDC_HAND 3
#define LOWORD(v) ((uint16_t)((uintptr_t)(v)&65535))
#define HIWORD(v) ((uint16_t)(((uintptr_t)(v)>>16)&65535))
#define MAKELPARAM(x,y) ((LPARAM)((uint32_t)(uint16_t)(x)|((uint32_t)(uint16_t)(y)<<16)))
#define MAKEWPARAM(x,y) ((WPARAM)MAKELPARAM(x,y))
#define GET_X_LPARAM(v) ((int)(int16_t)LOWORD(v))
#define GET_Y_LPARAM(v) ((int)(int16_t)HIWORD(v))
#define CHECK(c) do { if (!(c)) { fprintf(stderr,"Reorder replay line %d: %s\n",__LINE__,#c); return 1; } } while (0)

static HpFeed view,feed;
static HpFeed *g_hpView=&view,*g_hpFeed=&feed;
static HpLocal g_hpLocal,saved;
static HpDrag g_hpDrag;
static HWND g_hpList=1,g_hpWindow=2,g_hpDetail=3,capture;
static int g_cs,g_hpPage=1,g_hpRowCount,g_hpAllCount,g_hpRows[120],g_hpAllRows[120],g_hpDetailScroll;
static int g_hpLocalWritable=1,g_hpRebuilding;
static char g_hpBranch[64];
static wchar_t g_hpLocalNotice[256];
static int selected,top,dpi=96,height=246,width=500;
static int diskOK=1,branchOK=1,timerOK=1,captureOK=1,saveCalls,sourceCalls,timer,defaults,draws,lastY,menuCalls,changeDuringSave;
static LRESULT CALLBACK HpListProc(HWND,UINT,WPARAM,LPARAM,UINT_PTR,DWORD_PTR);
static int S(int value,int scale) { return (value*scale+48)/96; }
static int GetWinDpi(HWND hwnd) { (void)hwnd; return dpi; }
static void EnterCriticalSection(int *lock) { (void)lock; }
static void LeaveCriticalSection(int *lock) { (void)lock; }
static BOOL HpBranchMatchesLocked(void) { return branchOK; }
static const HpTask *HpViewTask(int encoded) { return encoded>=0 && encoded<view.taskCount ? &view.tasks[encoded]:NULL; }
static int HpSelectedRow(void) { return selected>=0 && selected<g_hpRowCount ? selected:-1; }
static const HpTask *HpSelectedTask(void) { int row=HpSelectedRow(); return row>=0 && g_hpPage==1 ? HpViewTask(g_hpRows[row]):NULL; }
static void HpSourceLabel(void) { sourceCalls++; }
static void InvalidateRect(HWND hwnd,const RECT *r,BOOL erase) { (void)hwnd; (void)r; (void)erase; }
static BOOL GetClientRect(HWND hwnd,RECT *r) { (void)hwnd; *r=(RECT){0,0,width,height}; return 1; }
static BOOL PtInRect(const RECT *r,POINT p) { return p.x>=r->left && p.x<r->right && p.y>=r->top && p.y<r->bottom; }
static HWND GetCapture(void) { return capture; }
static HWND SetCapture(HWND hwnd) { HWND old=capture; capture=captureOK ? hwnd:0; return old; }
static BOOL ReleaseCapture(void) { capture=0; HpListProc(g_hpList,WM_CAPTURECHANGED,0,0,1,0); return 1; }
static void SetFocus(HWND hwnd) { (void)hwnd; }
static BOOL SetTimer(HWND hwnd,UINT_PTR id,UINT milliseconds,void *proc) { (void)hwnd; (void)id; (void)proc; timer=timerOK && milliseconds==75; return timer; }
static void KillTimer(HWND hwnd,UINT_PTR id) { (void)hwnd; (void)id; timer=0; }
static int LoadCursorW(void *module,int id) { (void)module; return id; }
static void SetCursor(int cursor) { (void)cursor; }
static HPEN CreatePen(int style,int thickness,int color) { (void)style; (void)thickness; return color==COL_SKY ? 1:0; }
static HGDIOBJ SelectObject(HDC dc,HGDIOBJ object) { (void)dc; (void)object; return 1; }
static void DeleteObject(HGDIOBJ object) { (void)object; }
static void MoveToEx(HDC dc,int x,int y,void *previous) { (void)dc; (void)x; (void)previous; lastY=y; }
static void LineTo(HDC dc,int x,int y) { (void)dc; (void)x; if (y==lastY) draws++; }
static HDC GetDC(HWND hwnd) { return hwnd; }
static void ReleaseDC(HWND hwnd,HDC dc) { (void)hwnd; (void)dc; }
static void ClientToScreen(HWND hwnd,POINT *point) { (void)hwnd; (void)point; }
static void ScreenToClient(HWND hwnd,POINT *point) { (void)hwnd; (void)point; }
static void RemoveWindowSubclass(HWND hwnd,void *proc,UINT_PTR id) { (void)hwnd; (void)proc; (void)id; }
static void HpShowMenu(HWND hwnd,POINT point,BOOL onRow) { (void)hwnd; (void)point; menuCalls+=onRow; }
static LRESULT DefSubclassProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) { (void)hwnd; (void)msg; (void)wp; (void)lp; defaults++; return 555; }
static LRESULT SendMessageW(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    if (hwnd==g_hpWindow && msg==WM_COMMAND) { g_hpDetailScroll=0; return 0; }
    int rowHeight=S(82,dpi);
    if (msg==LB_GETCURSEL) return selected;
    if (msg==LB_GETTOPINDEX) return top;
    if (msg==LB_GETITEMHEIGHT) return rowHeight;
    if (msg==LB_SETTOPINDEX) { top=(int)wp; if (top<0) top=0; if (top>=g_hpRowCount) top=g_hpRowCount-1; return 0; }
    if (msg==LB_SETCURSEL) { selected=(int)wp; return selected; }
    if (msg==LB_GETITEMRECT) { if ((int)wp<0 || (int)wp>=g_hpRowCount) return LB_ERR; *(RECT *)lp=(RECT){0,((int)wp-top)*rowHeight,width,((int)wp-top+1)*rowHeight}; return 0; }
    if (msg==LB_ITEMFROMPOINT) {
        int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp),row=top+(y<0 ? 0:y/rowHeight);
        if (row>=g_hpRowCount) row=g_hpRowCount-1;
        return MAKELPARAM(row,x<0 || x>=width || y<0 || y>=height);
    }
    return 0;
}
static void HpBuildRows(BOOL preserve) {
    (void)preserve; g_hpAllCount=view.taskCount;
    for (int i=0;i<g_hpAllCount;i++) g_hpAllRows[i]=i;
    for (int i=0;i<g_hpAllCount;i++) for (int j=i+1;j<g_hpAllCount;j++)
        if (HpCompare(HpViewTask(g_hpAllRows[i]),HpViewTask(g_hpAllRows[j]),&g_hpLocal)>0) {
            int value=g_hpAllRows[i]; g_hpAllRows[i]=g_hpAllRows[j]; g_hpAllRows[j]=value;
        }
    g_hpRowCount=g_hpAllCount; memcpy(g_hpRows,g_hpAllRows,(size_t)g_hpAllCount*sizeof(g_hpRows[0])); selected=0; top=0; g_hpDetailScroll=0;
}
static void HpRememberRows(char *id,char *first) {
    id[0]=first[0]=0;
    if (HpSelectedTask()) strcpy(id,HpSelectedTask()->id);
    if (top>=0 && top<g_hpRowCount) strcpy(first,HpViewTask(g_hpRows[top])->id);
}
static void HpRestoreRows(const char *id,const char *first,BOOL reveal) {
    (void)reveal;
    for (int i=0;i<g_hpRowCount;i++) {
        if (!strcmp(id,HpViewTask(g_hpRows[i])->id)) selected=i;
        if (!strcmp(first,HpViewTask(g_hpRows[i])->id)) top=i;
    }
}
static void HpUpdateButtons(void) { }
static BOOL HpLocalSave(const HpLocal *candidate) {
    saveCalls++;
    if (!diskOK) return FALSE;
    saved=*candidate;
    if (changeDuringSave) branchOK=0;
    return TRUE;
}
#include "hub_project_reorder_subject.h"

static void Setup(void) {
    memset(&view,0,sizeof(view)); memset(&feed,0,sizeof(feed)); memset(&g_hpLocal,0,sizeof(g_hpLocal));
    strcpy(view.branch,"arena/reorder"); view.revision=7; view.taskCount=6;
    for (int i=0;i<6;i++) {
        HpTask *t=&view.tasks[i]; snprintf(t->id,sizeof(t->id),"item-%d",i); strcpy(t->title,t->id);
        strcpy(t->category,i%2 ? "Other category":"First category"); t->categoryOrder=i%2; t->order=i*100;
    }
    feed=view; strcpy(g_hpBranch,view.branch); strcpy(g_hpLocal.branch,view.branch);
    g_hpPage=1; g_hpLocalWritable=1; branchOK=diskOK=timerOK=captureOK=1;
    dpi=96; width=500; height=246; saveCalls=sourceCalls=timer=defaults=draws=menuCalls=changeDuringSave=0; capture=0;
    HpDragClear(&g_hpDrag); HpBuildRows(FALSE);
}
static LRESULT Event(UINT message,int x,int y,WPARAM wp) { return HpListProc(g_hpList,message,wp,MAKELPARAM(x,y),1,0); }
static void Start(int row) { Event(WM_LBUTTONDOWN,S(12,dpi),S(row*82+20,dpi),MK_LBUTTON); }
static void Move(int y) { Event(WM_MOUSEMOVE,S(12,dpi),y,MK_LBUTTON); }
static int At(int row,int item) { return row>=0 && row<g_hpRowCount && g_hpRows[row]==item; }

int main(int argc,char **argv) {
    if (argc!=2) return 2;
    int scenario=atoi(argv[1]); Setup();
    if (scenario==0) {
        CHECK(Event(WM_LBUTTONDOWN,60,20,MK_LBUTTON)==555 && !g_hpDrag.armed);
        g_hpLocalWritable=0; Start(0); CHECK(!g_hpDrag.armed);
        g_hpLocalWritable=1; g_hpPage=0; Start(0); CHECK(!g_hpDrag.armed && !saveCalls);
    } else if (scenario==1) {
        Start(0); CHECK(g_hpDrag.armed && !g_hpDrag.active && GetCapture()==g_hpList);
        Move(22); CHECK(!g_hpDrag.active); Event(WM_LBUTTONUP,12,22,0);
        CHECK(!g_hpDrag.armed && !capture && !timer && !saveCalls && g_hpLocal.count==0);
    } else if (scenario==2 || scenario==3) {
        Start(scenario==2 ? 0:2); Move(scenario==2 ? 220:5); CHECK(g_hpDrag.active && g_hpDrag.valid && timer);
        CHECK(g_hpLocal.count==0 && !saveCalls); g_hpDetailScroll=91; Event(WM_LBUTTONUP,12,scenario==2 ? 220:5,0);
        CHECK(!g_hpDrag.armed && !capture && !timer && saveCalls==1 && g_hpDetailScroll==91);
        CHECK(scenario==2 ? At(0,1)&&At(1,2)&&At(2,0):At(0,2)&&At(1,0)&&At(2,1));
        CHECK(HpSelectedTask() && !strcmp(HpSelectedTask()->id,scenario==2 ? "item-0":"item-2"));
    } else if (scenario==4 || scenario==5) {
        HpPref(&g_hpLocal,"item-0",1,0)->pinned=1;
        if (scenario==5) HpPref(&g_hpLocal,"item-1",1,100)->pinned=1;
        HpBuildRows(FALSE); HpLocal before=g_hpLocal;
        Start(scenario==4 ? 1:0); Move(scenario==4 ? 5:150);
        CHECK(g_hpDrag.valid==(scenario==5)); Event(WM_LBUTTONUP,12,scenario==4 ? 5:150,0);
        CHECK(saveCalls==(scenario==5));
        if (scenario==4) CHECK(!memcmp(&before,&g_hpLocal,sizeof(before)));
        else CHECK(At(0,1)&&At(1,0)&&HpPref(&g_hpLocal,"item-0",0,0)->pinned);
    } else if (scenario==6) {
        Start(0); Move(30); CHECK(g_hpDrag.active && !g_hpDrag.valid); Event(WM_LBUTTONUP,12,30,0);
        CHECK(!saveCalls && !g_hpLocal.count);
    } else if (scenario>=7 && scenario<=10) {
        Start(0); Move(220); CHECK(g_hpDrag.valid);
        UINT message=scenario==7 ? WM_KEYDOWN:scenario==8 ? WM_CAPTURECHANGED:scenario==9 ? WM_CANCELMODE:WM_KILLFOCUS;
        if (message==WM_CAPTURECHANGED) capture=17;
        Event(message,0,0,message==WM_KEYDOWN ? VK_ESCAPE:0);
        CHECK(!g_hpDrag.armed && !timer && !saveCalls && !g_hpLocal.count);
        if (scenario==8) CHECK(capture==17);
    } else if (scenario==11 || scenario==12 || scenario==13 || scenario==14) {
        Start(0); Move(220); CHECK(g_hpDrag.valid);
        if (scenario==11) strcpy(g_hpBranch,"arena/different");
        if (scenario==12) feed.revision++;
        if (scenario==13) g_hpLocalWritable=0;
        if (scenario==14) { g_hpRows[0]=1; g_hpRows[1]=2; g_hpRowCount=2; }
        Event(WM_LBUTTONUP,12,220,0); CHECK(!g_hpDrag.armed && !saveCalls && !g_hpLocal.count);
    } else if (scenario==15 || scenario==16) {
        Start(0); Move(220); g_hpDetailScroll=91;
        if (scenario==15) diskOK=0; else changeDuringSave=1;
        Event(WM_LBUTTONUP,12,220,0);
        CHECK(saveCalls==1 && !g_hpLocal.count && At(0,0) && At(1,1) && selected==0 && g_hpDetailScroll==91);
        CHECK(wcsstr(g_hpLocalNotice,scenario==15 ? L"Could not save":L"Branch changed during save"));
    } else if (scenario==17) {
        Start(0); Move(height-1); CHECK(g_hpDrag.active && timer);
        HpDragScroll(); CHECK(top==1 && g_hpDrag.dropRow==3 && !saveCalls);
        Move(0); HpDragScroll(); CHECK(top==0); HpDragScroll(); CHECK(top==0);
        HpCancelDrag(); CHECK(!timer && !capture && !g_hpLocal.count);
    } else if (scenario==18 || scenario==19) {
        Start(0); Move(220); Event(WM_LBUTTONUP,scenario==18 ? width+5:12,scenario==18 ? 220:height+5,0);
        CHECK(!saveCalls && !g_hpLocal.count && !g_hpDrag.armed);
    } else if (scenario==20) {
        dpi=192; height=492;
        Start(0); Move(43); CHECK(!g_hpDrag.active); Move(440); CHECK(g_hpDrag.valid && g_hpDrag.dropRow==2 && g_hpDrag.after);
        Event(WM_LBUTTONUP,24,440,0); CHECK(saveCalls==1 && At(2,0));
    } else if (scenario==21) {
        Start(0); Move(220); Event(WM_PAINT,0,0,0); CHECK(draws==1 && lastY==height-S(3,dpi));
        g_hpDrag.valid=0; Event(WM_PAINT,0,0,0); CHECK(draws==1);
        HpCancelDrag(); CHECK(!saveCalls);
    } else if (scenario==22 || scenario==23 || scenario==24) {
        if (scenario==23) captureOK=0;
        if (scenario==24) timerOK=0;
        Start(0);
        if (scenario==22) Event(WM_MOUSEMOVE,12,220,0); else if (scenario==24) Move(220);
        CHECK(!g_hpDrag.armed && !timer && !saveCalls);
    } else if (scenario==25) {
        g_hpRows[0]=0; g_hpRows[1]=3; g_hpRows[2]=5; g_hpRowCount=3;
        CHECK(HpPriority("item-5")==6 && HpNeighbor(1)==1 && HpNeighbor(-1)==-1);
        Start(0); Move(150); CHECK(g_hpDrag.valid); Event(WM_LBUTTONUP,12,150,0);
        CHECK(saveCalls==1 && At(0,1)&&At(1,2)&&At(2,3)&&At(3,0)&&At(4,4)&&At(5,5));
    } else if (scenario==26) {
        selected=0; CHECK(HpNeighbor(-1)==-1 && HpNeighbor(1)==1);
        HpPref(&g_hpLocal,"item-0",1,0)->pinned=1; CHECK(HpNeighbor(1)==-1);
        selected=1; CHECK(HpNeighbor(-1)==-1 && HpNeighbor(1)==2);
        g_hpLocalWritable=0; CHECK(HpNeighbor(1)==-1);
        g_hpLocalWritable=1; g_hpLocal.count=120;
        for (int i=0;i<120;i++) { snprintf(g_hpLocal.items[i].id,64,"old-%d",i); g_hpLocal.items[i].pinned=0; }
        CHECK(HpNeighbor(1)==-1);
    } else if (scenario==27) {
        selected=1; Event(WM_CONTEXTMENU,-1,-1,0); CHECK(menuCalls==1 && selected==1);
        Start(0); Move(220); Event(WM_NCDESTROY,0,0,0); CHECK(!g_hpDrag.armed && !timer && !capture && !saveCalls);
    } else if (scenario==28) {
        g_hpRowCount=1; Start(0); Move(200); Event(WM_LBUTTONUP,12,200,0); CHECK(!saveCalls);
        Event(WM_LBUTTONDOWN,12,200,MK_LBUTTON); CHECK(!g_hpDrag.armed);
    } else return 3;
    printf("PASS project reorder scenario %d\n",scenario); return 0;
}
