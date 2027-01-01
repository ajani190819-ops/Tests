/* Portable storage fault ABI only; never a native fixture include path. */
#include <windows.h>
#define SE_FILE_OBJECT 1
DWORD GetSecurityInfo(HANDLE, int, DWORD, PSID *, PSID *, PACL *, PACL *, PSECURITY_DESCRIPTOR *);
