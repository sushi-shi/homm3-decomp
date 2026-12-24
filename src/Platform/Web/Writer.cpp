#include "../Hosted/Writer.h"

#include <utility>

namespace platform {

struct Writer::State {
    std::function<void(const std::string&)> sink;
};

Writer::Writer(std::function<void(const std::string&)> sink)
    : m_state(new State{ std::move(sink) })
{
}

Writer::~Writer() = default;

void Writer::add(const std::string& text)
{
    m_state->sink(text);
}

// Everything added is written.
void Writer::flush() {}
void Writer::finish() {}

}
