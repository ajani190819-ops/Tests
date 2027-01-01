/* Staged, read-only Windows token adapter. NOT connected to an app or pipe.
   This establishes token facts only; it cannot authenticate a pipe, attest a
   running image or authorize a device operation. See PROTECTED-DEVICE-WORKERS.
   Expected identities must come from the local process token, never packets. */
#ifndef TESTS_SUITE_PROTECTED_WORKER_IDENTITY_H
#define TESTS_SUITE_PROTECTED_WORKER_IDENTITY_H

#include <windows.h>
#include "protected_worker_protocol.h"

typedef struct SuiteWorkerTokenIdentity {
    DWORD user_bytes, logon_bytes;
    BYTE user[SECURITY_MAX_SID_SIZE], logon[SECURITY_MAX_SID_SIZE];
    LUID authentication_id, token_id;
    DWORD session, integrity;
    TOKEN_TYPE token_type;
    SECURITY_IMPERSONATION_LEVEL impersonation_level;
    TOKEN_ELEVATION_TYPE elevation_type;
    BOOL elevated, restricted, app_container, ui_access;
} SuiteWorkerTokenIdentity;

typedef struct SuiteWorkerIdentityAnchor {
    SuiteWorkerTokenIdentity self, linked;
    BOOL has_linked;
} SuiteWorkerIdentityAnchor;

/* Bounded queries and owned SID copies. All failure outputs are empty.
   The caller retains ownership of token; this function changes no token. */
BOOL SuiteWorkerReadTokenIdentity(HANDLE token, SuiteWorkerTokenIdentity *out);

/* Opens only this process's token. Split UAC tokens are linked exclusively by
   the OS TokenLinkedToken result, with matching user/session and complementary
   elevation types. No guessed cross-logon equivalence or credential fallback. */
BOOL SuiteWorkerReadCurrentIdentityAnchor(SuiteWorkerIdentityAnchor *out);

/* Compares OS-produced snapshots to the local anchor. Session zero, services,
   low/anonymous/AppContainer/UIAccess identities and an unelevated server are
   refused. A split-token peer may match the OS-established linked logon.
   Output is ONLY identity evidence (0x1e, or 0x3e for an elevated server).
   LOCAL_PIPE and ALL image/storage facts remain absent even on success. */
BOOL SuiteWorkerMatchTokenIdentity(const SuiteWorkerIdentityAnchor *anchor,
                                  const SuiteWorkerTokenIdentity *peer, int role,
                                  uint32_t *identity_evidence);

#endif
