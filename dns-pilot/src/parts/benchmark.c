/* ---- bounded benchmark, owned workers, UI-thread publication ----
   There is no detached coordinator or completion-message race. The existing
   UI timer polls owned handles with a ZERO wait, and retires a run only after
   every worker exits. A run's storage is never reused while a worker owns it. */
#define TEST_BUDGET_MS 45000ULL
#define TEST_WORKERS 8

typedef struct TestRun {
    Row rows[128];
    volatile LONG ready[128];
    volatile LONG next, stop, expired;
    HANDLE workers[TEST_WORKERS];
    int rowCount, hasGlobalV6, expiredShown;
    ULONGLONG deadline;
} TestRun;
static TestRun g_test;
static int g_testQueued = 0, g_testQueuedAuto = 0;
static int DnsBackgroundBusy(void);
static void CancelAutomaticWork(void);

static int TestRemaining(TestRun *run, int limit) {
    if (InterlockedCompareExchange(&run->stop, 0, 0) ||
        InterlockedCompareExchange(&g_exitStop, 0, 0)) return 0;
    ULONGLONG now = GetTickCount64();
    if (now >= run->deadline) {
        InterlockedExchange(&run->expired, 1);
        return 0;
    }
    ULONGLONG left = run->deadline - now;
    return left < (ULONGLONG)limit ? (int)left : limit;
}

static void ProbeRow(Row *r, TestRun *run) {
    int got = 0, strikes = 0;
    if (r->family == 6 && !run->hasGlobalV6) return;
    r->tested = 1;
    for (int k = 0; k < 3; k++) {
        int budget = TestRemaining(run, k == 0 ? 900 : 500);
        if (!budget) break;
        int ms = 0;
        if (DnsProbe(r->ip, r->family, budget, &ms)) r->ms[got++] = ms;
        else if (++strikes >= 2) break;
    }
    if (got == 0) {
        for (int k = 0; k < 2; k++) {
            int budget = TestRemaining(run, 700);
            if (!budget) break;
            int ms = 0;
            if (DnsProbeTcp(r->ip, r->family, budget, &ms)) {
                r->ms[got++] = ms;
                r->usedTcp = 1;
            }
        }
    }
    if (got > 0) {
        r->ok = 1;
        if (got == 3) r->med = Median3(r->ms);
        else {
            int sum = 0;
            for (int k = 0; k < got; k++) sum += r->ms[k];
            r->med = sum / got;
        }
    }
    for (int k = got; k < 3; k++) r->ms[k] = -1;
}

static DWORD WINAPI TestWorker(LPVOID param) {
    TestRun *run = (TestRun *)param;
    while (TestRemaining(run, 1)) {
        int i = (int)InterlockedIncrement(&run->next) - 1;
        if (i >= run->rowCount) break;
        Row result = run->rows[i];
        ProbeRow(&result, run);
        run->rows[i] = result;
        /* Release/acquire via Interlocked: paint never sees a half-written row. */
        InterlockedExchange(&run->ready[i], 1);
    }
    return 0;
}

static void RankTestRows(void) {
    g_best4 = g_best6 = -1;
    for (int fam = 4; fam <= 6; fam += 2) {
        for (int pass = 0; pass < g_rowCount; pass++) {
            int pick = -1;
            for (int i = 0; i < g_rowCount; i++) {
                Row *r = &g_rows[i];
                if (r->family != fam || !r->ok || r->rank != 0) continue;
                if (pick < 0 || r->med < g_rows[pick].med) pick = i;
            }
            if (pick < 0) break;
            g_rows[pick].rank = pass + 1;
            if (pass == 0) {
                if (fam == 4) g_best4 = pick; else g_best6 = pick;
            }
        }
    }
}

/* 0 pending/idle; 1 completed; -1 partial/expired. No message can later apply
   a previous run's winners to a newer test or to newly disabled Auto-Pilot. */
static int PollTest(void) {
    if (!g_testing) return 0;
    int alive = 0, completed = 0;
    for (int i = 0; i < TEST_WORKERS; i++) {
        HANDLE h = g_test.workers[i];
        if (!h) continue;
        if (WaitForSingleObject(h, 0) == WAIT_OBJECT_0) {
            CloseHandle(h);
            g_test.workers[i] = NULL;
        } else alive++;   /* WAIT_FAILED is NOT proof of worker exit. */
    }
    /* A delayed UI timer must not expire workers that already finished within
       their own budget (for example while a native menu/drag loop was busy). */
    if (alive && GetTickCount64() >= g_test.deadline) {
        InterlockedExchange(&g_test.expired, 1);
        InterlockedExchange(&g_test.stop, 1);
        g_autoRun = 0;
    }
    for (int i = 0; i < g_test.rowCount; i++) {
        if (InterlockedCompareExchange(&g_test.ready[i], 0, 0)) {
            g_rows[i] = g_test.rows[i];
            completed++;
        }
    }
    int expired = InterlockedCompareExchange(&g_test.expired, 0, 0) != 0;
    if (completed != g_testedCount || (expired && !g_test.expiredShown)) {
        g_testedCount = completed;
        g_test.expiredShown = expired;
        _snwprintf(g_status, 511,
                   g_test.expired ? L"Test time limit reached (%d/%d) - finishing outstanding queries; Auto and Interval remain available."
                                  : L"Testing DNS: %d/%d endpoints finished - Auto and Interval remain available.",
                   completed, g_test.rowCount);
        g_status[511] = L'\0';
        InvalidateRect(g_hwnd, NULL, FALSE);
    }
    if (alive) return 0;
    g_testing = 0;
    g_lastTestAt = GetTickCount64();
    RankTestRows();
    if (g_test.expired || completed != g_test.rowCount || g_exitStop) {
        g_autoRun = 0;
        return -1;
    }
    g_testComplete = 1;
    return 1;
}

static void StartTest(int autoRun) {
    if (g_testing || InterlockedCompareExchange(&g_exitStop, 0, 0)) return;
    if (DnsBackgroundBusy()) {
        CancelAutomaticWork();
        if (!g_testQueued || !autoRun) g_testQueuedAuto = autoRun;
        g_testQueued = 1;
        WCpy(g_status, 512, L"Test queued - waiting for the current DNS operation to finish; Auto and Interval remain available.");
        InvalidateRect(g_hwnd, NULL, FALSE);
        return;
    }
    g_testQueued = 0;
    ZeroMemory(&g_test, sizeof(g_test));
    g_test.rowCount = g_rowCount;
    g_test.hasGlobalV6 = g_hasGlobalV6;
    g_test.deadline = GetTickCount64() + TEST_BUDGET_MS;
    g_testedCount = g_testComplete = 0;
    g_best4 = g_best6 = -1;
    g_autoRun = autoRun;
    for (int i = 0; i < g_rowCount; i++) {
        Row *r = &g_rows[i];
        r->tested = r->ok = r->usedTcp = r->rank = 0;
        r->med = r->ms[0] = r->ms[1] = r->ms[2] = -1;
        g_test.rows[i] = *r;
    }
    g_testing = 1;
    int started = 0;
    for (int i = 0; i < TEST_WORKERS && i < g_rowCount; i++) {
        g_test.workers[i] = CreateThread(NULL, 0, TestWorker, &g_test, 0, NULL);
        if (g_test.workers[i]) started++;
    }
    if (!started) {
        g_testing = g_autoRun = 0;
        WCpy(g_status, 512, L"Could not start DNS testing. No DNS settings changed; press Test & Rank to retry.");
    } else WCpy(g_status, 512, L"Testing DNS - Auto and Interval can be changed while the test runs.");
    InvalidateRect(g_hwnd, NULL, FALSE);
}
