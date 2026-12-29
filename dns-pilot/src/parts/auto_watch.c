/* ---- Auto-Pilot: immutable worker inputs, UI-thread publication ----
   Live watch retains the 20% AND 20ms margin, three winning rounds, 60s
   cooldown and two-minute health revert. Probes and DNS tools never hold a
   UI lock. One owned worker covers watch / scheduled apply / explicit apply;
   settings changes cancel uncommitted automatic work, not a dispatched tool. */
typedef struct WatchCand {
    char ip[64];
    int family, srv, isPrimary;
    double ewma;
    int misses, streak;
} WatchCand;

typedef struct WatchState {
    WatchCand candidates[12];
    int count, switchFam;
    ULONGLONG lastSwitchAt, switchedAt;
    char prevV4[64], prevV6[64];
} WatchState;

typedef struct DnsChange {
    int ifIndex;
    char v4a[64], v4b[64], v6a[64], v6b[64];
} DnsChange;

enum { DNS_JOB_WATCH = 1, DNS_JOB_AUTO_APPLY, DNS_JOB_MANUAL_APPLY };
typedef struct WatchJob {
    WatchState state;
    DnsChange change;
    char current4[64], current6[64];
    volatile LONG cancel;
    int kind, attempted, ok;
    wchar_t status[512];
} WatchJob;

static WatchState g_watchState;
static WatchJob g_watchJob;
static HANDLE g_watchThread = NULL;
static CRITICAL_SECTION g_watchCs;  /* short snapshot/publication only */
static int g_watchDirty = 1;

#define WATCH_MIN_GAIN_MS  20.0
#define WATCH_WIN_RATIO    0.80
#define WATCH_STREAK_NEED  3
#define WATCH_COOLDOWN_MS  (60ULL * 1000ULL)
#define WATCH_VERIFY_MS    (2ULL * 60000ULL)
#define AUTO_FULLTEST_MS   (30ULL * 60000ULL)

static int DnsBackgroundBusy(void) { return g_watchThread != NULL; }

static void CancelAutomaticWork(void) {
    if (g_watchThread && g_watchJob.kind != DNS_JOB_MANUAL_APPLY)
        InterlockedExchange(&g_watchJob.cancel, 1);
    g_watchDirty = 1;
}

static int WatchMayAct(WatchJob *job) {
    return !InterlockedCompareExchange(&job->cancel, 0, 0) &&
           !InterlockedCompareExchange(&g_exitStop, 0, 0) &&
           (job->kind == DNS_JOB_MANUAL_APPLY || !InterlockedCompareExchange(&g_dnsApplyPaused, 0, 0));
}

static void AddWatch(WatchState *state, const char *ip, int family, int srv) {
    if (!ip || !ip[0] || state->count >= 12) return;
    for (int i = 0; i < state->count; i++)
        if (state->candidates[i].family == family && strcmp(state->candidates[i].ip, ip) == 0) return;
    WatchCand *c = &state->candidates[state->count++];
    ZeroMemory(c, sizeof(*c));
    strncpy(c->ip, ip, 63);
    c->family = family; c->srv = srv; c->ewma = -1;
}

/* A ranked endpoint may be the catalogue's backup. Use its OTHER address as
   secondary, never re-add the selected primary and trigger a duplicate error. */
static const char *ResolverSecondary(int srv, int family, const char *ip) {
    if (srv < 0 || srv >= SERVER_COUNT || !ip || (family != 4 && family != 6)) return "";
    const DnsServer *sv = &SERVERS[srv];
    const char *a = family == 4 ? sv->v4a : sv->v6a;
    const char *b = family == 4 ? sv->v4b : sv->v6b;
    if (a[0] && strcmp(a, ip)) return a;
    if (b[0] && strcmp(b, ip)) return b;
    return "";
}

/* UI thread only. A running worker owns a COPY, never this UI state/rows. */
static void RebuildWatch(void) {
    EnterCriticalSection(&g_watchCs);
    WatchState *state = &g_watchState;
    state->count = 0;
    if (g_curV4[0]) AddWatch(state, g_curV4, 4, -1);
    if (g_curV6[0]) AddWatch(state, g_curV6, 6, -1);
    for (int i = 0; i < state->count; i++) state->candidates[i].isPrimary = 1;
    for (int fam = 4; fam <= 6; fam += 2) {
        int want = fam == 4 ? 4 : 2, added = 0;
        for (int rank = 1; added < want && rank <= g_rowCount; rank++) {
            for (int i = 0; i < g_rowCount && added < want; i++) {
                Row *r = &g_rows[i];
                if (r->family == fam && r->ok && !r->isBackup && r->rank == rank) {
                    int before = state->count;
                    AddWatch(state, r->ip, fam, r->srv);
                    if (state->count > before) added++;
                }
            }
        }
    }
    g_watchDirty = 0;
    LeaveCriticalSection(&g_watchCs);
}

static void SetDnsChange(DnsChange *change, const char *v4a, const char *v4b,
                          const char *v6a, const char *v6b) {
    ZeroMemory(change, sizeof(*change));
    change->ifIndex = (int)g_ifIndex;
    if (v4a) strncpy(change->v4a, v4a, 63);
    if (v4b) strncpy(change->v4b, v4b, 63);
    if (v6a) strncpy(change->v6a, v6a, 63);
    if (v6b) strncpy(change->v6b, v6b, 63);
}

static int RunWatchChange(WatchJob *job) {
    if (!WatchMayAct(job)) return 0;
    job->attempted = 1;
    DnsChange *c = &job->change;
    job->ok = RunDnsApplyCommands(c->ifIndex, c->v4a, c->v4b, c->v6a, c->v6b);
    return job->ok;
}

static void WatchSwitch(WatchJob *job, int fam, const char *ip, int srv, double chalMs, double actMs) {
    const DnsServer *sv = (srv >= 0 && srv < SERVER_COUNT) ? &SERVERS[srv] : NULL;
    const char *sec = ResolverSecondary(srv, fam, ip);
    /* ifIndex and all mutable inputs were captured before the worker began. */
    DnsChange *c = &job->change;
    if (fam == 4) { strcpy(c->v4a, ip); strcpy(c->v4b, sec); }
    else { strcpy(c->v6a, ip); strcpy(c->v6b, sec); }
    if (!RunWatchChange(job)) return;
    WatchState *state = &job->state;
    strcpy(state->prevV4, job->current4); strcpy(state->prevV6, job->current6);
    state->lastSwitchAt = state->switchedAt = GetTickCount64();
    state->switchFam = fam;
    for (int i = 0; i < state->count; i++) state->candidates[i].streak = 0;
    wchar_t wip[64], wname[64];
    Widen(ip, wip, 64); Widen(sv ? sv->name : "rival", wname, 64);
    _snwprintf(job->status, 511,
               L"Auto-Pilot switched IPv%d to %s %s (%.0f ms vs %.0f ms) - existing connections are unaffected.",
               fam, wname, wip, chalMs, actMs);
    job->status[511] = L'\0';
}

static void WatchTickBody(WatchJob *job) {
    if (!WatchMayAct(job)) return;
    WatchState *state = &job->state;
    for (int i = 0; i < state->count; i++) {
        if (!WatchMayAct(job)) return;
        WatchCand *c = &state->candidates[i];
        int ms = 0;
        if (DnsProbe(c->ip, c->family, 900, &ms)) {
            c->ewma = c->ewma < 0 ? (double)ms : c->ewma * 0.6 + (double)ms * 0.4;
            c->misses = 0;
        } else {
            c->misses++;
            if (c->ewma >= 0) c->ewma = c->ewma * 0.8 + 450.0 * 0.2;
        }
    }
    if (!WatchMayAct(job)) return;
    ULONGLONG now = GetTickCount64();
    for (int fam = 4; fam <= 6; fam += 2) {
        WatchCand *act = NULL, *best = NULL;
        for (int i = 0; i < state->count; i++) {
            WatchCand *c = &state->candidates[i];
            if (c->family != fam) continue;
            if (c->isPrimary) act = c;
            else if (c->ewma >= 0 && (!best || c->ewma < best->ewma)) best = c;
        }
        if (!act || !best) continue;
        int wins = act->ewma >= 0 && (act->ewma - best->ewma) >= WATCH_MIN_GAIN_MS &&
                   best->ewma <= act->ewma * WATCH_WIN_RATIO;
        for (int i = 0; i < state->count; i++) {
            WatchCand *c = &state->candidates[i];
            if (c->family != fam || c->isPrimary) continue;
            c->streak = wins && c == best ? c->streak + 1 : 0;
        }
        if (wins && best->streak >= WATCH_STREAK_NEED && now - state->lastSwitchAt >= WATCH_COOLDOWN_MS) {
            WatchSwitch(job, fam, best->ip, best->srv, best->ewma, act->ewma);
            return;
        }
    }
    if (state->switchFam && now - state->switchedAt < WATCH_VERIFY_MS) {
        for (int i = 0; i < state->count; i++) {
            WatchCand *c = &state->candidates[i];
            if (c->family != state->switchFam || !c->isPrimary || c->misses < 3) continue;
            const char *prev = state->switchFam == 4 ? state->prevV4 : state->prevV6;
            if (prev[0]) {
                if (state->switchFam == 4) strcpy(job->change.v4a, prev);
                else strcpy(job->change.v6a, prev);
                if (!RunWatchChange(job)) return;
                WCpy(job->status, 512, L"Auto-Pilot reverted - the new server failed its health check.");
                state->switchFam = 0;
                state->lastSwitchAt = GetTickCount64();
            }
            return;
        }
    }
}

static DWORD WINAPI WatchThread(LPVOID param) {
    WatchJob *job = (WatchJob *)param;
    if (job->kind == DNS_JOB_WATCH) WatchTickBody(job);
    else RunWatchChange(job);
    return 0;
}

static int LaunchDnsJob(void) {
    g_watchThread = CreateThread(NULL, 0, WatchThread, &g_watchJob, 0, NULL);
    if (g_watchThread) return 1;
    WCpy(g_status, 512, L"Could not start the DNS worker. No DNS settings changed; the next check or a manual retry can try again.");
    InvalidateRect(g_hwnd, NULL, FALSE);
    return 0;
}

static void StartWatch(void) {
    if (DnsBackgroundBusy() || g_testing || g_testQueued || !g_testComplete || !g_auto || !g_elevated ||
        InterlockedCompareExchange(&g_exitStop, 0, 0) ||
        InterlockedCompareExchange(&g_dnsApplyPaused, 0, 0)) return;
    if (g_watchDirty) RebuildWatch();
    ZeroMemory(&g_watchJob, sizeof(g_watchJob));
    g_watchJob.kind = DNS_JOB_WATCH;
    EnterCriticalSection(&g_watchCs);
    g_watchJob.state = g_watchState;
    LeaveCriticalSection(&g_watchCs);
    g_watchJob.change.ifIndex = (int)g_ifIndex;
    strcpy(g_watchJob.current4, g_curV4); strcpy(g_watchJob.current6, g_curV6);
    LaunchDnsJob();
}

static int StartDnsChange(const char *v4a, const char *v4b, const char *v6a, const char *v6b,
                           int manual, const wchar_t *success) {
    if (DnsBackgroundBusy() || g_testing || InterlockedCompareExchange(&g_exitStop, 0, 0)) {
        WCpy(g_status, 512, L"A DNS operation is still finishing. Auto and Interval remain available; apply again when it finishes.");
        InvalidateRect(g_hwnd, NULL, FALSE);
        return 0;
    }
    if (!manual && (!g_auto || !g_elevated || !g_testComplete || InterlockedCompareExchange(&g_dnsApplyPaused, 0, 0))) return 0;
    ZeroMemory(&g_watchJob, sizeof(g_watchJob));
    g_watchJob.kind = manual ? DNS_JOB_MANUAL_APPLY : DNS_JOB_AUTO_APPLY;
    SetDnsChange(&g_watchJob.change, v4a, v4b, v6a, v6b);
    WCpy(g_watchJob.status, 512, success);
    if (!LaunchDnsJob()) return 0;
    WCpy(g_status, 512, L"Applying DNS in the background - Auto and Interval remain available.");
    InvalidateRect(g_hwnd, NULL, FALSE);
    return 1;
}

static int PollWatch(void) {
    if (!g_watchThread || WaitForSingleObject(g_watchThread, 0) != WAIT_OBJECT_0) return 0;
    CloseHandle(g_watchThread); g_watchThread = NULL;
    WatchJob *job = &g_watchJob;
    if (job->attempted) {
        if (!PublishDnsApply(job->ok, job->change.v4a, job->change.v6a)) return 1;
        /* Even a cancelled, already-dispatched action has a real outcome.
           Publish it honestly; cancellation is not DNS rollback. */
        SaveConfig();
        WCpy(g_status, 512, job->status);
        g_watchDirty = 1;
        if (job->kind == DNS_JOB_WATCH) {
            EnterCriticalSection(&g_watchCs);
            g_watchState = job->state;
            LeaveCriticalSection(&g_watchCs);
        }
    } else if (job->kind == DNS_JOB_WATCH && !job->cancel) {
        EnterCriticalSection(&g_watchCs);
        g_watchState = job->state;
        LeaveCriticalSection(&g_watchCs);
    }
    InvalidateRect(g_hwnd, NULL, FALSE);
    return 1;
}
