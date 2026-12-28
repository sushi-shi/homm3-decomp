// Flows as fibers. Asyncify sets the call stack of one aside while another
// runs.
#include "../System.h"

#include <emscripten/fiber.h>

#include <utility>
#include <cstdint>
#include <vector>

namespace platform::system {
namespace {

// A flow's C stack, and the room Asyncify needs for its call stack. The
// first flow's C stack is the program's own (STACK_SIZE); its call stack can
// be deep, the others' are short.
const std::size_t kStack = 512 * 1024;
const std::size_t kUnwound = 128 * 1024;
const std::size_t kFirstUnwound = 1024 * 1024;

}

struct Flow::State {
    emscripten_fiber_t fiber;
    std::vector<char> stack;
    std::vector<char> unwound;
    std::function<void()> body;
    State* back = nullptr;

    // A fiber's entry must not return: the flow it resumes at its end
    // destroys it.
    static void enter(void* argument)
    {
        State& self = *static_cast<State*>(argument);
        self.body();
        emscripten_fiber_swap(&self.fiber, &self.back->fiber);
        __builtin_unreachable();
    }
};

Flow::Flow() : m_state(std::make_unique<State>())
{
    m_state->unwound.resize(kFirstUnwound);
    emscripten_fiber_init_from_current_context(&m_state->fiber, m_state->unwound.data(),
                                               m_state->unwound.size());
}

Flow::Flow(std::function<void()> body, Flow& back) : m_state(std::make_unique<State>())
{
    m_state->body = std::move(body);
    m_state->back = back.m_state.get();
    m_state->stack.resize(kStack);
    m_state->unwound.resize(kUnwound);
    // The stack grows down from its end, which compiled code takes for a
    // multiple of 16. The memory of a vector promises only 8.
    char* const end = m_state->stack.data() + m_state->stack.size();
    const std::size_t size = m_state->stack.size() - reinterpret_cast<std::uintptr_t>(end) % 16;
    emscripten_fiber_init(&m_state->fiber, State::enter, m_state.get(), m_state->stack.data(), size,
                          m_state->unwound.data(), m_state->unwound.size());
}

Flow::~Flow() = default;

void Flow::switchTo(Flow& next)
{
    emscripten_fiber_swap(&m_state->fiber, &next.m_state->fiber);
}

}
