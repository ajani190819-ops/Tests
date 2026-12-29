/* Fixed-path, handle-based read-only storage checks. NOT application wiring. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <wchar.h>
#include <aclapi.h>
#include <sddl.h>
#include <shlobj.h>
#include <bcrypt.h>
#include "protected_worker_identity.h"
#include "protected_worker_storage.h"

BOOL SuiteWorkerStorageDescriptorSafe(PSECURITY_DESCRIPTOR sd, BOOL ancestor) {
    BYTE admin[SECURITY_MAX_SID_SIZE], system[SECURITY_MAX_SID_SIZE];
    DWORD as = sizeof(admin), ss = sizeof(system), revision = 0;
    PSID owner = NULL, installer = NULL;
    PACL acl = NULL;
    BOOL present = FALSE, ignored = FALSE;
    SECURITY_DESCRIPTOR_CONTROL control = 0;
    if ((ancestor != FALSE && ancestor != TRUE) || !sd || !IsValidSecurityDescriptor(sd) ||
        !CreateWellKnownSid(WinBuiltinAdministratorsSid, NULL, admin, &as) ||
        !CreateWellKnownSid(WinLocalSystemSid, NULL, system, &ss) ||
        !GetSecurityDescriptorOwner(sd, &owner, &ignored) || !owner || !IsValidSid(owner) ||
        !GetSecurityDescriptorControl(sd, &control, &revision) ||
        (!ancestor && !(control & SE_DACL_PROTECTED)) ||
        !GetSecurityDescriptorDacl(sd, &present, &acl, &ignored) ||
        !present || !acl || !IsValidAcl(acl) || !acl->AceCount) return FALSE;
    BOOL trusted = EqualSid(owner, admin) || EqualSid(owner, system);
    /* Normal Program Files may be owned by the Windows servicing principal. */
    if (ancestor) {
        if (!ConvertStringSidToSidW(L"S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464", &installer)) return FALSE;
        trusted = trusted || EqualSid(owner, installer);
    }
    BOOL have_admin = FALSE, have_system = FALSE, ok = trusted;
    for (DWORD i = 0; ok && i < acl->AceCount; ++i) {
        ACE_HEADER *header = NULL;
        if (!GetAce(acl, i, (void **)&header) || !header || header->AceType != ACCESS_ALLOWED_ACE_TYPE ||
            (header->AceFlags & ~(OBJECT_INHERIT_ACE | CONTAINER_INHERIT_ACE | NO_PROPAGATE_INHERIT_ACE |
                                  INHERIT_ONLY_ACE | INHERITED_ACE)) ||
            header->AceSize < offsetof(ACCESS_ALLOWED_ACE, SidStart) + 8U) { ok = FALSE; break; }
        ACCESS_ALLOWED_ACE *ace = (ACCESS_ALLOWED_ACE *)header;
        PSID sid = &ace->SidStart;
        DWORD available = header->AceSize - offsetof(ACCESS_ALLOWED_ACE, SidStart);
        BYTE count = ((BYTE *)sid)[1];
        if (count > SID_MAX_SUB_AUTHORITIES || 8U + 4U * count != available ||
            !IsValidSid(sid) || GetLengthSid(sid) != available) { ok = FALSE; break; }
        if (header->AceFlags & INHERIT_ONLY_ACE) {
            if (!ancestor) ok = FALSE;
            continue;
        }
        if (EqualSid(sid, admin)) { have_admin = TRUE; continue; }
        if (EqualSid(sid, system)) { have_system = TRUE; continue; }
        if (ancestor && EqualSid(sid, installer)) continue;
        DWORD allowed = GENERIC_READ | GENERIC_EXECUTE | FILE_GENERIC_READ | FILE_GENERIC_EXECUTE | SYNCHRONIZE;
        if (ancestor) allowed |= FILE_ADD_SUBDIRECTORY;
        /* Reject unknown access bits and all ordinary-user data/ACL/ownership,
           delete-child and replacement rights. Generic write/all never pass. */
        if (ace->Mask & ~allowed) { ok = FALSE; break; }
    }
    if (installer && LocalFree(installer)) ok = FALSE;
    return ok && have_admin && have_system;
}

BOOL SuiteWorkerPayloadDigest(const BYTE *bytes, DWORD size, BYTE digest[32]) {
    if (!digest) return FALSE;
    memset(digest, 0, 32);
    if (!bytes || !size || size > SUITE_WORKER_MAX_PAYLOAD) return FALSE;
    BCRYPT_ALG_HANDLE algorithm = NULL;
    BCRYPT_HASH_HANDLE hash = NULL;
    BYTE result[32];
    BOOL ok = BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, NULL, 0) == 0 &&
              BCryptCreateHash(algorithm, &hash, NULL, 0, NULL, 0, 0) == 0 &&
              BCryptHashData(hash, (PUCHAR)bytes, size, 0) == 0 &&
              BCryptFinishHash(hash, result, sizeof(result), 0) == 0;
    if (hash) if (BCryptDestroyHash(hash) != 0) ok = FALSE;
    if (algorithm) if (BCryptCloseAlgorithmProvider(algorithm, 0) != 0) ok = FALSE;
    if (ok) memcpy(digest, result, 32);
    return ok;
}

BOOL SuiteWorkerClosePinnedPayload(SuiteWorkerPinnedPayload *payload) {
    if (!payload) return FALSE;
    BOOL ok = payload->count <= SUITE_WORKER_MAX_LOCKS;
    DWORD count = ok ? payload->count : SUITE_WORKER_MAX_LOCKS;
    while (count) {
        HANDLE file = payload->locks[--count];
        if (!file || file == INVALID_HANDLE_VALUE || !CloseHandle(file)) ok = FALSE;
    }
    memset(payload, 0, sizeof(*payload));
    return ok;
}

static size_t SwStorageLength(const wchar_t *text) {
    if (!text) return MAX_PATH;
    size_t n = 0;
    while (n < MAX_PATH && text[n]) ++n;
    return n;
}

static BOOL SwStorageSidText(const wchar_t *sid) {
    size_t n = SwStorageLength(sid);
    if (n < 7 || n >= 192 || wcsncmp(sid, L"S-1-", 4)) return FALSE;
    BOOL digit = FALSE;
    for (size_t i = 4; i < n; ++i) {
        if (sid[i] >= L'0' && sid[i] <= L'9') digit = TRUE;
        else if (sid[i] == L'-' && digit) digit = FALSE;
        else return FALSE;
    }
    return digit;
}

static BOOL SwStorageAbsolute(const wchar_t *path) {
    size_t n = SwStorageLength(path);
    if (n < 4 || n >= MAX_PATH || !((path[0] >= L'A' && path[0] <= L'Z') ||
        (path[0] >= L'a' && path[0] <= L'z')) || path[1] != L':' || path[2] != L'\\') return FALSE;
    size_t start = 3;
    for (size_t i = 3; i <= n; ++i) {
        wchar_t c = path[i];
        if (c == L'\\' || !c) {
            if (i == start || path[i-1] == L'.' || path[i-1] == L' ') return FALSE;
            start = i + 1;
        } else if (c < 32 || c == L'/' || c == L':' || c == L'"' || c == L'<' || c == L'>' ||
                   c == L'|' || c == L'*' || c == L'?') return FALSE;
    }
    return TRUE;
}

static BOOL SwStorageHandle(HANDLE file, const wchar_t *path, BOOL directory, BOOL ancestor,
                             BY_HANDLE_FILE_INFORMATION *result) {
    BY_HANDLE_FILE_INFORMATION info;
    wchar_t expected[MAX_PATH + 4], final[MAX_PATH + 4];
    size_t length = SwStorageLength(path);
    if (length >= MAX_PATH || GetFileType(file) != FILE_TYPE_DISK ||
        !GetFileInformationByHandle(file, &info) ||
        (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) ||
        !!(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != !!directory ||
        (!directory && info.nNumberOfLinks != 1)) return FALSE;
    memcpy(expected, L"\\\\?\\", 4 * sizeof(wchar_t));
    memcpy(expected + 4, path, (length + 1) * sizeof(wchar_t));
    DWORD used = GetFinalPathNameByHandleW(file, final, MAX_PATH + 4, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    if (!used || used >= MAX_PATH + 4 ||
        CompareStringOrdinal(expected, -1, final, -1, TRUE) != CSTR_EQUAL) return FALSE;
    PSECURITY_DESCRIPTOR sd = NULL;
    DWORD status = GetSecurityInfo(file, SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION,
                                   NULL, NULL, NULL, NULL, &sd);
    BOOL ok = status == ERROR_SUCCESS && sd && SuiteWorkerStorageDescriptorSafe(sd, ancestor);
    if (sd && LocalFree(sd)) ok = FALSE;
    if (ok && result) *result = info;
    return ok;
}

static BOOL SwStorageOpen(SuiteWorkerPinnedPayload *p, const wchar_t *path, BOOL directory, BOOL ancestor) {
    if (p->count >= SUITE_WORKER_MAX_LOCKS) return FALSE;
    DWORD access = directory ? FILE_LIST_DIRECTORY | READ_CONTROL : GENERIC_READ | READ_CONTROL;
    DWORD share = directory ? FILE_SHARE_READ | FILE_SHARE_WRITE : FILE_SHARE_READ;
    DWORD flags = FILE_FLAG_OPEN_REPARSE_POINT | (directory ? FILE_FLAG_BACKUP_SEMANTICS : FILE_FLAG_SEQUENTIAL_SCAN);
    HANDLE file = CreateFileW(path, access, share, NULL, OPEN_EXISTING, flags, NULL);
    if (!file || file == INVALID_HANDLE_VALUE) return FALSE;
    /* Count before validating, so every rejection takes the same cleanup path. */
    p->locks[p->count++] = file;
    return SwStorageHandle(file, path, directory, ancestor, directory ? NULL : &p->file);
}

static BOOL SwStorageAppend(wchar_t *path, const wchar_t *part) {
    size_t a = SwStorageLength(path), b = SwStorageLength(part);
    if (a >= MAX_PATH || b >= MAX_PATH || a + 1 + b >= MAX_PATH) return FALSE;
    path[a] = L'\\'; memcpy(path + a + 1, part, (b + 1) * sizeof(wchar_t));
    return TRUE;
}

static BOOL SwStorageBytes(HANDLE file, const BYTE *bytes, DWORD size) {
    LARGE_INTEGER length, zero;
    memset(&zero, 0, sizeof(zero));
    if (!GetFileSizeEx(file, &length) || length.QuadPart != size ||
        !SetFilePointerEx(file, zero, NULL, FILE_BEGIN)) return FALSE;
    BYTE buffer[16384];
    for (DWORD offset = 0; offset < size;) {
        DWORD count = size - offset, got = 0;
        if (count > sizeof(buffer)) count = sizeof(buffer);
        if (!ReadFile(file, buffer, count, &got, NULL) || got != count || memcmp(buffer, bytes + offset, count)) return FALSE;
        offset += count;
    }
    return TRUE;
}

BOOL SuiteWorkerOpenPinnedPayload(uint16_t feature, const BYTE *bytes, DWORD size,
                                  SuiteWorkerPinnedPayload *out, uint32_t *storage_evidence) {
    if (storage_evidence) *storage_evidence = 0;
    if (out) memset(out, 0, sizeof(*out));
    if (!out || !storage_evidence || !SuiteWorkerFeatureValid(feature) || !bytes ||
        size < 4096 || size > SUITE_WORKER_MAX_PAYLOAD || bytes[0] != 'M' || bytes[1] != 'Z') return FALSE;
    SuiteWorkerIdentityAnchor anchor;
    uint32_t identity = 0;
    BYTE digest[32];
    wchar_t root[MAX_PATH], partial[MAX_PATH], hex[65];
    LPWSTR sid = NULL;
    SuiteWorkerPinnedPayload p;
    memset(&p, 0, sizeof(p));
    BOOL ok = SuiteWorkerReadCurrentIdentityAnchor(&anchor) &&
        SuiteWorkerMatchTokenIdentity(&anchor, &anchor.self, SUITE_WORKER_CLIENT_PEER, &identity) &&
        ConvertSidToStringSidW((PSID)anchor.self.user, &sid) && sid && SwStorageSidText(sid) &&
        SuiteWorkerPayloadDigest(bytes, size, digest) &&
        SHGetFolderPathW(NULL, CSIDL_PROGRAM_FILES, NULL, SHGFP_TYPE_CURRENT, root) == S_OK && SwStorageAbsolute(root);
    if (ok) {
        wchar_t drive[4] = { root[0], L':', L'\\', 0 };
        DWORD fs = 0;
        ok = GetDriveTypeW(drive) == DRIVE_FIXED &&
             GetVolumeInformationW(drive, NULL, 0, NULL, NULL, &fs, NULL, 0) && (fs & FS_PERSISTENT_ACLS) &&
             SwStorageOpen(&p, drive, TRUE, TRUE);
        size_t length = SwStorageLength(root);
        for (size_t i = 3; ok && i <= length; ++i) if (i == length || root[i] == L'\\') {
            memcpy(partial, root, i * sizeof(wchar_t)); partial[i] = 0;
            ok = SwStorageOpen(&p, partial, TRUE, TRUE);
        }
        if (ok) {
            memcpy(partial, root, (length + 1) * sizeof(wchar_t));
            ok = SwStorageAppend(partial, L"TestsSuiteDeviceWorkers") && SwStorageOpen(&p, partial, TRUE, FALSE) &&
                 SwStorageAppend(partial, sid) && SwStorageOpen(&p, partial, TRUE, FALSE);
        }
        if (ok) {
            static const wchar_t digits[] = L"0123456789abcdef";
            for (unsigned i = 0; i < 32; ++i) { hex[2*i] = digits[digest[i] >> 4]; hex[2*i+1] = digits[digest[i] & 15]; }
            hex[64] = 0;
            ok = SwStorageAppend(partial, hex) && SwStorageOpen(&p, partial, TRUE, FALSE) &&
                 SwStorageAppend(partial, feature == SUITE_WORKER_GUARD ? L"GuardWorker.exe" : L"PrismWorker.exe") &&
                 SwStorageOpen(&p, partial, FALSE, FALSE) && SwStorageBytes(p.locks[p.count-1], bytes, size);
            if (ok) memcpy(p.image, partial, (SwStorageLength(partial) + 1) * sizeof(wchar_t));
        }
    }
    if (sid && LocalFree(sid)) ok = FALSE;
    if (!ok) { SuiteWorkerClosePinnedPayload(&p); return FALSE; }
    *out = p;
    *storage_evidence = SUITE_WORKER_PINNED_BYTES | SUITE_WORKER_PROTECTED_FILE | SUITE_WORKER_PROTECTED_PARENTS |
                        SUITE_WORKER_NO_REPARSE | SUITE_WORKER_SINGLE_LINK;
    return TRUE;
}
