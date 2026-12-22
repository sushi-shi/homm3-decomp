// Temporary: see include/Platform/Win32Shim/windows.h.
#include <windows.h>

#include <stdio.h>

HWND GetForegroundWindow(void)
{
    return nullptr;
}

int MessageBoxA(HWND, LPCSTR text, LPCSTR caption, UINT)
{
    fprintf(stderr, "%s: %s\n", caption ? caption : "", text ? text : "");
    return IDOK;
}

DWORD SetFilePointer(HANDLE, LONG, LONG*, DWORD)
{
    return INVALID_SET_FILE_POINTER;
}

BOOL ReadFile(HANDLE, void*, DWORD, DWORD* done, void*)
{
    if (done)
        *done = 0;
    return FALSE;
}
