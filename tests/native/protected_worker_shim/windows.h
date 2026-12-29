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
/* Connected-peer adapter ABI; not a replacement Windows SDK. */
#define FILE_TYPE_DISK 1U
#define FILE_TYPE_PIPE 3U
#define PIPE_SERVER_END 1U
#define PIPE_TYPE_MESSAGE 4U
#define PROCESS_QUERY_LIMITED_INFORMATION 0x1000U
#define SYNCHRONIZE 0x100000U
#define WAIT_TIMEOUT 258U
#define ERROR_NO_TOKEN 1008U
#define ERROR_CANNOT_IMPERSONATE 1368U
DWORD GetFileType(HANDLE);
BOOL GetNamedPipeInfo(HANDLE, DWORD *, DWORD *, DWORD *, DWORD *);
BOOL GetNamedPipeClientProcessId(HANDLE, DWORD *);
BOOL GetNamedPipeClientSessionId(HANDLE, DWORD *);
BOOL GetNamedPipeServerProcessId(HANDLE, DWORD *);
BOOL GetNamedPipeServerSessionId(HANDLE, DWORD *);
HANDLE OpenProcess(DWORD, BOOL, DWORD);
DWORD GetProcessId(HANDLE);
DWORD WaitForSingleObject(HANDLE, DWORD);
BOOL OpenThreadToken(HANDLE, DWORD, BOOL, HANDLE *);
HANDLE GetCurrentThread(void);
DWORD GetLastError(void);
BOOL ImpersonateNamedPipeClient(HANDLE);
BOOL RevertToSelf(void);
BOOL TerminateProcess(HANDLE, unsigned);
_Noreturn void ExitProcess(unsigned);
/* Protected storage adapter ABI. Native fixtures use the real SDK instead. */
#include <wchar.h>
typedef uint16_t WORD;
typedef wchar_t *LPWSTR;
typedef BYTE *PUCHAR;
typedef LONG HRESULT;
typedef WORD SECURITY_DESCRIPTOR_CONTROL;
typedef void *PSECURITY_DESCRIPTOR;
typedef struct { BYTE AclRevision, Sbz1; WORD AclSize, AceCount, Sbz2; } ACL, *PACL;
typedef struct { BYTE AceType, AceFlags; WORD AceSize; } ACE_HEADER;
typedef struct { ACE_HEADER Header; DWORD Mask, SidStart; } ACCESS_ALLOWED_ACE;
typedef struct { DWORD dwLowDateTime, dwHighDateTime; } FILETIME;
typedef struct { DWORD dwFileAttributes; FILETIME ftCreationTime, ftLastAccessTime, ftLastWriteTime; DWORD dwVolumeSerialNumber, nFileSizeHigh, nFileSizeLow, nNumberOfLinks, nFileIndexHigh, nFileIndexLow; } BY_HANDLE_FILE_INFORMATION;
#define MAX_PATH 260
#define S_OK 0
#define ERROR_SUCCESS 0U
#define WinBuiltinAdministratorsSid ((WELL_KNOWN_SID_TYPE)26)
#define SE_DACL_PROTECTED 0x1000U
#define ACCESS_ALLOWED_ACE_TYPE 0U
#define OBJECT_INHERIT_ACE 1U
#define CONTAINER_INHERIT_ACE 2U
#define NO_PROPAGATE_INHERIT_ACE 4U
#define INHERIT_ONLY_ACE 8U
#define INHERITED_ACE 16U
#define GENERIC_READ 0x80000000U
#define GENERIC_WRITE 0x40000000U
#define GENERIC_EXECUTE 0x20000000U
#define GENERIC_ALL 0x10000000U
#define READ_CONTROL 0x20000U
#define WRITE_DAC 0x40000U
#define WRITE_OWNER 0x80000U
#define DELETE 0x10000U
#define FILE_GENERIC_READ 0x120089U
#define FILE_GENERIC_EXECUTE 0x1200a0U
#define FILE_ADD_SUBDIRECTORY 4U
#define FILE_LIST_DIRECTORY 1U
#define FILE_SHARE_READ 1U
#define FILE_SHARE_WRITE 2U
#define FILE_SHARE_DELETE 4U
#define OPEN_EXISTING 3U
#define FILE_FLAG_OPEN_REPARSE_POINT 0x00200000U
#define FILE_FLAG_BACKUP_SEMANTICS 0x02000000U
#define FILE_FLAG_SEQUENTIAL_SCAN 0x08000000U
#define FILE_ATTRIBUTE_DIRECTORY 0x10U
#define FILE_ATTRIBUTE_REPARSE_POINT 0x400U
#define FILE_NAME_NORMALIZED 0U
#define VOLUME_NAME_DOS 0U
#define CSTR_EQUAL 2
#define DRIVE_FIXED 3U
#define FS_PERSISTENT_ACLS 8U
#define FILE_BEGIN 0U
#define OWNER_SECURITY_INFORMATION 1U
#define DACL_SECURITY_INFORMATION 4U
BOOL IsValidSecurityDescriptor(PSECURITY_DESCRIPTOR);
BOOL CreateWellKnownSid(WELL_KNOWN_SID_TYPE, PSID, PSID, DWORD *);
BOOL GetSecurityDescriptorOwner(PSECURITY_DESCRIPTOR, PSID *, BOOL *);
BOOL GetSecurityDescriptorControl(PSECURITY_DESCRIPTOR, SECURITY_DESCRIPTOR_CONTROL *, DWORD *);
BOOL GetSecurityDescriptorDacl(PSECURITY_DESCRIPTOR, BOOL *, PACL *, BOOL *);
BOOL IsValidAcl(PACL);
BOOL GetAce(PACL, DWORD, void **);
HANDLE LocalFree(HANDLE);
BOOL GetFileInformationByHandle(HANDLE, BY_HANDLE_FILE_INFORMATION *);
DWORD GetFinalPathNameByHandleW(HANDLE, wchar_t *, DWORD, DWORD);
int CompareStringOrdinal(const wchar_t *, int, const wchar_t *, int, BOOL);
HANDLE CreateFileW(const wchar_t *, DWORD, DWORD, void *, DWORD, DWORD, HANDLE);
BOOL GetFileSizeEx(HANDLE, LARGE_INTEGER *);
BOOL SetFilePointerEx(HANDLE, LARGE_INTEGER, LARGE_INTEGER *, DWORD);
BOOL ReadFile(HANDLE, void *, DWORD, DWORD *, void *);
DWORD GetDriveTypeW(const wchar_t *);
BOOL GetVolumeInformationW(const wchar_t *, wchar_t *, DWORD, DWORD *, DWORD *, DWORD *, wchar_t *, DWORD);
#endif
