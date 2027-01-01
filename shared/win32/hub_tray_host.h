/* Shared Project Hub unified-tray capability.
   The named event exists only while a current Project Hub has successfully
   placed its own notification-area icon. Suite apps open and close it for
   each probe; they do not retain a handle, so the event disappears promptly
   when Hub exits or crashes and each app can restore its own fallback icon. */
#ifndef TESTS_SUITE_HUB_TRAY_HOST_H
#define TESTS_SUITE_HUB_TRAY_HOST_H

#define HUB_TRAY_HOST_EVENT L"Local\\Tests_ProjectHub_UnifiedTray_v1"

static inline int SuiteHubOwnsTray(void) {
    HANDLE event = OpenEventW(SYNCHRONIZE, FALSE, HUB_TRAY_HOST_EVENT);
    if (!event) return 0;
    CloseHandle(event);
    return 1;
}

/* Reconcile an initialized companion icon on its existing UI timer. Shell
   results are not durable state: a failed delete may leave the icon present
   OR already absent. Retry the idempotent delete on EVERY host-owned tick,
   even if a previous attempt/broadcast cleared the local visible flag. This
   avoids both a stranded duplicate and a stale "visible" flag that prevents
   fallback recovery after Hub exits. No extra timer/startup route is added.

   Without a readable host, verify the fallback using callback-only MODIFY
   (never replay a notification). Re-add a silently lost icon; if Explorer
   already has the same HWND/uID after a delayed broadcast or ambiguous delete,
   recover it via MODIFY rather than treating duplicate ADD as icon loss.
   Only Notes/Weather negotiate version 4; other callback contracts stay put. */
static inline int SuiteReconcileTrayIcon(NOTIFYICONDATAW *icon, int visible,
                                          int version4) {
    if (!icon || !icon->cbSize) return 0;
    if (SuiteHubOwnsTray()) {
        Shell_NotifyIconW(NIM_DELETE, icon);
        return 0;
    }

    NOTIFYICONDATAW probe = *icon;
    probe.uFlags = NIF_MESSAGE;
    if (visible && Shell_NotifyIconW(NIM_MODIFY, &probe)) return 1;
    if (!Shell_NotifyIconW(NIM_ADD, icon) &&
        !Shell_NotifyIconW(NIM_MODIFY, &probe)) return 0;
    if (version4) {
        icon->uVersion = NOTIFYICON_VERSION_4;
        Shell_NotifyIconW(NIM_SETVERSION, icon);
    }
    return 1;
}

/* Explorer broadcasts this registered message after it rebuilds the
   notification area. Callers use it to reconcile their fallback icon;
   the Hub performs the same restoration for the unified icon. */
static inline UINT SuiteTaskbarCreatedMessage(void) {
    static UINT message = 0;
    if (!message) message = RegisterWindowMessageW(L"TaskbarCreated");
    return message;
}

#endif
