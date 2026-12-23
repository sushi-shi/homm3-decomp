#include "Writer.h"

#include "fixed_ints.h"

#include <chrono>
#include <utility>

namespace platform {

#ifdef __EMSCRIPTEN__

Writer::Writer(std::function<void(const std::string&)> sink) : m_sink(std::move(sink)) {}
Writer::~Writer() = default;
void Writer::add(const std::string& text) { m_sink(text); }
void Writer::flush() {}
void Writer::finish() {}

#else

Writer::Writer(std::function<void(const std::string&)> sink)
    : m_sink(std::move(sink)), m_thread([this] { run(); })
{
}

Writer::~Writer()
{
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_closing = true;
    }
    m_wake.notify_one();
    m_thread.join();
}

void Writer::add(const std::string& text)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_text += text;
}

void Writer::flush()
{
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_asked = true;
    }
    m_wake.notify_one();
}

void Writer::finish()
{
    for (i32 i = 0; i < 1000; ++i) {
        if (m_mutex.try_lock()) {
            bool done = m_text.empty() && !m_writing;
            m_asked = true;
            m_mutex.unlock();
            m_wake.notify_one();
            if (done)
                return;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

void Writer::run()
{
    std::unique_lock<std::mutex> lock(m_mutex);
    for (;;) {
        m_wake.wait(lock, [this] { return m_asked || m_closing; });
        m_asked = false;
        std::string text = std::exchange(m_text, std::string());
        if (!text.empty()) {
            m_writing = true;
            lock.unlock();
            m_sink(text);
            lock.lock();
            m_writing = false;
        } else if (m_closing) {
            return;
        }
    }
}

#endif

}
