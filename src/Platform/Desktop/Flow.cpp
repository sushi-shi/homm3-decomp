// Flows as threads that take turns.
#include "../Hosted/System.h"

#include <condition_variable>
#include <mutex>
#include <optional>
#include <pthread.h>
#include <system_error>
#include <utility>

namespace platform::system {
namespace {

// The game's threads had 1 MB of stack on Windows, and records grow with
// the size of a pointer. A Mac gives a second thread 512 KB unless asked
// for more, glibc gives it 8 MB and libnx 128 KB. The Switch takes the whole
// stack from its memory at once, so it asks for less (Switch/Platform.cmake).
#ifndef HOMM3_THREAD_STACK
#define HOMM3_THREAD_STACK (8 << 20)
#endif
const std::size_t kThreadStack = HOMM3_THREAD_STACK;

std::mutex g_mutex;

}

struct Flow::State {
    std::condition_variable turn;
    std::function<void()> body;
    State* back = nullptr;
    // The program's first flow has none to wait for at its end.
    std::optional<pthread_t> thread;

    static State* running;

    static void* enter(void* argument)
    {
        State& self = *static_cast<State*>(argument);
        {
            std::unique_lock<std::mutex> lock(g_mutex);
            self.turn.wait(lock, [&] { return running == &self; });
        }
        self.body();
        std::lock_guard<std::mutex> lock(g_mutex);
        running = self.back;
        running->turn.notify_one();
        return nullptr;
    }
};

Flow::State* Flow::State::running = nullptr;

Flow::Flow() : m_state(std::make_unique<State>())
{
    State::running = m_state.get();
}

Flow::Flow(std::function<void()> body, Flow& back) : m_state(std::make_unique<State>())
{
    m_state->body = std::move(body);
    m_state->back = back.m_state.get();
    pthread_attr_t attributes;
    pthread_attr_init(&attributes);
    pthread_attr_setstacksize(&attributes, kThreadStack);
    pthread_t thread;
    const i32 error = pthread_create(&thread, &attributes, State::enter, m_state.get());
    pthread_attr_destroy(&attributes);
    if (error)
        throw std::system_error(error, std::generic_category(), "a thread of the game");
    m_state->thread = thread;
}

// The thread's own teardown (its allocator caches, the body) is over before
// the next flow goes on, so that it happens at the same point of every run
// and the heap repeats with it.
Flow::~Flow()
{
    if (m_state->thread)
        pthread_join(*m_state->thread, nullptr);
}

void Flow::switchTo(Flow& next)
{
    std::unique_lock<std::mutex> lock(g_mutex);
    State::running = next.m_state.get();
    State::running->turn.notify_one();
    m_state->turn.wait(lock, [&] { return State::running == m_state.get(); });
}

}
