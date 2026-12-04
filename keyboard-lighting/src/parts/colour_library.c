/* Local named colours/palettes. Whole-look presets.ini and Windows picker
   custom boxes remain separate and are never migrated, deleted or rewritten. */
#include "colour_library_store.h"
static int g_colourSwatch = 0;
enum {
    LIB_LIST = 1001, LIB_NAME, LIB_BAND, LIB_PREVIEW, LIB_STATUS,
    LIB_SAVE_PALETTE, LIB_SAVE_COLOUR, LIB_UPDATE, LIB_RENAME, LIB_DELETE
};
typedef struct {
    ColourLibrary lib;
    int selected, zone;
    BOOL saving, readable;
    HBRUSH brush;
} ColourDialog;

static HWND ColourChild(HWND parent, const wchar_t *cls, const wchar_t *label,
                         DWORD style, int id, int x, int y, int w, int h) {
    RECT r = {x,y,x+w,y+h}; MapDialogRect(parent,&r);
    HWND child = CreateWindowExW(0,cls,label,WS_CHILD|WS_VISIBLE|style,r.left,r.top,
                                 r.right-r.left,r.bottom-r.top,parent,(HMENU)(INT_PTR)id,GetModuleHandleW(NULL),NULL);
    if (child) SendMessageW(child,WM_SETFONT,SendMessageW(parent,WM_GETFONT,0,0),FALSE);
    return child;
}

static GroupCfg *ColourDialogGroup(const ColourDialog *ctx) { return ctx->zone ? &g_cfg.bar : &g_cfg.kbd; }

static void ColourDialogStatus(HWND hwnd,const wchar_t *message) { SetDlgItemTextW(hwnd,LIB_STATUS,message); }

static void ColourDialogBands(HWND hwnd,ColourDialog *ctx) {
    HWND band=GetDlgItem(hwnd,LIB_BAND);SendMessageW(band,CB_RESETCONTENT,0,0);
    int count=ColourDialogGroup(ctx)->swatchCount;
    for(int i=0;i<count;i++) {
        wchar_t label[24];_snwprintf(label,23,L"Band %d",i+1);
        SendMessageW(band,CB_ADDSTRING,0,(LPARAM)label);
    }
    if(g_colourSwatch>=count) g_colourSwatch=0;
    SendMessageW(band,CB_SETCURSEL,(WPARAM)g_colourSwatch,0);
}

static void ColourDialogList(HWND hwnd,ColourDialog *ctx) {
    HWND list=GetDlgItem(hwnd,LIB_LIST);SendMessageW(list,LB_RESETCONTENT,0,0);
    int selected=-1;
    for(int s=0;s<COLOUR_LIBRARY_MAX;s++) if(ctx->lib.entry[s].name[0]) {
        int row=(int)SendMessageW(list,LB_ADDSTRING,0,(LPARAM)ctx->lib.entry[s].name);
        SendMessageW(list,LB_SETITEMDATA,(WPARAM)row,(LPARAM)s);
        if(s==ctx->selected) selected=row;
    }
    SendMessageW(list,LB_SETCURSEL,(WPARAM)selected,0);
    BOOL found=selected>=0;
    const int actions[]={IDOK,LIB_UPDATE,LIB_RENAME,LIB_DELETE};
    for(int i=0;i<4;i++) EnableWindow(GetDlgItem(hwnd,actions[i]),found);
    EnableWindow(GetDlgItem(hwnd,LIB_SAVE_PALETTE),ctx->readable);
    EnableWindow(GetDlgItem(hwnd,LIB_SAVE_COLOUR),ctx->readable);
    if(found) SetDlgItemTextW(hwnd,LIB_NAME,ctx->lib.entry[ctx->selected].name);
    InvalidateRect(GetDlgItem(hwnd,LIB_PREVIEW),NULL,FALSE);
}

/* Reusing colours never copies a source output's effect, On, brightness or
   calibration, even if a linked peer was changed externally in the meantime. */
static BOOL ColourDialogApply(ColourDialog *ctx,int band) {
    GroupCfg *group=ColourDialogGroup(ctx);
    if(ctx->selected<0 || ctx->selected>=COLOUR_LIBRARY_MAX ||
       !ApplyLibraryColour(&ctx->lib.entry[ctx->selected],group,band)) return FALSE;
    if(g_cfg.link) {
        GroupCfg *peer=ctx->zone?&g_cfg.kbd:&g_cfg.bar;
        peer->swatchCount=group->swatchCount;
        memcpy(peer->swatches,group->swatches,sizeof(peer->swatches));
        memcpy(peer->widths,group->widths,sizeof(peer->widths));
    }
    return TRUE;
}

static void ColourDialogStore(HWND hwnd,ColourDialog *ctx,int action) {
    SavedColour wanted;
    int slot=ctx->selected;
    if(action==LIB_UPDATE && slot>=0 && MessageBoxW(hwnd,
        L"Replace the selected library entry with this output's current colours? Its name stays the same.",
        L"Update saved colour / palette",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES) return;
    if(action==LIB_DELETE) {
        if(slot<0) return;
        if(MessageBoxW(hwnd,L"Delete this library entry? Current lighting and other saved entries will stay unchanged.",
                       L"Delete saved colour / palette",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES) return;
    } else {
        GroupCfg *group=ColourDialogGroup(ctx);
        if(action==LIB_RENAME) {
            if(slot<0) return;
            wanted=ctx->lib.entry[slot];
        } else {
            int band=(int)SendDlgItemMessageW(hwnd,LIB_BAND,CB_GETCURSEL,0,0);
            BOOL single=action==LIB_SAVE_COLOUR || (action==LIB_UPDATE && slot>=0 && ctx->lib.entry[slot].count==1);
            if(action==LIB_UPDATE && slot<0) return;
            if((single && band<0) || !CaptureLibraryColour(&wanted,group,single?band:-1)) return;
        }
        if(action==LIB_UPDATE) {
            wcscpy(wanted.name,ctx->lib.entry[slot].name);
        } else {
            wchar_t name[COLOUR_NAME_MAX];
            GetDlgItemTextW(hwnd,LIB_NAME,name,COLOUR_NAME_MAX);
            if(!ColourName(wanted.name,name)) {
                ColourDialogStatus(hwnd,L"Enter a name (1-47 characters, no control characters).");return;
            }
        }
        if(action==LIB_SAVE_PALETTE || action==LIB_SAVE_COLOUR) slot=-1; /* NEVER overwrite on Save new */
    }
    int result=StoreColourLibrary(&ctx->lib,&slot,action==LIB_DELETE?NULL:&wanted);
    const wchar_t *messages[]={L"Saved to the colour library.",L"Could not save. Existing library kept; check the local profile file.",
        L"All 32 entries are full. Delete one or explicitly Update a selected entry.",
        L"Name is invalid or already used. Choose another, or explicitly Update / Rename.",
        L"Library changed outside this window. Close and reopen before editing that entry."};
    if(result==LIBRARY_OK) {
        ctx->selected=slot;ColourDialogList(hwnd,ctx);
        if(action==LIB_DELETE) SetDlgItemTextW(hwnd,LIB_NAME,L"");
        ColourDialogStatus(hwnd,action==LIB_DELETE?L"Deleted. Current lighting is unchanged.":messages[result]);
    } else ColourDialogStatus(hwnd,messages[result]);
}

/* Owner-drawn buttons/previews use the same rounded rasteriser as the panel. */
static void ColourDialogDraw(HWND hwnd,ColourDialog *ctx,const DRAWITEMSTRUCT *draw) {
    int w=draw->rcItem.right-draw->rcItem.left,h=draw->rcItem.bottom-draw->rcItem.top;
    if(w<1 || h<1) return;
    BITMAPINFO bmi;ZeroMemory(&bmi,sizeof(bmi));
    bmi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bmi.bmiHeader.biWidth=w;bmi.bmiHeader.biHeight=-h;
    bmi.bmiHeader.biPlanes=1;bmi.bmiHeader.biBitCount=32;bmi.bmiHeader.biCompression=BI_RGB;
    uint32_t *pixels=NULL;
    HBITMAP bitmap=CreateDIBSection(draw->hDC,&bmi,DIB_RGB_COLORS,(void **)&pixels,NULL,0);
    HDC dc=bitmap?CreateCompatibleDC(draw->hDC):NULL;
    if(!bitmap || !dc) { if(bitmap) DeleteObject(bitmap);return; }
    HGDIOBJ old=SelectObject(dc,bitmap);
    SelectObject(dc,(HFONT)SendMessageW(hwnd,WM_GETFONT,0,0));SetBkMode(dc,TRANSPARENT);
    FillCanvasRect(pixels,w,h,0,0,w,h,COL_BG);
    int dpi=GetWinDpi(hwnd);
    RECT r={S(1,dpi),S(1,dpi),w-S(1,dpi),h-S(1,dpi)};
    if(draw->CtlType==ODT_LISTBOX) {
        if(draw->itemID!=(UINT)-1 && draw->itemData<COLOUR_LIBRARY_MAX) {
            const SavedColour *e=&ctx->lib.entry[draw->itemData];
            BOOL selected=(draw->itemState&ODS_SELECTED)!=0;
            SmoothRoundRect(pixels,w,h,&r,(float)S(5,dpi),selected?COL_SEC_HOV:COL_BG,
                            selected?COL_HOVER_RIM:COL_BG,0,h);
            RECT text={S(8,dpi),0,w-S(58,dpi),h};
            SetTextColor(dc,selected?COL_TEXT:COL_MUTED);
            DrawTextW(dc,e->name,-1,&text,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
            for(int c=0;c<e->count && c<3;c++) {
                RECT sw={w-S(49-c*15,dpi),S(7,dpi),w-S(36-c*15,dpi),h-S(7,dpi)};
                SmoothRoundRect(pixels,w,h,&sw,(float)S(3,dpi),e->colours[c],COL_BORDER,0,h);
            }
        }
    } else if(draw->CtlID==LIB_PREVIEW) {
        SavedColour current;
        const SavedColour *e;
        if(ctx->selected>=0) e=&ctx->lib.entry[ctx->selected];
        else { CaptureLibraryColour(&current,ColourDialogGroup(ctx),-1);e=&current; }
        wchar_t label[96];
        if(ctx->selected>=0) _snwprintf(label,95,e->count==1?L"Saved colour - choose target band below":L"Saved palette - %d colours + widths",e->count);
        else _snwprintf(label,95,L"Current palette - %d colours",e->count);
        RECT text={0,0,w,S(24,dpi)};SetTextColor(dc,COL_TEXT);
        DrawTextW(dc,label,-1,&text,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
        for(int c=0;c<e->count;c++) {
            int cell=(w-S(4,dpi)*(e->count-1))/e->count;
            RECT sw={c*(cell+S(4,dpi)),S(30,dpi),c*(cell+S(4,dpi))+cell,h-S(1,dpi)};
            SmoothRoundRect(pixels,w,h,&sw,(float)S(5,dpi),e->colours[c],COL_BORDER,0,h);
        }
    } else {
        BOOL enabled=(draw->itemState&ODS_DISABLED)==0;
        BOOL pressed=(draw->itemState&ODS_SELECTED)!=0;
        SmoothRoundRect(pixels,w,h,&r,(float)S(7,dpi),pressed?COL_SEC_HOV:COL_SEC_BTN,
                        (draw->itemState&ODS_FOCUS)?COL_ACCENT:COL_BTN_BORDER,0,h);
        wchar_t label[80];GetWindowTextW(draw->hwndItem,label,80);SetTextColor(dc,enabled?COL_TEXT:COL_TELEMETRY);
        DrawTextW(dc,label,-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
    }
    BitBlt(draw->hDC,draw->rcItem.left,draw->rcItem.top,w,h,dc,0,0,SRCCOPY);
    SelectObject(dc,old);DeleteDC(dc);DeleteObject(bitmap);
}

static INT_PTR CALLBACK ColourDialogProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    ColourDialog *ctx=(ColourDialog *)GetWindowLongPtrW(hwnd,DWLP_USER);
    if(msg==WM_INITDIALOG) {
        ctx=(ColourDialog *)lp;SetWindowLongPtrW(hwnd,DWLP_USER,(LONG_PTR)ctx);
        ctx->brush=CreateSolidBrush(COL_BG);ApplyModernWindowFrame(hwnd);
        SetWindowTextW(hwnd,ctx->zone?L"Colour library - Bar":L"Colour library - Keyboard");
        ColourChild(hwnd,L"STATIC",L"Colours replace one band; palettes replace colours + widths only.\nEffects, brightness, device balance and whole-look patterns stay separate.",SS_LEFT,0,12,8,376,26);
        ColourChild(hwnd,L"LISTBOX",L"",WS_TABSTOP|WS_VSCROLL|WS_BORDER|LBS_NOTIFY|LBS_OWNERDRAWFIXED|LBS_HASSTRINGS,LIB_LIST,12,40,188,154);
        ColourChild(hwnd,L"STATIC",L"",SS_OWNERDRAW,LIB_PREVIEW,212,40,176,42);
        ColourChild(hwnd,L"STATIC",L"Name",SS_LEFT,0,212,91,176,12);
        HWND name=ColourChild(hwnd,L"EDIT",L"",WS_BORDER|WS_TABSTOP|ES_AUTOHSCROLL,LIB_NAME,212,104,176,15);
        SendMessageW(name,EM_SETLIMITTEXT,COLOUR_NAME_MAX-1,0);
        ColourChild(hwnd,L"BUTTON",L"Save palette (new)",WS_TABSTOP|BS_OWNERDRAW,LIB_SAVE_PALETTE,212,126,85,20);
        ColourChild(hwnd,L"BUTTON",L"Save colour (new)",WS_TABSTOP|BS_OWNERDRAW,LIB_SAVE_COLOUR,303,126,85,20);
        ColourChild(hwnd,L"STATIC",L"Colour target / source:",SS_LEFT,0,212,153,100,12);
        ColourChild(hwnd,L"COMBOBOX",L"",WS_TABSTOP|WS_VSCROLL|CBS_DROPDOWNLIST,LIB_BAND,315,150,73,120);
        ColourChild(hwnd,L"BUTTON",L"Use selected entry",WS_TABSTOP|BS_OWNERDRAW,IDOK,212,173,176,21);
        struct {int id,x;const wchar_t *label;} buttons[]={{LIB_UPDATE,12,L"Update selected"},{LIB_RENAME,108,L"Rename"},{LIB_DELETE,204,L"Delete"},{IDCANCEL,300,L"Close"}};
        for(int i=0;i<4;i++) ColourChild(hwnd,L"BUTTON",buttons[i].label,WS_TABSTOP|BS_OWNERDRAW,buttons[i].id,buttons[i].x,202,88,21);
        ColourChild(hwnd,L"STATIC",L"",SS_LEFT,LIB_STATUS,12,229,376,24);
        const int required[]={LIB_LIST,LIB_NAME,LIB_PREVIEW,LIB_BAND,LIB_STATUS,LIB_SAVE_PALETTE,LIB_SAVE_COLOUR,LIB_UPDATE,LIB_RENAME,LIB_DELETE,IDOK,IDCANCEL};
        for(unsigned i=0;i<sizeof(required)/sizeof(required[0]);i++) {
            if(!GetDlgItem(hwnd,required[i])) {EndDialog(hwnd,-1);return TRUE;}
        }
        ctx->readable=LoadColourLibrary(&ctx->lib);
        if(!ctx->readable) ZeroMemory(&ctx->lib,sizeof(ctx->lib));
        ColourDialogBands(hwnd,ctx);ColourDialogList(hwnd,ctx);
        ColourDialogStatus(hwnd,ctx->readable?L"New captures current colours. Update replaces the selected entry. Use applies saved colours. 32 entries; no automatic overwrite.":L"Cannot read the existing library. No entries will be overwritten. Check colour-library.txt in the local profile.");
        if(ctx->saving) { SetFocus(name);return FALSE; }
        return TRUE;
    }
    if(!ctx) return FALSE;
    switch(msg) {
    case WM_MEASUREITEM:
        ((MEASUREITEMSTRUCT *)lp)->itemHeight=(UINT)S(28,GetWinDpi(hwnd));return TRUE;
    case WM_DRAWITEM:
        ColourDialogDraw(hwnd,ctx,(const DRAWITEMSTRUCT *)lp);return TRUE;
    case WM_CTLCOLORDLG: case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX:
        SetTextColor((HDC)wp,COL_TEXT);SetBkColor((HDC)wp,COL_BG);return (INT_PTR)ctx->brush;
    case WM_COMMAND: {
        int id=LOWORD(wp);
        if(id==IDCANCEL) { EndDialog(hwnd,IDCANCEL);return TRUE; }
        if(id==LIB_LIST && (HIWORD(wp)==LBN_SELCHANGE || HIWORD(wp)==LBN_DBLCLK)) {
            int row=(int)SendDlgItemMessageW(hwnd,LIB_LIST,LB_GETCURSEL,0,0);
            ctx->selected=row>=0?(int)SendDlgItemMessageW(hwnd,LIB_LIST,LB_GETITEMDATA,(WPARAM)row,0):-1;
            ColourDialogList(hwnd,ctx);
            if(HIWORD(wp)!=LBN_DBLCLK) return TRUE;
            id=IDOK;
        }
        if(id==IDOK) {
            if(ctx->selected<0) return TRUE;
            int band=(int)SendDlgItemMessageW(hwnd,LIB_BAND,CB_GETCURSEL,0,0);
            if(ColourDialogApply(ctx,band)) {
                FlushLiveApply();ColourDialogBands(hwnd,ctx);InvalidateRect(g_hwnd,NULL,FALSE);
                ColourDialogStatus(hwnd,g_panelSaveFailed?L"Applied live, but panel settings could not be saved. The library entry is still safe.":
                    L"Applied colours / widths only. Effects, brightness and white balance are unchanged.");
            }
            return TRUE;
        }
        if(id>=LIB_SAVE_PALETTE && id<=LIB_DELETE) { if(ctx->readable) ColourDialogStore(hwnd,ctx,id);return TRUE; }
        if(id==LIB_BAND && HIWORD(wp)==CBN_SELCHANGE) {
            g_colourSwatch=(int)SendDlgItemMessageW(hwnd,LIB_BAND,CB_GETCURSEL,0,0);return TRUE;
        }
        break;
    }
    case WM_CLOSE: EndDialog(hwnd,IDCANCEL);return TRUE;
    case WM_DESTROY: if(ctx->brush) {DeleteObject(ctx->brush);ctx->brush=NULL;}return TRUE;
    }
    return FALSE;
}

static void OpenColourLibrary(HWND hwnd,BOOL saving) {
    /* No packed child-template construction: the empty native dialog owns
       keyboard navigation/modal lifetime; controls are laid out in dialog units. */
    union { DLGTEMPLATE align; BYTE bytes[128]; } buffer;
    ZeroMemory(&buffer,sizeof(buffer));
    DLGTEMPLATE *dialog=(DLGTEMPLATE *)buffer.bytes;
    dialog->style=WS_POPUP|WS_CAPTION|WS_SYSMENU|DS_MODALFRAME|DS_CENTER|DS_SETFONT;
    dialog->cx=400;dialog->cy=260;
    WORD *tail=(WORD *)(buffer.bytes+18); /* Win32 standard template wire header */
    *tail++=0;*tail++=0;*tail++=0;*tail++=9;
    static const wchar_t face[]=L"Segoe UI";memcpy(tail,face,sizeof(face));
    ColourDialog ctx;ZeroMemory(&ctx,sizeof(ctx));ctx.selected=-1;ctx.zone=g_tab==1;ctx.saving=saving;
    INT_PTR result=DialogBoxIndirectParamW(GetModuleHandleW(NULL),dialog,hwnd,ColourDialogProc,(LPARAM)&ctx);
    if(result==-1) MessageBoxW(hwnd,L"Could not open the colour library. No saved entries were changed.",L"Colour library",MB_OK|MB_ICONWARNING);
}
