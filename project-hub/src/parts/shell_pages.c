/* One top-level Hub presentation. These are our own native child pages, not
   foreign-window reparenting, synthetic input or an app execution broker.
   The app-controls page is explicitly a transitional, bounded surface. */
typedef struct { int x,y; HWND focus; } HsPageState;
static HWND g_hsRoot,g_hsTabs,g_hsViewport;
static HsPageState g_hsPages[HS_PAGE_COUNT];
static BOOL g_hsLayoutBusy;
static void HsViewportLayout(void);
static void HsFocusVisible(void);

static HWND HubDialogOwner(HWND owner) {
    HWND root=GetAncestor(owner,GA_ROOT);
    return root ? root : owner;
}
static HWND HsPageWindow(int page) {
    return page==HS_PROJECTS ? g_hpWindow : page==HS_APPS ? g_hcWindow :
           page==HS_SETTINGS ? g_setHwnd : NULL;
}
static int HsClampOffset(int position,int canvas,int view) {
    int maximum=canvas>view ? canvas-view : 0;
    return position<0 ? 0 : position>maximum ? maximum : position;
}
static int HsRevealOffset(int position,int first,int last,int canvas,int view) {
    if (first<position || last-first>view) position=first;
    else if (last>position+view) position=last-view;
    return HsClampOffset(position,canvas,view);
}
static void HsMinimum(int page,int dpi,int *width,int *height) {
    /* Project controls keep their proven minimum geometry. The outer viewport
       makes that geometry reachable on a smaller/high-DPI monitor. Controls
       already have their own scrolling; do not put a second scroll around it. */
    *width=page==HS_PROJECTS ? S(820,dpi) : page==HS_SETTINGS ? S(640,dpi) : 0;
    *height=page==HS_PROJECTS ? S(560,dpi) : page==HS_SETTINGS ? S(772,dpi) : 0;
}
/* Stable timer/status refresh must not synthesize a resize and cancel an
   in-progress project drag when the viewport did not actually move. */
static void HsPlace(HWND window,int x,int y,int width,int height) {
    RECT current,wanted={x,y,x+width,y+height};
    if (GetWindowRect(window,&current)) {
        MapWindowPoints(NULL,GetParent(window),(POINT *)&current,2);
        if (EqualRect(&current,&wanted)) return;
    }
    MoveWindow(window,x,y,width,height,TRUE);
}
static BOOL CALLBACK HsCloseCombo(HWND child,LPARAM data) {
    (void)data; wchar_t kind[32];
    if (GetClassNameW(child,kind,32) && !_wcsicmp(kind,L"ComboBox")) SendMessageW(child,CB_SHOWDROPDOWN,FALSE,0);
    return TRUE;
}
static void HsCloseDropdowns(HWND page) { if (page) EnumChildWindows(page,HsCloseCombo,0); }
static void HsViewportLayout(void) {
    HWND page=HsPageWindow(g_hsPage);
    if (g_hsLayoutBusy || !g_hsViewport || !page) return;
    g_hsLayoutBusy=TRUE;
    int minimumW,minimumH; HsMinimum(g_hsPage,GetWinDpi(g_hsRoot),&minimumW,&minimumH);
    HsPageState *state=&g_hsPages[g_hsPage]; RECT client;
    /* Showing one scrollbar changes the other axis' viewport. Iterate after
       those synchronous WM_SIZE messages, guarded against layout recursion. */
    for (int pass=0;pass<3;pass++) {
        GetClientRect(g_hsViewport,&client);
        int width=max(1,client.right),height=max(1,client.bottom);
        SCROLLINFO horizontal={sizeof(horizontal),SIF_RANGE|SIF_PAGE|SIF_POS,0,max(width,minimumW)-1,(UINT)width,state->x,0};
        SCROLLINFO vertical={sizeof(vertical),SIF_RANGE|SIF_PAGE|SIF_POS,0,max(height,minimumH)-1,(UINT)height,state->y,0};
        SetScrollInfo(g_hsViewport,SB_HORZ,&horizontal,TRUE);
        SetScrollInfo(g_hsViewport,SB_VERT,&vertical,TRUE);
    }
    GetClientRect(g_hsViewport,&client);
    int width=max(1,client.right),height=max(1,client.bottom);
    int canvasW=max(width,minimumW),canvasH=max(height,minimumH);
    state->x=HsClampOffset(GetScrollPos(g_hsViewport,SB_HORZ),canvasW,width);
    state->y=HsClampOffset(GetScrollPos(g_hsViewport,SB_VERT),canvasH,height);
    HsPlace(page,-state->x,-state->y,canvasW,canvasH);
    g_hsLayoutBusy=FALSE;
}
static void HsScroll(int bar,int command) {
    if (g_hsPage==HS_HOME || !g_hsViewport) return;
    SCROLLINFO info={sizeof(info),SIF_ALL,0,0,0,0,0};
    if (!GetScrollInfo(g_hsViewport,bar,&info)) return;
    int position=info.nPos,line=S(28,GetWinDpi(g_hsRoot));
    switch (command) {
    case SB_LINEUP: position-=line; break;
    case SB_LINEDOWN: position+=line; break;
    case SB_PAGEUP: position-=(int)info.nPage; break;
    case SB_PAGEDOWN: position+=(int)info.nPage; break;
    case SB_THUMBTRACK: case SB_THUMBPOSITION: position=info.nTrackPos; break;
    case SB_TOP: position=0; break;
    case SB_BOTTOM: position=info.nMax; break;
    default: return;
    }
    info.fMask=SIF_POS; info.nPos=HsClampOffset(position,info.nMax+1,(int)info.nPage);
    SetScrollInfo(g_hsViewport,bar,&info,TRUE);
    HsPageState *state=&g_hsPages[g_hsPage];
    state->x=GetScrollPos(g_hsViewport,SB_HORZ); state->y=GetScrollPos(g_hsViewport,SB_VERT);
    HsViewportLayout(); InvalidateRect(g_hsViewport,NULL,FALSE);
}
static void HsFocusVisible(void) {
    HWND page=HsPageWindow(g_hsPage),focus=GetFocus(); RECT child,view,canvas;
    if (!page || !focus || !IsChild(page,focus) || !GetWindowRect(focus,&child)) return;
    if (g_hsPage==HS_APPS) HcFocusVisible();
    GetWindowRect(focus,&child); MapWindowPoints(NULL,page,(POINT *)&child,2);
    GetClientRect(g_hsViewport,&view); GetClientRect(page,&canvas);
    HsPageState *state=&g_hsPages[g_hsPage];
    int x=HsRevealOffset(state->x,child.left,child.right,canvas.right,view.right);
    int y=HsRevealOffset(state->y,child.top,child.bottom,canvas.bottom,view.bottom);
    if (x!=state->x || y!=state->y) {
        state->x=x; state->y=y;
        SCROLLINFO horizontal={sizeof(horizontal),SIF_POS,0,0,0,x,0};
        SCROLLINFO vertical={sizeof(vertical),SIF_POS,0,0,0,y,0};
        SetScrollInfo(g_hsViewport,SB_HORZ,&horizontal,TRUE); SetScrollInfo(g_hsViewport,SB_VERT,&vertical,TRUE);
        HsViewportLayout();
    }
}
static LRESULT CALLBACK HsViewportProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    switch (msg) {
    case WM_SIZE: HsViewportLayout(); return 0;
    case WM_HSCROLL: case WM_VSCROLL: HsScroll(msg==WM_HSCROLL ? SB_HORZ : SB_VERT,LOWORD(wp)); return 0;
    case WM_MOUSEWHEEL: {
        int delta=GET_WHEEL_DELTA_WPARAM(wp);
        for (int i=0;i<3*abs(delta/WHEEL_DELTA);i++) HsScroll(SB_VERT,delta>0 ? SB_LINEUP : SB_LINEDOWN);
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT paint; HDC dc=BeginPaint(hwnd,&paint); RECT r; GetClientRect(hwnd,&r);
        HBRUSH brush=CreateSolidBrush(COL_BG); FillRect(dc,&r,brush); DeleteObject(brush); EndPaint(hwnd,&paint); return 0;
    }
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}
static LRESULT CALLBACK HsTabsProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR subclass,DWORD_PTR reference) {
    (void)reference;
    if (msg==WM_ERASEBKGND) {
        RECT r; GetClientRect(hwnd,&r); HBRUSH brush=CreateSolidBrush(COL_BG);
        FillRect((HDC)wp,&r,brush); DeleteObject(brush); return 1;
    }
    if (msg==WM_NCDESTROY) RemoveWindowSubclass(hwnd,HsTabsProc,subclass);
    return DefSubclassProc(hwnd,msg,wp,lp);
}
static void HubShellLayout(HWND owner) {
    if (!g_hsTabs || owner!=g_hsRoot) return;
    RECT r; GetClientRect(owner,&r); int dpi=GetWinDpi(owner),header=HubHeaderHeight(r.right,dpi);
    int top=header+S(HS_NAV_HEIGHT,dpi),footer=S(42,dpi);
    int available=max(1,r.right-S(56,dpi));
    int itemWidth=max(S(72,dpi),min(S(146,dpi),(available-S(12,dpi))/HS_PAGE_COUNT-S(4,dpi)));
    TabCtrl_SetItemSize(g_hsTabs,itemWidth,S(32,dpi));
    HsPlace(g_hsTabs,S(28,dpi),header+S(5,dpi),available,S(35,dpi));
    HsPlace(g_hsViewport,0,top,max(1,r.right),max(1,r.bottom-top-footer));
    HsViewportLayout();
}
static BOOL HubShellInit(HWND owner) {
    owner=HubDialogOwner(owner);
    if (g_hsRoot) return owner==g_hsRoot && IsWindow(g_hsTabs) && IsWindow(g_hsViewport);
    if (!IsWindow(owner)) return FALSE;
    INITCOMMONCONTROLSEX controls={sizeof(controls),ICC_TAB_CLASSES|ICC_STANDARD_CLASSES};
    if (!InitCommonControlsEx(&controls)) return FALSE;
    WNDCLASSEXW wc; ZeroMemory(&wc,sizeof(wc)); wc.cbSize=sizeof(wc); wc.hInstance=g_hInst;
    wc.lpfnWndProc=HsViewportProc; wc.hCursor=LoadCursorW(NULL,IDC_ARROW); wc.lpszClassName=L"TestsHubPageViewport";
    if (!RegisterClassExW(&wc) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS) return FALSE;
    g_hsRoot=owner;
    g_hsViewport=CreateWindowExW(WS_EX_CONTROLPARENT,wc.lpszClassName,L"Hub page viewport",
        WS_CHILD|WS_CLIPCHILDREN|WS_CLIPSIBLINGS|WS_HSCROLL|WS_VSCROLL,0,0,1,1,owner,NULL,g_hInst,NULL);
    g_hsTabs=CreateWindowExW(0,WC_TABCONTROLW,L"Hub pages",
        WS_CHILD|WS_VISIBLE|WS_TABSTOP|TCS_BUTTONS|TCS_FLATBUTTONS|TCS_SINGLELINE|TCS_FIXEDWIDTH|TCS_OWNERDRAWFIXED,
        0,0,1,1,owner,(HMENU)(INT_PTR)HS_NAV,g_hInst,NULL);
    if (!g_hsViewport || !g_hsTabs) { HubShellShutdown(); return FALSE; }
    if (!SetWindowSubclass(g_hsTabs,HsTabsProc,1,0)) { HubShellShutdown(); return FALSE; }
    const wchar_t *names[HS_PAGE_COUNT]={L"Home",L"Projects / reports",L"App controls (partial)",L"Settings"};
    for (int i=0;i<HS_PAGE_COUNT;i++) {
        TCITEMW item; ZeroMemory(&item,sizeof(item)); item.mask=TCIF_TEXT; item.pszText=(LPWSTR)names[i];
        if (TabCtrl_InsertItem(g_hsTabs,i,&item)<0) { HubShellShutdown(); return FALSE; }
    }
    HubShellDpi(owner); return TRUE;
}
static HWND HubShellPageParent(HWND owner) {
    HWND root=HubDialogOwner(owner);
    return IsWindowEnabled(root) && HubShellInit(root) ? g_hsViewport : NULL;
}
static BOOL HsValidFocus(HWND page,HWND focus) {
    return focus && IsWindow(focus) && IsChild(page,focus) && IsWindowEnabled(focus) && IsWindowVisible(focus);
}
static BOOL HubShellSelect(HWND owner,int page) {
    HWND root=HubDialogOwner(owner);
    if (page<HS_HOME || page>=HS_PAGE_COUNT || !IsWindowEnabled(root) || !HubShellInit(root)) return FALSE;
    if (page==HS_PROJECTS && !g_hpWindow) HubProjectEnsure(g_hsViewport,1);
    else if (page==HS_APPS) HubControlsEnsure(g_hsViewport);
    else if (page==HS_SETTINGS) HubSettingsEnsure(g_hsViewport);
    HWND next=HsPageWindow(page),previous=HsPageWindow(g_hsPage);
    if (page!=HS_HOME && !next) { TabCtrl_SetCurSel(g_hsTabs,g_hsPage); return FALSE; }
    HWND focus=GetFocus();
    if (previous && IsChild(previous,focus)) g_hsPages[g_hsPage].focus=focus;
    BOOL changing=page!=g_hsPage;
    if (changing) { HpCancelDrag(); HsCloseDropdowns(previous); }
    if (previous && previous!=next) ShowWindow(previous,SW_HIDE);
    g_hsPage=page; g_hoverId=0; TabCtrl_SetCurSel(g_hsTabs,page);
    ShowWindow(g_hsViewport,page==HS_HOME ? SW_HIDE : SW_SHOWNOACTIVATE);
    HubShellLayout(root);
    if (next) {
        ShowWindow(next,SW_SHOWNOACTIVATE);
        HWND resume=g_hsPages[page].focus;
        if (!HsValidFocus(next,resume)) resume=GetNextDlgTabItem(next,NULL,FALSE);
        if ((changing || !IsChild(next,focus)) && HsValidFocus(next,resume)) SetFocus(resume);
        HsFocusVisible();
    } else if (changing) SetFocus(g_hsTabs);
    InvalidateRect(root,NULL,FALSE); return TRUE;
}
static void HubShellDpi(HWND owner) {
    if (!g_hsTabs) return;
    SendMessageW(g_hsTabs,WM_SETFONT,(WPARAM)g_fontBtn,TRUE);
    TabCtrl_SetItemSize(g_hsTabs,S(146,GetWinDpi(owner)),S(32,GetWinDpi(owner)));
    if (g_hpWindow) { HpWindowFonts(g_hpWindow); HpLayout(g_hpWindow); }
    if (g_hcWindow) { HcFonts(); HcLayout(); }
    if (g_setHwnd) HubSettingsLayout();
    HubShellLayout(owner); HsFocusVisible();
}
static BOOL HubShellNotify(LPARAM lp) {
    NMHDR *header=(NMHDR *)lp;
    if (!header || header->hwndFrom!=g_hsTabs || header->idFrom!=HS_NAV || header->code!=TCN_SELCHANGE) return FALSE;
    if (!HubShellSelect(g_hsRoot,TabCtrl_GetCurSel(g_hsTabs))) TabCtrl_SetCurSel(g_hsTabs,g_hsPage);
    SetFocus(g_hsTabs); /* native arrow navigation stays on the tab strip */
    return TRUE;
}
static BOOL HubShellDrawTab(const DRAWITEMSTRUCT *item) {
    if (!item || item->CtlType!=ODT_TAB || item->CtlID!=HS_NAV || item->hwndItem!=g_hsTabs || item->itemID>=HS_PAGE_COUNT) return FALSE;
    HDC dc=item->hDC; int saved=SaveDC(dc),dpi=GetWinDpi(g_hsRoot); RECT r=item->rcItem;
    HBRUSH canvas=CreateSolidBrush(COL_BG); FillRect(dc,&r,canvas); DeleteObject(canvas);
    BOOL selected=(int)item->itemID==g_hsPage;
    HBRUSH brush=CreateSolidBrush(selected ? COL_SKY_BG : COL_BTN_BG);
    HPEN pen=CreatePen(PS_SOLID,1,selected ? COL_SKY : COL_BTN_BORDER);
    HGDIOBJ oldBrush=SelectObject(dc,brush),oldPen=SelectObject(dc,pen);
    InflateRect(&r,-S(2,dpi),-S(1,dpi)); RoundRect(dc,r.left,r.top,r.right,r.bottom,S(10,dpi),S(10,dpi));
    SelectObject(dc,oldBrush); SelectObject(dc,oldPen); DeleteObject(brush); DeleteObject(pen);
    wchar_t text[80]; TCITEMW tab; ZeroMemory(&tab,sizeof(tab)); tab.mask=TCIF_TEXT; tab.pszText=text; tab.cchTextMax=80;
    text[0]=0; TabCtrl_GetItem(g_hsTabs,item->itemID,&tab);
    SelectObject(dc,g_fontBtn); SetBkMode(dc,TRANSPARENT); SetTextColor(dc,COL_TEXT_PRIMARY);
    DrawTextW(dc,text,-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
    if ((item->itemState&ODS_FOCUS) && GetFocus()==g_hsTabs) { InflateRect(&r,-S(3,dpi),-S(3,dpi)); DrawFocusRect(dc,&r); }
    if (saved) RestoreDC(dc,saved); return TRUE;
}
static BOOL HubShellKey(MSG *msg) {
    if (!g_hsRoot || (msg->message!=WM_KEYDOWN && msg->message!=WM_SYSKEYDOWN) || !IsWindowEnabled(g_hsRoot) ||
        (msg->hwnd!=g_hsRoot && !IsChild(g_hsRoot,msg->hwnd))) return FALSE;
    BOOL control=(GetKeyState(VK_CONTROL)&0x8000)!=0;
    if (control && msg->wParam==VK_TAB) {
        int step=(GetKeyState(VK_SHIFT)&0x8000) ? HS_PAGE_COUNT-1 : 1;
        HubShellSelect(g_hsRoot,(g_hsPage+step)%HS_PAGE_COUNT); return TRUE;
    }
    if ((GetKeyState(VK_MENU)&0x8000) && msg->wParam==VK_HOME) { HubShellSelect(g_hsRoot,HS_HOME); return TRUE; }
    if (msg->wParam==VK_F7) { HubControlsOpen(g_hsRoot); return TRUE; }
    if (msg->wParam==VK_F6 || (control && (msg->wParam=='U' || msg->wParam=='P'))) {
        HubProjectOpen(g_hsRoot,msg->wParam=='U' ? 0 : msg->wParam=='P' ? 1 : 2); return TRUE;
    }
    if (msg->wParam==VK_ESCAPE && g_hsPage!=HS_HOME) {
        if (g_hsPage==HS_PROJECTS && g_hpDrag.armed) { HpCancelDrag(); return TRUE; }
        HWND focus=GetFocus(); wchar_t kind[32];
        if (focus && GetClassNameW(focus,kind,32) && !_wcsicmp(kind,L"ComboBox") && SendMessageW(focus,CB_GETDROPPEDSTATE,0,0)) return FALSE;
        HubShellSelect(g_hsRoot,HS_HOME); return TRUE;
    }
    return FALSE;
}
static void HubShellShutdown(void) {
    if (g_hsViewport) DestroyWindow(g_hsViewport);
    if (g_hsTabs) DestroyWindow(g_hsTabs);
    g_hsViewport=g_hsTabs=g_hsRoot=NULL; g_hsLayoutBusy=FALSE; g_hsPage=HS_HOME;
    ZeroMemory(g_hsPages,sizeof(g_hsPages));
}
