/* Optional capability advertisement for guarded, owning-UI reveal.
   Include after windows.h and window_reveal.h. This property is routing only,
   never sender authentication or authority to run a command. Older windows do
   not advertise it and retain the existing compatibility route. */
#ifndef TESTS_SUITE_WINDOW_REVEAL_READY_H
#define TESTS_SUITE_WINDOW_REVEAL_READY_H

#define SUITE_WINDOW_REVEAL_READY_NAME L"Tests.Suite.RevealWindow.Guarded.v1"
#define SUITE_WINDOW_REVEAL_READY_VALUE ((HANDLE)(UINT_PTR)1)

static inline BOOL SuiteWindowRevealReady(HWND window) {
    return window && GetPropW(window, SUITE_WINDOW_REVEAL_READY_NAME) == SUITE_WINDOW_REVEAL_READY_VALUE;
}

/* Call only after this window admitted the existing show-only message. */
static inline BOOL SuiteAdvertiseWindowReveal(HWND window) {
    return SetPropW(window, SUITE_WINDOW_REVEAL_READY_NAME, SUITE_WINDOW_REVEAL_READY_VALUE);
}

static inline void SuiteClearWindowReveal(HWND window) {
    RemovePropW(window, SUITE_WINDOW_REVEAL_READY_NAME);
}

/* TRUE means the current receiver owns this attempt, even if posting fails.
   Never echo it into an unguarded event/file timer after rejection or failure. */
static inline BOOL SuiteTryGuardedWindowReveal(HWND window) {
    if (!SuiteWindowRevealReady(window)) return FALSE;
    (void)SuitePostWindowReveal(window);
    return TRUE;
}

/* A Hub retry must carry the original owner's input, not reauthorize an old
   Open using whatever input most recently started a different Windows action. */
static inline BOOL SuitePostWindowRevealForInput(HWND window, DWORD expectedInput) {
    UINT message = SuiteWindowRevealMessage();
    LASTINPUTINFO input = { sizeof(input), 0 };
    return message && GetLastInputInfo(&input) && input.dwTime == expectedInput &&
           PostMessageW(window, message, (WPARAM)(DWORD)GetTickCount64(), (LPARAM)expectedInput);
}

#endif
