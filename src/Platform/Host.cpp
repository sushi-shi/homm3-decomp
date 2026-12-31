#include "Host.h"

#include "Audio.h"
#include "Session.h"
#include "System.h"
#include "Trace.h"
#include "Window.h"

#include "Platform/Clock.h"
#include "Platform/File.h"
#include "Platform/Program.h"
#include "Platform/Report.h"
#include "Platform/Time.h"

#include <SDL3/SDL_filesystem.h>

#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <memory>
#include <mutex>
#include <set>
#include <system_error>
#include <utility>
#include <variant>
#include <vector>

#include <strings.h>

namespace platform::host {
namespace {

namespace fs = std::filesystem;

// --- The clock ----------------------------------------------------------

// The virtual clock starts here, so that the game's arithmetic on times
// near zero never matters, and stays well away from the 32-bit wrap.
const std::uint32_t kVirtualStart = 1000000;
// A thread that reads the virtual clock this often without waiting is
// polling it; the clock moves on by a millisecond so that it can finish.
const i32 kQueriesPerMillisecond = 10000;

// How the game's clock runs (Host.h).
enum class Clock {
    Host,     // the host's monotonic clock
    Virtual,  // moves only when the game waits
    Paced,    // the same, kept to the host's pace
};
Clock g_clock = Clock::Host;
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
std::chrono::steady_clock::time_point g_paceOrigin;
const std::chrono::milliseconds kPaceSlack(50);

void pace()
{
    if (g_clock != Clock::Paced)
        return;
    auto target = g_paceOrigin + std::chrono::milliseconds(g_virtualNow - kVirtualStart);
    auto now = std::chrono::steady_clock::now();
    if (now < target)
        system::sleepUntil(target);
    else if (g_unattended && now - target > kPaceSlack)
        g_paceOrigin += now - target;
}

std::uint32_t realTicks()
{
    auto elapsed = std::chrono::steady_clock::now() - g_start;
    return static_cast<std::uint32_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count()) + kVirtualStart;
}

// The host's clock at the last empty pump.
std::uint32_t g_lastIdle = 0;

// The game pumped an empty queue twice within one millisecond of the
// host's clock, so it is waiting for something: input, or time, which it
// reads in whole milliseconds. Nothing it can see changes before the next
// millisecond begins, so the host sleeps until then instead of letting it
// spin; input that arrives meanwhile is read at the next pump.
void restUntilNextMillisecond()
{
    auto elapsed = std::chrono::steady_clock::now() - g_start;
    auto next = std::chrono::duration_cast<std::chrono::milliseconds>(elapsed)
        + std::chrono::milliseconds(1);
    system::sleepUntil(g_start + next);
}

bool reached(std::uint32_t now, std::uint32_t deadline)
{
    return static_cast<std::int32_t>(now - deadline) >= 0;
}

// --- Tasks ----------------------------------------------------------------

// A task starts, takes turns with the main thread, and ends:
//
//     Fresh ---> Running <---> Waiting
//                   |
//                   +---> Finished
struct Fresh {};
struct Running {};
// The main thread asks ready while the task rests, so the game's state is
// never read concurrently.
struct Waiting {
    const std::function<bool()>* ready;
    std::optional<std::uint32_t> deadline;
};
struct Finished {};

struct Task {
    TaskId id;
    std::variant<Fresh, Running, Waiting, Finished> state;
    system::Flow flow;

    // The main thread.
    Task() : id(kMainTask), state(Running()) {}
    Task(TaskId number, TaskStart start);
};

struct TaskExit {};

// The main thread's task and the others in the order they were started.
// They last as long as the program: at its end some still rest.
Task& mainTask()
{
    static Task& task = *new Task;
    return task;
}
std::vector<std::unique_ptr<Task>>& g_tasks = *new std::vector<std::unique_ptr<Task>>;

// The task whose turn it is; null on a thread that is none of the game's,
// such as the sound device's.
thread_local Task* t_task = nullptr;

Task::Task(TaskId number, TaskStart start)
    : id(number), state(Fresh()), flow([this, start = std::move(start)] {
          t_task = this;
          try {
              start();
          } catch (const TaskExit&) {
          }
          state = Finished();
      }, mainTask().flow)
{
}

// The caller rests until a task switches back to it.
void switchTo(Task& self, Task& next)
{
    self.flow.switchTo(next.flow);
    t_task = &self;
}

bool canRun(const Task& task, std::uint32_t now)
{
    if (const Waiting* waiting = std::get_if<Waiting>(&task.state))
        return (waiting->deadline && reached(now, *waiting->deadline)) || (*waiting->ready)();
    return true;
}

// The main thread gives every task that can run one turn, in the order
// they were started.
void runReadyTasks()
{
    for (std::size_t i = 0; i < g_tasks.size();) {
        Task& task = *g_tasks[i];
        if (canRun(task, ticks())) {
            task.state = Running();
            switchTo(mainTask(), task);
        }
        // Each sound starts a task, so finished ones leave the list.
        if (std::holds_alternative<Finished>(task.state))
            g_tasks.erase(g_tasks.begin() + static_cast<std::ptrdiff_t>(i));
        else
            ++i;
    }
}

bool earlier(std::uint32_t left, std::uint32_t right)
{
    return static_cast<std::int32_t>(left - right) < 0;
}

// The earliest deadline among waiting tasks, if any.
std::optional<std::uint32_t> nextDeadline()
{
    std::optional<std::uint32_t> first;
    for (const std::unique_ptr<Task>& task : g_tasks) {
        const Waiting* waiting = std::get_if<Waiting>(&task->state);
        if (waiting && waiting->deadline && (!first || earlier(*waiting->deadline, *first)))
            first = waiting->deadline;
    }
    return first;
}

// Lets time pass for a main thread that nothing else can satisfy.
void passTime(std::optional<std::uint32_t> ownDeadline)
{
    if (!g_unattended)
        window::present();
    std::optional<std::uint32_t> next = nextDeadline();
    if (!next || (ownDeadline && !earlier(*next, *ownDeadline)))
        next = ownDeadline;
    const std::uint32_t deadline = next ? *next : ticks() + 1;
    if (virtualClock()) {
        if (earlier(g_virtualNow, deadline))
            g_virtualNow = deadline;
        else
            ++g_virtualNow;
        g_queries = 0;
        system::giveTurn();
        pace();
        return;
    }
    // At most a millisecond, since input may arrive.
    const i32 wait = reached(ticks(), deadline) ? 0 : 1;
    system::sleepUntil(std::chrono::steady_clock::now() + std::chrono::milliseconds(wait));
}

std::string g_dataRoot;
std::string g_userRoot;

fs::path withoutTrailingSlash(const fs::path& folder)
{
    return folder.has_filename() ? folder : folder.parent_path();
}

}

std::string environment(const char* name)
{
    const char* value = std::getenv(name);
    return value ? value : "";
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
    system::giveTurn();
    if (!virtualClock())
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
    return virtualClock() ? g_virtualNow : realTicks();
}

bool virtualClock()
{
    return g_clock != Clock::Host;
}

bool unattended()
{
    return g_unattended;
}

std::uint32_t clockLag()
{
    if (g_clock != Clock::Paced || g_unattended)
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
    system::giveTurn();
    if (virtualClock()) {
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
    static TaskId last = kMainTask;
    g_tasks.push_back(std::make_unique<Task>(++last, std::move(start)));
    return last;
}

bool taskFinished(TaskId id)
{
    for (const std::unique_ptr<Task>& task : g_tasks) {
        if (task->id == id)
            return std::holds_alternative<Finished>(task->state);
    }
    return true;
}

TaskId currentTask()
{
    return t_task ? t_task->id : kMainTask;
}

bool waitUntil(const std::function<bool()>& ready, std::optional<std::uint32_t> timeoutMs)
{
    const std::uint32_t start = ticks();
    std::optional<std::uint32_t> deadline;
    if (timeoutMs)
        deadline = start + *timeoutMs;
    Task& self = *t_task;
    for (;;) {
        if (ready())
            return true;
        if (deadline && reached(ticks(), *deadline))
            return false;
        if (&self == &mainTask()) {
            runReadyTasks();
            if (ready())
                return true;
            passTime(deadline);
        } else {
            self.state = Waiting{ &ready, deadline };
            switchTo(self, mainTask());
        }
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

fs::path gameFolder(const fs::path& named)
{
    const fs::path folder = withoutTrailingSlash(named);
    return strcasecmp(folder.filename().string().c_str(), "Data") == 0 ? folder.parent_path() : folder;
}

namespace {

// The installed game of this start. HOMM3_DATA may name any folder: the game
// says itself which file it lacks.
std::optional<std::string> dataFolder()
{
    const std::string named = environment("HOMM3_DATA");
    if (named.empty()) {
        std::optional<std::string> found =
            system::installedGame(g_unattended ? system::Ask::Nobody : system::Ask::Player);
        if (!found)
            log("set HOMM3_DATA to the folder of an installed Heroes III Complete");
        return found;
    }
    const fs::path folder = gameFolder(named);
    if (!fs::is_directory(folder)) {
        log("HOMM3_DATA: %s is not a folder", folder.string().c_str());
        return std::nullopt;
    }
    return folder.string();
}

// The recording to write of this start, or nothing. A person's input is
// recorded in a new session (Session.h) unless HOMM3_INPUT_RECORD names a
// file or says "off". A replay's is only on demand, which tests the
// recording.
std::optional<std::string> recordingPath()
{
    const std::string choice = environment("HOMM3_INPUT_RECORD");
    if (choice == "off" || choice == "0" || (choice.empty() && g_unattended))
        return std::nullopt;
    if (!choice.empty())
        return choice;
    return session::startup(g_userRoot);
}

// The clock of this start. HOMM3_REAL_CLOCK plays a replay on the host's: a
// run that does not repeat, for measuring the game in real time.
Clock clockFor(bool replay, bool recording)
{
    if (!replay)
        return recording ? Clock::Paced : Clock::Host;
    if (!environment("HOMM3_REAL_CLOCK").empty())
        return Clock::Host;
    return environment("HOMM3_REPLAY_PACE") == "1" ? Clock::Paced : Clock::Virtual;
}

}

namespace {
char** g_arguments;
}

void keepArguments(char** arguments)
{
    g_arguments = arguments;
}

bool startup(Program program)
{
    t_task = &mainTask();

    const std::string replay = environment("HOMM3_INPUT_REPLAY");
    g_unattended = !replay.empty();
    std::optional<std::string> data = dataFolder();
    if (!data)
        return false;
    g_dataRoot = std::move(*data);
    g_userRoot = environment("HOMM3_USER_DATA");
    if (g_userRoot.empty())
        g_userRoot = system::playerFolder();
    g_userRoot = withoutTrailingSlash(g_userRoot).string();
    std::error_code error;
    fs::create_directories(g_userRoot, error);
    if (error) {
        log("cannot create the player's folder %s: %s", g_userRoot.c_str(),
            error.message().c_str());
        return false;
    }

    const std::optional<std::string> record = program == Program::Game ? recordingPath() : std::nullopt;
    g_clock = clockFor(g_unattended, record.has_value());
    // The game's time of day starts at the host's.
    if (record && !g_unattended)
        g_virtualDate = static_cast<i64>(std::time(nullptr)) - kVirtualStart / 1000;
    trace::open();
    g_paceOrigin = std::chrono::steady_clock::now();
    if (program == Program::Editor)
        return true;
    if (!window::startup(replay, record.value_or(""), environment("HOMM3_SCREENSHOT")))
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

std::string platform::environment(const char* name)
{
    return host::environment(name);
}

std::string platform::programFolder()
{
    const char* folder = SDL_GetBasePath();
    return gamePathOf(folder ? folder : "/");
}

void platform::startAgain()
{
    if (host::unattended()) {
        host::log("the game would start again; its replay ends here");
        std::exit(0);
    }
    // The recording and the sound end with this run.
    host::shutdown();
    system::startAgain(host::g_arguments);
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
