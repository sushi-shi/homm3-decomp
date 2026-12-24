#include "Host.h"

#include "Audio.h"
#ifndef __EMSCRIPTEN__
#include "InstalledGame.h"
#endif
#include "Session.h"
#include "Trace.h"
#include "Window.h"

#include "Platform/Clock.h"
#include "Platform/Report.h"
#include "Platform/Time.h"

#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <memory>
#include <mutex>
#include <set>
#include <system_error>
#include <vector>

#include <sys/stat.h>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <emscripten/fiber.h>
#else
#include <condition_variable>
#include <pthread.h>
#include <thread>
#endif

namespace platform::host {
namespace {

// --- The clock ----------------------------------------------------------

// The virtual clock starts here, so that the game's arithmetic on times
// near zero never matters, and stays well away from the 32-bit wrap.
const std::uint32_t kVirtualStart = 1000000;
// A thread that reads the virtual clock this often without waiting is
// polling it; the clock moves on by a millisecond so that it can finish.
const i32 kQueriesPerMillisecond = 10000;

bool g_virtual = false;
bool g_unattended = false;
std::uint32_t g_virtualNow = kVirtualStart;
i32 g_queries = 0;
const auto g_start = std::chrono::steady_clock::now();
// 2000-01-01 00:00:00 UTC.
i64 g_virtualDate = 946684800LL;

// A paced virtual clock keeps to the host's: the host's time that the
// virtual clock's start stands for. When the game computes, the host gets
// ahead. A recording then moves the game's clock on (clockLag); a replay
// has its script for that and only moves the origin.
bool g_paced = false;
std::chrono::steady_clock::time_point g_paceOrigin;
const std::chrono::milliseconds kPaceSlack(50);

void pace()
{
    if (!g_paced)
        return;
    auto target = g_paceOrigin + std::chrono::milliseconds(g_virtualNow - kVirtualStart);
    auto now = std::chrono::steady_clock::now();
    if (now < target) {
#ifndef __EMSCRIPTEN__
        std::this_thread::sleep_until(target);
#endif
    } else if (g_unattended && now - target > kPaceSlack) {
        g_paceOrigin += now - target;
    }
}

std::uint32_t realTicks()
{
    auto elapsed = std::chrono::steady_clock::now() - g_start;
    return static_cast<std::uint32_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count()) + kVirtualStart;
}

// The host's clock at the last empty message pump.
std::uint32_t g_lastIdle = 0;

// The game pumped an empty queue twice within one millisecond of the
// host's clock, so it is waiting for something: input, or time, which it
// reads in whole milliseconds. Nothing it can see changes before the next
// millisecond begins, so the host sleeps until then instead of letting it
// spin; input that arrives meanwhile is read at the next pump. In the
// browser the shortest wait is the browser's timer, 1 to 4 ms.
void restUntilNextMillisecond()
{
#ifdef __EMSCRIPTEN__
    emscripten_sleep(1);
#else
    auto elapsed = std::chrono::steady_clock::now() - g_start;
    auto next = std::chrono::duration_cast<std::chrono::milliseconds>(elapsed)
        + std::chrono::milliseconds(1);
    std::this_thread::sleep_until(g_start + next);
#endif
}

bool reached(std::uint32_t now, std::uint32_t deadline)
{
    return static_cast<std::int32_t>(now - deadline) >= 0;
}

// --- The browser's turn ---------------------------------------------------

#ifdef __EMSCRIPTEN__
// The browser handles its events, draws the page and feeds the sound
// device only between calls into the program, and the game never returns
// from its loops. So the program gives the browser a turn (Asyncify sets
// the call stack aside and takes it up again) whenever this long has
// passed on the host's clock since the last one, at the moments the game
// waits, pumps an empty queue or reads the clock. A turn changes nothing
// the game can see; under a replay the host's input is ignored anyway.
const double kBrowserTurnMs = 10.0;
double g_lastTurn = 0;

// A message to the page's own port comes back as the next task of the
// browser's event loop, without the clamp that nested timers get.
EM_ASYNC_JS(void, homm3_browser_turn, (), {
    await new Promise(resolve => {
        const channel = new MessageChannel();
        channel.port1.onmessage = () => resolve();
        channel.port2.postMessage(null);
    });
});

void browserTurn()
{
    double now = emscripten_get_now();
    if (now - g_lastTurn < kBrowserTurnMs)
        return;
    homm3_browser_turn();
    g_lastTurn = emscripten_get_now();
}
#else
void browserTurn()
{
}
#endif

// --- Tasks ----------------------------------------------------------------

#ifdef __EMSCRIPTEN__
// A task's C stack, and the room Asyncify needs to set a fiber's call
// stack aside while another runs. The main thread's C stack is the
// program's own (STACK_SIZE); its call stack can be deep, the tasks' are
// short.
const std::size_t kTaskStack = 512 * 1024;
const std::size_t kTaskUnwound = 128 * 1024;
const std::size_t kMainUnwound = 1024 * 1024;
#endif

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
#ifdef __EMSCRIPTEN__
    // In the browser a task is a fiber, and the baton is the processor.
    emscripten_fiber_t fiber;
    std::vector<char> stack;
    std::vector<char> unwound;
#else
    bool baton = false;
    std::condition_variable wake;
    pthread_t thread;
    bool joinable = false;

    ~Task()
    {
        if (joinable)
            pthread_detach(thread);
    }
#endif
};

struct TaskExit {};

std::mutex g_mutex;
std::vector<std::unique_ptr<Task>> g_tasks;
thread_local Task* t_task = nullptr;

Task& mainTask()
{
    return *g_tasks.front();
}

#ifdef __EMSCRIPTEN__
// Switches to next. The caller resumes when a task switches back to it,
// which sets t_task to the caller again.
void handOver(std::unique_lock<std::mutex>&, Task& self, Task& next)
{
    t_task = &next;
    emscripten_fiber_swap(&self.fiber, &next.fiber);
}
#else
// Hands the baton to next and parks the caller until it comes back.
void handOver(std::unique_lock<std::mutex>& lock, Task& self, Task& next)
{
    self.baton = false;
    next.baton = true;
    next.wake.notify_one();
    self.wake.wait(lock, [&] { return self.baton; });
}
#endif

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

#ifdef __EMSCRIPTEN__
// A fiber's entry. It must not return: a finished task hands the baton
// back for good, and the main thread frees its stacks (releaseFinished).
void fiberEntry(void* argument)
{
    Task& task = *static_cast<Task*>(argument);
    try {
        task.start();
    } catch (const TaskExit&) {
    }
    task.finished = true;
    task.ready = nullptr;
    t_task = &mainTask();
    emscripten_fiber_swap(&task.fiber, &mainTask().fiber);
    std::abort();
}

void runTask(Task& task)
{
    task.stack.resize(kTaskStack);
    task.unwound.resize(kTaskUnwound);
    emscripten_fiber_init(&task.fiber, fiberEntry, &task, task.stack.data(), task.stack.size(),
                          task.unwound.data(), task.unwound.size());
}

void releaseFinished(Task& task)
{
    if (task.finished && !task.stack.empty()) {
        std::vector<char>().swap(task.stack);
        std::vector<char>().swap(task.unwound);
    }
}
#else
// A finished task's thread is joined before the main thread goes on, so
// that the thread's own teardown (its allocator caches, the callable)
// happens at the same point of every run and the heap repeats with it.
void releaseFinished(Task& task)
{
    if (task.finished && task.joinable) {
        pthread_join(task.thread, nullptr);
        task.joinable = false;
    }
}

void* threadEntry(void* argument)
{
    Task& task = *static_cast<Task*>(argument);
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
    return nullptr;
}

// The game's threads had 1 MB of stack on Windows, and records grow with
// the size of a pointer. A Mac gives a second thread 512 KB unless asked
// for more, glibc gives it 8 MB.
const std::size_t kThreadStack = 8 << 20;

void runTask(Task& task)
{
    pthread_attr_t attributes;
    pthread_attr_init(&attributes);
    pthread_attr_setstacksize(&attributes, kThreadStack);
    i32 error = pthread_create(&task.thread, &attributes, threadEntry, &task);
    pthread_attr_destroy(&attributes);
    if (error)
        throw std::system_error(error, std::generic_category(), "a thread of the game");
    task.joinable = true;
}
#endif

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
        // Each sound starts a thread, so finished ones leave the list.
        if (task.finished) {
            releaseFinished(task);
            g_tasks.erase(g_tasks.begin() + static_cast<std::ptrdiff_t>(i));
            --i;
        }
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
    if (!g_unattended)
        window::present();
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
        browserTurn();
        pace();
        return;
    }
    std::uint32_t now = ticks();
    std::uint32_t wait = reached(now, deadline) ? 0 : deadline - now;
    if (wait > 1)
        wait = 1;
#ifdef __EMSCRIPTEN__
    // The browser's timers wait a millisecond or more, so a wait of
    // nothing is a turn of its event loop instead.
    if (wait == 0) {
        g_lastTurn = 0;
        browserTurn();
    } else {
        emscripten_sleep(wait);
        g_lastTurn = emscripten_get_now();
    }
#else
    std::this_thread::sleep_for(std::chrono::milliseconds(wait));
#endif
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

// The folder of this port below the host's folder for such data: the
// XDG folders, and on a Mac its Application Support for both.
std::string ownFolder([[maybe_unused]] const char* variable, [[maybe_unused]] const char* below)
{
#ifdef __APPLE__
    return environment("HOME") + "/Library/Application Support/homm3";
#else
    std::string base = environment(variable);
    if (base.empty())
        base = environment("HOME") + below;
    return base + "/homm3";
#endif
}

}

void log(const char* format, ...)
{
    char line[2048];
    std::va_list arguments;
    va_start(arguments, format);
    std::vsnprintf(line, sizeof(line), format, arguments);
    va_end(arguments);
    std::fprintf(stderr, "[homm3] %s\n", line);
    session::log(line);
}

namespace {
std::set<std::string> g_reported;
}

void report(const char* kind, const char* format, ...)
{
    {
        // A sound helper can report beside the main thread's log.
        static std::mutex guard;
        std::lock_guard<std::mutex> lock(guard);
        if (!g_reported.insert(kind).second)
            return;
    }
    char line[2048];
    std::va_list arguments;
    va_start(arguments, format);
    std::vsnprintf(line, sizeof(line), format, arguments);
    va_end(arguments);
    log("NOT SUPPORTED, %s: %s", kind, line);
}

}

// include/Platform/Report.h, for the shared sources.
void platform::reportProblem(const char* subject, const char* line)
{
    host::report(subject, "%s", line);
}

void platform::noteOnce(const char* subject, const char* line)
{
    static std::set<std::string> noted;
    if (noted.insert(subject).second)
        host::log("%s", line);
}

namespace platform::host {

bool reported()
{
    return !g_reported.empty();
}

std::uint32_t ticks()
{
    window::presentStanding();
    browserTurn();
    if (!g_virtual)
        return realTicks();
    if (t_task == &mainTask() && ++g_queries >= kQueriesPerMillisecond) {
        ++g_virtualNow;
        g_queries = 0;
        // Polling is computing, not waiting: it is not slept for.
        g_paceOrigin -= std::chrono::milliseconds(1);
    }
    return g_virtualNow;
}

std::uint32_t clockUnread()
{
    return g_virtual ? g_virtualNow : realTicks();
}

bool virtualClock()
{
    return g_virtual;
}

bool unattended()
{
    return g_unattended;
}

std::uint32_t clockLag()
{
    if (!g_paced || g_unattended)
        return 0;
    auto lag = std::chrono::steady_clock::now() - g_paceOrigin
        - std::chrono::milliseconds(g_virtualNow - kVirtualStart);
    auto count = std::chrono::duration_cast<std::chrono::milliseconds>(lag).count();
    return count > 0 ? static_cast<std::uint32_t>(count) : 0;
}

void advanceClock(std::uint32_t milliseconds)
{
    g_virtualNow += milliseconds;
    g_queries = 0;
}

void setVirtualDate(i64 seconds)
{
    g_virtualDate = seconds;
}

i64 virtualDate()
{
    return g_virtualDate;
}

void idle()
{
    if (t_task != &mainTask())
        return;
    trace::stall();
    browserTurn();
    if (g_virtual) {
        ++g_virtualNow;
        g_queries = 0;
        pace();
    } else {
        if (realTicks() == g_lastIdle)
            restUntilNextMillisecond();
        g_lastIdle = realTicks();
    }
    runReadyTasks();
}

TaskId startTask(TaskStart start)
{
    std::lock_guard<std::mutex> lock(g_mutex);
    auto task = std::make_unique<Task>();
    static TaskId last = kMainTask;
    task->id = ++last;
    task->start = std::move(start);
    runTask(*task);
    g_tasks.push_back(std::move(task));
    return g_tasks.back()->id;
}

bool taskFinished(TaskId id)
{
    std::lock_guard<std::mutex> lock(g_mutex);
    for (const std::unique_ptr<Task>& task : g_tasks) {
        if (task->id == id)
            return task->finished;
    }
    return true;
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

bool startup(i32, char**)
{
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        auto main = std::make_unique<Task>();
        main->id = kMainTask;
        main->fresh = false;
#ifdef __EMSCRIPTEN__
        main->unwound.resize(kMainUnwound);
        emscripten_fiber_init_from_current_context(&main->fiber, main->unwound.data(),
                                                   main->unwound.size());
#else
        main->baton = true;
#endif
        t_task = main.get();
        g_tasks.push_back(std::move(main));
    }

    const std::string replay = environment("HOMM3_INPUT_REPLAY");
    g_dataRoot = withoutTrailingSlash(environment("HOMM3_DATA"));
#ifndef __EMSCRIPTEN__
    if (g_dataRoot.empty())
        g_dataRoot = findInstalledGame(ownFolder("XDG_CONFIG_HOME", "/.config"), replay.empty());
#endif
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
    if (g_userRoot.empty())
        g_userRoot = ownFolder("XDG_DATA_HOME", "/.local/share");
    if (!makeDirectories(g_userRoot)) {
        log("cannot create the player's folder %s", g_userRoot.c_str());
        return false;
    }

    // A replay drives the game; otherwise a person plays, and the input is
    // recorded unless HOMM3_INPUT_RECORD is "off" (Session.h).
    std::string record;
    if (!replay.empty()) {
        // HOMM3_REAL_CLOCK plays a replay on the host's clock: a run that
        // does not repeat, for measuring the game in real time.
        g_virtual = environment("HOMM3_REAL_CLOCK").empty();
        g_unattended = true;
        g_paced = g_virtual && environment("HOMM3_REPLAY_PACE") == "1";
        // A replay can be recorded too, which tests the recording.
        std::string choice = environment("HOMM3_INPUT_RECORD");
        if (choice != "off" && choice != "0")
            record = choice;
    } else {
        std::string choice = environment("HOMM3_INPUT_RECORD");
#ifdef __EMSCRIPTEN__
        // A page has no folder to hand over, and runs on the host's clock.
        choice = "off";
#endif
        if (choice != "off" && choice != "0") {
            if (!choice.empty())
                record = choice;
            else if (!session::startup(g_userRoot, record))
                record.clear();
        }
        if (!record.empty()) {
            g_virtual = true;
            g_paced = true;
            // The game's time of day starts at the host's.
            g_virtualDate = static_cast<i64>(std::time(nullptr)) - kVirtualStart / 1000;
        }
    }
    trace::open();
    g_paceOrigin = std::chrono::steady_clock::now();
    if (!window::startup(replay, record, environment("HOMM3_SCREENSHOT")))
        return false;
    session::describeHost();
    return true;
}

void shutdown()
{
    audio::close();
    session::finish();
    window::shutdown();
    trace::close();
    if (g_unattended && reported()) {
        std::fflush(nullptr);
        std::_Exit(kReportedStatus);
    }
}

}

// Under a replay the day starts at 2000-01-01 00:00:00 UTC, or a
// recording's date, and the game's clock adds to it.
i32 platform::currentTime()
{
    if (platform::host::virtualClock())
        return static_cast<i32>(platform::host::virtualDate())
            + static_cast<i32>(platform::host::ticks() / 1000);
    return static_cast<i32>(std::time(nullptr));
}

u32 platform::milliseconds()
{
    return platform::host::ticks();
}

void platform::sleep(u32 milliseconds)
{
    platform::host::sleep(static_cast<std::uint32_t>(milliseconds));
}
