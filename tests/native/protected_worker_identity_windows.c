/* Actual Windows token APIs, current process only. No UAC prompt, pipe, task,
   service, Program Files write, app/device action or sensor access. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "../../shared/win32/protected_worker_identity.h"
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL native worker identity L%d: %s (Windows %lu)\n", __LINE__, #x, (unsigned long)GetLastError()); return 1; } } while (0)
static int Empty(const void *data, size_t bytes) { const BYTE *p = data; for (size_t i = 0; i < bytes; ++i) if (p[i]) return 0; return 1; }
static int SameLuid(LUID a, LUID b) { return a.LowPart == b.LowPart && a.HighPart == b.HighPart; }
static int Eligible(const SuiteWorkerTokenIdentity *id) {
    return id->session != 0 && id->integrity >= 0x2000 && id->integrity < 0x4000 && !id->app_container && !id->ui_access &&
        !IsWellKnownSid((PSID)id->user, WinLocalSystemSid) && !IsWellKnownSid((PSID)id->user, WinLocalServiceSid) &&
        !IsWellKnownSid((PSID)id->user, WinNetworkServiceSid);
}
static int CurrentToken(void) {
    HANDLE token = NULL; SuiteWorkerTokenIdentity id;
    CHECK(OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token));
    CHECK(SuiteWorkerReadTokenIdentity(token, &id));
    TOKEN_STATISTICS stats; DWORD used = 0, session = UINT32_MAX;
    CHECK(GetTokenInformation(token, TokenStatistics, &stats, sizeof(stats), &used) && used == sizeof(stats));
    CHECK(GetTokenInformation(token, TokenSessionId, &session, sizeof(session), &used) && used == sizeof(session));
    CHECK(SameLuid(id.authentication_id, stats.AuthenticationId) && SameLuid(id.token_id, stats.TokenId));
    CHECK(id.session == session && id.token_type == TokenPrimary);
    union { TOKEN_USER alignment; BYTE bytes[sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE]; } user;
    CHECK(GetTokenInformation(token, TokenUser, &user, sizeof(user), &used));
    CHECK(IsValidSid((PSID)id.user) && EqualSid((PSID)id.user, user.alignment.User.Sid));
    CHECK(id.user_bytes == GetLengthSid((PSID)id.user) && id.logon_bytes == GetLengthSid((PSID)id.logon));
    /* The result owns its SID bytes after the input handle is closed. */
    CHECK(CloseHandle(token)); CHECK(IsValidSid((PSID)id.user) && IsValidSid((PSID)id.logon));
    memset(&id, 0x55, sizeof(id)); CHECK(!SuiteWorkerReadTokenIdentity(NULL, &id) && Empty(&id, sizeof(id)));
    memset(&id, 0x55, sizeof(id)); CHECK(!SuiteWorkerReadTokenIdentity(INVALID_HANDLE_VALUE, &id) && Empty(&id, sizeof(id)));
    CHECK(!SuiteWorkerReadTokenIdentity(NULL, NULL));
    return 0;
}
static int CurrentAnchor(void) {
    SuiteWorkerIdentityAnchor anchor; CHECK(SuiteWorkerReadCurrentIdentityAnchor(&anchor));
    CHECK(anchor.self.token_type == TokenPrimary);
    CHECK(anchor.has_linked == (anchor.self.elevation_type != TokenElevationTypeDefault));
    uint32_t evidence = UINT32_MAX;
    BOOL matched = SuiteWorkerMatchTokenIdentity(&anchor, &anchor.self, SUITE_WORKER_CLIENT_PEER, &evidence);
    CHECK(!!matched == Eligible(&anchor.self)); CHECK(evidence == (matched ? 0x1eU : 0U));
    if (anchor.has_linked) {
        CHECK(anchor.linked.token_type == TokenPrimary && anchor.linked.session == anchor.self.session);
        CHECK(EqualSid((PSID)anchor.self.user, (PSID)anchor.linked.user));
        CHECK(anchor.linked.elevation_type != anchor.self.elevation_type);
        CHECK(!SameLuid(anchor.linked.token_id, anchor.self.token_id));
        matched = SuiteWorkerMatchTokenIdentity(&anchor, &anchor.linked, SUITE_WORKER_CLIENT_PEER, &evidence);
        CHECK(!!matched == (Eligible(&anchor.self) && Eligible(&anchor.linked)));
        CHECK(evidence == (matched ? 0x1eU : 0U));
    } else CHECK(Empty(&anchor.linked, sizeof(anchor.linked)));
    /* No assertion that CI is an interactive medium user or elevated. Check
       the real token's role honestly; neither outcome attests a pipe/server. */
    BOOL expected = Eligible(&anchor.self) && anchor.self.elevated && !anchor.self.restricted && anchor.self.integrity == 0x3000;
    matched = SuiteWorkerMatchTokenIdentity(&anchor, &anchor.self, SUITE_WORKER_SERVER_PEER, &evidence);
    CHECK(!!matched == !!expected); CHECK(evidence == (matched ? 0x3eU : 0U));
    CHECK(!SuiteWorkerPeerEvidenceComplete(evidence, SUITE_WORKER_SERVER_PEER));
    return 0;
}
static int RefusalBoundary(void) {
    SuiteWorkerIdentityAnchor anchor; CHECK(SuiteWorkerReadCurrentIdentityAnchor(&anchor));
    CHECK(*GetSidSubAuthorityCount((PSID)anchor.self.user) > 0);
    for (unsigned scenario = 0; scenario < 8; ++scenario) {
        SuiteWorkerTokenIdentity peer = anchor.self;
        uint32_t evidence = UINT32_MAX;
        switch (scenario) {
        case 0: (*GetSidSubAuthority((PSID)peer.user, *GetSidSubAuthorityCount((PSID)peer.user)-1))++; break;
        case 1: peer.session++; break;
        case 2: peer.integrity = 0x1000; break;
        case 3: peer.app_container = TRUE; break;
        case 4: peer.ui_access = TRUE; break;
        case 5: peer.session = 0; break;
        case 6: peer.user_bytes--; break;
        case 7: peer.logon_bytes = UINT32_MAX; break;
        }
        CHECK(!SuiteWorkerMatchTokenIdentity(&anchor, &peer, SUITE_WORKER_CLIENT_PEER, &evidence) && evidence == 0);
    }
    uint32_t evidence = UINT32_MAX;
    CHECK(!SuiteWorkerMatchTokenIdentity(&anchor, &anchor.self, 7, &evidence) && evidence == 0);
    CHECK(!SuiteWorkerMatchTokenIdentity(&anchor, &anchor.self, 0, NULL));
    CHECK(!SuiteWorkerMatchTokenIdentity(NULL, &anchor.self, 0, &evidence) && evidence == 0);
    (void)SuiteWorkerMatchTokenIdentity(&anchor, &anchor.self, 0, &evidence);
    CHECK(!(evidence & (SUITE_WORKER_LOCAL_PIPE | SUITE_WORKER_EXPECTED_IMAGE | SUITE_WORKER_PINNED_BYTES |
        SUITE_WORKER_PROTECTED_FILE | SUITE_WORKER_PROTECTED_PARENTS | SUITE_WORKER_NO_REPARSE | SUITE_WORKER_SINGLE_LINK)));
    CHECK(!SuiteWorkerPeerEvidenceComplete(evidence, SUITE_WORKER_CLIENT_PEER));
    return 0;
}
int main(int argc, char **argv) {
    if (argc != 2) return 2;
    int status = 2;
    if (!strcmp(argv[1], "current-token")) status = CurrentToken();
    else if (!strcmp(argv[1], "current-anchor")) status = CurrentAnchor();
    else if (!strcmp(argv[1], "refusal-boundary")) status = RefusalBoundary();
    if (!status) printf("PASS native worker token adapter %s\n", argv[1]);
    return status;
}
