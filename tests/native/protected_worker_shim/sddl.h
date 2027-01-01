/* Portable storage fault ABI only. */
#include <windows.h>
BOOL ConvertStringSidToSidW(const wchar_t *, PSID *);
BOOL ConvertSidToStringSidW(PSID, LPWSTR *);
