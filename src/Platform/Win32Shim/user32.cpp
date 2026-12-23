// Temporary: the shell call of the online service.
#define NOMINMAX
#include <windows.h>

#include "../Host.h"

HINSTANCE ShellExecuteA(HWND, LPCSTR, LPCSTR file, LPCSTR, LPCSTR, int)
{
    platform::host::report("ShellExecute", "%s", file ? file : "");
    return reinterpret_cast<HINSTANCE>(2);
}
