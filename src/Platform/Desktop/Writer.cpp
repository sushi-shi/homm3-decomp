#include "../Hosted/Writer.h"

#include "fixed_ints.h"

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <utility>

namespace platform {

struct Writer::State {
    std::function<void(const std::string&)> sink;
    std::mutex mutex;
    std::condition_variable wake;
    std::string text;
    bool asked = false;
    bool writing = false;
    bool closing = false;
    std::thread thread;

    explicit State(std::function<void(const std::string&)> to)
        : sink(std::move(to)), thread([this] { run(); })
    {
    }

    void run()
    {
        std::unique_lock<std::mutex> lock(mutex);
        for (;;) {
            wake.wait(lock, [this] { return asked || closing; });
            asked = false;
            std::string piece = std::exchange(text, std::string());
            if (!piece.empty()) {
                writing = true;
                lock.unlock();
                sink(piece);
                lock.lock();
                writing = false;
            } else if (closing) {
                return;
            }
        }
    }
};

Writer::Writer(std::function<void(const std::string&)> sink)
    : m_state(std::make_unique<State>(std::move(sink)))
{
}

Writer::~Writer()
{
    {
        std::lock_guard<std::mutex> lock(m_state->mutex);
        m_state->closing = true;
    }
    m_state->wake.notify_one();
    m_state->thread.join();
}

void Writer::add(const std::string& text)
{
    std::lock_guard<std::mutex> lock(m_state->mutex);
    m_state->text += text;
}

void Writer::flush()
{
    {
        std::lock_guard<std::mutex> lock(m_state->mutex);
        m_state->asked = true;
    }
    m_state->wake.notify_one();
}

void Writer::finish()
{
    for (i32 i = 0; i < 1000; ++i) {
        if (m_state->mutex.try_lock()) {
            bool done = m_state->text.empty() && !m_state->writing;
            m_state->asked = true;
            m_state->mutex.unlock();
            m_state->wake.notify_one();
            if (done)
                return;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

}
