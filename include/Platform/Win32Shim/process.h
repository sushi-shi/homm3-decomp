// Temporary: the runtime's thread starts of soundmgr.cpp and
// singleselectionwindow.cpp (src/Platform/Win32Shim/kernel32.cpp).
#ifndef HOMM3_PLATFORM_WIN32SHIM_PROCESS_H
#define HOMM3_PLATFORM_WIN32SHIM_PROCESS_H

#ifdef __cplusplus
extern "C" {
#endif
unsigned long _beginthread(void (*start)(void*), unsigned stackSize, void* argument);
void _endthread(void);
unsigned long _beginthreadex(void* security, unsigned stackSize,
                             unsigned (*start)(void*), void* argument,
                             unsigned flags, unsigned* threadId);
void _endthreadex(unsigned result);
#ifdef __cplusplus
}
#endif

#endif
