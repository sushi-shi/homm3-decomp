// A thread reads the files. It ends with the list.
#include "Platform/ReadAhead.h"

#include "../Hosted/Host.h"
#include "../Hosted/System.h"

#include <algorithm>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <system_error>
#include <thread>
#include <utility>

namespace platform {
namespace {

class Reader {
public:
    Reader(const std::vector<FoundFile>& files, FileWork* (*newWork)())
        : m_files(files), m_newWork(newWork), m_thread([this] { run(); })
    {
    }

    ~Reader()
    {
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_closing = true;
        }
        m_wake.notify_one();
        m_thread.join();
    }

    Reader(const Reader&) = delete;
    Reader& operator=(const Reader&) = delete;

    void ask(i32 file)
    {
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            if (file == m_current || m_read.count(file))
                return;
            m_asked.erase(std::remove(m_asked.begin(), m_asked.end(), file), m_asked.end());
            m_asked.push_front(file);
        }
        m_wake.notify_one();
    }

    bool has(i32 file)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_read.count(file) != 0;
    }

    std::unique_ptr<FileWork> take(i32 file)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        const auto found = m_read.find(file);
        if (found == m_read.end()) {
            // The game reads it by itself now.
            m_asked.erase(std::remove(m_asked.begin(), m_asked.end(), file), m_asked.end());
            return nullptr;
        }
        std::unique_ptr<FileWork> work = std::move(found->second);
        m_read.erase(found);
        return work;
    }

private:
    void run()
    {
        system::placeReader();
        std::unique_lock<std::mutex> lock(m_mutex);
        for (;;) {
            m_wake.wait(lock, [this] { return m_closing || !m_asked.empty(); });
            if (m_closing)
                return;
            m_current = m_asked.front();
            m_asked.pop_front();
            lock.unlock();
            std::unique_ptr<FileWork> work(m_newWork());
            work->run(read(m_files[m_current]));
            lock.lock();
            m_read[m_current] = std::move(work);
            m_current = -1;
        }
    }

    std::string read(const FoundFile& file) const
    {
        std::string data;
        std::FILE* opened = std::fopen(file.hostPath.c_str(), "rb");
        if (!opened)
            return data;
        const std::size_t size = static_cast<std::size_t>(std::max<i64>(file.size, 0));
        data.resize(size);
        // In one piece, past the library's buffer.
        std::setvbuf(opened, nullptr, _IONBF, 0);
        data.resize(std::fread(&data[0], 1, size, opened));
        std::fclose(opened);
        return data;
    }

    const std::vector<FoundFile> m_files;
    FileWork* (*const m_newWork)();
    std::mutex m_mutex;
    std::condition_variable m_wake;
    std::deque<i32> m_asked;
    std::map<i32, std::unique_ptr<FileWork>> m_read;
    i32 m_current = -1;
    bool m_closing = false;
    std::thread m_thread;  // the last, as it uses the others
};

std::unique_ptr<Reader> g_reader;

}

// A replay reads by count and not by time, so that it repeats.
bool startReadAhead(const std::vector<FoundFile>& files, FileWork* (*newWork)())
{
    endReadAhead();
    if (host::virtualClock())
        return false;
    try {
        g_reader = std::make_unique<Reader>(files, newWork);
    } catch (const std::system_error&) {
        return false;
    }
    return true;
}

void readAhead(i32 file)
{
    if (g_reader)
        g_reader->ask(file);
}

bool isReadAhead(i32 file)
{
    return g_reader && g_reader->has(file);
}

FileWork* takeRead(i32 file)
{
    return g_reader ? g_reader->take(file).release() : nullptr;
}

void endReadAhead()
{
    g_reader.reset();
}

}
