/* Portable storage fault ABI only. */
#include <windows.h>
#define CSIDL_PROGRAM_FILES 38
#define SHGFP_TYPE_CURRENT 0
HRESULT SHGetFolderPathW(HANDLE, int, HANDLE, DWORD, wchar_t *);
