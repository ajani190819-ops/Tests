/* Real Win32 token queries, staged independently from apps/transport/devices.
   No impersonation, elevation, process launch, task, storage or sensor access. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "protected_worker_identity.h"

#define SW_TOKEN_QUERY_BYTES 16384U

/* Bound variable SID bytes BEFORE any Windows SID API reads the SID. Windows
   returns pointers into its token-query buffer; never trust an unchecked one. */
static BOOL SwSidInBuffer(const void *buffer, DWORD used, PSID sid, DWORD *length) {
    if (length) *length = 0;
    if (!buffer || !sid || !length) return FALSE;
    uintptr_t base = (uintptr_t)buffer, address = (uintptr_t)sid;
    if (address < base || address - base > used || used - (address - base) < 8U) return FALSE;
    const BYTE *bytes = (const BYTE *)sid;
    DWORD count = bytes[1];
    if (count > SID_MAX_SUB_AUTHORITIES) return FALSE;
    DWORD size = 8U + 4U * count;
    if (size > used - (address - base) || !IsValidSid(sid) || GetLengthSid(sid) != size) return FALSE;
    *length = size;
    return TRUE;
}

static BOOL SwReadToken(HANDLE token, TOKEN_INFORMATION_CLASS kind, void *buffer,
                        DWORD capacity, DWORD minimum, DWORD *used) {
    DWORD bytes = 0;
    if (used) *used = 0;
    memset(buffer, 0, capacity);
    if (!GetTokenInformation(token, kind, buffer, capacity, &bytes) ||
        bytes < minimum || bytes > capacity) return FALSE;
    if (used) *used = bytes;
    return TRUE;
}

static BOOL SwLuidEqual(LUID a, LUID b) {
    return a.LowPart == b.LowPart && a.HighPart == b.HighPart;
}
static BOOL SwLuidPresent(LUID value) { return value.LowPart != 0 || value.HighPart != 0; }

static BOOL SwStoredSidValid(const BYTE *sid, DWORD bytes) {
    DWORD actual = 0;
    return bytes <= SECURITY_MAX_SID_SIZE &&
           SwSidInBuffer(sid, bytes, (PSID)sid, &actual) && actual == bytes;
}

static BOOL SwLogonSidValid(const BYTE *sid, DWORD bytes) {
    static const SID_IDENTIFIER_AUTHORITY nt = SECURITY_NT_AUTHORITY;
    return SwStoredSidValid(sid, bytes) && *GetSidSubAuthorityCount((PSID)sid) == 3 &&
           !memcmp(GetSidIdentifierAuthority((PSID)sid), &nt, sizeof(nt)) &&
           *GetSidSubAuthority((PSID)sid, 0) == SECURITY_LOGON_IDS_RID;
}

static BOOL SwIdentityValid(const SuiteWorkerTokenIdentity *id) {
    if (!id || !SwStoredSidValid(id->user, id->user_bytes) ||
        !SwLogonSidValid(id->logon, id->logon_bytes) ||
        !SwLuidPresent(id->authentication_id) || !SwLuidPresent(id->token_id) ||
        (id->token_type != TokenPrimary && id->token_type != TokenImpersonation) ||
        (id->token_type == TokenImpersonation &&
         (id->impersonation_level < SecurityIdentification || id->impersonation_level > SecurityDelegation)) ||
        (id->elevation_type != TokenElevationTypeDefault && id->elevation_type != TokenElevationTypeFull &&
         id->elevation_type != TokenElevationTypeLimited) ||
        (id->elevated != FALSE && id->elevated != TRUE) ||
        (id->restricted != FALSE && id->restricted != TRUE) ||
        (id->app_container != FALSE && id->app_container != TRUE) ||
        (id->ui_access != FALSE && id->ui_access != TRUE)) return FALSE;
    if (id->elevation_type == TokenElevationTypeFull && !id->elevated) return FALSE;
    if (id->elevation_type == TokenElevationTypeLimited && id->elevated) return FALSE;
    return TRUE;
}

static BOOL SwInteractiveIdentity(const SuiteWorkerTokenIdentity *id) {
    return SwIdentityValid(id) && id->session != 0 &&
           id->integrity >= SECURITY_MANDATORY_MEDIUM_RID && id->integrity < SECURITY_MANDATORY_SYSTEM_RID &&
           !id->app_container && !id->ui_access &&
           !IsWellKnownSid((PSID)id->user, WinLocalSystemSid) &&
           !IsWellKnownSid((PSID)id->user, WinLocalServiceSid) &&
           !IsWellKnownSid((PSID)id->user, WinNetworkServiceSid);
}

static BOOL SwLinkedPairValid(const SuiteWorkerTokenIdentity *self, const SuiteWorkerTokenIdentity *linked) {
    if (!SwIdentityValid(self) || !SwIdentityValid(linked) ||
        self->token_type != TokenPrimary || linked->token_type != TokenPrimary ||
        self->session != linked->session || !EqualSid((PSID)self->user, (PSID)linked->user) ||
        SwLuidEqual(self->token_id, linked->token_id)) return FALSE;
    const SuiteWorkerTokenIdentity *full, *limited;
    if (self->elevation_type == TokenElevationTypeFull && linked->elevation_type == TokenElevationTypeLimited) {
        full = self; limited = linked;
    } else if (self->elevation_type == TokenElevationTypeLimited && linked->elevation_type == TokenElevationTypeFull) {
        full = linked; limited = self;
    } else return FALSE;
    return full->elevated && full->integrity == SECURITY_MANDATORY_HIGH_RID &&
           !full->restricted && !full->app_container && !full->ui_access &&
           !limited->elevated && limited->integrity >= SECURITY_MANDATORY_MEDIUM_RID &&
           limited->integrity < SECURITY_MANDATORY_HIGH_RID && !limited->app_container && !limited->ui_access;
}

BOOL SuiteWorkerReadTokenIdentity(HANDLE token, SuiteWorkerTokenIdentity *out) {
    if (!out) return FALSE;
    memset(out, 0, sizeof(*out));
    if (!token || token == INVALID_HANDLE_VALUE) return FALSE;
    SuiteWorkerTokenIdentity id;
    memset(&id, 0, sizeof(id));
    union { TOKEN_USER alignment; BYTE bytes[sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE]; } user;
    union { TOKEN_GROUPS alignment; BYTE bytes[SW_TOKEN_QUERY_BYTES]; } groups;
    union { TOKEN_MANDATORY_LABEL alignment; BYTE bytes[sizeof(TOKEN_MANDATORY_LABEL) + SECURITY_MAX_SID_SIZE]; } label;
    TOKEN_STATISTICS stats;
    TOKEN_ELEVATION elevation;
    DWORD used = 0, sid_bytes = 0, flag = 0;
    if (!SwReadToken(token, TokenUser, &user, sizeof(user), sizeof(TOKEN_USER), &used) ||
        !SwSidInBuffer(&user, used, user.alignment.User.Sid, &sid_bytes) ||
        !CopySid(sizeof(id.user), id.user, user.alignment.User.Sid)) return FALSE;
    id.user_bytes = sid_bytes;
    if (!SwReadToken(token, TokenLogonSid, &groups, sizeof(groups), sizeof(TOKEN_GROUPS), &used) ||
        groups.alignment.GroupCount != 1 ||
        (groups.alignment.Groups[0].Attributes & SE_GROUP_LOGON_ID) != SE_GROUP_LOGON_ID ||
        !(groups.alignment.Groups[0].Attributes & SE_GROUP_ENABLED) ||
        (groups.alignment.Groups[0].Attributes & SE_GROUP_USE_FOR_DENY_ONLY) ||
        !SwSidInBuffer(&groups, used, groups.alignment.Groups[0].Sid, &sid_bytes) ||
        !CopySid(sizeof(id.logon), id.logon, groups.alignment.Groups[0].Sid)) return FALSE;
    id.logon_bytes = sid_bytes;
    if (!SwReadToken(token, TokenIntegrityLevel, &label, sizeof(label), sizeof(TOKEN_MANDATORY_LABEL), &used) ||
        !(label.alignment.Label.Attributes & SE_GROUP_INTEGRITY) ||
        !SwSidInBuffer(&label, used, label.alignment.Label.Sid, &sid_bytes)) return FALSE;
    static const SID_IDENTIFIER_AUTHORITY mandatory = SECURITY_MANDATORY_LABEL_AUTHORITY;
    PSID integrity_sid = label.alignment.Label.Sid;
    if (*GetSidSubAuthorityCount(integrity_sid) != 1 ||
        memcmp(GetSidIdentifierAuthority(integrity_sid), &mandatory, sizeof(mandatory))) return FALSE;
    id.integrity = *GetSidSubAuthority(integrity_sid, 0);
    if (!SwReadToken(token, TokenStatistics, &stats, sizeof(stats), sizeof(stats), NULL) ||
        !SwReadToken(token, TokenSessionId, &id.session, sizeof(id.session), sizeof(id.session), NULL) ||
        !SwReadToken(token, TokenElevation, &elevation, sizeof(elevation), sizeof(elevation), NULL) ||
        elevation.TokenIsElevated > 1 ||
        !SwReadToken(token, TokenElevationType, &id.elevation_type, sizeof(id.elevation_type), sizeof(id.elevation_type), NULL))
        return FALSE;
    id.authentication_id = stats.AuthenticationId;
    id.token_id = stats.TokenId;
    id.token_type = stats.TokenType;
    id.impersonation_level = stats.ImpersonationLevel;
    id.elevated = elevation.TokenIsElevated != 0;
    if (!SwReadToken(token, TokenIsAppContainer, &flag, sizeof(flag), sizeof(flag), NULL) || flag > 1) return FALSE;
    id.app_container = flag != 0;
    if (!SwReadToken(token, TokenUIAccess, &flag, sizeof(flag), sizeof(flag), NULL) || flag > 1) return FALSE;
    id.ui_access = flag != 0;
    /* Restricted SIDs are queried rather than interpreting an API's FALSE as
       both "unrestricted" and an unreported query failure. Bound the array. */
    if (!SwReadToken(token, TokenRestrictedSids, &groups, sizeof(groups), offsetof(TOKEN_GROUPS, Groups), &used) ||
        groups.alignment.GroupCount > (used - offsetof(TOKEN_GROUPS, Groups)) / sizeof(SID_AND_ATTRIBUTES)) return FALSE;
    id.restricted = groups.alignment.GroupCount != 0;
    if (!SwIdentityValid(&id)) return FALSE;
    *out = id;
    return TRUE;
}

BOOL SuiteWorkerReadCurrentIdentityAnchor(SuiteWorkerIdentityAnchor *out) {
    if (!out) return FALSE;
    memset(out, 0, sizeof(*out));
    SuiteWorkerIdentityAnchor anchor;
    memset(&anchor, 0, sizeof(anchor));
    HANDLE token = NULL;
    TOKEN_LINKED_TOKEN linked;
    memset(&linked, 0, sizeof(linked));
    BOOL ok = OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token) &&
              SuiteWorkerReadTokenIdentity(token, &anchor.self) && anchor.self.token_type == TokenPrimary;
    if (ok && anchor.self.elevation_type != TokenElevationTypeDefault) {
        ok = SwReadToken(token, TokenLinkedToken, &linked, sizeof(linked), sizeof(linked), NULL) &&
             linked.LinkedToken && linked.LinkedToken != INVALID_HANDLE_VALUE && linked.LinkedToken != token &&
             SuiteWorkerReadTokenIdentity(linked.LinkedToken, &anchor.linked) &&
             SwLinkedPairValid(&anchor.self, &anchor.linked);
        if (ok) anchor.has_linked = TRUE;
    }
    if (linked.LinkedToken && linked.LinkedToken != INVALID_HANDLE_VALUE && linked.LinkedToken != token)
        if (!CloseHandle(linked.LinkedToken)) ok = FALSE;
    if (token && token != INVALID_HANDLE_VALUE) if (!CloseHandle(token)) ok = FALSE;
    if (!ok) return FALSE;
    *out = anchor;
    return TRUE;
}

static BOOL SwSameLogon(const SuiteWorkerTokenIdentity *a, const SuiteWorkerTokenIdentity *b) {
    return SwLuidEqual(a->authentication_id, b->authentication_id) &&
           EqualSid((PSID)a->logon, (PSID)b->logon);
}

BOOL SuiteWorkerMatchTokenIdentity(const SuiteWorkerIdentityAnchor *anchor,
                                  const SuiteWorkerTokenIdentity *peer, int role,
                                  uint32_t *identity_evidence) {
    if (!identity_evidence) return FALSE;
    *identity_evidence = 0;
    if (!anchor || !peer || (role != SUITE_WORKER_CLIENT_PEER && role != SUITE_WORKER_SERVER_PEER) ||
        !SwInteractiveIdentity(&anchor->self) || anchor->self.token_type != TokenPrimary ||
        !SwInteractiveIdentity(peer) || (anchor->has_linked != FALSE && anchor->has_linked != TRUE) ||
        (anchor->has_linked && !SwLinkedPairValid(&anchor->self, &anchor->linked)) ||
        !EqualSid((PSID)anchor->self.user, (PSID)peer->user) || anchor->self.session != peer->session ||
        (!SwSameLogon(&anchor->self, peer) &&
         !(anchor->has_linked && SwSameLogon(&anchor->linked, peer)))) return FALSE;
    if (role == SUITE_WORKER_SERVER_PEER &&
        (peer->token_type != TokenPrimary || !peer->elevated || peer->restricted ||
         peer->integrity != SECURITY_MANDATORY_HIGH_RID)) return FALSE;
    *identity_evidence = SUITE_WORKER_SAME_USER | SUITE_WORKER_SAME_LOGON |
                         SUITE_WORKER_SAME_SESSION | SUITE_WORKER_MINIMUM_MEDIUM;
    if (role == SUITE_WORKER_SERVER_PEER) *identity_evidence |= SUITE_WORKER_HIGH_SERVER;
    return TRUE;
}
