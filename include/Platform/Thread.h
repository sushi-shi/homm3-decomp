#ifndef HOMM3_PLATFORM_THREAD_H
#define HOMM3_PLATFORM_THREAD_H

// The game's threads, the event its pointer thread waits for and the
// critical sections that guard what they share with the main thread:
//
//     sound helpers      startThread ... endThread        nobody waits
//     set-up pointer     startWaitedThread ... endWaitedThread,
//                        waitForEvent(end, 41) in its loop,
//                        setEvent(end) and waitForThread from the screen
//     sound and pointer  enterCriticalSection ... leaveCriticalSection
//
// On Windows each is the original C runtime or kernel32 call, inline
// here. Elsewhere the threads are the host's tasks (docs/porting.md): one
// runs at a time and the others run whenever it waits, so a critical
// section only has to remember its owner, and an event or a thread is
// waited for by letting the others run.
#ifdef _WIN32
#include <windows.h>
#include <process.h>
#endif

namespace platform {

#ifdef _WIN32

typedef CRITICAL_SECTION CriticalSection;
typedef HANDLE Thread;
typedef HANDLE Event;

inline void initializeCriticalSection(CriticalSection* section)
{
    InitializeCriticalSection(section);
}

inline void deleteCriticalSection(CriticalSection* section)
{
    DeleteCriticalSection(section);
}

inline void enterCriticalSection(CriticalSection* section)
{
    EnterCriticalSection(section);
}

inline void leaveCriticalSection(CriticalSection* section)
{
    LeaveCriticalSection(section);
}

inline void startThread(void(__cdecl* start)(void*), void* argument)
{
    _beginthread(start, 0, argument);
}

inline void endThread()
{
    _endthread();
}

// Null if the thread could not start.
inline Thread startWaitedThread(unsigned(__stdcall* start)(void*), void* argument)
{
    unsigned id;
    return (HANDLE)_beginthreadex(NULL, 0, start, argument, 0, &id);
}

inline void endWaitedThread(unsigned code)
{
    _endthreadex(code);
}

inline void waitForThread(Thread thread)
{
    WaitForSingleObject(thread, INFINITE);
}

inline void closeThread(Thread thread)
{
    CloseHandle(thread);
}

// Null if the event could not be made.
inline Event createEvent(bool manualReset, bool signaled)
{
    return CreateEventA(NULL, manualReset, signaled, NULL);
}

inline void setEvent(Event event)
{
    SetEvent(event);
}

// False when the time ran out before the event was set.
inline bool waitForEvent(Event event, unsigned long milliseconds)
{
    return WaitForSingleObject(event, milliseconds) != WAIT_TIMEOUT;
}

inline void closeEvent(Event event)
{
    CloseHandle(event);
}

#else

struct CriticalSection {
    unsigned owner;
    int depth;
};
struct ThreadState;
struct EventState;
typedef ThreadState* Thread;
typedef EventState* Event;

void initializeCriticalSection(CriticalSection* section);
void deleteCriticalSection(CriticalSection* section);
void enterCriticalSection(CriticalSection* section);
void leaveCriticalSection(CriticalSection* section);

void startThread(void (*start)(void*), void* argument);
void endThread();
Thread startWaitedThread(unsigned (*start)(void*), void* argument);
void endWaitedThread(unsigned code);
void waitForThread(Thread thread);
void closeThread(Thread thread);

Event createEvent(bool manualReset, bool signaled);
void setEvent(Event event);
bool waitForEvent(Event event, unsigned long milliseconds);
void closeEvent(Event event);

#endif

}

#endif
