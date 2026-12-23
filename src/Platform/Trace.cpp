#include "Trace.h"

#include "Host.h"
#include "Writer.h"

#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#ifdef __GLIBC__
#include <execinfo.h>
#endif

namespace platform::trace {
namespace {

std::FILE* g_log = nullptr;
std::unique_ptr<Writer> g_writer;
bool g_random = false;
std::mutex g_mutex;
std::int64_t g_flushed = 0;
std::int64_t g_opened = 0;
// The rest of HOMM3_FEEL_STALLS.
const char* g_stalls = nullptr;

}

void open()
{
    const char* path = std::getenv("HOMM3_FEEL_LOG");
    if (!path || !*path)
        return;
    g_log = std::fopen(path, "w");
    if (!g_log)
        host::report("feel log", "HOMM3_FEEL_LOG: cannot write %s", path);
    else
        g_writer = std::make_unique<Writer>([](const std::string& text) {
            std::fwrite(text.data(), 1, text.size(), g_log);
            std::fflush(g_log);
        });
    g_opened = now();
    g_stalls = g_log ? std::getenv("HOMM3_FEEL_STALLS") : nullptr;
    g_random = g_log && std::getenv("HOMM3_FEEL_RANDOM");
}

void close()
{
    std::lock_guard<std::mutex> lock(g_mutex);
    g_writer.reset();
    if (g_log)
        std::fclose(g_log);
    g_log = nullptr;
}

bool on()
{
    return g_log != nullptr;
}

std::int64_t now()
{
    return std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

void event(const char* format, ...)
{
    if (!g_log)
        return;
    std::int64_t time = now();
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_log)
        return;
    char line[512];
    int length = std::snprintf(line, sizeof(line), "%lld %u ", static_cast<long long>(time),
                               host::clockUnread());
    std::va_list arguments;
    va_start(arguments, format);
    std::vsnprintf(line + length, sizeof(line) - static_cast<std::size_t>(length), format, arguments);
    va_end(arguments);
    g_writer->add(std::string(line) + "\n");
    if (time - g_flushed > 250000) {
        g_writer->flush();
        g_flushed = time;
    }
}

void stall()
{
    long after;
    int length;
    int read;
    if (!g_stalls || std::sscanf(g_stalls, "%ld:%d%n", &after, &length, &read) != 2
        || now() - g_opened < after * 1000ll)
        return;
    g_stalls += read;
    event("stall %d", length);
    std::this_thread::sleep_for(std::chrono::milliseconds(length));
}

void random(const char* what, std::uint32_t state)
{
    if (!g_random)
        return;
    void* callers[8] = {};
#ifdef __GLIBC__
    backtrace(callers, 8);
#endif
    event("%s %08x %p %p %p %p", what, state, callers[2], callers[3], callers[4], callers[5]);
}

}
