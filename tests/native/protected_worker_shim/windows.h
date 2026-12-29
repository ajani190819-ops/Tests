/* Test-only minimal Win32 token ABI for portable failure injection. Production
   and native Windows fixtures MUST compile against the real Windows SDK. */
#ifndef TESTS_WORKER_IDENTITY_WINDOWS_SHIM_H
#define TESTS_WORKER_IDENTITY_WINDOWS_SHIM_H
#include <stddef.h>
#include <stdint.h>
typedef int32_t BOOL;
typedef uint32_t DWORD;
typedef int32_t LONG;
typedef uint8_t BYTE;
typedef void *HANDLE;
typedef void *PSID;
typedef struct { DWORD LowPart; LONG HighPart; } LUID;
typedef struct { int64_t QuadPart; } LARGE_INTEGER;
typedef struct { BYTE Value[6]; } SID_IDENTIFIER_AUTHORITY;
typedef struct { BYTE Revision, SubAuthorityCount; SID_IDENTIFIER_AUTHORITY IdentifierAuthority; DWORD SubAuthority[1]; } SID;
typedef struct { PSID Sid; DWORD Attributes; } SID_AND_ATTRIBUTES;
typedef struct { SID_AND_ATTRIBUTES User; } TOKEN_USER;
typedef struct { DWORD GroupCount; SID_AND_ATTRIBUTES Groups[1]; } TOKEN_GROUPS;
typedef struct { SID_AND_ATTRIBUTES Label; } TOKEN_MANDATORY_LABEL;
typedef enum { TokenPrimary = 1, TokenImpersonation } TOKEN_TYPE;
typedef enum { SecurityAnonymous, SecurityIdentification, SecurityImpersonation, SecurityDelegation } SECURITY_IMPERSONATION_LEVEL;
typedef enum { TokenElevationTypeDefault = 1, TokenElevationTypeFull, TokenElevationTypeLimited } TOKEN_ELEVATION_TYPE;
typedef enum {
    TokenUser = 1, TokenGroups = 2, TokenStatistics = 10, TokenRestrictedSids = 11,
    TokenSessionId = 12, TokenElevationType = 18, TokenLinkedToken = 19,
    TokenElevation = 20, TokenIntegrityLevel = 25, TokenUIAccess = 26,
    TokenLogonSid = 28, TokenIsAppContainer = 29
} TOKEN_INFORMATION_CLASS;
typedef enum { WinLocalSystemSid = 22, WinLocalServiceSid = 23, WinNetworkServiceSid = 24 } WELL_KNOWN_SID_TYPE;
typedef struct {
    LUID TokenId, AuthenticationId;
    LARGE_INTEGER ExpirationTime;
    TOKEN_TYPE TokenType;
    SECURITY_IMPERSONATION_LEVEL ImpersonationLevel;
    DWORD DynamicCharged, DynamicAvailable, GroupCount, PrivilegeCount;
    LUID ModifiedId;
} TOKEN_STATISTICS;
typedef struct { DWORD TokenIsElevated; } TOKEN_ELEVATION;
typedef struct { HANDLE LinkedToken; } TOKEN_LINKED_TOKEN;
#define TRUE 1
#define FALSE 0
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define SECURITY_MAX_SID_SIZE 68
#define SID_MAX_SUB_AUTHORITIES 15
#define SECURITY_NT_AUTHORITY {{0,0,0,0,0,5}}
#define SECURITY_MANDATORY_LABEL_AUTHORITY {{0,0,0,0,0,16}}
#define SECURITY_LOGON_IDS_RID 5U
#define SECURITY_MANDATORY_MEDIUM_RID 0x2000U
#define SECURITY_MANDATORY_HIGH_RID 0x3000U
#define SECURITY_MANDATORY_SYSTEM_RID 0x4000U
#define SE_GROUP_ENABLED 4U
#define SE_GROUP_USE_FOR_DENY_ONLY 0x10U
#define SE_GROUP_INTEGRITY 0x20U
#define SE_GROUP_LOGON_ID 0xc0000000U
#define TOKEN_QUERY 8U
BOOL GetTokenInformation(HANDLE, TOKEN_INFORMATION_CLASS, void *, DWORD, DWORD *);
BOOL IsValidSid(PSID);
DWORD GetLengthSid(PSID);
BOOL CopySid(DWORD, PSID, PSID);
BYTE *GetSidSubAuthorityCount(PSID);
DWORD *GetSidSubAuthority(PSID, DWORD);
SID_IDENTIFIER_AUTHORITY *GetSidIdentifierAuthority(PSID);
BOOL EqualSid(PSID, PSID);
BOOL IsWellKnownSid(PSID, WELL_KNOWN_SID_TYPE);
BOOL OpenProcessToken(HANDLE, DWORD, HANDLE *);
HANDLE GetCurrentProcess(void);
BOOL CloseHandle(HANDLE);
#endif
