/* AgentNotes - quick notes from the owner straight to the agent workspace.
 *
 * Notes use a discovered receiver: a paired hosted inbox, or the legacy
 * session bridge. Unavailable/unapproved receivers leave the durable outbox
 * on this PC. Saved means receiver persistence, not an agent read; Read needs
 * a later real inbox checkpoint and explicit acknowledgement.
 *
 * Agent Notes also watches the same session while it is running. When the
 * agent publishes a generic waiting-for-input state, a notification-area
 * alert is shown once. The Windows visual alert is on by default; its normal
 * system sound is an explicit, persisted opt-in, never custom mixed audio.
 * Closing the window keeps this watcher in the notification area. The app
 * deliberately does not register itself to start at sign-in.
 */
#include <windows.h>
#include <richedit.h>
#include <windowsx.h>
#include <winhttp.h>
#include <commctrl.h>
#include <shellapi.h>
#include <bcrypt.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include "../../shared/win32/hub_tray_host.h"
#include "../../shared/win32/window_reveal.h"

#define APP_TITLE_W   L"Agent Notes"
#define MUTEX_NAME    L"Local\\Tests_AgentNotes_SingleInstance_v1"
#define SHOW_EVENT    L"Local\\Tests_AgentNotes_Show_v1"

/* Soft Slate palette - exact tokens from docs/UI_STYLE_GUIDE.md */
/* The palette follows the Windows app theme, exactly like the lighting
   flyout does. These are globals, not defines: InitPalette fills them before
   the first window exists. The dark values are the original slate scheme;
   the light values keep every text-on-surface pair at reading contrast. */
static COLORREF COL_BG, COL_CARD, COL_INPUT, COL_TXT, COL_MUTED, COL_ACCENT;
static COLORREF COL_WARN, COL_GOOD, COL_DIV, COL_HOT, COL_CARD_BD;

static int AppsUseLightTheme(void) {
    DWORD val = 0, sz = sizeof(val);
    LSTATUS st = RegGetValueW(HKEY_CURRENT_USER,
                              L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                              L"AppsUseLightTheme", RRF_RT_REG_DWORD, NULL, &val, &sz);
    if (st != ERROR_SUCCESS) return 0;
    return val != 0;
}

static void InitPalette(void) {
    if (AppsUseLightTheme()) {
        COL_BG      = RGB(247, 248, 250);
        COL_CARD    = RGB(255, 255, 255);
        COL_INPUT   = RGB(238, 241, 246);
        COL_TXT     = RGB(23, 27, 36);
        COL_MUTED   = RGB(88, 97, 114);
        COL_ACCENT  = RGB(2, 108, 163);
        COL_WARN    = RGB(146, 84, 6);
        COL_GOOD    = RGB(4, 108, 78);
        COL_DIV     = RGB(206, 212, 222);
        COL_HOT     = RGB(140, 150, 170);
        COL_CARD_BD = RGB(221, 226, 235);
    } else {
        COL_BG      = RGB(24, 27, 36);
        COL_CARD    = RGB(34, 39, 52);
        COL_INPUT   = RGB(43, 49, 66);
        COL_TXT     = RGB(236, 239, 246);
        COL_MUTED   = RGB(154, 163, 184);
        COL_ACCENT  = RGB(56, 189, 248);
        COL_WARN    = RGB(251, 191, 36);
        COL_GOOD    = RGB(52, 211, 153);
        COL_DIV     = RGB(58, 66, 86);
        COL_HOT     = RGB(82, 94, 122);
        COL_CARD_BD = RGB(56, 64, 84);
    }
}

#ifndef EM_SETBKGNDCOLOR
#define EM_SETBKGNDCOLOR (WM_USER + 67)   /* rich edit background color */
#endif

enum { BTN_SEND = 0, BTN_COUNT };
enum { TIMER_FLUSH = 1, TIMER_SPIN = 2, TIMER_WATCH = 3, TIMER_TRAY_SYNC = 4 };
enum { ID_TRAY_OPEN = 201, ID_TRAY_SOUND = 202, ID_TRAY_EXIT = 203 };
#define ID_EDIT_NOTE   102
#define ID_OPEN_FALLBACK 103
#define NOTES_FALLBACK_URL L"https://docs.google.com/document/d/1XRzQ4yhq2slvH1E2r2t9c7uK-vGcI1EBAxQOmSZArN8/edit"
/* Project Hub sends this standard WM_COMMAND before it replaces the EXE.
   Keep it equal to the tray Exit command so hidden watcher windows exit too. */
#define AGENT_NOTES_EXIT_COMMAND ID_TRAY_EXIT
#define WM_TRAYICON     (WM_APP + 29)
#define WM_NOTES_STATUS (WM_APP + 30)

#define HINT_TEXT  L"Type a note for the agent. It is safely queued if the session is away."
#define HIST_MAX   20
#define HIST_SHOW  3

static HINSTANCE g_hInst;
static HWND      g_hwnd, g_hNote;
static HWND      g_hFallback;
static HFONT     g_fontUI, g_fontTitle, g_fontBtn;
static HBRUSH    g_bgBrush;
static UINT      g_dpi = 96;
static int       g_fit = 100;      /* uniform shrink so the window always fits the screen */
static int       g_hoverBtn = -1;
static HANDLE    g_showEvent = NULL;
static NOTIFYICONDATAW g_nid;
static int       g_trayVisible = 0;  /* Hub owns the one suite icon when present */

static wchar_t   g_link[256] = L"";
static wchar_t   g_deviceKey[80] = L""; /* user-profile capability; never diagnostics */
static wchar_t   g_cfgDir[MAX_PATH] = L"";
static wchar_t   g_cfgPath[MAX_PATH] = L"";
static wchar_t   g_histPath[MAX_PATH] = L"";
static wchar_t   g_outboxDir[MAX_PATH] = L"";
static wchar_t   g_receiptDir[MAX_PATH] = L"";
static int       g_storageReady = 0;
static int       g_sessionOnline = 0;
static wchar_t   g_status[256] = L"Ready to keep notes locally; direct delivery depends on a reachable active session.";
static int       g_lastOk = -1;          /* -1 unknown, 0 failed, 1 delivered */
static int       g_sending = 0;
static int       g_noteHint = 1;         /* note box is showing the hint */
static int       g_quitting = 0;
static int       g_waitSound = 0;        /* off until the owner explicitly opts in */
static wchar_t   g_seenWait[80] = L"";   /* persisted: avoids alerting again on restart */
static wchar_t   g_activeWait[80] = L"";

static int S(int px) {
    return MulDiv(MulDiv(px, (int)g_dpi, 96), g_fit, 100);
}

/* Dark title bar + full Windows 11 rounded corners (same as the hub). */
typedef HRESULT (WINAPI *PFN_DwmSetWindowAttribute)(HWND, DWORD, LPCVOID, DWORD);

static void ApplyModernWindowFrame(HWND hwnd) {
    HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
    if (!dwm) return;
    PFN_DwmSetWindowAttribute setAttr =
        (PFN_DwmSetWindowAttribute)(void *)GetProcAddress(dwm, "DwmSetWindowAttribute");
    if (setAttr) {
        BOOL dark = TRUE;
        DWORD cornerPref = 2;   /* DWMWCP_ROUND */
        COLORREF captionCol = COL_BG;
        COLORREF borderCol  = COL_DIV;
        setAttr(hwnd, 20, &dark, sizeof(dark));
        setAttr(hwnd, 19, &dark, sizeof(dark));
        setAttr(hwnd, 33, &cornerPref, sizeof(cornerPref));
        setAttr(hwnd, 35, &captionCol, sizeof(captionCol));
        setAttr(hwnd, 34, &borderCol, sizeof(borderCol));
    }
    FreeLibrary(dwm);
}

static UINT GetWinDpi(HWND h) {
    UINT (WINAPI *pfn)(HWND) = (UINT (WINAPI *)(HWND))
        GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow");
    return (pfn && h) ? pfn(h) : 96;
}


/* ---- modularized (unity build): each section lives in its own file under
      parts/ and is textually included here IN ORIGINAL ORDER, so agent_notes.c
      is still ONE translation unit. Edit the part files; the build compiles
      this one file. ---- */
#include "parts/notes_protocol.h"
#include "parts/notes_network.h"
#include "parts/config_outbox.c"
#include "parts/http_agent.c"
#include "parts/outbox_delivery.c"
#include "parts/wait_alerts.c"
#include "../../shared/win32/suite_emblem.c"
#include "parts/emblem.c"
#include "parts/window_activation.c"
#include "parts/ui.c"
#include "parts/entry.c"
