/* Stub declarations for established Windows hashing APIs; no hash algorithm
   is implemented here. Native fixtures must use the actual Windows provider. */
#include <windows.h>
typedef HANDLE BCRYPT_ALG_HANDLE;
typedef HANDLE BCRYPT_HASH_HANDLE;
#define BCRYPT_SHA256_ALGORITHM L"SHA256"
LONG BCryptOpenAlgorithmProvider(BCRYPT_ALG_HANDLE *, const wchar_t *, const wchar_t *, DWORD);
LONG BCryptCreateHash(BCRYPT_ALG_HANDLE, BCRYPT_HASH_HANDLE *, PUCHAR, DWORD, PUCHAR, DWORD, DWORD);
LONG BCryptHashData(BCRYPT_HASH_HANDLE, PUCHAR, DWORD, DWORD);
LONG BCryptFinishHash(BCRYPT_HASH_HANDLE, PUCHAR, DWORD, DWORD);
LONG BCryptDestroyHash(BCRYPT_HASH_HANDLE);
LONG BCryptCloseAlgorithmProvider(BCRYPT_ALG_HANDLE, DWORD);
