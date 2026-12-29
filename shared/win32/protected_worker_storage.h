/* Staged, READ-ONLY protected payload verifier. No installer, ACL mutation,
   task registration, process launch or device access. Expected bytes must be
   exact embedded build bytes, NEVER a payload/path/digest from a pipe packet.
   A successful disk check does NOT attest a running image or authenticate a
   connected server. See docs/PROTECTED-DEVICE-WORKERS.md before integration. */
#ifndef TESTS_SUITE_PROTECTED_WORKER_STORAGE_H
#define TESTS_SUITE_PROTECTED_WORKER_STORAGE_H
#include <windows.h>
#include "protected_worker_protocol.h"
#define SUITE_WORKER_MAX_LOCKS 20U
#define SUITE_WORKER_MAX_PAYLOAD (4U * 1024U * 1024U)
typedef struct SuiteWorkerPinnedPayload {
    HANDLE locks[SUITE_WORKER_MAX_LOCKS];
    DWORD count;
    wchar_t image[MAX_PATH];
    BY_HANDLE_FILE_INFORMATION file;
} SuiteWorkerPinnedPayload;

/* Policy predicate only, not evidence that any object's descriptor was read.
   Requires validated standard allow ACEs, trusted ownership and bounded SIDs.
   Ancestors may allow new subdirectories, never deleting/replacing an existing
   child. Payloads/version roots require a protected non-inherited write ACL. */
BOOL SuiteWorkerStorageDescriptorSafe(PSECURITY_DESCRIPTOR sd, BOOL ancestor);

/* Established Windows SHA-256 provider, for immutable version naming only.
   Exact bytes are compared separately on the held file. Clears failed output. */
BOOL SuiteWorkerPayloadDigest(const BYTE *bytes, DWORD size, BYTE digest[32]);

/* Derives Program Files / TestsSuiteDeviceWorkers / actual local token user /
   SHA256 / fixed feature EXE. No caller-selected root, account, path or filename.
   Keeps every opened ancestor and the byte-matched file locked against rename
   or deletion; file also denies writes. Out must be fresh/empty, closed before
   reuse. On success evidence is ONLY 0x0f80 (disk/storage postconditions), never
   EXPECTED_IMAGE, LOCAL_PIPE or identity. All failure outputs are cleared. */
BOOL SuiteWorkerOpenPinnedPayload(uint16_t feature, const BYTE *bytes, DWORD size,
                                  SuiteWorkerPinnedPayload *out, uint32_t *storage_evidence);
BOOL SuiteWorkerClosePinnedPayload(SuiteWorkerPinnedPayload *payload);
#endif
