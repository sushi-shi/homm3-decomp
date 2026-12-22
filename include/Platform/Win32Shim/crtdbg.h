// Temporary: the debug runtime's report flags. Only _DEBUG builds of
// kbwin.cpp name them, and the port has no debug runtime.
#ifndef HOMM3_PLATFORM_WIN32SHIM_CRTDBG_H
#define HOMM3_PLATFORM_WIN32SHIM_CRTDBG_H

#define _CRTDBG_REPORT_FLAG -1
#define _CRTDBG_LEAK_CHECK_DF 0x20
#define _CrtSetDbgFlag(flag) 0

#endif
