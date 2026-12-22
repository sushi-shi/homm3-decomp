// Thread.h over the host's tasks (Host.h). One task runs at a time and
// the others run whenever it waits, so the game's shared state is read and
// written in turns, as on one Windows processor.
#include "Platform/Thread.h"

#include "Host.h"

namespace platform {

struct ThreadState {
    host::TaskId task = 0;
};

struct EventState {
    bool manualReset = false;
    bool signaled = false;
};

// A critical section remembers its owner for the turn in which another
// task asks for it, and how often the owner entered.
void initializeCriticalSection(CriticalSection* section)
{
    section->owner = 0;
    section->depth = 0;
}

void deleteCriticalSection(CriticalSection* section)
{
    section->owner = 0;
    section->depth = 0;
}

void enterCriticalSection(CriticalSection* section)
{
    host::TaskId self = host::currentTask();
    if (section->owner != 0 && section->owner != self)
        host::waitUntil([section] { return section->owner == 0; }, ~0u);
    section->owner = self;
    ++section->depth;
}

void leaveCriticalSection(CriticalSection* section)
{
    if (--section->depth == 0)
        section->owner = 0;
}

void startThread(void (*start)(void*), void* argument)
{
    host::startTask([start, argument] { start(argument); });
}

void endThread()
{
    host::exitTask();
}

Thread startWaitedThread(unsigned (*start)(void*), void* argument)
{
    Thread thread = new ThreadState;
    thread->task = host::startTask([start, argument] { start(argument); });
    return thread;
}

void endWaitedThread(unsigned)
{
    host::exitTask();
}

void waitForThread(Thread thread)
{
    host::TaskId task = thread->task;
    host::waitUntil([task] { return host::taskFinished(task); }, ~0u);
}

void closeThread(Thread thread)
{
    delete thread;
}

Event createEvent(bool manualReset, bool signaled)
{
    Event event = new EventState;
    event->manualReset = manualReset;
    event->signaled = signaled;
    return event;
}

void setEvent(Event event)
{
    event->signaled = true;
}

bool waitForEvent(Event event, unsigned long milliseconds)
{
    if (!host::waitUntil([event] { return event->signaled; },
                         static_cast<std::uint32_t>(milliseconds)))
        return false;
    if (!event->manualReset)
        event->signaled = false;
    return true;
}

void closeEvent(Event event)
{
    delete event;
}

}
