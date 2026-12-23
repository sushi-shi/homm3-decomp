// A file written by a thread of its own, since a busy disk can hold up a
// write for tenths of a second and the game must not stand still for it.
// C++17, platform only. In the browser, whose files are in memory, the text
// is written at once.
#ifndef HOMM3_PLATFORM_WRITER_H
#define HOMM3_PLATFORM_WRITER_H

#include <condition_variable>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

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
    void run();

    std::function<void(const std::string&)> m_sink;
    std::mutex m_mutex;
    std::condition_variable m_wake;
    std::string m_text;
    bool m_asked = false;
    bool m_writing = false;
    bool m_closing = false;
    std::thread m_thread;
};

}

#endif
