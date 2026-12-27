// A file written beside the game, since a busy disk can hold up a write for
// tenths of a second and the game must not stand still for it. C++17,
// platform only. On Linux and the Mac a thread of its own writes
// (Desktop/Writer.cpp); a page's files are in memory, and the text is
// written at once (Web/Writer.cpp).
#ifndef HOMM3_PLATFORM_WRITER_H
#define HOMM3_PLATFORM_WRITER_H

#include <functional>
#include <memory>
#include <string>

namespace platform {

class Writer {
public:
    // Calls sink with what was added, in order, always from the same thread.
    explicit Writer(std::function<void(const std::string&)> sink);
    // Writes the rest.
    ~Writer();
    Writer(const Writer&) = delete;
    Writer& operator=(const Writer&) = delete;

    // Any thread.
    void add(const std::string& text);
    // Has everything added so far written soon.
    void flush();
    // The same, and waits until it is, for a second at most: a program that
    // crashes waits with the lock perhaps held, so this tries for it.
    void finish();

private:
    struct State;
    std::unique_ptr<State> m_state;
};

}

#endif
