/* Portable fault injection of the actual Win32-token adapter, linked directly
   from shared/win32/protected_worker_identity.c. Only OS I/O is simulated. */
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../shared/win32/protected_worker_identity.h"

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL identity fixture L%d: %s\n", __LINE__, #x); exit(1); } } while (0)
#define TOKEN_ONE ((HANDLE)(uintptr_t)1)
#define TOKEN_TWO ((HANDLE)(uintptr_t)2)
static SuiteWorkerTokenIdentity tokens[2];
static unsigned steps, fail_step, opens, closes, live, linked_queries;
static BOOL close_failure;
static HANDLE forced_link;
static int defect;
static BOOL Next(void) { return ++steps != fail_step; }
static void MakeSid(BYTE out[SECURITY_MAX_SID_SIZE], BYTE authority, BYTE count, DWORD a, DWORD b, DWORD c) {
    memset(out, 0, SECURITY_MAX_SID_SIZE); out[0] = 1; out[1] = count; out[7] = authority;
    const DWORD subs[] = {a,b,c};
    for (unsigned i = 0; i < count && i < 3; ++i) memcpy(out + 8 + 4*i, &subs[i], 4);
}
static void Reset(void) {
    CHECK(live == 0);
    memset(tokens, 0, sizeof(tokens));
    SuiteWorkerTokenIdentity *t = &tokens[0];
    /* Deliberately distinct token and logon identifiers, including high DWORDs. */
    MakeSid(t->user, 5, 3, 21, 71, 1001); t->user_bytes = 20;
    MakeSid(t->logon, 5, 3, 5, 19, 3001); t->logon_bytes = 20;
    t->authentication_id.LowPart = 3001; t->authentication_id.HighPart = 19;
    t->token_id.LowPart = 1234; t->token_id.HighPart = 67;
    t->session = 3; t->integrity = 0x2000; t->token_type = TokenPrimary;
    t->elevation_type = TokenElevationTypeDefault;
    tokens[1] = *t;
    tokens[1].token_id.LowPart++;
    steps = fail_step = opens = closes = linked_queries = 0;
    close_failure = FALSE; forced_link = TOKEN_TWO; defect = 0;
}
static void Split(void) {
    tokens[0].elevation_type = TokenElevationTypeLimited;
    tokens[1].elevation_type = TokenElevationTypeFull;
    tokens[1].integrity = 0x3000; tokens[1].elevated = TRUE;
    /* OS-linked UAC logons may differ; equality is not guessed from user alone. */
    tokens[1].authentication_id.LowPart++;
    tokens[1].logon[16]++;
}
BOOL IsValidSid(PSID sid) {
    const BYTE *s = sid;
    return s && s[0] == 1 && s[1] <= SID_MAX_SUB_AUTHORITIES;
}
DWORD GetLengthSid(PSID sid) { CHECK(IsValidSid(sid)); return 8U + 4U * ((BYTE *)sid)[1]; }
BOOL CopySid(DWORD capacity, PSID destination, PSID sid) {
    if (!Next()) return FALSE;
    CHECK(IsValidSid(sid) && destination && GetLengthSid(sid) <= capacity);
    memcpy(destination, sid, GetLengthSid(sid)); return TRUE;
}
BYTE *GetSidSubAuthorityCount(PSID sid) { CHECK(IsValidSid(sid)); return (BYTE *)sid + 1; }
DWORD *GetSidSubAuthority(PSID sid, DWORD index) {
    CHECK(IsValidSid(sid) && index < ((BYTE *)sid)[1]); return (DWORD *)((BYTE *)sid + 8 + index*4);
}
SID_IDENTIFIER_AUTHORITY *GetSidIdentifierAuthority(PSID sid) { CHECK(IsValidSid(sid)); return (SID_IDENTIFIER_AUTHORITY *)((BYTE *)sid + 2); }
BOOL EqualSid(PSID a, PSID b) {
    CHECK(IsValidSid(a) && IsValidSid(b));
    return GetLengthSid(a) == GetLengthSid(b) && !memcmp(a, b, GetLengthSid(a));
}
BOOL IsWellKnownSid(PSID sid, WELL_KNOWN_SID_TYPE kind) {
    CHECK(IsValidSid(sid));
    BYTE expected[68]; MakeSid(expected, 5, 1, kind == WinLocalSystemSid ? 18 : kind == WinLocalServiceSid ? 19 : 20, 0, 0);
    return EqualSid(sid, expected);
}
HANDLE GetCurrentProcess(void) { return (HANDLE)(uintptr_t)0x41; }
BOOL OpenProcessToken(HANDLE process, DWORD access, HANDLE *token) {
    CHECK(process == GetCurrentProcess() && access == TOKEN_QUERY && token);
    opens++;
    if (!Next()) return FALSE;
    CHECK(!live); live = 1; *token = TOKEN_ONE; return TRUE;
}
BOOL CloseHandle(HANDLE token) {
    CHECK((token == TOKEN_ONE || token == TOKEN_TWO) && live > 0);
    /* Track every cleanup attempt. The injected reported error proves result
       refusal, NOT that a real failing CloseHandle released an OS handle. */
    --live; ++closes; return !close_failure;
}
static void SidResult(void *out, DWORD capacity, DWORD *used, size_t prefix, PSID *pointer, const BYTE *sid) {
    DWORD bytes = GetLengthSid((PSID)sid);
    CHECK(prefix + bytes <= capacity);
    *pointer = (BYTE *)out + prefix; memcpy(*pointer, sid, bytes); *used = (DWORD)(prefix + bytes);
}
BOOL GetTokenInformation(HANDLE token, TOKEN_INFORMATION_CLASS kind, void *out, DWORD capacity, DWORD *used) {
    CHECK(out && used && (token == TOKEN_ONE || token == TOKEN_TWO));
    if (!Next()) return FALSE;
    SuiteWorkerTokenIdentity *t = &tokens[token == TOKEN_TWO];
    switch (kind) {
    case TokenUser: {
        TOKEN_USER *u = out;
        SidResult(out, capacity, used, sizeof(*u), &u->User.Sid, t->user);
        if (defect == 1) u->User.Sid = (void *)(uintptr_t)1;
        if (defect == 2) u->User.Sid = (BYTE *)out + capacity;
        if (defect == 3) *used = sizeof(*u) - 1;
        if (defect == 4) *used = capacity + 1;
        if (defect == 5) ((BYTE *)u->User.Sid)[1] = 255;
        if (defect == 6) --*used;
        if (defect == 7) ((BYTE *)u->User.Sid)[0] = 2;
        break;
    }
    case TokenLogonSid: {
        TOKEN_GROUPS *g = out; g->GroupCount = 1;
        g->Groups[0].Attributes = SE_GROUP_LOGON_ID | SE_GROUP_ENABLED;
        SidResult(out, capacity, used, sizeof(*g), &g->Groups[0].Sid, t->logon);
        if (defect == 8) g->GroupCount = 0;
        if (defect == 9) g->GroupCount = 2;
        if (defect == 10) g->Groups[0].Attributes ^= SE_GROUP_ENABLED;
        if (defect == 11) g->Groups[0].Attributes |= SE_GROUP_USE_FOR_DENY_ONLY;
        if (defect == 12) g->Groups[0].Attributes ^= 0x80000000U;
        if (defect == 13) ((BYTE *)g->Groups[0].Sid)[8] = 6;
        if (defect == 14) ((BYTE *)g->Groups[0].Sid)[7] = 16;
        if (defect == 15) g->Groups[0].Sid = NULL;
        break;
    }
    case TokenIntegrityLevel: {
        TOKEN_MANDATORY_LABEL *l = out;
        BYTE sid[68]; MakeSid(sid, 16, 1, t->integrity, 0, 0);
        l->Label.Attributes = SE_GROUP_INTEGRITY;
        SidResult(out, capacity, used, sizeof(*l), &l->Label.Sid, sid);
        if (defect == 16) l->Label.Attributes = 0;
        if (defect == 17) ((BYTE *)l->Label.Sid)[7] = 5;
        if (defect == 18) { ((BYTE *)l->Label.Sid)[1] = 2; *used += 4; }
        if (defect == 19) l->Label.Sid = (BYTE *)out + *used - 1;
        break;
    }
    case TokenStatistics: {
        TOKEN_STATISTICS stats; memset(&stats, 0, sizeof(stats));
        stats.TokenId = t->token_id; stats.AuthenticationId = t->authentication_id;
        stats.TokenType = t->token_type; stats.ImpersonationLevel = t->impersonation_level;
        CHECK(capacity == sizeof(stats)); memcpy(out, &stats, sizeof(stats)); *used = sizeof(stats);
        if (defect == 20) ((TOKEN_STATISTICS *)out)->TokenType = 0;
        if (defect == 21) { ((TOKEN_STATISTICS *)out)->TokenType = TokenImpersonation; ((TOKEN_STATISTICS *)out)->ImpersonationLevel = SecurityAnonymous; }
        if (defect == 22) memset(&((TOKEN_STATISTICS *)out)->AuthenticationId, 0, sizeof(LUID));
        if (defect == 23) memset(&((TOKEN_STATISTICS *)out)->TokenId, 0, sizeof(LUID));
        if (defect == 24) --*used;
        break;
    }
    case TokenSessionId: CHECK(capacity == sizeof(DWORD)); memcpy(out, &t->session, sizeof(DWORD)); *used = sizeof(DWORD); break;
    case TokenElevation: CHECK(capacity == sizeof(TOKEN_ELEVATION)); ((TOKEN_ELEVATION *)out)->TokenIsElevated = defect == 25 ? 2U : (DWORD)t->elevated; *used = sizeof(TOKEN_ELEVATION); break;
    case TokenElevationType: CHECK(capacity == sizeof(TOKEN_ELEVATION_TYPE)); *(TOKEN_ELEVATION_TYPE *)out = defect == 26 ? 0 : t->elevation_type; *used = sizeof(TOKEN_ELEVATION_TYPE); break;
    case TokenIsAppContainer: CHECK(capacity == sizeof(DWORD)); *(DWORD *)out = defect == 27 ? 2U : (DWORD)t->app_container; *used = sizeof(DWORD); break;
    case TokenUIAccess: CHECK(capacity == sizeof(DWORD)); *(DWORD *)out = defect == 28 ? 2U : (DWORD)t->ui_access; *used = sizeof(DWORD); break;
    case TokenRestrictedSids: {
        TOKEN_GROUPS *g = out; g->GroupCount = t->restricted ? 1 : 0;
        *used = g->GroupCount ? sizeof(*g) : offsetof(TOKEN_GROUPS, Groups);
        if (defect == 29) g->GroupCount = 8192;
        break;
    }
    case TokenLinkedToken:
        CHECK(capacity == sizeof(TOKEN_LINKED_TOKEN)); ++linked_queries;
        ((TOKEN_LINKED_TOKEN *)out)->LinkedToken = forced_link;
        if (forced_link && forced_link != INVALID_HANDLE_VALUE && forced_link != token) ++live;
        *used = sizeof(TOKEN_LINKED_TOKEN); break;
    default: CHECK(0);
    }
    return TRUE;
}
static BOOL Empty(const void *p, size_t n) { const BYTE *b = p; for (size_t i = 0; i < n; ++i) if (b[i]) return FALSE; return TRUE; }
static void RejectRead(void) {
    SuiteWorkerTokenIdentity id; memset(&id, 0x55, sizeof(id));
    CHECK(!SuiteWorkerReadTokenIdentity(TOKEN_ONE, &id)); CHECK(Empty(&id, sizeof(id)));
}
static void RejectAnchor(void) {
    SuiteWorkerIdentityAnchor a; memset(&a, 0x55, sizeof(a));
    CHECK(!SuiteWorkerReadCurrentIdentityAnchor(&a)); CHECK(Empty(&a, sizeof(a)) && !live);
}
static void RejectMatch(const SuiteWorkerIdentityAnchor *a, const SuiteWorkerTokenIdentity *p, int role) {
    uint32_t evidence = UINT32_MAX;
    CHECK(!SuiteWorkerMatchTokenIdentity(a, p, role, &evidence)); CHECK(evidence == 0);
}
static void TokenCopy(void) {
    Reset(); SuiteWorkerTokenIdentity id; SuiteWorkerTokenIdentity original = tokens[0];
    CHECK(SuiteWorkerReadTokenIdentity(TOKEN_ONE, &id));
    CHECK(!memcmp(&id, &tokens[0], sizeof(id))); CHECK(!memcmp(&original, &tokens[0], sizeof(original)));
    CHECK(!opens && !closes && !live && !linked_queries);
    tokens[0].user[16]++; tokens[0].logon[16]++;
    CHECK(id.user[16] == original.user[16] && id.logon[16] == original.logon[16]);
    CHECK(id.authentication_id.HighPart == 19 && id.token_id.HighPart == 67);
    memset(&id, 0x55, sizeof(id)); CHECK(!SuiteWorkerReadTokenIdentity(NULL, &id) && Empty(&id, sizeof(id)));
    memset(&id, 0x55, sizeof(id)); CHECK(!SuiteWorkerReadTokenIdentity(INVALID_HANDLE_VALUE, &id) && Empty(&id, sizeof(id)));
    CHECK(!SuiteWorkerReadTokenIdentity(TOKEN_ONE, NULL)); CHECK(!SuiteWorkerReadCurrentIdentityAnchor(NULL));
}
static void QueryFailures(void) {
    Reset(); SuiteWorkerTokenIdentity id; CHECK(SuiteWorkerReadTokenIdentity(TOKEN_ONE, &id));
    unsigned count = steps;
    for (unsigned i = 1; i <= count; ++i) { Reset(); fail_step = i; RejectRead(); CHECK(!opens && !closes && !live); }
    Reset(); Split(); SuiteWorkerIdentityAnchor a; CHECK(SuiteWorkerReadCurrentIdentityAnchor(&a));
    CHECK(opens == 1 && closes == 2 && !live && linked_queries == 1); count = steps;
    for (unsigned i = 1; i <= count; ++i) { Reset(); Split(); fail_step = i; RejectAnchor(); CHECK(opens == 1); }
    Reset(); close_failure = TRUE; RejectAnchor(); CHECK(closes == 1);
    Reset(); Split(); close_failure = TRUE; RejectAnchor(); CHECK(closes == 2);
}
static void MalformedToken(void) {
    for (int i = 1; i <= 29; ++i) { Reset(); defect = i; RejectRead(); CHECK(!live); }
    Reset(); tokens[0].elevation_type = TokenElevationTypeFull; RejectRead();
    Reset(); tokens[0].elevation_type = TokenElevationTypeLimited; tokens[0].elevated = TRUE; RejectRead();
    Reset(); tokens[0].token_type = TokenImpersonation; tokens[0].impersonation_level = (SECURITY_IMPERSONATION_LEVEL)99; RejectRead();
}
static void LinkedAnchor(void) {
    Reset(); SuiteWorkerIdentityAnchor a; uint32_t evidence;
    CHECK(SuiteWorkerReadCurrentIdentityAnchor(&a));
    CHECK(!a.has_linked && Empty(&a.linked, sizeof(a.linked)) && !linked_queries && closes == 1 && !live);
    Reset(); Split(); CHECK(SuiteWorkerReadCurrentIdentityAnchor(&a));
    CHECK(a.has_linked && !memcmp(&a.self, &tokens[0], sizeof(a.self)) && !memcmp(&a.linked, &tokens[1], sizeof(a.linked)));
    CHECK(!live && closes == 2 && linked_queries == 1);
    CHECK(SuiteWorkerMatchTokenIdentity(&a, &tokens[1], SUITE_WORKER_SERVER_PEER, &evidence) && evidence == 0x3e);
    CHECK(!SuiteWorkerPeerEvidenceComplete(evidence, SUITE_WORKER_SERVER_PEER));
    Reset(); Split(); SuiteWorkerTokenIdentity swap = tokens[0]; tokens[0] = tokens[1]; tokens[1] = swap;
    CHECK(SuiteWorkerReadCurrentIdentityAnchor(&a));
    CHECK(SuiteWorkerMatchTokenIdentity(&a, &tokens[1], SUITE_WORKER_CLIENT_PEER, &evidence) && evidence == 0x1e);
    CHECK(!SuiteWorkerPeerEvidenceComplete(evidence, SUITE_WORKER_CLIENT_PEER));
}
static void LinkedReject(void) {
    for (unsigned scenario = 0; scenario < 14; ++scenario) {
        Reset(); Split();
        switch (scenario) {
        case 0: tokens[1].user[16]++; break;
        case 1: tokens[1].session++; break;
        case 2: tokens[1].elevation_type = TokenElevationTypeLimited; tokens[1].elevated = FALSE; break;
        case 3: tokens[1].token_id = tokens[0].token_id; break;
        case 4: tokens[1].restricted = TRUE; break;
        case 5: tokens[1].integrity = 0x2000; break;
        case 6: tokens[1].elevated = FALSE; break;
        case 7: tokens[0].integrity = 0x3000; break;
        case 8: tokens[0].app_container = TRUE; break;
        case 9: tokens[1].ui_access = TRUE; break;
        case 10: forced_link = NULL; break;
        case 11: forced_link = INVALID_HANDLE_VALUE; break;
        case 12: forced_link = TOKEN_ONE; break;
        case 13: tokens[1].token_type = TokenImpersonation; tokens[1].impersonation_level = SecurityIdentification; break;
        }
        RejectAnchor();
    }
    Reset(); tokens[0].token_type = TokenImpersonation; tokens[0].impersonation_level = SecurityIdentification; RejectAnchor();
}
static void PrincipalMatch(void) {
    Reset(); SuiteWorkerIdentityAnchor a; CHECK(SuiteWorkerReadCurrentIdentityAnchor(&a));
    uint32_t evidence = 0; SuiteWorkerTokenIdentity p = a.self;
    unsigned before = steps;
    CHECK(SuiteWorkerMatchTokenIdentity(&a, &p, 0, &evidence) && evidence == 0x1e && steps == before);
    p.user[16]++; RejectMatch(&a, &p, 0); p = a.self;
    p.logon[16]++; RejectMatch(&a, &p, 0); p = a.self;
    p.authentication_id.LowPart++; RejectMatch(&a, &p, 0); p = a.self;
    p.authentication_id.HighPart++; RejectMatch(&a, &p, 0); p = a.self;
    p.session++; RejectMatch(&a, &p, 0); p = a.self;
    p.user_bytes--; RejectMatch(&a, &p, 0); p = a.self;
    p.user_bytes++; RejectMatch(&a, &p, 0); p = a.self;
    p.logon_bytes = UINT32_MAX; RejectMatch(&a, &p, 0); p = a.self;
    p.token_id.LowPart++; CHECK(SuiteWorkerMatchTokenIdentity(&a, &p, 0, &evidence) && evidence == 0x1e);
    /* Same user/session is NOT enough for an unrelated logon. */
    p = tokens[1]; p.logon[16]++; p.authentication_id.LowPart++; RejectMatch(&a, &p, 0);
    Reset(); Split(); CHECK(SuiteWorkerReadCurrentIdentityAnchor(&a));
    p = a.linked; p.authentication_id = a.self.authentication_id; RejectMatch(&a, &p, 1);
    p = a.linked; memcpy(p.logon, a.self.logon, sizeof(p.logon)); RejectMatch(&a, &p, 1);
    p = a.self; a.has_linked = 2; RejectMatch(&a, &p, 0);
    a.has_linked = TRUE; a.linked.user[16]++; RejectMatch(&a, &p, 0);
    CHECK(!live);
}
static void IntegrityRoles(void) {
    Reset(); SuiteWorkerIdentityAnchor a; CHECK(SuiteWorkerReadCurrentIdentityAnchor(&a));
    const DWORD levels[] = {0,0x1000,0x1fff,0x2000,0x2100,0x2fff,0x3000,0x3001,0x4000,UINT32_MAX};
    for (size_t i = 0; i < sizeof(levels)/sizeof(levels[0]); ++i) {
        SuiteWorkerTokenIdentity p = a.self; uint32_t evidence = UINT32_MAX;
        p.integrity = levels[i]; p.elevated = TRUE;
        BOOL client = SuiteWorkerMatchTokenIdentity(&a, &p, 0, &evidence);
        CHECK(client == (levels[i] >= 0x2000 && levels[i] < 0x4000));
        CHECK(evidence == (client ? 0x1eU : 0U));
        BOOL server = SuiteWorkerMatchTokenIdentity(&a, &p, 1, &evidence);
        CHECK(server == (levels[i] == 0x3000)); CHECK(evidence == (server ? 0x3eU : 0U));
    }
    for (unsigned scenario = 0; scenario < 10; ++scenario) {
        SuiteWorkerTokenIdentity p = a.self;
        switch (scenario) {
        case 0: p.session = 0; break;
        case 1: p.app_container = TRUE; break;
        case 2: p.ui_access = TRUE; break;
        case 3: p.token_type = TokenImpersonation; p.impersonation_level = SecurityAnonymous; break;
        case 4: p.token_type = (TOKEN_TYPE)77; break;
        case 5: p.elevation_type = (TOKEN_ELEVATION_TYPE)77; break;
        case 6: p.elevated = 2; break;
        case 7: p.restricted = 2; break;
        case 8: p.app_container = 2; break;
        case 9: p.ui_access = 2; break;
        }
        RejectMatch(&a, &p, 0);
    }
    SuiteWorkerTokenIdentity p = a.self; uint32_t evidence;
    p.token_type = TokenImpersonation;
    for (int level = 1; level <= 3; ++level) {
        p.impersonation_level = (SECURITY_IMPERSONATION_LEVEL)level;
        CHECK(SuiteWorkerMatchTokenIdentity(&a, &p, 0, &evidence) && evidence == 0x1e);
        p.elevated = TRUE; p.integrity = 0x3000; RejectMatch(&a, &p, 1);
        p.elevated = FALSE; p.integrity = 0x2000;
    }
    p = a.self; p.integrity = 0x3000; RejectMatch(&a, &p, 1);
    p.elevated = TRUE; p.restricted = TRUE; RejectMatch(&a, &p, 1);
    p = a.self; p.restricted = TRUE; CHECK(SuiteWorkerMatchTokenIdentity(&a, &p, 0, &evidence));
    for (DWORD rid = 18; rid <= 20; ++rid) {
        SuiteWorkerIdentityAnchor service = a; MakeSid(service.self.user, 5, 1, rid, 0, 0); service.self.user_bytes = 12;
        p = service.self; RejectMatch(&service, &p, 0);
    }
    RejectMatch(NULL, &a.self, 0); RejectMatch(&a, NULL, 0); RejectMatch(&a, &a.self, -1); RejectMatch(&a, &a.self, 2);
    CHECK(!SuiteWorkerMatchTokenIdentity(&a, &a.self, 0, NULL));
    SuiteWorkerIdentityAnchor bad = a; bad.self.session = 0; RejectMatch(&bad, &a.self, 0);
    /* Both session IDs can be equal and still be a non-interactive service
       session. The same-session check must not replace the session-zero gate. */
    p = bad.self; RejectMatch(&bad, &p, 0);
    bad = a; bad.self.integrity = 0x1000; RejectMatch(&bad, &a.self, 0);
    bad = a; bad.self.token_type = TokenImpersonation; bad.self.impersonation_level = SecurityIdentification; RejectMatch(&bad, &a.self, 0);
}
int main(int argc, char **argv) {
    if (argc != 2) return 2;
    if (!strcmp(argv[1], "token-copy")) TokenCopy();
    else if (!strcmp(argv[1], "query-failures")) QueryFailures();
    else if (!strcmp(argv[1], "malformed-token")) MalformedToken();
    else if (!strcmp(argv[1], "linked-anchor")) LinkedAnchor();
    else if (!strcmp(argv[1], "linked-reject")) LinkedReject();
    else if (!strcmp(argv[1], "principal-match")) PrincipalMatch();
    else if (!strcmp(argv[1], "integrity-roles")) IntegrityRoles();
    else return 2;
    CHECK(!live);
    printf("PASS protected worker identity %s\n", argv[1]); return 0;
}
