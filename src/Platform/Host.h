// The host services behind the builds other than Windows: the game's clock, its
// threads, the two roots of its file system and the window. C++17, for
// the platform layer only; the game reaches them through
// the interfaces of include/Platform.
#ifndef HOMM3_PLATFORM_HOST_H
#define HOMM3_PLATFORM_HOST_H

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>

#include "fixed_ints.h"

namespace platform::host {

// A request for default settings runs in place of startup. Return the exit
// status for this command, or nothing to continue starting the program.
std::optional<i32> settingsCommand(i32 argc, char** argv, std::string (*defaults)());

// Startup and shutdown of everything below. startup reads HOMM3_DATA,
// HOMM3_USER_DATA, HOMM3_INPUT_REPLAY, HOMM3_INPUT_RECORD,
// HOMM3_REPLAY_PACE and HOMM3_SCREENSHOT; Session.h describes what a
// session keeps.
// An editor has no session: nothing of it is recorded. Its window is its own
// (docs/dialogs.md).
enum class Program { Game, Editor };
bool startup(Program program = Program::Game);
void shutdown();

// The value of an environment variable, "" when it is not set.
std::string environment(const char* name);

// Writes a line to the standard error stream, prefixed with [homm3].
void log(const char* format, ...);

// The port was asked for something it cannot do. Nothing is dropped
// without a word: the line goes to the log, once for each kind, and an
// unattended run that made such a report ends with kReportedStatus, so
// that a test fails. A condition the game itself handles, such as a file
// that may be missing, is not a report.
void report(const char* kind, const char* format, ...);
bool reported();
const i32 kReportedStatus = 70;

// --- The clock --------------------------------------------------------
//
// Milliseconds, as timeGetTime counts them. Under an input replay the
// clock is virtual: it starts at a fixed value and moves only when the
// game waits (sleep, a timed wait, an empty pump), so a run does
// the same work at the same game time every time, as fast as the host
// allows. While input is recorded the clock is the same virtual clock,
// kept to the host's pace: a wait that the virtual clock passes at once
// is also slept on the host, and where the game computed for longer than
// its clock shows, the recording moves the clock on and writes that down.
// So the game sees the host's time, and a replay of the recording does
// the same work at the same game times.
// HOMM3_REPLAY_PACE=1 paces a replay the same way, to watch it. With
// neither, it is the host's monotonic clock.
std::uint32_t ticks();
// The same without moving a virtual clock on, for a log; any thread.
std::uint32_t clockUnread();
bool virtualClock();

// No person is at the controls: a replay drives the game.
bool unattended();

// How far the host's clock is ahead of a recording's, in milliseconds
// (0 without a recording), and the step that takes it up. A recording
// notes each step as an action, which its replay repeats.
std::uint32_t clockLag();
void advanceClock(std::uint32_t milliseconds);

// The time of day in seconds since 1970 when the virtual clock started:
// 2000-01-01 by default, a recording's own date (InputReplay.h) when
// one is replayed.
void setVirtualDate(i64 seconds);
i64 virtualDate();

// The game pumped its input and there was none. The virtual clock moves on
// by one millisecond; the game's other threads get their turn either way.
void idle();

// --- Threads ----------------------------------------------------------
//
// The game's threads (the set-up screen's pointer, the sound helpers)
// take turns with the main thread instead of running beside it: one runs
// at a time, and the others run while it waits. The main thread lets them
// run whenever it pumps its input or waits. Their order is therefore fixed,
// a browser can run them as fibers, and the game's unguarded shared state
// stays as consistent as it was on one Windows processor.
using TaskStart = std::function<void()>;
using TaskId = std::uint32_t;

// Starts a task; it first runs at the next pump or wait of the main
// thread. The identifier is never 0.
TaskId startTask(TaskStart start);
bool taskFinished(TaskId task);
TaskId currentTask();
const TaskId kMainTask = 1;

// Waits until ready() is true or, with a timeout, until that many
// milliseconds have passed. Returns false on the timeout. ready is evaluated
// only while no other task runs.
bool waitUntil(const std::function<bool()>& ready,
               std::optional<std::uint32_t> timeoutMs = std::nullopt);
void sleep(std::uint32_t milliseconds);

// Ends the calling task (not the main thread) at once, as _endthread does.
[[noreturn]] void exitTask();

// Lets the other tasks run that can (main thread only; others return).
void yieldToTasks();

// --- Files --------------------------------------------------------------
//
// The game's file system has two roots: the installed game (HOMM3_DATA,
// read only) and the player's folder (HOMM3_USER_DATA), where everything the
// game writes goes. System.h gives both when they are not named. A game path
// is looked up in the player's folder first.
const std::string& dataRoot();
const std::string& userRoot();

// The folder of the game that a person named, who may mean its Data folder.
std::filesystem::path gameFolder(const std::filesystem::path& named);

}

#endif
