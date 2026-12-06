/* Real WinHTTP/INI boundary tests, never the installed app or owner's profile.
   The production entry point is compiled but not called. Public probe mode is
   explicit and read-only: discovery, health and generic status GETs only. */
#define wWinMain NotesUnusedApplicationEntry
#include "../../agent-notes/src/agent_notes.c"
#undef wWinMain

static int checks;
#define REQUIRE(c) do { ++checks; if (!(c)) { \
    fprintf(stderr, "Notes Windows fixture line %d: %s\n", __LINE__, #c); return 1; \
} } while (0)

static int FixtureGet(const wchar_t *base, const wchar_t *path, char *out, int cap,
                       StatusPollResult *job, unsigned stage) {
    wchar_t url[384];
    _snwprintf(url, 384, L"%ls%ls", base, path);
    url[383] = L'\0';
    job->startedAt = GetTickCount64();
    return HttpGetText(url, out, cap, job, stage);
}

static int Fixture(const wchar_t *base) {
    /* Even a direct fixture-EXE launch cannot POST to a non-loopback origin or
       read a normal profile by accident. Only the parent creates this marker. */
    const wchar_t *prefix = L"http://127.0.0.1:";
    REQUIRE(!wcsncmp(base, prefix, wcslen(prefix)));
    const wchar_t *p = base + wcslen(prefix);
    unsigned port = 0;
    REQUIRE(*p);
    for (; *p; p++) {
        REQUIRE(*p >= L'0' && *p <= L'9');
        port = port * 10u + (unsigned)(*p - L'0');
        REQUIRE(port <= 65535u);
    }
    REQUIRE(port > 0);
    wchar_t allowed[MAX_PATH], actual[MAX_PATH];
    DWORD a = GetEnvironmentVariableW(L"NOTES_WINDOWS_FIXTURE_PROFILE", allowed, MAX_PATH);
    DWORD b = GetEnvironmentVariableW(L"LOCALAPPDATA", actual, MAX_PATH);
    REQUIRE(a > 0 && a < MAX_PATH && b > 0 && b < MAX_PATH && !wcscmp(allowed, actual));
    StatusPollResult job;
    ZeroMemory(&job, sizeof(job));
    char body[256], receipt[NOTES_ID_CAP], wait[NOTES_ID_CAP];
    wchar_t branch[64];
    /* The parent runner sets LOCALAPPDATA to a disposable fixture profile. */
    NotesReadHubBranch(branch, 64);
    REQUIRE(!wcscmp(branch, L"arena/fixture-tests"));
    REQUIRE(FixtureGet(base, L"/health", body, sizeof(body), &job, NOTES_STAGE_HEALTH) == 2);
    REQUIRE(!strcmp(body, "ok") && !job.requestIssue.kind);
    REQUIRE(FixtureGet(base, L"/echo?ticket=fixture%2Fone&n=2", body, sizeof(body), &job, NOTES_STAGE_DISCOVERY) > 0);
    REQUIRE(!strcmp(body, "query-ok") && !job.requestIssue.kind);
    REQUIRE(FixtureGet(base, L"/status", body, sizeof(body), &job, NOTES_STAGE_STATUS) > 0);
    REQUIRE(NotesWaitingReply(body, wait, sizeof(wait)) == 0);
    job.startedAt = GetTickCount64();
    REQUIRE(HealthOk(base, &job));

    const char note[] = "Synthetic Windows transport fixture: caf\xc3\xa9. Not an owner note.";
    job.startedAt = GetTickCount64();
    REQUIRE(HttpPostNote(base, L"/note", L"n-windows-fixture-00000001", note, (int)strlen(note), receipt, sizeof(receipt), &job));
    REQUIRE(NotesIdValid(receipt, "r_") && job.postCode == 200 && !job.requestIssue.kind);
    char first[NOTES_ID_CAP];
    strcpy(first, receipt);
    job.startedAt = GetTickCount64();
    REQUIRE(HttpPostNote(base, L"/note", L"n-windows-fixture-00000001", note, (int)strlen(note), receipt, sizeof(receipt), &job));
    REQUIRE(!strcmp(first, receipt));

    REQUIRE(!FixtureGet(base, L"/refused", body, sizeof(body), &job, NOTES_STAGE_HEALTH));
    REQUIRE(!body[0] && job.requestIssue.kind == NOTES_ISSUE_HTTP && job.requestIssue.code == 403);
    REQUIRE(job.requestIssue.stage == NOTES_STAGE_HEALTH);
    REQUIRE(!FixtureGet(base, L"/large", body, 16, &job, NOTES_STAGE_STATUS));
    REQUIRE(!body[0] && job.requestIssue.kind == NOTES_ISSUE_REPLY);
    wchar_t notApi[320];
    _snwprintf(notApi, 320, L"%ls/not-api", base);
    notApi[319] = L'\0';
    job.startedAt = GetTickCount64();
    REQUIRE(!HealthOk(notApi, &job));
    REQUIRE(job.discoveryIssue.kind == NOTES_ISSUE_REPLY && job.discoveryIssue.stage == NOTES_STAGE_HEALTH);

    job.startedAt = GetTickCount64();
    REQUIRE(!HttpPostNote(base, L"/redirect-note", L"n-windows-fixture-00000001", note, (int)strlen(note), receipt, sizeof(receipt), &job));
    REQUIRE(!receipt[0] && job.postCode == 307 && job.requestIssue.kind == NOTES_ISSUE_HTTP && job.requestIssue.code == 307);
    job.startedAt = GetTickCount64();
    REQUIRE(!HttpPostNote(base, L"/html-note", L"n-windows-fixture-00000001", note, (int)strlen(note), receipt, sizeof(receipt), &job));
    REQUIRE(!receipt[0] && job.requestIssue.kind == NOTES_ISSUE_REPLY);
    job.startedAt = GetTickCount64();
    ULONGLONG before = GetTickCount64();
    REQUIRE(!HttpPostNote(base, L"/rate-note", L"n-windows-fixture-00000001", note, (int)strlen(note), receipt, sizeof(receipt), &job));
    REQUIRE(job.postCode == 429 && job.requestIssue.kind == NOTES_ISSUE_HTTP && job.requestIssue.code == 429);
    REQUIRE(job.retryNotBefore >= before + 60000ULL);
    REQUIRE(FixtureGet(base, L"/status", body, sizeof(body), &job, NOTES_STAGE_STATUS) > 0);
    REQUIRE(!job.requestIssue.kind && !job.requestIssue.code);
    printf("{\"schema\":\"tests.agent-notes-windows.v1\",\"native_windows\":true,\"synthetic_fixture\":true,"
           "\"checks\":%d,\"query_preserved\":true,\"http_errors_preserved\":true,\"invalid_replies_rejected\":true,"
           "\"post_redirect_blocked\":true,\"rate_backoff\":true,\"owner_acceptance\":false}\n", checks);
    return 0;
}

static int PublicProbe(const wchar_t *branch) {
    StatusPollResult job;
    ZeroMemory(&job, sizeof(job));
    size_t n = wcslen(branch);
    if (!n || n >= 64) return 1;
    for (size_t i = 0; i < n; i++)
        if (!(NotesIdChar((unsigned)branch[i]) || branch[i] == L'/' || branch[i] == L'.')) return 1;
    wcscpy(job.branch, branch);
    job.startedAt = GetTickCount64();
    int discovered = LinkDiscoveryTick(&job), status = 0;
    NotesConnectionIssue issue = job.discoveryIssue;
    if (discovered) {
        char body[256], id[NOTES_ID_CAP];
        wchar_t url[384];
        _snwprintf(url, 384, L"%ls/status", job.link);
        url[383] = L'\0';
        status = HttpGetText(url, body, sizeof(body), &job, NOTES_STAGE_STATUS) > 0 &&
                 NotesWaitingReply(body, id, sizeof(id)) >= 0;
        if (!status && !job.requestIssue.kind) NotesRequestFailed(&job, NOTES_ISSUE_REPLY, 0);
        issue = job.requestIssue;
    }
    /* No URL, response body, opaque wait ID, profile or note data in output. */
    printf("{\"schema\":\"tests.agent-notes-public-probe.v1\",\"native_windows\":true,\"read_only\":true,"
           "\"discovery_verified\":%s,\"status_verified\":%s,\"stage\":%u,\"kind\":%u,\"code\":%u,"
           "\"owner_acceptance\":false}\n", discovered ? "true" : "false", status ? "true" : "false",
           issue.stage, issue.kind, issue.code);
    return discovered && status ? 0 : 2;
}

/* Explicit pre-cutover GET-only probe of the pinned hosted receiver. */
static int HostedPublicProbe(void) {
    StatusPollResult job;
    ZeroMemory(&job, sizeof(job));
    job.startedAt = GetTickCount64();
    int health = HealthOk(NOTES_HOSTED_BASE, &job), status = 0;
    NotesConnectionIssue issue = job.discoveryIssue;
    if (health) {
        char body[256], id[NOTES_ID_CAP];
        status = FixtureGet(NOTES_HOSTED_BASE, L"/status", body, sizeof(body), &job, NOTES_STAGE_STATUS) > 0 &&
                 NotesWaitingReply(body, id, sizeof(id)) >= 0;
        if (!status && !job.requestIssue.kind) NotesRequestFailed(&job, NOTES_ISSUE_REPLY, 0);
        issue = job.requestIssue;
    }
    printf("{\"schema\":\"tests.agent-notes-hosted-probe.v1\",\"native_windows\":true,\"read_only\":true,"
           "\"health_verified\":%s,\"status_verified\":%s,\"stage\":%u,\"kind\":%u,\"code\":%u,"
           "\"owner_acceptance\":false}\n", health ? "true" : "false", status ? "true" : "false",
           issue.stage, issue.kind, issue.code);
    return health && status ? 0 : 2;
}

int wmain(int argc, wchar_t **argv) {
    if (argc == 2 && !wcscmp(argv[1], L"--hosted-probe")) return HostedPublicProbe();
    if (argc == 3 && !wcscmp(argv[1], L"--fixture")) return Fixture(argv[2]);
    if (argc == 3 && !wcscmp(argv[1], L"--probe")) return PublicProbe(argv[2]);
    fputs("Usage: notes-windows --fixture loopback-origin | --probe public-branch\n", stderr);
    return 1;
}
