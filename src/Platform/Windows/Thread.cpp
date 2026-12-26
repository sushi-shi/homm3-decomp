#include "Platform/Thread.h"

#include <process.h>

namespace platform {

namespace {

// What startWaitedThread hands to the new thread.
struct WaitedStart {
    u32 (PLATFORM_CALL* start)(void*);
    void* argument;
};

// The C runtime starts a thread with the stdcall convention.
unsigned __stdcall runWaited(void* packet)
{
    WaitedStart* const given = static_cast<WaitedStart*>(packet);
    const WaitedStart task = *given;
    delete given;
    return task.start(task.argument);
}

HANDLE native(Thread thread)
{
    return reinterpret_cast<HANDLE>(thread);
}

HANDLE native(Event event)
{
    return reinterpret_cast<HANDLE>(event);
}

}

void PLATFORM_CALL initializeCriticalSection(CriticalSection* section)
{
    InitializeCriticalSection(section);
}

void PLATFORM_CALL deleteCriticalSection(CriticalSection* section)
{
    DeleteCriticalSection(section);
}

void PLATFORM_CALL enterCriticalSection(CriticalSection* section)
{
    EnterCriticalSection(section);
}

void PLATFORM_CALL leaveCriticalSection(CriticalSection* section)
{
    LeaveCriticalSection(section);
}

void PLATFORM_CALL startThread(void (PLATFORM_CALL* start)(void*), void* argument)
{
    _beginthread(start, 0, argument);
}

void PLATFORM_CALL endThread()
{
    _endthread();
}

Thread PLATFORM_CALL startWaitedThread(u32 (PLATFORM_CALL* start)(void*), void* argument)
{
    WaitedStart* const packet = new WaitedStart;
    packet->start = start;
    packet->argument = argument;
    u32 id;
    const uintptr_t thread = _beginthreadex(NULL, 0, runWaited, packet, 0, &id);
    if (thread == 0)
        delete packet;
    return reinterpret_cast<Thread>(thread);
}

void PLATFORM_CALL endWaitedThread(u32 code)
{
    _endthreadex(code);
}

void PLATFORM_CALL waitForThread(Thread thread)
{
    WaitForSingleObject(native(thread), INFINITE);
}

void PLATFORM_CALL closeThread(Thread thread)
{
    CloseHandle(native(thread));
}

Event PLATFORM_CALL createEvent(bool manualReset, bool signaled)
{
    return reinterpret_cast<Event>(CreateEventA(NULL, manualReset, signaled, NULL));
}

void PLATFORM_CALL setEvent(Event event)
{
    SetEvent(native(event));
}

bool PLATFORM_CALL waitForEvent(Event event, u32 milliseconds)
{
    return WaitForSingleObject(native(event), milliseconds) != WAIT_TIMEOUT;
}

void PLATFORM_CALL closeEvent(Event event)
{
    CloseHandle(native(event));
}

}
