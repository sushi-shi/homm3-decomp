#ifndef HOMM3_PLATFORM_THREAD_H
#define HOMM3_PLATFORM_THREAD_H

#include "fixed_ints.h"
#include "PlatformTypes.h"

// The game's threads, the event its pointer thread waits for and the
// critical sections that guard what they share with the main thread:
//
//     sound helpers      startThread ... endThread        nobody waits
//     set-up pointer     startWaitedThread ... endWaitedThread,
//                        waitForEvent(end, 41) in its loop,
//                        setEvent(end) and waitForThread from the screen
//     sound and pointer  enterCriticalSection ... leaveCriticalSection
//
// Off Windows the threads are the host's tasks (docs/porting.md): one
// runs at a time and the others run whenever it waits, so a critical
// section only has to remember its owner, and an event or a thread is
// waited for by letting the others run.
namespace platform {

struct ThreadState;
struct EventState;
typedef ThreadState* Thread;
typedef EventState* Event;

void PLATFORM_CALL initializeCriticalSection(CriticalSection* section);
void PLATFORM_CALL deleteCriticalSection(CriticalSection* section);
void PLATFORM_CALL enterCriticalSection(CriticalSection* section);
void PLATFORM_CALL leaveCriticalSection(CriticalSection* section);

void PLATFORM_CALL startThread(void (PLATFORM_CALL* start)(void*), void* argument);
void PLATFORM_CALL endThread();

// Null if the thread could not start.
Thread PLATFORM_CALL startWaitedThread(u32 (PLATFORM_CALL* start)(void*), void* argument);
void PLATFORM_CALL endWaitedThread(u32 code);
void PLATFORM_CALL waitForThread(Thread thread);
void PLATFORM_CALL closeThread(Thread thread);

// Null if the event could not be made.
Event PLATFORM_CALL createEvent(bool manualReset, bool signaled);
void PLATFORM_CALL setEvent(Event event);
// False when the time ran out before the event was set.
bool PLATFORM_CALL waitForEvent(Event event, u32 milliseconds);
void PLATFORM_CALL closeEvent(Event event);

}

#endif
