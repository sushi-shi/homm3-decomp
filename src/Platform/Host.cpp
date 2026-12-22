#include "Host.h"

#include "Audio.h"
#include "Window.h"

#include "Platform/Time.h"

#include <chrono>
#include <condition_variable>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include <sys/stat.h>

namespace platform::host {
namespace {

// --- The clock ----------------------------------------------------------

// The virtual clock starts here, so that the game's arithmetic on times
// near zero never matters, and stays well away from the 32-bit wrap.
const std::uint32_t kVirtualStart = 1000000;
// A thread that reads the virtual clock this often without waiting is
// polling it; the clock moves on by a millisecond so that it can finish.
const int kQueriesPerMillisecond = 10000;

bool g_virtual = false;
std::uint32_t g_virtualNow = kVirtualStart;
int g_queries = 0;
const auto g_start = std::chrono::steady_clock::now();

std::uint32_t realTicks()
{
    auto elapsed = std::chrono::steady_clock::now() - g_start;
    return static_cast<std::uint32_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count()) + kVirtualStart;
}

bool reached(std::uint32_t now, std::uint32_t deadline)
{
    return static_cast<std::int32_t>(now - deadline) >= 0;
}

// --- Tasks ----------------------------------------------------------------

struct Task {
    TaskId id = 0;
    TaskStart start;
    // Set while the task waits; the main thread evaluates them while the
    // task is parked, so the game's state is never read concurrently.
    std::function<bool()> ready;
    bool timed = false;
    std::uint32_t deadline = 0;
    bool fresh = true;
    bool finished = false;
    bool baton = false;
    std::condition_variable wake;
};

struct TaskExit {};

std::mutex g_mutex;
std::vector<std::unique_ptr<Task>> g_tasks;
thread_local Task* t_task = nullptr;

Task& mainTask()
{
    return *g_tasks.front();
}

// Hands the baton to next and parks the caller until it comes back.
void handOver(std::unique_lock<std::mutex>& lock, Task& self, Task& next)
{
    self.baton = false;
    next.baton = true;
    next.wake.notify_one();
    self.wake.wait(lock, [&] { return self.baton; });
}

bool canRun(Task& task, std::uint32_t now)
{
    if (task.finished)
        return false;
    if (task.fresh)
        return true;
    if (task.timed && reached(now, task.deadline))
        return true;
    return task.ready && task.ready();
}

void runTask(Task& task)
{
    std::thread([&task] {
        std::unique_lock<std::mutex> lock(g_mutex);
        task.wake.wait(lock, [&] { return task.baton; });
        t_task = &task;
        lock.unlock();
        try {
            task.start();
        } catch (const TaskExit&) {
        }
        lock.lock();
        task.finished = true;
        task.ready = nullptr;
        task.baton = false;
        mainTask().baton = true;
        mainTask().wake.notify_one();
    }).detach();
}

// The main thread gives every task that can run one turn, in the order
// they were started.
void runReadyTasks()
{
    std::unique_lock<std::mutex> lock(g_mutex);
    for (std::size_t i = 1; i < g_tasks.size(); ++i) {
        Task& task = *g_tasks[i];
        lock.unlock();
        bool run = canRun(task, ticks());
        lock.lock();
        if (!run)
            continue;
        task.fresh = false;
        handOver(lock, mainTask(), task);
    }
}

// The earliest deadline among waiting tasks, if any.
bool nextDeadline(std::uint32_t& deadline)
{
    std::lock_guard<std::mutex> lock(g_mutex);
    bool found = false;
    for (std::size_t i = 1; i < g_tasks.size(); ++i) {
        Task& task = *g_tasks[i];
        if (task.finished || !task.timed)
            continue;
        if (!found || static_cast<std::int32_t>(task.deadline - deadline) < 0)
            deadline = task.deadline;
        found = true;
    }
    return found;
}

// Lets time pass for a main thread that nothing else can satisfy.
void passTime(bool timed, std::uint32_t deadline)
{
    std::uint32_t taskDeadline;
    bool other = nextDeadline(taskDeadline);
    if (other && (!timed || static_cast<std::int32_t>(taskDeadline - deadline) < 0))
        deadline = taskDeadline;
    else if (!timed)
        deadline = ticks() + 1;
    if (g_virtual) {
        if (static_cast<std::int32_t>(deadline - g_virtualNow) > 0)
            g_virtualNow = deadline;
        else
            ++g_virtualNow;
        g_queries = 0;
        return;
    }
    std::uint32_t now = ticks();
    std::uint32_t wait = reached(now, deadline) ? 0 : deadline - now;
    if (wait > 1)
        wait = 1;
    std::this_thread::sleep_for(std::chrono::milliseconds(wait));
}

std::string g_dataRoot;
std::string g_userRoot;

std::string environment(const char* name)
{
    const char* value = std::getenv(name);
    return value ? value : "";
}

std::string withoutTrailingSlash(std::string path)
{
    while (path.size() > 1 && path.back() == '/')
        path.pop_back();
    return path;
}

bool isDirectory(const std::string& path)
{
    struct stat status;
    return stat(path.c_str(), &status) == 0 && S_ISDIR(status.st_mode);
}

bool makeDirectories(const std::string& path)
{
    std::string::size_type at = 0;
    while (at != std::string::npos) {
        at = path.find('/', at + 1);
        std::string prefix = path.substr(0, at);
        if (!prefix.empty() && !isDirectory(prefix) && mkdir(prefix.c_str(), 0755) != 0)
            return false;
    }
    return true;
}

}

void log(const char* format, ...)
{
    std::va_list arguments;
    va_start(arguments, format);
    std::fputs("[homm3] ", stderr);
    std::vfprintf(stderr, format, arguments);
    std::fputc('\n', stderr);
    va_end(arguments);
}

std::uint32_t ticks()
{
    if (!g_virtual)
        return realTicks();
    if (t_task == &mainTask() && ++g_queries >= kQueriesPerMillisecond) {
        ++g_virtualNow;
        g_queries = 0;
    }
    return g_virtualNow;
}

bool virtualClock()
{
    return g_virtual;
}

void idle()
{
    if (t_task != &mainTask())
        return;
    if (g_virtual) {
        ++g_virtualNow;
        g_queries = 0;
    }
    runReadyTasks();
}

TaskId startTask(TaskStart start)
{
    std::lock_guard<std::mutex> lock(g_mutex);
    auto task = std::make_unique<Task>();
    task->id = static_cast<TaskId>(g_tasks.size() + 1);
    task->start = std::move(start);
    runTask(*task);
    g_tasks.push_back(std::move(task));
    return g_tasks.back()->id;
}

bool taskFinished(TaskId id)
{
    std::lock_guard<std::mutex> lock(g_mutex);
    return id >= 1 && id <= g_tasks.size() && g_tasks[id - 1]->finished;
}

TaskId currentTask()
{
    return t_task ? t_task->id : kMainTask;
}

bool waitUntil(const std::function<bool()>& ready, std::uint32_t timeoutMs)
{
    bool timed = timeoutMs != ~0u;
    std::uint32_t deadline = ticks() + timeoutMs;
    Task& self = *t_task;
    for (;;) {
        if (ready())
            return true;
        if (timed && reached(ticks(), deadline))
            return false;
        if (&self == &mainTask()) {
            runReadyTasks();
            if (ready())
                return true;
            passTime(timed, deadline);
            continue;
        }
        std::unique_lock<std::mutex> lock(g_mutex);
        self.ready = ready;
        self.timed = timed;
        self.deadline = deadline;
        handOver(lock, self, mainTask());
        self.ready = nullptr;
        self.timed = false;
    }
}

void sleep(std::uint32_t milliseconds)
{
    if (milliseconds == 0) {
        if (t_task == &mainTask())
            runReadyTasks();
        else
            waitUntil([] { return false; }, 0);
        return;
    }
    waitUntil([] { return false; }, milliseconds);
}

void yieldToTasks()
{
    if (t_task == &mainTask())
        runReadyTasks();
}

[[noreturn]] void exitTask()
{
    throw TaskExit();
}

const std::string& dataRoot()
{
    return g_dataRoot;
}

const std::string& userRoot()
{
    return g_userRoot;
}

bool startup(int, char**)
{
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        auto main = std::make_unique<Task>();
        main->id = kMainTask;
        main->fresh = false;
        main->baton = true;
        t_task = main.get();
        g_tasks.push_back(std::move(main));
    }

    g_dataRoot = withoutTrailingSlash(environment("HOMM3_DATA"));
    if (g_dataRoot.empty()) {
        log("set HOMM3_DATA to the folder of an installed Heroes III Complete");
        return false;
    }
    // HOMM3_DATA may also name the Data folder itself.
    std::string::size_type slash = g_dataRoot.rfind('/');
    std::string last = g_dataRoot.substr(slash == std::string::npos ? 0 : slash + 1);
    if ((last == "Data" || last == "DATA" || last == "data") && slash != std::string::npos)
        g_dataRoot.erase(slash);
    if (!isDirectory(g_dataRoot)) {
        log("HOMM3_DATA: %s is not a folder", g_dataRoot.c_str());
        return false;
    }

    g_userRoot = withoutTrailingSlash(environment("HOMM3_USER_DATA"));
    if (g_userRoot.empty()) {
        std::string base = environment("XDG_DATA_HOME");
        if (base.empty())
            base = environment("HOME") + "/.local/share";
        g_userRoot = base + "/homm3";
    }
    if (!makeDirectories(g_userRoot)) {
        log("cannot create the player's folder %s", g_userRoot.c_str());
        return false;
    }

    std::string replay = environment("HOMM3_INPUT_REPLAY");
    g_virtual = !replay.empty();
    return window::startup(replay, environment("HOMM3_SCREENSHOT"));
}

void shutdown()
{
    audio::close();
    window::shutdown();
}

}

// Under a replay the day starts at 2000-01-01 00:00:00 UTC and the game's
// clock adds to it.
long platform::currentTime(long* result)
{
    long now;
    if (platform::host::virtualClock())
        now = 946684800L + static_cast<long>(platform::host::ticks() / 1000);
    else
        now = static_cast<long>(std::time(nullptr));
    if (result)
        *result = now;
    return now;
}
